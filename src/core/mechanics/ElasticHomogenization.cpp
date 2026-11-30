#include "mechanics/ElasticHomogenization.h"

#include <Eigen/Eigenvalues>
#include <Eigen/IterativeLinearSolvers>
#include <Eigen/Sparse>

#include <cmath>

namespace resonant::mechanics {

namespace {

using Mat24 = Eigen::Matrix<double, 24, 24>;
using Mat6x24 = Eigen::Matrix<double, 6, 24>;
using Vec24 = Eigen::Matrix<double, 24, 1>;
using Vec6 = Eigen::Matrix<double, 6, 1>;

// The element of a box h0 x h1 x h2 with one stiffness: K = int B^T C B dV and
// S = int C B dV (so that the element's stress integral is C E V + S u and its
// load for a macroscopic strain E is -S^T E).
struct Element {
    Mat24 K = Mat24::Zero();
    Mat6x24 S = Mat6x24::Zero();
    double volume = 0.0;

    Element(const std::array<double, 3>& h, const Stiffness6& C)
    {
        volume = h[0] * h[1] * h[2];
        const double g = 1.0 / std::sqrt(3.0), w = volume / 8.0;
        for (int gz = 0; gz < 2; ++gz)
            for (int gy = 0; gy < 2; ++gy)
                for (int gx = 0; gx < 2; ++gx) {
                    const double p[3] = {gx ? g : -g, gy ? g : -g, gz ? g : -g};
                    Mat6x24 B = Mat6x24::Zero();
                    for (int a = 0; a < 8; ++a) {
                        const double s[3] = {(a & 1) ? 1.0 : -1.0, (a & 2) ? 1.0 : -1.0, (a & 4) ? 1.0 : -1.0};
                        const double f[3] = {1 + s[0] * p[0], 1 + s[1] * p[1], 1 + s[2] * p[2]};
                        const double dx = 0.125 * s[0] * f[1] * f[2] * 2.0 / h[0];
                        const double dy = 0.125 * f[0] * s[1] * f[2] * 2.0 / h[1];
                        const double dz = 0.125 * f[0] * f[1] * s[2] * 2.0 / h[2];
                        const int c = 3 * a;
                        B(0, c) = dx;       // xx
                        B(1, c + 1) = dy;   // yy
                        B(2, c + 2) = dz;   // zz
                        B(3, c) = dy;       // xy (engineering)
                        B(3, c + 1) = dx;
                        B(4, c + 1) = dz;   // yz
                        B(4, c + 2) = dy;
                        B(5, c + 2) = dx;   // zx
                        B(5, c) = dz;
                    }
                    const Mat6x24 CB = C * B;
                    K += w * B.transpose() * CB;
                    S += w * CB;
                }
    }
};

}  // namespace

Stiffness6 isotropicStiffness(double E, double nu)
{
    const double lambda = E * nu / ((1.0 + nu) * (1.0 - 2.0 * nu)), mu = E / (2.0 * (1.0 + nu));
    Stiffness6 c = Stiffness6::Zero();
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            c(i, j) = lambda;
        c(i, i) = lambda + 2.0 * mu;
        c(3 + i, 3 + i) = mu;
    }
    return c;
}

std::vector<double> phaseFractions(const ElasticCell& cell)
{
    std::vector<double> f(cell.materials.size(), 0.0);
    for (int m : cell.material)
        if (m >= 0 && static_cast<size_t>(m) < f.size())
            f[static_cast<size_t>(m)] += 1.0;
    for (double& v : f)
        v /= static_cast<double>(std::max<size_t>(cell.material.size(), 1));
    return f;
}

Stiffness6 voigtStiffness(const ElasticCell& cell)
{
    const auto f = phaseFractions(cell);
    Stiffness6 c = Stiffness6::Zero();
    for (size_t m = 0; m < f.size(); ++m)
        c += f[m] * cell.materials[m];
    return c;
}

Stiffness6 reussStiffness(const ElasticCell& cell)
{
    const auto f = phaseFractions(cell);
    Stiffness6 s = Stiffness6::Zero();
    for (size_t m = 0; m < f.size(); ++m)
        s += f[m] * cell.materials[m].inverse();
    return s.inverse();
}

Result<double> effectiveDensity(const ElasticCell& cell)
{
    if (cell.density.size() != cell.materials.size())
        return Result<double>::failure("the effective density needs the density of every phase");
    const auto f = phaseFractions(cell);
    double rho = 0.0;
    for (size_t m = 0; m < f.size(); ++m)
        rho += f[m] * cell.density[m];
    return rho;
}

Result<ElasticHomogenized> homogenizeElastic(const ElasticCell& cell, double tolerance, const std::function<bool()>& cancelled)
{
    using R = Result<ElasticHomogenized>;
    const int nx = cell.n[0], ny = cell.n[1], nz = cell.n[2];
    if (nx < 1 || ny < 1 || nz < 1)
        return R::failure("an elastic cell has at least one voxel along each axis");
    const size_t voxels = static_cast<size_t>(nx) * ny * nz;
    if (cell.material.size() != voxels)
        return R::failure("an elastic cell has one material index per voxel");
    if (cell.materials.empty())
        return R::failure("an elastic cell has at least one material");
    for (double h : cell.size)
        if (!(h > 0.0))
            return R::failure("the sizes of an elastic cell are positive");
    for (int m : cell.material)
        if (m < 0 || static_cast<size_t>(m) >= cell.materials.size())
            return R::failure("a voxel names a material the cell does not have");
    for (size_t m = 0; m < cell.materials.size(); ++m) {
        const Stiffness6& c = cell.materials[m];
        if (!c.allFinite() || (c - c.transpose()).norm() > 1e-9 * std::max(c.norm(), 1e-300))
            return R::failure("the stiffness of material " + std::to_string(m) + " is not symmetric");
        Eigen::SelfAdjointEigenSolver<Stiffness6> eig(c);
        if (eig.eigenvalues()[0] <= 0.0)
            return R::failure("the stiffness of material " + std::to_string(m) + " is not positive definite (an empty phase needs a small stiffness, not zero)");
    }
    const std::array<double, 3> h{cell.size[0] / nx, cell.size[1] / ny, cell.size[2] / nz};
    std::vector<Element> elements;
    elements.reserve(cell.materials.size());
    for (const auto& c : cell.materials)
        elements.emplace_back(h, c);

    const auto node = [&](int i, int j, int k) { return (i % nx) + nx * ((j % ny) + ny * (k % nz)); };
    const int N = nx * ny * nz, dofs = 3 * N;
    auto dofsOf = [&](int i, int j, int k) {
        std::array<int, 24> d{};
        for (int a = 0; a < 8; ++a) {
            const int nd = node(i + (a & 1), j + ((a >> 1) & 1), k + ((a >> 2) & 1));
            for (int c = 0; c < 3; ++c)
                d[static_cast<size_t>(3 * a + c)] = 3 * nd + c;
        }
        return d;
    };

    ElasticHomogenized out;
    Stiffness6 voigt = Stiffness6::Zero();
    {
        const auto f = phaseFractions(cell);
        for (size_t m = 0; m < f.size(); ++m)
            voigt += f[m] * cell.materials[m];
    }
    const double total = cell.size[0] * cell.size[1] * cell.size[2];

    // One voxel in total, or a homogeneous cell: the fluctuation vanishes.
    bool homogeneous = true;
    for (int m : cell.material)
        homogeneous = homogeneous && m == cell.material.front();
    if (homogeneous || N == 1) {
        out.effective = voigt;
        return out;
    }

    std::vector<Eigen::Triplet<double>> triplets;
    triplets.reserve(voxels * 576);
    for (int k = 0; k < nz; ++k)
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i) {
                const size_t v = static_cast<size_t>(i) + static_cast<size_t>(nx) * (j + static_cast<size_t>(ny) * k);
                const Element& e = elements[static_cast<size_t>(cell.material[v])];
                const auto d = dofsOf(i, j, k);
                for (int a = 0; a < 24; ++a)
                    for (int b = 0; b < 24; ++b)
                        if (d[static_cast<size_t>(a)] >= 3 && d[static_cast<size_t>(b)] >= 3 && e.K(a, b) != 0.0)
                            triplets.emplace_back(d[static_cast<size_t>(a)] - 3, d[static_cast<size_t>(b)] - 3, e.K(a, b));
            }
    // The displacement of node 0 is fixed (the rigid translations): its three rows and columns are dropped.
    Eigen::SparseMatrix<double> A(dofs - 3, dofs - 3);
    A.setFromTriplets(triplets.begin(), triplets.end());
    triplets.clear();
    triplets.shrink_to_fit();
    Eigen::ConjugateGradient<Eigen::SparseMatrix<double>, Eigen::Lower | Eigen::Upper, Eigen::IncompleteCholesky<double>> cg;
    cg.setTolerance(tolerance);
    cg.setMaxIterations(std::max<Eigen::Index>(2000, 4 * A.rows()));
    cg.compute(A);
    if (cg.info() != Eigen::Success)
        return R::failure("the preconditioner of the elastic cell could not be built");
    out.unknowns = dofs - 3;

    for (int load = 0; load < 6; ++load) {
        if (cancelled && cancelled())
            return R::failure("cancelled");
        Vec6 E = Vec6::Zero();
        E[load] = 1.0;
        Eigen::VectorXd b = Eigen::VectorXd::Zero(dofs);
        for (int k = 0; k < nz; ++k)
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i) {
                    const size_t v = static_cast<size_t>(i) + static_cast<size_t>(nx) * (j + static_cast<size_t>(ny) * k);
                    const Element& e = elements[static_cast<size_t>(cell.material[v])];
                    const Vec24 f = -(e.S.transpose() * E);
                    const auto d = dofsOf(i, j, k);
                    for (int a = 0; a < 24; ++a)
                        b(d[static_cast<size_t>(a)]) += f(a);
                }
        const Eigen::VectorXd x = cg.solve(b.tail(dofs - 3));
        if (cg.info() != Eigen::Success && cg.error() > 1e3 * tolerance)
            return R::failure("conjugate gradients did not converge on the elastic cell (relative residual " + std::to_string(cg.error()) + ")");
        out.residual = std::max(out.residual, cg.error());
        out.iterations = std::max(out.iterations, static_cast<int>(cg.iterations()));
        Eigen::VectorXd u = Eigen::VectorXd::Zero(dofs);
        u.tail(dofs - 3) = x;
        Vec6 stress = Vec6::Zero();
        double energy = 0.0;
        for (int k = 0; k < nz; ++k)
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i) {
                    const size_t v = static_cast<size_t>(i) + static_cast<size_t>(nx) * (j + static_cast<size_t>(ny) * k);
                    const size_t m = static_cast<size_t>(cell.material[v]);
                    const Element& e = elements[m];
                    const auto d = dofsOf(i, j, k);
                    Vec24 ue;
                    for (int a = 0; a < 24; ++a)
                        ue(a) = u(d[static_cast<size_t>(a)]);
                    const Vec6 su = e.S * ue;
                    stress += cell.materials[m] * E * e.volume + su;
                    energy += E.dot(cell.materials[m] * E) * e.volume + 2.0 * E.dot(su) + ue.dot(e.K * ue);
                }
        stress /= total;
        energy /= total;
        out.effective.col(load) = stress;
        const double macro = E.dot(stress);
        out.hillMandel = std::max(out.hillMandel, std::abs(energy - macro) / std::max(std::abs(macro), 1e-300));
    }
    out.asymmetry = (out.effective - out.effective.transpose()).norm() / std::max(out.effective.norm(), 1e-300);
    return out;
}

Result<PlaneWaves> planeWaves(const Stiffness6& c, double density, const Eigen::Vector3d& direction)
{
    using R = Result<PlaneWaves>;
    if (!(density > 0.0))
        return R::failure("plane waves need a positive density");
    if (!(direction.norm() > 0.0))
        return R::failure("plane waves need a direction");
    const Eigen::Vector3d n = direction.normalized();
    // The Christoffel tensor G_ik = C_ijkl n_j n_l, with the Voigt index of each pair.
    static constexpr int voigt[3][3] = {{0, 3, 5}, {3, 1, 4}, {5, 4, 2}};
    Eigen::Matrix3d gamma = Eigen::Matrix3d::Zero();
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k)
            for (int j = 0; j < 3; ++j)
                for (int l = 0; l < 3; ++l)
                    gamma(i, k) += c(voigt[i][j], voigt[k][l]) * n[j] * n[l];
    Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> eig(0.5 * (gamma + gamma.transpose()));
    if (eig.info() != Eigen::Success || eig.eigenvalues()[0] <= 0.0)
        return R::failure("the stiffness gives no real wave speed along that direction (it is not positive definite)");
    PlaneWaves out;
    for (int m = 0; m < 3; ++m) {
        out.speed[m] = std::sqrt(eig.eigenvalues()[m] / density);
        out.impedance[m] = density * out.speed[m];
    }
    out.polarization = eig.eigenvectors();
    return out;
}

Result<EngineeringConstants> engineeringConstants(const Stiffness6& c)
{
    using R = Result<EngineeringConstants>;
    Eigen::FullPivLU<Stiffness6> lu(c);
    if (!lu.isInvertible())
        return R::failure("the stiffness is singular: it has no compliance");
    const Stiffness6 s = lu.inverse();
    for (int i = 0; i < 6; ++i)
        if (!(s(i, i) > 0.0))
            return R::failure("the stiffness is not positive definite: a compliance on the diagonal is not positive");
    EngineeringConstants e;
    e.E1 = 1.0 / s(0, 0);
    e.E2 = 1.0 / s(1, 1);
    e.E3 = 1.0 / s(2, 2);
    e.G12 = 1.0 / s(3, 3);
    e.G23 = 1.0 / s(4, 4);
    e.G31 = 1.0 / s(5, 5);
    e.nu12 = -s(1, 0) / s(0, 0);
    e.nu23 = -s(2, 1) / s(1, 1);
    e.nu31 = -s(0, 2) / s(2, 2);
    return e;
}

}  // namespace resonant::mechanics
