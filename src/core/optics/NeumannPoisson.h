// The Poisson equation on a regular grid with zero-flux (Neumann) edges, solved exactly by the
// cosine transform (REQ-CHAT-20261206-003, RES-COPT-016).
//
// The operator is the grid's graph Laplacian: (L u)_ij = sum over the existing neighbours of
// (u_nb - u_ij) / h^2, with h = hx along i and hy along j. Its eigenvectors are the products of
// DCT-II basis vectors, with eigenvalues -(4 sin^2(pi k / 2n) / hx^2 + 4 sin^2(pi l / 2m) / hy^2).
// Two uses in inverse design:
//   - the transport map: cells of the aperture grid, the excess of each cell's power;
//   - the surface: nodes of a height field, the least-squares integration of a slope field
//     (the normal equations of min sum_edges ((u_b - u_a) / h - e)^2 are exactly L u = f).
// An optional smoothing term lambda |L u|^2 adds lambda * mu^2 to each mode (mu = -eigenvalue),
// a regularization that is diagonal in the same basis.
#pragma once
#include <Eigen/Dense>
#include <vector>

namespace resonant::optics {

class NeumannPoisson {
public:
    // nx x ny unknowns (row-major: index j * nx + i), spacings hx, hy (> 0).
    NeumannPoisson(int nx, int ny, double hx, double hy);

    int nx() const { return nx_; }
    int ny() const { return ny_; }

    // Solves L u = f, or (with lambda > 0) the regularized (L - lambda L^2) u = f in the modal sense
    // u_hat = -f_hat / (mu + lambda mu^2). f is first shifted to zero mean (the solvability
    // condition of the pure Neumann problem); u has zero mean.
    std::vector<double> solve(const std::vector<double>& f, double lambda = 0.0) const;

    // (L u) for a given u, for checks.
    std::vector<double> apply(const std::vector<double>& u) const;

private:
    int nx_, ny_;
    double hx_, hy_;
    Eigen::MatrixXd cx_, cy_;  // orthonormal DCT-II: (n x n), row k = mode k
    Eigen::MatrixXd mu_;       // ny x nx, the operator's -eigenvalues (>= 0)
};

}  // namespace resonant::optics
