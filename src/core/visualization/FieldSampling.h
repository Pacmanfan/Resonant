#pragma once

// Reading a dataset at a position (REQ-CHAT-20261128-012, RES-VIS-010, ADR-000248), the way
// its metadata says values between samples may be read:
//
//   none           only at a sample (a position between samples has no value)
//   nearest        the nearest sample (on a mesh: the nearest node of the containing cell)
//   linear         trilinear on a grid; the linear shape functions of lines, triangles,
//                  tetrahedra, quadrilaterals (bilinear) and hexahedra (trilinear)
//   cell-constant  the value of the containing cell, never blended with its neighbours
//   element-shape  the cell's own shape functions (20-node hexahedra: quadratic serendipity)
//
// A sample says whether the position is inside the dataset's domain, whether a value exists
// there (masked samples and interpolation corners are not silently used), which samples and
// weights made it, and why not when it is not valid.
//
// Point location on a mesh tests every cell (bounding box first, then the inverse of the
// cell's map by Newton iteration): fine for probes, not for millions of queries.
//
// Cells of a grid are numbered cu = max(nu - 1, 1), cv = max(nv - 1, 1):
// cell (iu, iv, iw) is cell iu + cu * (iv + cv * iw). A position on a face between two cells
// reads the cell with the lower index.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/FieldDataset.h"

#include <complex>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace resonant::visualization {

struct FieldSample {
    bool inside = false;  // in the dataset's domain (within the tolerance of a surface, line or plane)
    bool valid = false;   // inside, and a value exists there under the dataset's interpolation
    std::string reason;   // why not, when not valid
    Interpolation interpolation = Interpolation::None;
    std::vector<std::complex<double>> values;              // one per component (empty when not valid)
    std::vector<std::pair<std::size_t, double>> weights;   // the tuples read and their weights
    std::size_t cell = std::numeric_limits<std::size_t>::max();  // the containing cell, when there is one
    double distance = 0.0;  // from the domain (a plane, a surface, a line), m
};

// `tolerance` (m): how far from a surface, a line or a planar grid a position may be and still
// count as on it; 0 takes 1e-6 of the dataset's characteristic spacing.
Result<FieldSample> sampleAt(const FieldDataset& dataset, std::size_t frame, const Vec3& position, double tolerance = 0.0);
// The same for a dataset the caller has validated already (integrators read thousands of
// samples of one dataset; validating a mesh each time would cost a pass over it per sample).
Result<FieldSample> sampleValidated(const FieldDataset& dataset, std::size_t frame, const Vec3& position, double tolerance = 0.0);
// A dataset on a sampled axis (a time series, a spectrum) read at an axis coordinate.
Result<FieldSample> sampleAxisAt(const FieldDataset& dataset, std::size_t frame, double coordinate);

// The shape functions of a cell at natural coordinates xi (lines: t in [0, 1]; triangles and
// tetrahedra: barycentric (u, v, w) with N0 = 1 - u - v - w; quadrilaterals and hexahedra:
// [-1, 1] per axis), and their derivatives with respect to xi (rows: nodes).
void shapeFunctions(CellType type, const Vec3& xi, Eigen::VectorXd& n, Eigen::MatrixXd& dn);

}  // namespace resonant::visualization
