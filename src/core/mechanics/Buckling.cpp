#include "mechanics/Buckling.h"

#include <Eigen/Cholesky>
#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>

namespace resonant::mechanics {

Eigen::Matrix<double, 12, 12> frameGeometricStiffness(double N, double L)
{
    Eigen::Matrix<double, 12, 12> g = Eigen::Matrix<double, 12, 12>::Zero();
    const auto put = [&](const std::array<int, 4>& dofs, const Eigen::Matrix4d& block) {
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                g(dofs[static_cast<size_t>(i)], dofs[static_cast<size_t>(j)]) += block(i, j);
    };
    Eigen::Matrix4d b;  // the x-y plane: v, rz
    b << 36, 3 * L, -36, 3 * L, 3 * L, 4 * L * L, -3 * L, -L * L, -36, -3 * L, 36, -3 * L, 3 * L, -L * L, -3 * L, 4 * L * L;
    Eigen::Matrix4d c;  // the x-z plane: w, ry (a positive ry turns +x towards -z)
    c << 36, -3 * L, -36, -3 * L, -3 * L, 4 * L * L, 3 * L, -L * L, -36, 3 * L, 36, 3 * L, -3 * L, -L * L, 3 * L, 4 * L * L;
    put({1, 5, 7, 11}, b * (N / (30 * L)));
    put({2, 4, 8, 10}, c * (N / (30 * L)));
    return g;
}

Result<BucklingSolution> solveBuckling(const StructuralModel& model, const SystemMatrices& system, const Eigen::VectorXd& u, int count)
{
    using R = Result<BucklingSolution>;
    if (model.kind != ElementKind::Frame)
        return R::failure("linear buckling is implemented for frame models");
    const auto n = static_cast<Eigen::Index>(system.map.freeCount());
    if (n == 0)
        return R::failure("no free dofs");
    if (n > 3000)
        return R::failure("the dense buckling eigenproblem is limited to 3000 free dofs");
    BucklingSolution out;
    Eigen::MatrixXd G = Eigen::MatrixXd::Zero(n, n);
    for (const Element& e : model.elements) {
        const double N = frameAxialForce(model, e, u);
        out.axialForce.push_back(N);
        const double L = (model.nodes[static_cast<size_t>(e.nodes[1])] - model.nodes[static_cast<size_t>(e.nodes[0])]).norm();
        const Eigen::Matrix<double, 12, 12> c = frameReleaseTransform(model, e);
        const Eigen::Matrix<double, 12, 12> local = c.transpose() * frameGeometricStiffness(N, L) * c;
        const Eigen::Matrix3d r = frameAxes(model, e);
        Eigen::Matrix<double, 12, 12> t = Eigen::Matrix<double, 12, 12>::Zero();
        for (int i = 0; i < 4; ++i)
            t.block<3, 3>(3 * i, 3 * i) = r;
        const Eigen::Matrix<double, 12, 12> global = t.transpose() * local * t;
        std::array<int, 12> index{};
        for (int q = 0; q < 2; ++q)
            for (int d = 0; d < 6; ++d)
                index[static_cast<size_t>(q * 6 + d)] = system.map.free[model.dof(static_cast<size_t>(e.nodes[static_cast<size_t>(q)]), d)];
        for (int i = 0; i < 12; ++i)
            for (int j = 0; j < 12; ++j)
                if (index[static_cast<size_t>(i)] >= 0 && index[static_cast<size_t>(j)] >= 0)
                    G(index[static_cast<size_t>(i)], index[static_cast<size_t>(j)]) += global(i, j);
    }
    const Eigen::MatrixXd K = Eigen::MatrixXd(system.stiffness);
    Eigen::LLT<Eigen::MatrixXd> llt(K);
    if (llt.info() != Eigen::Success)
        return R::failure("the stiffness is not positive definite: support the frame against rigid-body motion");
    // C = L^-1 (-G) L^-T has the eigenvalues mu = 1 / lambda.
    const Eigen::MatrixXd Linv = llt.matrixL().solve(Eigen::MatrixXd::Identity(n, n));
    const Eigen::MatrixXd C = Linv * (-G) * Linv.transpose();
    Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> eig(0.5 * (C + C.transpose()));
    if (eig.info() != Eigen::Success)
        return R::failure("the buckling eigenproblem did not converge");
    const Eigen::VectorXd mu = eig.eigenvalues();
    const double scale = std::max(1e-300, mu.cwiseAbs().maxCoeff());
    for (Eigen::Index k = n - 1; k >= 0 && static_cast<int>(out.modes.size()) < count; --k) {
        if (!(mu(k) > 1e-12 * scale))
            break;
        BucklingMode mode;
        mode.loadFactor = 1.0 / mu(k);
        const Eigen::VectorXd reduced = llt.matrixU().solve(eig.eigenvectors().col(k));
        mode.shape = system.map.expand(reduced);
        double largest = 0.0;
        for (size_t node = 0; node < model.nodes.size(); ++node)
            largest = std::max(largest, model.translation(mode.shape, node).norm());
        if (largest > 0)
            mode.shape /= largest;
        out.modes.push_back(std::move(mode));
    }
    if (out.modes.empty())
        return R::failure("the load case puts no member in compression: it cannot buckle the frame");
    return out;
}

}  // namespace resonant::mechanics
