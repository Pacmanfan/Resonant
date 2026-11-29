#include "coupling/BellDemonstration.h"

#include "mechanics/Laminate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kEpsilon0 = 8.8541878128e-12;  // F/m, as in mechanics/PiezoelectricBeam

json quantity(double value, const char* unit)
{
    return {{"value", value}, {"unit", unit}};
}

json frequencyPointJson(const BellFrequencyPoint& p)
{
    return {{"frequency", p.frequency}, {"tipAmplitude", p.tipAmplitude}, {"voltageAmplitude", p.voltageAmplitude},
            {"inputPower", p.inputPower}, {"loadPower", p.loadPower}, {"efficiency", p.efficiency}};
}

// The value of the largest entry of a curve and where it lies.
template <class T, class Get>
double argmaxOf(const std::vector<T>& points, Get value, double T::*at)
{
    double best = -1.0, where = 0.0;
    for (const T& p : points)
        if (value(p) > best) {
            best = value(p);
            where = p.*at;
        }
    return where;
}

}  // namespace

// --- the resonator through its thickness and along its length --------------------------------

Result<BellSection> bellSection(const ElectricBellSystem& system)
{
    using R = Result<BellSection>;
    auto description = describeBell(system);
    if (!description.ok())
        return R::failure(description.message());
    if (system.transducers.empty())
        return R::failure("the resonator has no transducer");
    const BellResonator& r = system.resonator;
    BellSection s;
    s.length = r.length;
    s.width = r.width;
    double z = 0.0;
    for (const BellLayer& l : r.layers) {
        s.names.push_back(l.name);
        s.materials.push_back(l.material);
        s.bottom.push_back(z);
        z += l.thickness;
        s.top.push_back(z);
    }
    // The constants of the bending-layer reduction, as the lumped and modal models take them.
    const mechanics::BeamSection beam = mechanics::beamSection(description.value().spec.plies);
    const BellTransducer& t = system.transducers.front();
    s.transducerLayer = t.layer;
    s.neutralAxis = beam.neutralAxis;
    const double modulus = beam.axialModulus[size_t(t.layer)];
    s.e31 = t.d31 * modulus;
    s.eps33 = t.eps33T * kEpsilon0 - t.d31 * t.d31 * modulus;
    s.poling = t.poling;
    s.electrodeStart = t.electrodeStart;
    s.electrodeEnd = t.electrodeEnd;
    s.offset = beam.centroid[size_t(t.layer)] - beam.neutralAxis;
    return s;
}

namespace {

// phi, phi' and phi'' (in s = x / L) of a shape: the lumped static shape for one coordinate,
// else the modal shapes.
void shapeAt(const BellDemonstration& d, BellFidelity shapes, size_t i, double s, double& value, double& slope, double& curvature)
{
    if (shapes != BellFidelity::Modal || i >= d.modal.shapes.size()) {
        value = bellStaticShape(s);
        slope = 3.0 * s - 1.5 * s * s;
        curvature = 3.0 - 3.0 * s;
        return;
    }
    const mechanics::BeamMode& m = d.modal.shapes[i];
    value = m.value(s);
    slope = m.slope(s);
    curvature = m.curvature(s);
}

}  // namespace

std::vector<BellBeamPoint> bellBeamProfile(const BellDemonstration& d, BellFidelity shapes, const std::vector<double>& q, double voltage, int points)
{
    const BellSection& sec = d.section;
    const double L = sec.length;
    const int layer = sec.transducerLayer;
    const double h = layer >= 0 ? sec.top[size_t(layer)] - sec.bottom[size_t(layer)] : 0.0;
    std::vector<BellBeamPoint> out;
    points = std::max(points, 2);
    for (int k = 0; k < points; ++k) {
        BellBeamPoint p;
        p.s = double(k) / double(points - 1);
        double w = 0.0, slope = 0.0, curvature = 0.0;
        for (size_t i = 0; i < q.size(); ++i) {
            double v = 0.0, sl = 0.0, c = 0.0;
            shapeAt(d, shapes, i, p.s, v, sl, c);
            w += q[i] * v;
            slope += q[i] * sl / L;
            curvature += q[i] * c / (L * L);
        }
        p.deflection = w;
        p.slope = slope;
        p.strain = -sec.offset * curvature;
        const bool electroded = p.s >= sec.electrodeStart - 1e-12 && p.s <= sec.electrodeEnd + 1e-12;
        if (electroded && h > 0.0) {
            // The upper electrode is wired towards the positive terminal (the transducer's convention).
            p.electricField = -voltage / h;
            // The charge the bending strain generates, with the sign the models give theta:
            // theta = e31 p b (z - z_n) [phi'(s1) - phi'(s0)] / L = -b integral of e31 p S1 dx / q.
            p.chargeDensity = -sec.e31 * sec.poling * p.strain;
        }
        out.push_back(p);
    }
    return out;
}

double bellGeneratedCharge(const BellDemonstration& d, BellFidelity shapes, const std::vector<double>& q)
{
    const BellSection& sec = d.section;
    std::vector<double> xs, ws;
    gaussLegendre01(24, xs, ws);
    const double a = sec.electrodeStart, b = sec.electrodeEnd;
    double charge = 0.0;
    for (size_t k = 0; k < xs.size(); ++k) {
        const double s = a + (b - a) * xs[k];
        double curvature = 0.0;
        for (size_t i = 0; i < q.size(); ++i) {
            double v = 0.0, sl = 0.0, c = 0.0;
            shapeAt(d, shapes, i, s, v, sl, c);
            curvature += q[i] * c / (sec.length * sec.length);
        }
        const double strain = -sec.offset * curvature;
        charge += ws[k] * (b - a) * sec.length * sec.width * (-sec.e31 * sec.poling * strain);
    }
    return charge;
}

std::vector<double> bellCoordinatesAt(const BellHarmonicResult& r, double phase)
{
    std::vector<double> q;
    const Complex rotation = std::polar(1.0, phase);
    for (Eigen::Index i = 0; i < r.solution.displacement.size(); ++i)
        q.push_back((r.solution.displacement[i] * rotation).real());
    return q;
}

double bellVoltageAt(const BellHarmonicResult& r, double phase)
{
    return (r.voltage * std::polar(1.0, phase)).real();
}

// --- the demonstration's calculation --------------------------------------------------------------

json BellOperatingCondition::toJson() const
{
    return {{"id", id},
            {"label", label},
            {"frequency", quantity(frequency, "Hz")},
            {"resistance", quantity(resistance, "ohm")},
            {"tipAmplitude", quantity(std::abs(result.tipDisplacement), "m")},
            {"voltageAmplitude", quantity(std::abs(result.voltage), "V")},
            {"currentAmplitude", quantity(std::abs(result.current), "A")},
            {"inputPower", quantity(result.inputPower, "W")},
            {"loadPower", quantity(result.loadPower, "W")},
            {"structuralLoss", quantity(result.structuralLoss, "W")},
            {"radiatedPower", quantity(result.radiatedPower, "W")},
            {"efficiency", result.inputPower > 0.0 ? result.loadPower / result.inputPower : 0.0},
            {"verified", result.verified}};
}

json BellDemonstrationOptions::toJson() const
{
    json v = json::array();
    for (const auto& x : variations)
        v.push_back({{"id", x.id}, {"label", x.label}, {"frequencyFactor", x.frequencyFactor}, {"loadFactor", x.loadFactor}});
    return {{"solve", solve.toJson()},
            {"modes", modes},
            {"sweepSpan", sweepSpan},
            {"sweepPoints", sweepPoints},
            {"loadFrom", quantity(loadFrom, "ohm")},
            {"loadTo", quantity(loadTo, "ohm")},
            {"loadPoints", loadPoints},
            {"transientPeriods", transientPeriods},
            {"transientSamples", transientSamples},
            {"variations", v}};
}

json BellDemonstration::toJson() const
{
    json withLoad = json::array(), open = json::array(), shorted = json::array(), sweep = json::array(), cond = json::array(), modes = json::array();
    for (const auto& p : response)
        withLoad.push_back(frequencyPointJson(p));
    for (const auto& p : openResponse)
        open.push_back(frequencyPointJson(p));
    for (const auto& p : shortResponse)
        shorted.push_back(frequencyPointJson(p));
    for (const auto& p : loads)
        sweep.push_back({{"resistance", p.resistance}, {"voltageAmplitude", p.voltageAmplitude}, {"inputPower", p.inputPower},
                         {"loadPower", p.loadPower}, {"efficiency", p.efficiency}});
    for (const auto& c : conditions)
        cond.push_back(c.toJson());
    for (size_t i = 0; i < modal.shortCircuitHz.size(); ++i)
        modes.push_back({{"mode", i + 1}, {"shortCircuit", quantity(modal.shortCircuitHz[i], "Hz")}});
    return {{"format", "resonant.electric-bell-demonstration"},
            {"version", 1},
            {"system", system.toJson()},
            {"options", options.toJson()},
            {"description", description.toJson()},
            {"acoustic", acoustic.toJson()},
            {"section",
             {{"neutralAxis", quantity(section.neutralAxis, "m")},
              {"transducerLayer", section.transducerLayer},
              {"e31", quantity(section.e31, "C/m^2")},
              {"eps33", quantity(section.eps33, "F/m")},
              {"offset", quantity(section.offset, "m")}}},
            {"modes", modes},
            {"drive", drive.toJson()},
            {"modalDrive", modalDrive.toJson()},
            {"frequencyResponse",
             {{"load", withLoad}, {"open", open}, {"short", shorted},
              {"loadPowerPeak", quantity(responsePeak, "Hz")}, {"openPeak", quantity(openPeak, "Hz")}, {"shortPeak", quantity(shortPeak, "Hz")},
              {"note", "on the grid of the sweep: a peak is located to within one step of it"}}},
            {"loadSweep",
             {{"points", sweep}, {"bestPower", quantity(bestPowerResistance, "ohm")}, {"bestEfficiency", quantity(bestEfficiencyResistance, "ohm")},
              {"note", "on the grid of the sweep (logarithmic): a best load is located to within one step of it"}}},
            {"transient", transient.toJson(false)},
            {"energy", {{"steady", steadyEnergy.toJson()}, {"run", runEnergy.toJson()}}},
            {"conditions", cond},
            {"seconds", seconds},
            {"provenance", "every value calculated in this run by the Electric Bell's models from the configuration above; nothing measured"}};
}

Result<BellDemonstration> computeBellDemonstration(const ElectricBellSystem& system, const BellDemonstrationOptions& options)
{
    using R = Result<BellDemonstration>;
    const auto started = std::chrono::steady_clock::now();
    if (Status s = system.validate(); !s)
        return R::failure(s.message());
    if (!system.circuit.linear())
        return R::failure("the demonstration shows a linear load in the frequency domain: a rectifier has no harmonic solution");
    if (options.sweepPoints < 3 || options.loadPoints < 3 || !(options.sweepSpan > 0.0 && options.sweepSpan < 1.0) ||
        !(options.loadFrom > 0.0 && options.loadTo > options.loadFrom))
        return R::failure("the sweeps need at least three points, a span between 0 and 1 and a rising positive load range");
    BellDemonstration d;
    d.system = system;
    d.options = options;
    auto description = describeBell(system);
    if (!description.ok())
        return R::failure(description.message());
    d.description = description.take();
    auto acoustic = bellAcousticLoad(system);
    if (!acoustic.ok())
        return R::failure(acoustic.message());
    d.acoustic = acoustic.take();
    auto section = bellSection(system);
    if (!section.ok())
        return R::failure(section.message());
    d.section = section.take();
    auto modal = bellModalModel(system, options.modes);
    if (!modal.ok())
        return R::failure(modal.message());
    d.modal = modal.take();

    auto drive = solveBellHarmonic(system, 0.0, options.solve);
    if (!drive.ok())
        return R::failure(drive.message());
    d.drive = drive.take();
    d.steadyEnergy = bellEnergyDiagnostics(d.drive);
    BellSolveOptions modalOptions = options.solve;
    modalOptions.fidelity = BellFidelity::Modal;
    modalOptions.modes = options.modes;
    auto modalDrive = solveBellHarmonic(system, 0.0, modalOptions);
    if (!modalDrive.ok())
        return R::failure(modalDrive.message());
    d.modalDrive = modalDrive.take();

    // The frequency response with the system's load, open and short circuited.
    const double f0 = system.source.frequency;
    const auto sweep = [&](const ElectricBellSystem& s, std::vector<BellFrequencyPoint>& out) -> Status {
        for (int k = 0; k < options.sweepPoints; ++k) {
            const double f = f0 * (1.0 - options.sweepSpan + 2.0 * options.sweepSpan * double(k) / double(options.sweepPoints - 1));
            auto r = solveBellHarmonic(s, f, options.solve);
            if (!r.ok())
                return Status::failure(r.message());
            const BellHarmonicResult& h = r.value();
            out.push_back({f, std::abs(h.tipDisplacement), std::abs(h.voltage), h.inputPower, h.loadPower,
                           h.inputPower > 0.0 ? h.loadPower / h.inputPower : 0.0});
        }
        return Status::success();
    };
    if (Status s = sweep(system, d.response); !s)
        return R::failure(s.message());
    ElectricBellSystem open = system, shorted = system;
    open.circuit.kind = "open";
    shorted.circuit.kind = "short";
    if (Status s = sweep(open, d.openResponse); !s)
        return R::failure(s.message());
    if (Status s = sweep(shorted, d.shortResponse); !s)
        return R::failure(s.message());
    d.responsePeak = argmaxOf(d.response, [](const BellFrequencyPoint& p) { return p.loadPower; }, &BellFrequencyPoint::frequency);
    d.openPeak = argmaxOf(d.openResponse, [](const BellFrequencyPoint& p) { return p.tipAmplitude; }, &BellFrequencyPoint::frequency);
    d.shortPeak = argmaxOf(d.shortResponse, [](const BellFrequencyPoint& p) { return p.tipAmplitude; }, &BellFrequencyPoint::frequency);

    // The load sweep at the drive (a resistor across the terminals).
    for (int k = 0; k < options.loadPoints; ++k) {
        ElectricBellSystem s = system;
        s.circuit.kind = "resistive";
        s.circuit.resistance = options.loadFrom * std::pow(options.loadTo / options.loadFrom, double(k) / double(options.loadPoints - 1));
        auto r = solveBellHarmonic(s, 0.0, options.solve);
        if (!r.ok())
            return R::failure(r.message());
        const BellHarmonicResult& h = r.value();
        d.loads.push_back({s.circuit.resistance, std::abs(h.voltage), h.inputPower, h.loadPower, h.inputPower > 0.0 ? h.loadPower / h.inputPower : 0.0});
    }
    d.bestPowerResistance = argmaxOf(d.loads, [](const BellLoadPoint& p) { return p.loadPower; }, &BellLoadPoint::resistance);
    d.bestEfficiencyResistance = argmaxOf(d.loads, [](const BellLoadPoint& p) { return p.efficiency; }, &BellLoadPoint::resistance);

    // The response from rest: the source switched on at t = 0.
    BellTransientOptions to;
    to.solve = options.solve;
    const double zeta = d.description.model.dampingRatio > 0.0 ? d.description.model.dampingRatio : 0.01;
    const double periods = options.transientPeriods > 0.0 ? options.transientPeriods : std::ceil(8.0 / (2.0 * kPi * zeta));
    to.duration = periods / f0;
    to.samples = options.transientSamples;
    auto transient = solveBellTransient(system, to);
    if (!transient.ok())
        return R::failure(transient.message());
    d.transient = transient.take();
    d.runEnergy = bellEnergyDiagnostics(d.transient);

    // The operating conditions: the reference, then each variation of its drive or load.
    d.conditions.push_back({"reference", "the reference", f0, system.circuit.resistance, d.drive});
    for (const auto& v : options.variations) {
        ElectricBellSystem s = system;
        if (v.loadFactor != 1.0) {
            if (system.circuit.kind != "resistive" && system.circuit.kind != "resistive-capacitive")
                return R::failure("a variation of the load needs a resistive load");
            s.circuit.resistance = system.circuit.resistance * v.loadFactor;
        }
        s.source.frequency = f0 * v.frequencyFactor;
        if (Status st = s.validate(); !st)
            return R::failure(v.id + ": " + st.message());
        auto r = solveBellHarmonic(s, 0.0, options.solve);
        if (!r.ok())
            return R::failure(v.id + ": " + r.message());
        d.conditions.push_back({v.id, v.label, s.source.frequency, s.circuit.resistance, r.take()});
    }
    d.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return d;
}

}  // namespace resonant::coupling
