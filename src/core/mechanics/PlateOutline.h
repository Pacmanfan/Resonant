#pragma once

// Thin plates of any outline on the structural model (REQ-CHAT-20261129-004
// stage 2, RES-VMF; ADR-000293): outlines (a disc, rectangles, regular and
// custom polygons), their triangulation, a plate model of triangular Kirchhoff
// elements with edge conditions and point supports, and the deflection
// sampled anywhere on the plate from the element's own interpolation.
//
// Outlines are given in the plate's plane (coordinates along axis1, axis2,
// metres). A polygon must be simple and star-shaped about its centroid (every
// fan triangle from the centroid to an edge positively oriented, turning once):
// the triangulation is a fan from the centroid with each fan triangle divided
// uniformly; anything else is refused with the reason. A disc is meshed by
// rings of 6 k nodes: its edge is the inscribed polygon of 6 n sides (n rings),
// whose area falls short of the circle's by about 2 pi^2 / (3 (6 n)^2), stated.
//
// Edge conditions: free; simply supported (the deflection held at the edge
// nodes, rotations free - the condition that converges to the simply supported
// plate on straight and on polygon-approximated curved edges); clamped
// (deflection and both rotations held).

#include "foundation/Result.h"
#include "mechanics/PlateTriangle.h"
#include "mechanics/StructuralModel.h"

#include <complex>
#include <string>
#include <vector>

namespace resonant::mechanics {

struct PlateOutline {
    enum class Shape { Disc, Polygon };
    Shape shape = Shape::Polygon;
    std::string name;                       // "disc", "square", "equilateral triangle", "custom"
    double radius = 0.0;                    // Disc, m
    std::vector<Eigen::Vector2d> vertices;  // Polygon, counter-clockwise, m
};

PlateOutline discOutline(double radius);
PlateOutline rectangleOutline(double sideA, double sideB);           // centred on the origin
PlateOutline regularPolygonOutline(int sides, double circumradius);  // a vertex on +x
PlateOutline equilateralTriangleOutline(double side);                // centroid at the origin, base parallel to x
PlateOutline polygonOutline(std::vector<Eigen::Vector2d> vertices, std::string name = "custom");

Status validateOutline(const PlateOutline& outline);
double outlineArea(const PlateOutline& outline);  // of the outline itself (the circle for a disc), m^2
Eigen::Vector2d outlineCentroid(const PlateOutline& outline);

struct TriangulatedOutline {
    std::vector<Eigen::Vector2d> points;
    std::vector<std::array<int, 3>> triangles;  // counter-clockwise
    std::vector<int> boundary;                  // the edge nodes in order around the outline
    std::vector<int> boundaryEdge;              // per edge node: the polygon edge it lies on (-1: a vertex, or a disc)
    double meshArea = 0.0;                      // m^2
    std::string description;
};

// divisions: rings of a disc, or subdivisions of each fan triangle of a polygon.
Result<TriangulatedOutline> triangulateOutline(const PlateOutline& outline, int divisions);

enum class EdgeCondition { Free, SimplySupported, Clamped };
std::string_view toString(EdgeCondition condition);

struct PointSupport {
    Eigen::Vector2d position = Eigen::Vector2d::Zero();
    bool clamped = false;  // false: the deflection only (a pin); true: deflection and rotations (a clamp)
    std::string label;
};

struct PlateSpec {
    PlateOutline outline;
    double thickness = 1e-3;  // m
    ElasticMaterial material;
    EdgeCondition edge = EdgeCondition::Free;
    std::vector<EdgeCondition> polygonEdges;  // optional, per polygon edge (overrides `edge`)
    std::vector<PointSupport> supports;
    int divisions = 12;
    Vec3 origin = Vec3::Zero(), axis1 = Vec3::UnitX(), axis2 = Vec3::UnitY();
};

struct PlateModel {
    StructuralModel model;
    TriangulatedOutline mesh;
    std::vector<size_t> supportNodes;  // per point support: the node held
    std::vector<std::string> notes;
};

Result<PlateModel> buildPlate(const PlateSpec& spec);

// The deflection anywhere on a plate of triangular elements: the element's own
// reduced-cubic interpolation of the nodal dofs (not a smoothing).
class PlateDeflectionSampler {
public:
    explicit PlateDeflectionSampler(const PlateModel& plate);
    // The element containing a point of the plane, and false outside the mesh.
    bool locate(const Eigen::Vector2d& point, int& element) const;
    bool deflection(const Eigen::VectorXd& u, const Eigen::Vector2d& point, double& w) const;
    bool deflection(const Eigen::VectorXcd& u, const Eigen::Vector2d& point, std::complex<double>& w) const;
    // The nearest point of the mesh's edge.
    Eigen::Vector2d nearestEdgePoint(const Eigen::Vector2d& point) const;
    bool inside(const Eigen::Vector2d& point) const;
    Eigen::Vector2d lower() const { return lower_; }
    Eigen::Vector2d upper() const { return upper_; }

private:
    const PlateModel* plate_ = nullptr;
    std::vector<PlaneTriangle> corners_;
    std::vector<PlateTriangleInterpolation> interpolation_;
    Eigen::Vector2d lower_, upper_;
    int bins_ = 1;
    double binSize_ = 1.0;
    std::vector<std::vector<int>> buckets_;
    std::vector<Eigen::Vector2d> edge_;  // the boundary polygon
    template <typename V, typename S>
    bool sample(const V& u, const Eigen::Vector2d& point, S& w) const;
};

}  // namespace resonant::mechanics
