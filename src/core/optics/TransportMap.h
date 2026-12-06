// The transport map of inverse caustic design (REQ-CHAT-20261206-003, RES-COPT-016).
//
// Each part of an element's aperture is assigned the part of the target that receives its light:
// the L2-optimal transport map T from the source's irradiance on the aperture (mu) to the target's
// distribution (nu), both on the unit square [0, 1]^2 (the aperture and the target rectangle, each
// normalized). By Brenier's theorem T(x) = x - grad psi(x), psi being c-concave for the cost
// |x - y|^2 / 2. psi and its dual phi are found by the back-and-forth method of Jacobs and Leger
// (Numer. Math. 146, 2020): gradient ascent on the dual Kantorovich functional in the H^1 metric
// (each step one Neumann Poisson solve), alternating between the two potentials, each obtained from
// the other by the c-transform (separable discrete Legendre transforms, linear time). The
// push-forward T#mu is formed by sampling each source cell and depositing its power bilinearly; its
// L1 distance to nu is reported. That estimate has a floor of a few percent from its own sampling
// (a moire where the map compresses), so convergence is judged by the dual functional: the
// iteration stops when it has stopped rising (or when the L1 distance meets its tolerance).
//
// A Poisson grid deformation (Yue et al., ACM TOG 33(5), 2014) was tried first and rejected: on a
// high-contrast target (a bright square, text) the cells next to a corner shear to zero area while
// still short of power, and the iteration stalls. The optimal map has no mesh to fold, and being the
// gradient of a convex function it is what a smooth refracting surface can produce.
#pragma once
#include "foundation/Result.h"

#include <Eigen/Core>
#include <functional>
#include <nlohmann/json.hpp>
#include <vector>

namespace resonant::optics {

struct TransportSettings {
    int maxIterations = 400;
    double tolerance = 0.01;       // converged when sum |T#mu - nu| / sum nu falls below this...
    double dualTolerance = 1e-7;   // ...or the dual functional rose by less than this (relative) over 10 iterations
    int stallIterations = 40;      // stop, not converged, when neither improves for this many iterations
    int samples = 3;               // push-forward samples per cell and axis, at least (see pushForward)
    nlohmann::json toJson() const;
    static TransportSettings fromJson(const nlohmann::json& j);
};

struct TransportIteration {
    int iteration = 0;
    double l1Error = 0;    // sum |T#mu - nu| / sum nu
    double dualValue = 0;  // the dual Kantorovich functional (rises to the transport cost)
    double sigma = 0;      // the H^1 step
};

struct TransportMap {
    int nx = 0, ny = 0;                  // cells over the unit square (index j * nx + i)
    std::vector<Eigen::Vector2d> map;    // T at each cell centre ((i + 0.5) / nx, (j + 0.5) / ny), target coordinates in [0, 1]^2
    std::vector<double> potential;       // psi at the cell centres
    std::vector<double> pushforward;     // T#mu with mean 1 (compare with the target scaled to mean 1)
    std::vector<TransportIteration> history;
    bool converged = false;
    double l1Error = 0;
    double seconds = 0;

    // T at a normalized aperture point: bilinear between the cell centres, extended linearly over the
    // outer half cell, clamped to the unit square.
    Eigen::Vector2d at(double s, double t) const;
    // T at the nodes of a regular mx x my grid spanning the aperture edge to edge (a height field's
    // nodes: (i / (mx - 1), j / (my - 1))), index j * mx + i.
    std::vector<Eigen::Vector2d> resample(int mx, int my) const;
    nlohmann::json summary() const;
};

// `target`: the power each target cell should receive (any scale, >= 0, some > 0), nx x ny, row-major.
// `source`: the irradiance on each aperture cell (same grid; empty: uniform). Both at least 2 x 2.
Result<TransportMap> computeTransportMap(const std::vector<double>& target, int nx, int ny, const std::vector<double>& source = {},
                                         const TransportSettings& settings = {}, const std::function<bool()>& cancelled = {});

// The push-forward of `density` (nx x ny) by a map given at the cell centres; the result has the same
// sum. Each cell is sampled as finely as its image spans target cells, and at least `minSamples` x
// `minSamples` times (one sample per cell aliases where the map stretches by a fraction).
std::vector<double> pushForward(const std::vector<double>& density, const std::vector<Eigen::Vector2d>& map, int nx, int ny, int minSamples = 1);

}  // namespace resonant::optics
