#include "coupling/HarvesterArrays.h"

#include "acoustics/SourceExcitation.h"
#include "coupling/CavityResonators.h"
#include "coupling/HarvesterMaterials.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

json quantity(double value, const char* unit)
{
    return {{"value", value}, {"unit", unit}};
}

// One element's model at one frequency: its input impedance at the aperture (no radiation), and its state for a
// pressure at the aperture.
struct ElementModel {
    bool helmholtz = false;
    manipulators::HelmholtzSpec spec;
    std::vector<CavityCantilever> beams;
    Complex impedance;  // Pa s/m^3
};

Result<ElementModel> elementModel(const HarvesterDevice& d, double f, bool resistancesAtFrequency)
{
    using R = Result<ElementModel>;
    auto system = harvesterSystem(d);
    if (!system)
        return R::failure(system.message());
    ElementModel m;
    m.helmholtz = d.collector.kind == "helmholtz";
    m.spec = d.collector.helmholtz;
    std::vector<ElectricBellSystem> all = {system.value()};
    all.insert(all.end(), d.cavityResonators.begin(), d.cavityResonators.end());
    for (const auto& s : all) {
        auto b = cavityCantilever(s);
        if (!b)
            return R::failure(b.message());
        m.beams.push_back(b.take());
    }
    const double w = 2.0 * kPi * f;
    if (m.helmholtz) {
        auto unit = solveCavitySteadyState(m.spec, m.beams, Complex(1.0), f, resistancesAtFrequency, false);
        if (!unit)
            return R::failure(unit.message());
        m.impedance = 1.0 / unit.value().U;
    } else {
        const CavityCantilever& b = m.beams.front();
        const Complex zq = -w * w * b.m + kJ * w * b.c + b.k + (b.voltage ? kJ * w * b.theta * b.theta / (kJ * w * b.E + b.Au + b.Ao) : Complex(0.0));
        m.impedance = zq / (kJ * w * b.a * b.a);
    }
    return m;
}

}  // namespace

Status HarvesterArray::validate() const
{
    if (elements.size() < 2)
        return Status::failure("an array has at least two elements");
    const auto& first = elements.front().device;
    for (size_t i = 0; i < elements.size(); ++i) {
        const auto& e = elements[i];
        if (Status v = e.device.validate(); !v)
            return Status::failure("the element '" + e.id + "': " + v.message());
        if (e.device.structure.kind != "none")
            return Status::failure("an array's elements are compact apertures in the wall: an acoustic structure is not solved in an array");
        if (e.device.collector.kind == "housing")
            return Status::failure("an array's apertures open in one rigid wall: a housing collector stands in free space");
        if (e.device.system.source.model != "plane-wave")
            return Status::failure("an array is solved under a plane wave");
        if (e.device.system.source.model != first.system.source.model || std::abs(e.device.system.source.amplitude - first.system.source.amplitude) > 1e-12 ||
            (e.device.system.source.direction - first.system.source.direction).norm() > 1e-12 ||
            std::abs(e.device.system.medium.density - first.system.medium.density) > 1e-12 ||
            std::abs(e.device.system.medium.soundSpeed - first.system.medium.soundSpeed) > 1e-12)
            return Status::failure("every element meets the same incident wave in the same medium");
        if ((e.device.system.resonator.normal.normalized() - first.system.resonator.normal.normalized()).norm() > 1e-9)
            return Status::failure("every aperture opens in the same wall (one normal)");
        if (std::abs((e.position - elements.front().position).dot(first.system.resonator.normal.normalized())) > 1e-9)
            return Status::failure("every aperture lies in the wall's plane");
        for (size_t j = 0; j < i; ++j)
            if ((e.position - elements[j].position).norm() < 1e-9)
                return Status::failure("two elements share one position");
    }
    return Status::success();
}

Result<HarvesterArray> regularHarvesterArray(const HarvesterDevice& device, int rows, int columns, double spacing)
{
    using R = Result<HarvesterArray>;
    if (rows < 1 || columns < 1 || rows * columns < 2)
        return R::failure("an array has at least two elements");
    if (!(spacing > 0.0))
        return R::failure("an array's spacing is positive");
    HarvesterArray a;
    a.id = device.id + "-array";
    a.name = device.name + " (" + std::to_string(rows) + " x " + std::to_string(columns) + ")";
    a.layout = rows == 1 || columns == 1 ? "linear" : "planar";
    const Vec3 n = device.system.resonator.normal.normalized();
    Vec3 u = device.system.resonator.axis.normalized();
    u = (u - u.dot(n) * n).normalized();
    const Vec3 v = n.cross(u);
    const Vec3 origin = device.system.resonator.faceCentre();
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < columns; ++c) {
            HarvesterArrayElement e;
            e.id = device.id + "-" + std::to_string(r) + "-" + std::to_string(c);
            e.device = device;
            e.position = origin + (c - 0.5 * (columns - 1)) * spacing * u + (r - 0.5 * (rows - 1)) * spacing * v;
            a.elements.push_back(e);
        }
    if (Status s = a.validate(); !s)
        return R::failure(s.message());
    return a;
}

json HarvesterArrayResult::toJson() const
{
    json el = json::array();
    for (const auto& e : elements)
        el.push_back({{"id", e.id},
                      {"position", {e.position.x(), e.position.y(), e.position.z()}},
                      {"apertureWork", quantity(e.apertureWork, "W")},
                      {"absorbed", quantity(e.absorbed, "W")},
                      {"mechanicalInput", quantity(e.mechanicalInput, "W")},
                      {"loadPower", quantity(e.loadPower, "W")},
                      {"isolatedLoadPower", quantity(e.isolatedLoadPower, "W")}});
    return {{"frequency", quantity(frequency, "Hz")},
            {"intensity", quantity(intensity, "W/m^2")},
            {"apertureWork", quantity(apertureWork, "W")},
            {"reradiated", quantity(reradiated, "W")},
            {"absorbed", quantity(absorbed, "W")},
            {"mechanicalInput", quantity(mechanicalInput, "W")},
            {"loadPower", quantity(loadPower, "W")},
            {"isolatedLoadPower", quantity(isolatedLoadPower, "W")},
            {"interaction", interaction},
            {"availableSingle", quantity(availableSingle, "W")},
            {"balance", quantity(balance, "W")},
            {"elementLoadPower",
             {{"minimum", minimumElement}, {"maximum", maximumElement}, {"mean", meanElement}, {"spread", spreadElement}, {"unit", "W"}}},
            {"mass", quantity(mass, "kg")},
            {"elements", el},
            {"verified", verified},
            {"assumptions", assumptions},
            {"warnings", warnings}};
}

Result<HarvesterArrayResult> solveHarvesterArray(const HarvesterArray& array, double frequencyHz, const HarvesterSolveOptions& options)
{
    using R = Result<HarvesterArrayResult>;
    if (Status v = array.validate(); !v)
        return R::failure(v.message());
    const HarvesterDevice& first = array.elements.front().device;
    const double f = frequencyHz > 0.0 ? frequencyHz : first.system.source.frequency;
    if (!(f > 0.0))
        return R::failure("the array's response needs a positive frequency");
    const double rho = first.system.medium.density, c = first.system.medium.soundSpeed, w = 2.0 * kPi * f, k = w / c;
    const size_t n = array.elements.size();
    std::vector<ElementModel> models;
    Eigen::MatrixXcd Z = Eigen::MatrixXcd::Zero(Eigen::Index(n), Eigen::Index(n));
    Eigen::VectorXcd pb = Eigen::VectorXcd::Zero(Eigen::Index(n));
    const acoustics::Excitation e = bellExcitation(first.system);
    const acoustics::Medium medium = bellMedium(first.system);
    const double selfResistance = rho * c * k * k / (2.0 * kPi);
    HarvesterArrayResult out;
    out.frequency = f;
    for (size_t i = 0; i < n; ++i) {
        const auto& el = array.elements[i];
        auto m = elementModel(el.device, f, options.resistancesAtFrequency);
        if (!m)
            return R::failure("the element '" + el.id + "': " + m.message());
        models.push_back(m.take());
        if (0.5 * std::hypot(el.device.system.resonator.length, el.device.system.resonator.width) * k > 1.0 && !models.back().helmholtz)
            out.warnings.push_back("the element '" + el.id + "' is not compact: its radiation is not a simple source's");
        pb[Eigen::Index(i)] = 2.0 * acoustics::excitationPressure(e, medium, f, el.position);
        for (size_t j = 0; j < n; ++j) {
            if (i == j) {
                Z(Eigen::Index(i), Eigen::Index(i)) = models.back().impedance + selfResistance;
            } else {
                const double d = (el.position - array.elements[j].position).norm();
                Z(Eigen::Index(i), Eigen::Index(j)) = kJ * w * rho * std::exp(-kJ * k * d) / (2.0 * kPi * d);
            }
        }
    }
    const Eigen::VectorXcd U = Z.fullPivLu().solve(pb);
    // The array's radiated power from the symmetric radiation impedance's real part; the devices' absorbed power.
    Eigen::MatrixXd Rrad = Eigen::MatrixXd::Zero(Eigen::Index(n), Eigen::Index(n));
    for (size_t i = 0; i < n; ++i)
        for (size_t j = 0; j < n; ++j) {
            const double d = (array.elements[i].position - array.elements[j].position).norm();
            Rrad(Eigen::Index(i), Eigen::Index(j)) = i == j ? selfResistance : selfResistance * std::sin(k * d) / (k * d);
        }
    out.reradiated = 0.5 * std::real(U.dot(Rrad.cast<Complex>() * U));
    out.intensity = std::norm(pb[0] / 2.0) / (2.0 * rho * c);
    out.availableSingle = std::norm(pb[0]) / (8.0 * selfResistance);
    bool verified = true;
    std::vector<double> loads;
    for (size_t i = 0; i < n; ++i) {
        const auto& el = array.elements[i];
        const ElementModel& m = models[i];
        HarvesterArrayElementResult r;
        r.id = el.id;
        r.position = el.position;
        r.apertureVolumeVelocity = U[Eigen::Index(i)];
        r.aperturePressure = m.impedance * r.apertureVolumeVelocity;
        r.apertureWork = 0.5 * std::real(pb[Eigen::Index(i)] * std::conj(r.apertureVolumeVelocity));
        r.absorbed = 0.5 * m.impedance.real() * std::norm(r.apertureVolumeVelocity);
        // The device from the pressure at its aperture: its own terms, an independent check of what it absorbs.
        double internal = 0.0;
        if (m.helmholtz) {
            auto st = solveCavitySteadyState(m.spec, m.beams, r.aperturePressure, f, options.resistancesAtFrequency, false);
            if (!st)
                return R::failure(st.message());
            const auto& s = st.value();
            internal = 0.5 * s.Rv * std::norm(s.U);
            for (size_t b = 0; b < m.beams.size(); ++b) {
                const Complex v = kJ * w * s.q[b];
                r.mechanicalInput += 0.5 * std::real(-m.beams[b].a * s.cavityPressure * std::conj(v));
                r.loadPower += 0.5 * m.beams[b].Au * std::norm(s.V[b]);
                internal += 0.5 * m.beams[b].c * std::norm(v) + 0.5 * (m.beams[b].Au + m.beams[b].Ao) * std::norm(s.V[b]);
            }
        } else {
            const CavityCantilever& b = m.beams.front();
            const Complex zq = -w * w * b.m + kJ * w * b.c + b.k + (b.voltage ? kJ * w * b.theta * b.theta / (kJ * w * b.E + b.Au + b.Ao) : Complex(0.0));
            const Complex q = b.a * r.aperturePressure / zq;
            const Complex v = kJ * w * q;
            const Complex V = b.voltage ? kJ * w * b.theta * q / (kJ * w * b.E + b.Au + b.Ao) : Complex(0.0);
            r.mechanicalInput = 0.5 * std::real(b.a * r.aperturePressure * std::conj(v));
            r.loadPower = 0.5 * b.Au * std::norm(V);
            internal = 0.5 * b.c * std::norm(v) + 0.5 * (b.Au + b.Ao) * std::norm(V);
        }
        verified = verified && std::abs(internal - r.absorbed) <= 1e-6 * std::max(r.absorbed, 1e-30);
        // The same device alone in the wall.
        {
            const Complex Ui = pb[Eigen::Index(i)] / (m.impedance + selfResistance);
            const Complex pi = m.impedance * Ui;
            if (m.helmholtz) {
                auto st = solveCavitySteadyState(m.spec, m.beams, pi, f, options.resistancesAtFrequency, false);
                if (st)
                    for (size_t b = 0; b < m.beams.size(); ++b)
                        r.isolatedLoadPower += 0.5 * m.beams[b].Au * std::norm(st.value().V[b]);
            } else {
                const CavityCantilever& b = m.beams.front();
                const Complex zq = -w * w * b.m + kJ * w * b.c + b.k + (b.voltage ? kJ * w * b.theta * b.theta / (kJ * w * b.E + b.Au + b.Ao) : Complex(0.0));
                const Complex q = b.a * pi / zq;
                const Complex V = b.voltage ? kJ * w * b.theta * q / (kJ * w * b.E + b.Au + b.Ao) : Complex(0.0);
                r.isolatedLoadPower = 0.5 * b.Au * std::norm(V);
            }
        }
        out.apertureWork += r.apertureWork;
        out.absorbed += r.absorbed;
        out.mechanicalInput += r.mechanicalInput;
        out.loadPower += r.loadPower;
        out.isolatedLoadPower += r.isolatedLoadPower;
        loads.push_back(r.loadPower);
        auto system = harvesterSystem(el.device);
        if (system.ok()) {
            for (const auto& l : system.value().resonator.layers)
                out.mass += l.density * l.thickness * system.value().resonator.length * system.value().resonator.width;
            out.mass += system.value().resonator.tipMass;
        }
        out.elements.push_back(r);
    }
    out.balance = out.apertureWork - out.reradiated - out.absorbed;
    verified = verified && std::abs(out.balance) <= 1e-9 * std::max(out.apertureWork, 1e-30);
    out.verified = verified;
    out.interaction = out.isolatedLoadPower > 0.0 ? out.loadPower / out.isolatedLoadPower : 0.0;
    out.minimumElement = *std::min_element(loads.begin(), loads.end());
    out.maximumElement = *std::max_element(loads.begin(), loads.end());
    for (double x : loads)
        out.meanElement += x / double(loads.size());
    for (double x : loads)
        out.spreadElement += (x - out.meanElement) * (x - out.meanElement) / double(loads.size());
    out.spreadElement = std::sqrt(out.spreadElement);
    out.assumptions = {"compact apertures in one rigid wall: each a simple source, the others' sound at its mouth by the half-space Green's function",
                       "the incident plane wave prescribed; the wall infinite (no edge diffraction)",
                       "no structural or electrical coupling between the devices: each drives its own load and the outputs are summed"};
    return out;
}

}  // namespace resonant::coupling
