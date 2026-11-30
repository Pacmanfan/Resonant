#include "coupling/CavityResonators.h"

#include "conversion/Transduction.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

}  // namespace

Result<CavityCantilever> cavityCantilever(const ElectricBellSystem& s)
{
    using R = Result<CavityCantilever>;
    if (s.resonator.rootStiffness > 0.0)
        return R::failure("a cantilever behind the cavity is solved rigidly clamped: a support of finite stiffness is not solved with the cavity");
    auto d = describeBell(s);
    if (!d)
        return R::failure(d.message());
    const conversion::LoadCircuit circuit = bellCircuit(s);
    if (!circuit.linear())
        return R::failure("a rectifier is nonlinear: the cavity's steady response needs a linear load");
    const auto& model = d.value().model;
    auto ts = conversion::piezoelectricTransduction(Eigen::VectorXd::Constant(1, model.mass), Eigen::VectorXd::Constant(1, model.stiffness),
                                                    Eigen::VectorXd::Constant(1, model.damping), Eigen::VectorXd::Constant(1, model.theta), model.capacitance,
                                                    circuit);
    if (!ts)
        return R::failure(ts.message());
    CavityCantilever b;
    b.id = s.id;
    b.m = model.mass;
    b.k = model.stiffness;
    b.c = model.damping;
    b.a = 0.375 * s.resonator.length * s.resonator.width;
    b.voltage = ts.value().states() == 1;
    b.theta = model.theta;
    if (b.voltage) {
        b.theta = ts.value().coupling(0, 0);
        b.E = ts.value().storage(0, 0);
        b.Au = ts.value().usefulLoss(0, 0);
        b.Ao = ts.value().otherLoss(0, 0);
    }
    b.Cp = model.capacitance;
    b.length = s.resonator.length;
    b.outerFibre = std::max(model.neutralAxis, s.resonator.thickness() - model.neutralAxis);
    for (const auto& l : s.resonator.layers)
        b.stiffest = std::max(b.stiffest, l.youngsModulus);
    b.shortCircuitHz = model.shortCircuitHz;
    b.openCircuitHz = model.openCircuitHz;
    b.assumptions = model.assumptions;
    return b;
}

Result<CavitySteadyState> solveCavitySteadyState(const manipulators::HelmholtzSpec& spec, const std::vector<CavityCantilever>& beams, Complex pb,
                                                 double f, bool resistancesAtFrequency, bool radiation)
{
    using R = Result<CavitySteadyState>;
    if (!(f > 0.0) || !std::isfinite(f))
        return R::failure("the cavity's steady response needs a positive frequency");
    if (beams.empty())
        return R::failure("the cavity's back wall holds at least one cantilever");
    auto analysis = manipulators::analyzeHelmholtz(spec);
    if (!analysis)
        return R::failure("the Helmholtz resonator: " + analysis.message());
    const auto& h = analysis.value();
    CavitySteadyState out;
    out.frequency = f;
    out.M = h.inertance;
    out.C = h.compliance;
    out.Rr = h.radiationResistance;
    out.Rv = h.viscousResistance;
    const double w = 2.0 * kPi * f;
    if (resistancesAtFrequency) {
        const double k = w / spec.soundSpeed;
        out.Rr = spec.radiationLoss ? spec.density * spec.soundSpeed * k * k / ((spec.flanged ? 2.0 : 4.0) * kPi) : 0.0;
        out.Rv = manipulators::helmholtzImpedance(spec, f).real() - out.Rr;
    }
    if (!radiation)
        out.Rr = 0.0;  // the neck's viscous resistance stays; the mouth radiates into the network, not the free field
    out.blockedPressure = pb;
    const int n = int(beams.size());
    std::vector<int> vIndex(size_t(n), -1);
    int size = 1 + n;
    for (int i = 0; i < n; ++i)
        if (beams[size_t(i)].voltage)
            vIndex[size_t(i)] = size++;
    Eigen::MatrixXcd A = Eigen::MatrixXcd::Zero(size, size);
    Eigen::VectorXcd rhs = Eigen::VectorXcd::Zero(size);
    rhs[0] = pb;
    A(0, 0) = -w * w * out.M + kJ * w * (out.Rr + out.Rv) + 1.0 / out.C;
    for (int i = 0; i < n; ++i) {
        const CavityCantilever& b = beams[size_t(i)];
        A(0, 1 + i) = b.a / out.C;
        A(1 + i, 0) = b.a / out.C;
        for (int j = 0; j < n; ++j)
            A(1 + i, 1 + j) = b.a * beams[size_t(j)].a / out.C;
        A(1 + i, 1 + i) += -w * w * b.m + kJ * w * b.c + b.k;
        if (vIndex[size_t(i)] >= 0) {
            const int v = vIndex[size_t(i)];
            A(1 + i, v) = b.theta;
            A(v, 1 + i) = -kJ * w * b.theta;
            A(v, v) = kJ * w * b.E + b.Au + b.Ao;
        }
    }
    // Rows of pressures, forces and currents differ by many orders of magnitude: each row is scaled by its largest
    // coefficient, and the solution is accepted only when its normwise backward error is at rounding.
    Eigen::VectorXd scale = A.cwiseAbs().rowwise().maxCoeff();
    for (int i = 0; i < size; ++i)
        if (!(scale[i] > 0.0))
            scale[i] = 1.0;
    const Eigen::MatrixXcd As = scale.cwiseInverse().asDiagonal() * A;
    const Eigen::VectorXcd bs = scale.cwiseInverse().asDiagonal() * rhs;
    const Eigen::VectorXcd x = As.fullPivLu().solve(bs);
    out.backwardError = (As * x - bs).norm() / (As.norm() * x.norm() + bs.norm());
    if (!(out.backwardError < 1e-10))
        return R::failure("the cavity's steady response could not be solved accurately (backward error " + std::to_string(out.backwardError) + ")");
    out.X = x[0];
    out.U = kJ * w * out.X;
    Complex displaced = out.X;
    for (int i = 0; i < n; ++i) {
        const CavityCantilever& b = beams[size_t(i)];
        const Complex q = x[1 + i];
        const Complex V = vIndex[size_t(i)] >= 0 ? x[vIndex[size_t(i)]] : Complex(0.0);
        out.q.push_back(q);
        out.V.push_back(V);
        // The transducer's current theta q' less what its own capacitance takes: the current into the load network.
        out.loadCurrent.push_back(kJ * w * b.theta * q - (b.voltage ? kJ * w * b.Cp * V : Complex(0.0)));
        displaced += b.a * q;
    }
    out.cavityPressure = displaced / out.C;
    return out;
}

Result<std::vector<double>> cavityNaturalFrequencies(const manipulators::HelmholtzSpec& spec, const std::vector<CavityCantilever>& beams, bool open)
{
    using R = Result<std::vector<double>>;
    auto analysis = manipulators::analyzeHelmholtz(spec);
    if (!analysis)
        return R::failure(analysis.message());
    const int n = int(beams.size());
    const double C = analysis.value().compliance;
    Eigen::MatrixXd K = Eigen::MatrixXd::Zero(n + 1, n + 1), M = Eigen::MatrixXd::Zero(n + 1, n + 1);
    K(0, 0) = 1.0 / C;
    M(0, 0) = analysis.value().inertance;
    for (int i = 0; i < n; ++i) {
        const CavityCantilever& b = beams[size_t(i)];
        K(0, 1 + i) = K(1 + i, 0) = b.a / C;
        for (int j = 0; j < n; ++j)
            K(1 + i, 1 + j) = b.a * beams[size_t(j)].a / C;
        K(1 + i, 1 + i) += b.k + (open ? b.theta * b.theta / b.Cp : 0.0);
        M(1 + i, 1 + i) = b.m;
    }
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> es(K, M);
    if (es.info() != Eigen::Success)
        return R::failure("the coupled natural frequencies could not be computed");
    std::vector<double> f;
    for (int i = 0; i < n + 1; ++i)
        f.push_back(std::sqrt(std::max(es.eigenvalues()[i], 0.0)) / (2.0 * kPi));
    std::sort(f.begin(), f.end());
    return f;
}

}  // namespace resonant::coupling
