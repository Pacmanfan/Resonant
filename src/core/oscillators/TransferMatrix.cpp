// The transfer matrix of a lumped network (REQ-CHAT-20261128-145, RES-PHC-014).
#include "oscillators/TransferMatrix.h"

#include <cmath>
#include <limits>
#include <complex>
#include <numbers>

namespace resonant::oscillators {

namespace {

constexpr double kPi = std::numbers::pi;

Status check(const Network& net, const TransferSpec& spec)
{
    if (Status v = net.validate(); !v)
        return v;
    const long n = net.size();
    if (spec.B.rows() != n || spec.B.cols() < 1)
        return Status::failure("B has one row per coordinate and at least one input");
    if (spec.Cy.cols() != n || spec.Cy.rows() < 1)
        return Status::failure("Cy has one column per coordinate and at least one output");
    if (static_cast<long>(spec.derivative.size()) != spec.Cy.rows())
        return Status::failure("one derivative order per output");
    for (int d : spec.derivative)
        if (d < 0 || d > 2)
            return Status::failure("an output is a displacement (0), a velocity (1) or an acceleration (2)");
    return Status::success();
}

// An undamped resonance makes D singular: its smallest pivot vanishes against the scale of K and w^2 M.
bool singular(const Eigen::FullPivLU<Eigen::MatrixXcd>& lu, double scale)
{
    const Eigen::MatrixXcd& u = lu.matrixLU();
    double smallest = std::numeric_limits<double>::infinity();
    for (long i = 0; i < u.rows(); ++i)
        smallest = std::min(smallest, std::abs(u(i, i)));
    return !(smallest > 1e-12 * scale);
}

Eigen::MatrixXcd dampingAt(const Network& net, const TransferSpec& spec, double w, std::map<std::string, Eigen::MatrixXd>* byMechanism)
{
    std::map<std::string, Eigen::MatrixXd> parts = spec.damping ? spec.damping(w) : net.dampingMatrices();
    Eigen::MatrixXd C = Eigen::MatrixXd::Zero(net.size(), net.size());
    for (const auto& [name, c] : parts)
        C += c;
    if (byMechanism)
        *byMechanism = std::move(parts);
    return C.cast<std::complex<double>>();
}

}  // namespace

TransferSpec coordinateTransfer(int n, const std::vector<int>& inputs, const std::vector<int>& outputs, int derivative)
{
    TransferSpec s;
    s.B = Eigen::MatrixXd::Zero(n, static_cast<long>(inputs.size()));
    s.Cy = Eigen::MatrixXd::Zero(static_cast<long>(outputs.size()), n);
    for (size_t c = 0; c < inputs.size(); ++c)
        if (inputs[c] >= 0 && inputs[c] < n)
            s.B(inputs[c], static_cast<long>(c)) = 1.0;
    for (size_t r = 0; r < outputs.size(); ++r)
        if (outputs[r] >= 0 && outputs[r] < n)
            s.Cy(static_cast<long>(r), outputs[r]) = 1.0;
    s.derivative.assign(outputs.size(), derivative);
    return s;
}

Result<std::vector<TransferPoint>> transferMatrix(const Network& net, const TransferSpec& spec, const std::vector<double>& frequencies)
{
    using R = Result<std::vector<TransferPoint>>;
    if (Status s = check(net, spec); !s)
        return R::failure(s.message());
    const Eigen::MatrixXcd M = net.M().cast<std::complex<double>>(), K = net.K().cast<std::complex<double>>();
    const Eigen::MatrixXcd B = spec.B.cast<std::complex<double>>(), Cy = spec.Cy.cast<std::complex<double>>();
    const std::complex<double> j(0.0, 1.0);
    std::vector<TransferPoint> out;
    out.reserve(frequencies.size());
    for (double f : frequencies) {
        if (!(f > 0.0))
            return R::failure("frequencies must be positive");
        const double w = 2.0 * kPi * f;
        const Eigen::MatrixXcd D = K - w * w * M + j * w * dampingAt(net, spec, w, nullptr);
        auto lu = D.fullPivLu();
        if (singular(lu, K.norm() + w * w * M.norm()))
            return R::failure("the network has no steady response at " + std::to_string(f) + " Hz (an undamped resonance)");
        TransferPoint p;
        p.frequencyHz = f;
        p.Q = lu.solve(B);
        p.H = Cy * p.Q;
        for (long r = 0; r < p.H.rows(); ++r)
            p.H.row(r) *= std::pow(j * w, spec.derivative[static_cast<size_t>(r)]);
        out.push_back(std::move(p));
    }
    return out;
}

Result<HarmonicBalance> harmonicBalance(const Network& net, const TransferSpec& spec, const Eigen::VectorXcd& input, double f)
{
    using R = Result<HarmonicBalance>;
    if (Status s = check(net, spec); !s)
        return R::failure(s.message());
    if (input.size() != spec.B.cols())
        return R::failure("one input amplitude per input");
    if (!(f > 0.0))
        return R::failure("the frequency must be positive");
    const std::complex<double> j(0.0, 1.0);
    const double w = 2.0 * kPi * f;
    std::map<std::string, Eigen::MatrixXd> parts;
    const Eigen::MatrixXcd C = dampingAt(net, spec, w, &parts);
    const Eigen::MatrixXcd M = net.M().cast<std::complex<double>>(), K = net.K().cast<std::complex<double>>();
    const Eigen::MatrixXcd D = K - w * w * M + j * w * C;
    auto lu = D.fullPivLu();
    if (singular(lu, K.norm() + w * w * M.norm()))
        return R::failure("the network has no steady response at " + std::to_string(f) + " Hz (an undamped resonance)");
    const Eigen::VectorXcd F = spec.B.cast<std::complex<double>>() * input;
    HarmonicBalance b;
    b.frequencyHz = f;
    b.displacement = lu.solve(F);
    const Eigen::VectorXcd V = j * w * b.displacement;
    b.output = spec.Cy.cast<std::complex<double>>() * b.displacement;
    for (long r = 0; r < b.output.size(); ++r)
        b.output(r) *= std::pow(j * w, spec.derivative[static_cast<size_t>(r)]);
    b.suppliedPower = 0.5 * F.dot(V).real();
    double dissipated = 0.0;
    for (const auto& [name, c] : parts) {
        const double pw = 0.5 * V.dot(c.cast<std::complex<double>>() * V).real();
        b.dissipated[name] = pw;
        dissipated += pw;
    }
    b.kineticEnergy = 0.25 * V.dot(M * V).real();
    b.potentialEnergy = 0.25 * b.displacement.dot(K * b.displacement).real();
    b.residual = std::abs(b.suppliedPower) > 0.0 ? std::abs(b.suppliedPower - dissipated) / std::abs(b.suppliedPower) : 0.0;
    return b;
}

}  // namespace resonant::oscillators
