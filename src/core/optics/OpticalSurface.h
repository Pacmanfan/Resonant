// Optical surfaces and their intersection with rays (REQ-CHAT-20261206-002, RES-COPT-004).
//
// A surface lives in its own frame: origin `center`, axes u, v and w = `normal` (v from `up`).
// Its front side is the +w side; the normal a hit reports faces it.
//   plane         z = 0 within a rectangle or a disc
//   sphere        a spherical cap with its vertex at the origin, radius R (signed: R > 0 puts
//                 the centre of curvature on the +w side), within the aperture
//   height-field  a freeform z = h(x, y) on a regular grid over the rectangle, interpolated
//                 bicubically (Catmull-Rom: continuous slopes); found by marching through
//                 its height range and bisecting
//   mesh          triangles (Moller-Trumbore) under a bounding-volume hierarchy; a scene
//                 object's tessellation can be one
#pragma once

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "geometry/TriangleMesh.h"

#include <nlohmann/json.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace resonant::optics {

enum class SurfaceShape { Plane, Sphere, HeightField, Mesh };
std::string toString(SurfaceShape shape);

struct HeightField {
    int nx = 2, ny = 2;              // nodes along x and y
    double width = 0.1, height = 0.1; // m: x in [-width/2, width/2], y in [-height/2, height/2]
    std::vector<double> z;            // m, row-major: z[j * nx + i]

    static HeightField flat(int nx, int ny, double width, double height);
    double node(int i, int j) const;
    // Height and its gradient at (x, y) (clamped to the rectangle).
    double at(double x, double y) const;
    void gradient(double x, double y, double& dzdx, double& dzdy) const;
    // The lowest and highest node.
    double minZ() const;
    double maxZ() const;
    // Bounds on the interpolated surface. Catmull-Rom weights can be negative, so between
    // nodes the surface can rise above the highest node or dip below the lowest. The negative
    // weight is at most 1/8 per axis (t(1-t)/2), 9/32 for the tensor product, so the surface
    // stays within 9/32 of the node range outside [minZ, maxZ].
    double lowerBound() const;
    double upperBound() const;
};

struct SurfaceHit {
    double t = 0;                   // distance along the (unit) ray direction
    Vec3 point = Vec3::Zero();      // world
    Vec3 normal = Vec3::UnitZ();    // world, unit, on the front (+w) side
    double x = 0, y = 0;            // local coordinates of the hit
    int triangle = -1;              // mesh: the triangle hit
};

class OpticalSurface {
public:
    static OpticalSurface plane(const Vec3& center, const Vec3& normal, const Vec3& up, double width, double height,
                                const std::string& aperture = "rectangle");
    static OpticalSurface sphere(const Vec3& center, const Vec3& normal, const Vec3& up, double radius, double width, double height,
                                 const std::string& aperture = "disc");
    static OpticalSurface heightField(const Vec3& center, const Vec3& normal, const Vec3& up, HeightField field);
    // Triangles given in world coordinates (the frame is then the identity).
    static OpticalSurface mesh(const TriangleMesh& triangles, const Mat4& model);

    SurfaceShape shape() const { return shape_; }
    const Vec3& center() const { return center_; }
    Vec3 normal() const { return axes_.col(2); }
    Vec3 up() const { return axes_.col(1); }
    const Mat3& axes() const { return axes_; }  // columns u, v, w
    double width() const { return width_; }
    double height() const { return height_; }
    double radius() const { return radius_; }
    const std::string& aperture() const { return aperture_; }
    const HeightField& field() const { return field_; }
    void setField(HeightField field);  // new heights (same frame); a height field's bounds are kept current
    // A plane's rectangle bounded across its local x by two profiles: the heights (local y) of
    // two curves at equally spaced points from x = -width/2 to +width/2, Catmull-Rom between
    // them. A point counts only between the curves. The plate's edge walls use it so that each
    // wall ends where the faces meet it instead of standing above a face that is lower there.
    void setProfile(const std::vector<double>& first, const std::vector<double>& second);
    bool profiled() const { return profiled_; }
    // The two profiles' heights at local x (equal to -height/2 and +height/2 without a profile).
    double profileLow(double x) const;
    double profileHigh(double x) const;
    std::size_t triangleCount() const { return tri_.size(); }
    std::vector<double> triangleAreas() const;  // mesh: m^2 per triangle

    // The nearest hit with t in (tMin, tMax) of the ray (origin, unit direction), world frame.
    std::optional<SurfaceHit> intersect(const Vec3& origin, const Vec3& direction, double tMin, double tMax) const;
    // The front normal at local (x, y) (plane, sphere, height field).
    Vec3 normalAt(double x, double y) const;
    // Local (x, y, z) -> world.
    Vec3 toWorld(const Vec3& local) const { return center_ + axes_ * local; }
    Vec3 toLocal(const Vec3& world) const { return axes_.transpose() * (world - center_); }
    // Whether local (x, y) lies within the aperture.
    bool inside(double x, double y) const;
    // The surface's area (m^2) within its aperture (exact for planes, numerical otherwise).
    double area() const;
    // A display mesh of the surface (resolution x resolution points over the aperture).
    TriangleMesh tessellate(int resolution) const;

    nlohmann::json toJson() const;
    static Result<OpticalSurface> fromJson(const nlohmann::json& j);

private:
    struct Node {
        Eigen::Vector3d lo, hi;
        int left = -1, right = -1, first = 0, count = 0;
    };
    void buildHierarchy();
    std::optional<SurfaceHit> intersectMesh(const Vec3& o, const Vec3& d, double tMin, double tMax) const;
    std::optional<SurfaceHit> intersectField(const Vec3& o, const Vec3& d, double tMin, double tMax) const;

    SurfaceShape shape_ = SurfaceShape::Plane;
    Vec3 center_ = Vec3::Zero();
    Mat3 axes_ = Mat3::Identity();
    std::string aperture_ = "rectangle";
    double width_ = 0.1, height_ = 0.1, radius_ = 0.0;
    HeightField field_;
    HeightField profileFirst_, profileSecond_;  // 1-D (two equal rows) along local x
    bool profiled_ = false;
    double fieldLo_ = 0, fieldHi_ = 0;  // bounds on the interpolated field, for intersection (scanning every node per ray is slow)
    std::vector<std::array<Vec3, 3>> tri_;  // world coordinates (mesh)
    std::vector<int> order_;                // triangle order of the hierarchy's leaves
    std::vector<Node> nodes_;
};

}  // namespace resonant::optics
