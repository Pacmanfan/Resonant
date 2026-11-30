#include "acoustics/DuctNetwork.h"

#include <Eigen/Dense>

#include <cmath>
#include <numbers>
#include <set>

namespace resonant::acoustics {

namespace {

constexpr Complex j{0.0, 1.0};
constexpr double kPi = std::numbers::pi;

Complex orificeImpedance(const Aperture& a, const DuctMedium& m, double f)
{
    const double w = 2 * kPi * f;
    const double radius = std::sqrt(a.area / kPi);
    // Flanged end corrections on both sides, reduced by the duct's walls (Ingard's interaction
    // factor; zero when the orifice is as wide as the duct).
    const double xi = a.ductArea > 0 ? std::min(1.0, std::sqrt(a.area / a.ductArea)) : 0.0;
    const double psi = 1 - 1.47 * xi + 0.47 * xi * xi * xi;
    const double effective = a.thickness + 2 * 0.8488 * radius * psi;
    const double resistance = (2 * effective / (kPi * radius * radius * radius)) * std::sqrt(w * m.density * m.viscosity / 2);
    return Complex(resistance, w * m.density * effective / a.area);
}

Complex resonatorImpedance(const SideResonator& r, const DuctMedium& m, double f)
{
    manipulators::HelmholtzSpec h = r.resonator;
    h.radiationLoss = false;  // the duct is its outside
    h.density = m.density;
    h.soundSpeed = m.soundSpeed;
    h.viscosity = m.viscosity;
    return manipulators::helmholtzImpedance(h, f);
}

Complex radiationImpedance(double area, const DuctMedium& m, double f)
{
    const double k = 2 * kPi * f / m.soundSpeed, a = std::sqrt(area / kPi);
    return (m.density * m.soundSpeed / area) * Complex(k * a * k * a / 4, 0.6133 * k * a);
}

}  // namespace

double Duct::equivalentRadius() const { return radius > 0 ? radius : std::sqrt(area / kPi); }

double cutoffFrequency(const Duct& duct, const DuctMedium& medium)
{
    if (duct.width > 0)
        return medium.soundSpeed / (2 * duct.width);  // the (1, 0) mode of a rectangular duct
    return 1.8412 * medium.soundSpeed / (2 * kPi * duct.equivalentRadius());
}

Complex ductWavenumber(const Duct& d, const DuctMedium& m, double f)
{
    const double w = 2 * kPi * f, k0 = w / m.soundSpeed;
    if (!d.wallLosses)
        return Complex(k0, 0.0);
    const double nu = m.viscosity / m.density;
    const double alpha = std::sqrt(w * nu / 2) * (1 + (m.gamma - 1) / std::sqrt(m.prandtl)) / (d.equivalentRadius() * m.soundSpeed);
    return Complex(k0 + alpha, -alpha);
}

Status DuctNetwork::validate() const
{
    if (nodes <= 0)
        return Status::failure("a duct network needs nodes");
    if (!(medium.density > 0 && medium.soundSpeed > 0 && medium.viscosity >= 0))
        return Status::failure("the medium needs a density, a sound speed and a viscosity");
    std::vector<int> used(static_cast<std::size_t>(nodes), 0);
    auto node = [&](int n) { return n >= 0 && n < nodes; };
    for (const Duct& d : ducts) {
        if (!node(d.a) || !node(d.b) || d.a == d.b)
            return Status::failure("duct " + d.id + " joins two different nodes of the network");
        if (!(d.length > 0 && d.area > 0))
            return Status::failure("duct " + d.id + " needs a positive length and area");
        ++used[static_cast<std::size_t>(d.a)];
        ++used[static_cast<std::size_t>(d.b)];
    }
    for (const SideResonator& r : resonators) {
        if (!node(r.node))
            return Status::failure("resonator " + r.id + " is at no node");
        if (Status s = r.resonator.validate(); !s)
            return Status::failure("resonator " + r.id + ": " + s.message());
    }
    for (const Aperture& a : apertures) {
        if (!node(a.a) || !node(a.b) || a.a == a.b)
            return Status::failure("aperture " + a.id + " joins two different nodes");
        if (!(a.thickness >= 0))
            return Status::failure("aperture " + a.id + " needs a thickness that is not negative");
        if (!(a.ductArea >= 0) || (a.ductArea > 0 && a.area > a.ductArea * (1 + 1e-9)))
            return Status::failure("aperture " + a.id + " cannot open wider than the duct it sits in");
        if (a.area > 0) {
            ++used[static_cast<std::size_t>(a.a)];
            ++used[static_cast<std::size_t>(a.b)];
        }
    }
    for (const Termination& t : terminations) {
        if (!node(t.node))
            return Status::failure("termination " + t.id + " is at no node");
        if ((t.kind == TerminationKind::Anechoic || t.kind == TerminationKind::Open) && !(t.area > 0))
            return Status::failure("termination " + t.id + " needs the area of the duct beyond it");
        if (t.kind == TerminationKind::Impedance && std::abs(t.impedance) == 0)
            return Status::failure("termination " + t.id + " needs an impedance");
    }
    for (const Source& s : sources) {
        if (!node(s.node) || !(s.area > 0))
            return Status::failure("source " + s.id + " needs a node and the area of its input duct");
        ++used[static_cast<std::size_t>(s.node)];
    }
    for (int n = 0; n < nodes; ++n)
        if (used[static_cast<std::size_t>(n)] == 0)
            return Status::failure("node " + std::to_string(n) + " is joined to nothing");
    return Status::success();
}

Result<NetworkPoint> solveNetwork(const DuctNetwork& net, double f)
{
    using R = Result<NetworkPoint>;
    if (Status s = net.validate(); !s)
        return R::failure(s.message());
    if (!(f > 0))
        return R::failure("the frequency must be positive");
    const DuctMedium& m = net.medium;
    const double w = 2 * kPi * f, rc = m.density * m.soundSpeed;
    const int n = net.nodes;
    Eigen::MatrixXcd Y = Eigen::MatrixXcd::Zero(n, n);
    Eigen::VectorXcd rhs = Eigen::VectorXcd::Zero(n);
    NetworkPoint out;
    out.frequencyHz = f;
    std::vector<std::array<Complex, 2>> ductY(net.ducts.size());
    for (std::size_t i = 0; i < net.ducts.size(); ++i) {
        const Duct& d = net.ducts[i];
        const Complex k = ductWavenumber(d, m, f);
        const Complex Z = m.density * w / (k * d.area);
        const Complex s = std::sin(k * d.length);
        if (std::abs(s) < 1e-12)
            return R::failure("duct " + d.id + " is an exact multiple of half a wavelength at " + std::to_string(f) + " Hz (lossless): enable its wall losses");
        const Complex self = std::cos(k * d.length) / (j * Z * s), mutual = -1.0 / (j * Z * s);
        ductY[i] = {self, mutual};
        Y(d.a, d.a) += self;
        Y(d.b, d.b) += self;
        Y(d.a, d.b) += mutual;
        Y(d.b, d.a) += mutual;
        if (f > cutoffFrequency(d, m))
            out.warnings.push_back("duct " + d.id + " is above its first cross mode (" + std::to_string(cutoffFrequency(d, m))
                                   + " Hz): the plane-wave model does not hold");
    }
    for (const SideResonator& r : net.resonators)
        Y(r.node, r.node) += 1.0 / resonatorImpedance(r, m, f);
    for (const Aperture& a : net.apertures) {
        if (!(a.area > 0))
            continue;
        const Complex y = 1.0 / orificeImpedance(a, m, f);
        Y(a.a, a.a) += y;
        Y(a.b, a.b) += y;
        Y(a.a, a.b) -= y;
        Y(a.b, a.a) -= y;
    }
    for (const Termination& t : net.terminations) {
        switch (t.kind) {
        case TerminationKind::Rigid: break;
        case TerminationKind::Anechoic: Y(t.node, t.node) += t.area / rc; break;
        case TerminationKind::Open: Y(t.node, t.node) += 1.0 / radiationImpedance(t.area, m, f); break;
        case TerminationKind::Impedance: Y(t.node, t.node) += 1.0 / t.impedance; break;
        }
    }
    for (const Source& s : net.sources) {
        Y(s.node, s.node) += s.area / rc;
        rhs(s.node) += 2.0 * s.amplitude * s.area / rc;
    }
    Eigen::FullPivLU<Eigen::MatrixXcd> lu(Y);
    if (lu.rank() < n)
        return R::failure("the network is singular at " + std::to_string(f) + " Hz (a part of it is isolated)");
    const Eigen::VectorXcd p = lu.solve(rhs);
    out.pressure.assign(p.data(), p.data() + n);

    for (const Source& s : net.sources) {
        const Complex reflected = p(s.node) - s.amplitude;
        out.incident += std::norm(s.amplitude) * s.area / (2 * rc);
        out.reflected += std::norm(reflected) * s.area / (2 * rc);
        out.reflection[s.id] = std::abs(s.amplitude) > 0 ? reflected / s.amplitude : Complex(0.0);
    }
    double outgoing = 0.0;
    for (const Termination& t : net.terminations) {
        double power = 0.0;
        switch (t.kind) {
        case TerminationKind::Rigid: continue;
        case TerminationKind::Anechoic: power = std::norm(p(t.node)) * t.area / (2 * rc); break;
        case TerminationKind::Open: power = 0.5 * std::norm(p(t.node)) * (1.0 / radiationImpedance(t.area, m, f)).real(); break;
        case TerminationKind::Impedance: power = 0.5 * std::norm(p(t.node)) * (1.0 / t.impedance).real(); break;
        }
        out.transmitted[t.id] = power;
        outgoing += power;
    }
    for (const SideResonator& r : net.resonators) {
        const Complex Z = resonatorImpedance(r, m, f), U = p(r.node) / Z;
        out.absorbed[r.id] = 0.5 * Z.real() * std::norm(U);
        outgoing += out.absorbed[r.id];
    }
    for (const Aperture& a : net.apertures) {
        if (!(a.area > 0))
            continue;
        const Complex Z = orificeImpedance(a, m, f), U = (p(a.a) - p(a.b)) / Z;
        out.absorbed[a.id] = 0.5 * Z.real() * std::norm(U);
        outgoing += out.absorbed[a.id];
    }
    for (std::size_t i = 0; i < net.ducts.size(); ++i) {
        const Duct& d = net.ducts[i];
        const Complex ua = ductY[i][0] * p(d.a) + ductY[i][1] * p(d.b);  // into the duct at a
        const Complex ub = ductY[i][0] * p(d.b) + ductY[i][1] * p(d.a);  // into the duct at b
        out.ductLoss[d.id] = 0.5 * (p(d.a) * std::conj(ua)).real() + 0.5 * (p(d.b) * std::conj(ub)).real();
        outgoing += out.ductLoss[d.id];
    }
    // The net power delivered by the sources: incident - reflected for one source; for several
    // coherent sources the cross terms are in Re(p U*) at each.
    double delivered = 0.0;
    for (const Source& s : net.sources) {
        const Complex U = (2.0 * s.amplitude - p(s.node)) * s.area / rc;  // into the network
        delivered += 0.5 * (p(s.node) * std::conj(U)).real();
    }
    out.residual = delivered - outgoing;
    return out;
}

Result<std::vector<NetworkPoint>> sweepNetwork(const DuctNetwork& net, const std::vector<double>& frequencies)
{
    std::vector<NetworkPoint> out;
    for (double f : frequencies) {
        auto p = solveNetwork(net, f);
        if (!p)
            return Result<std::vector<NetworkPoint>>::failure(p.message());
        out.push_back(p.take());
    }
    return out;
}

std::vector<Complex> ductPressure(const DuctNetwork& net, const NetworkPoint& point, std::size_t index, int samples)
{
    const Duct& d = net.ducts.at(index);
    const Complex k = ductWavenumber(d, net.medium, point.frequencyHz);
    const Complex pa = point.pressure.at(static_cast<std::size_t>(d.a)), pb = point.pressure.at(static_cast<std::size_t>(d.b));
    // p(x) = (pa sin k(L - x) + pb sin kx) / sin kL: the two-wave solution through both ends.
    const Complex s = std::sin(k * d.length);
    std::vector<Complex> out;
    for (int i = 0; i < samples; ++i) {
        const double x = samples > 1 ? d.length * i / (samples - 1) : 0.0;
        out.push_back((pa * std::sin(k * (d.length - x)) + pb * std::sin(k * x)) / s);
    }
    return out;
}

}  // namespace resonant::acoustics
