#pragma once

// Tensor visualization (REQ-CHAT-20261128-019, RES-VIS-038..041, ADR-000262).
//
// - Invariants of a second-order tensor as named derivations: I1 (the trace), I2 (the sum of the
//   principal 2 x 2 minors: (I1^2 - tr T^2) / 2), I3 (the determinant), and the norm of the
//   deviator.
// - Tensor glyphs at sampled points of a real symmetric tensor field: an ellipsoid or three
//   principal axes along the eigenvectors, each half-axis |lambda_i| x scale long, with the sign
//   of every principal value kept (tension and compression are drawn apart, never folded into a
//   magnitude). The frame of the axes is the dataset's.
// - Directional surfaces of a material tensor: r(n) = n^T K n along every direction n (a
//   conductivity, a permittivity, a diffusion tensor: the property along that direction), and
//   the directional Young's modulus E(n) = 1 / (n n : S : n n) of a 6 x 6 stiffness in the
//   stated Voigt order (xx yy zz yz zx xy or xx yy zz xy yz zx), with engineering shear.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/DataGeometry.h"
#include "visualization/FieldDataset.h"

#include <Eigen/Core>

#include <array>
#include <string>
#include <vector>

namespace resonant::visualization {

// I1, I2 or I3 (k = 1, 2, 3) of a second-order tensor.
Result<FieldDataset> invariant(const FieldDataset& source, int k);
// |dev T| = sqrt(dev T : dev T) of a real symmetric tensor.
Result<FieldDataset> deviatorNorm(const FieldDataset& source);

enum class TensorGlyphShape { Ellipsoid, PrincipalAxes };

struct TensorGlyphOptions {
    TensorGlyphShape shape = TensorGlyphShape::Ellipsoid;
    double scale = 0.0;   // m of half-axis per unit of the quantity; 0: the largest |lambda| is half the spacing
    int stride = 1;       // every stride-th sample (or cell) along each grid axis, every stride-th of a mesh
    double minimumFraction = 0.0;  // glyphs whose largest |lambda| is below this fraction of the largest are left out
};

struct TensorGlyph {
    Vec3 centre = Vec3::Zero();
    Eigen::Matrix3d axes = Eigen::Matrix3d::Identity();  // columns: unit eigenvectors, by decreasing principal value
    Eigen::Vector3d values = Eigen::Vector3d::Zero();    // principal values (signed), decreasing
    Eigen::Vector3d radii = Eigen::Vector3d::Zero();     // m, |values| x scale
};

struct TensorGlyphSet {
    std::vector<TensorGlyph> glyphs;
    TensorGlyphShape shape = TensorGlyphShape::Ellipsoid;
    double scale = 0.0;
    double largest = 0.0;
    std::string unit, frame;
    std::size_t leftOut = 0;
    std::vector<std::string> notes;
};

Result<TensorGlyphSet> tensorGlyphs(const FieldDataset& dataset, std::size_t frame, const TensorGlyphOptions& options = {});

struct DirectionalSurface {
    std::vector<Vec3> positions;  // r(n) n, centred at the origin (m per unit, scaled by the caller)
    std::vector<double> values;   // r(n) at each vertex
    std::vector<std::array<std::uint32_t, 3>> triangles;
    double minimum = 0.0, maximum = 0.0;
    Vec3 minimumDirection = Vec3::UnitX(), maximumDirection = Vec3::UnitX();
};

// n^T K n over the sphere of directions (`subdivisions` refinements of an icosahedron).
Result<DirectionalSurface> directionalSurface(const Eigen::Matrix3d& tensor, int subdivisions = 3);
enum class VoigtOrder { XxYyZzYzZxXy, XxYyZzXyYzZx };
// The directional Young's modulus of a stiffness (Pa) in the stated Voigt order.
Result<DirectionalSurface> youngsModulusSurface(const Eigen::Matrix<double, 6, 6>& stiffness, VoigtOrder order, int subdivisions = 3);

}  // namespace resonant::visualization
