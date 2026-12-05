#include "coupling/BellDemonstration.h"

#include "coupling/ElectricBellStudies.h"
#include "simulation/JobPart.h"
#include "mechanics/Laminate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <map>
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

Result<BellDemonstration> computeBellDemonstration(const ElectricBellSystem& system, const BellDemonstrationOptions& options, JobContext* context)
{
    using R = Result<BellDemonstration>;
    const auto started = std::chrono::steady_clock::now();
    const auto cancelled = [context] { return isCancelled(context); };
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

    if (cancelled())
        return R::failure("cancelled");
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
            if (cancelled())
                return Status::failure("cancelled");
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
        if (cancelled())
            return R::failure("cancelled");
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
    if (cancelled())
        return R::failure("cancelled");
    auto transient = solveBellTransient(system, to);
    if (!transient.ok())
        return R::failure(transient.message());
    d.transient = transient.take();
    d.runEnergy = bellEnergyDiagnostics(d.transient);

    // The operating conditions: the reference, then each variation of its drive or load.
    d.conditions.push_back({"reference", "the reference", f0, system.circuit.resistance, d.drive});
    for (const auto& v : options.variations) {
        if (cancelled())
            return R::failure("cancelled");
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

// --- the struck hand bell (REQ-CHAT-20261128-048, RES-BELLDEMO-008..010, ADR-000255) -----------

HandBellPlacement handBellPlacement(const ElectricBellSystem& system, const HandBellRingingOptions& options)
{
    // As coupling::ringHandBell hangs the bell: z up the wall's normal, x along the beam's axis
    // projected on the wall (towards the face), the lip's centre above the wall and beside the face.
    HandBellPlacement p;
    const Vec3 n = system.resonator.normal.normalized();
    Vec3 side = system.resonator.axis - system.resonator.axis.dot(n) * n;
    side = side.norm() > 0.0 ? Vec3(side.normalized()) : Vec3(n.unitOrthogonal());
    p.origin = system.resonator.faceCentre() + options.height * n - options.offset * side;
    p.rotation.col(0) = side;
    p.rotation.col(1) = n.cross(side);
    p.rotation.col(2) = n;
    return p;
}

HandBellSurface handBellSurface(const HandBellModes& modes)
{
    HandBellSurface out;
    const mechanics::StructuralModel& m = modes.mesh.structure;
    if (m.kind != mechanics::ElementKind::Solid20)
        return out;
    // The six faces of the 20-node element in its natural coordinates: the eight nodes on each,
    // in order around it (corner, edge midpoint, corner, ...).
    const auto& natural = mechanics::solid20NaturalCoordinates();
    std::array<std::array<int, 8>, 6> faces{};
    for (int axis = 0; axis < 3; ++axis)
        for (int side = 0; side < 2; ++side) {
            const int value = side == 0 ? -1 : 1, a = (axis + 1) % 3, b = (axis + 2) % 3;
            std::vector<std::pair<double, int>> ring;
            for (int k = 0; k < 20; ++k)
                if (natural[size_t(k)][size_t(axis)] == value)
                    ring.push_back({std::atan2(double(natural[size_t(k)][size_t(b)]), double(natural[size_t(k)][size_t(a)])), k});
            std::sort(ring.begin(), ring.end());
            // Start at a corner (both other coordinates +-1).
            size_t first = 0;
            while (first < ring.size() && (natural[size_t(ring[first].second)][size_t(a)] == 0 || natural[size_t(ring[first].second)][size_t(b)] == 0))
                ++first;
            for (size_t i = 0; i < 8 && ring.size() == 8; ++i)
                faces[size_t(2 * axis + side)][i] = ring[(first + i) % 8].second;
        }
    // A face belongs to the surface when no other element shares its four corners.
    std::map<std::array<int, 4>, int> count;
    const auto cornersOf = [&](const mechanics::Element& e, const std::array<int, 8>& f) {
        std::array<int, 4> c = {e.nodes[size_t(f[0])], e.nodes[size_t(f[2])], e.nodes[size_t(f[4])], e.nodes[size_t(f[6])]};
        std::sort(c.begin(), c.end());
        return c;
    };
    for (const auto& e : m.elements)
        for (const auto& f : faces)
            ++count[cornersOf(e, f)];
    for (const auto& e : m.elements) {
        Vec3 centre = Vec3::Zero();
        for (int k = 0; k < 20; ++k)
            centre += m.nodes[size_t(e.nodes[size_t(k)])];
        centre /= 20.0;
        for (const auto& f : faces) {
            if (count[cornersOf(e, f)] != 1)
                continue;
            std::array<int, 8> r{};
            for (size_t i = 0; i < 8; ++i)
                r[i] = e.nodes[size_t(f[i])];
            // Six triangles: one at each corner, two across the middle.
            const std::array<std::array<int, 3>, 6> tris = {{{r[0], r[1], r[7]}, {r[1], r[2], r[3]}, {r[3], r[4], r[5]}, {r[5], r[6], r[7]}, {r[1], r[3], r[5]}, {r[1], r[5], r[7]}}};
            Vec3 faceCentre = Vec3::Zero();
            for (int node : r)
                faceCentre += m.nodes[size_t(node)];
            faceCentre /= 8.0;
            for (auto t : tris) {
                // Facing away from the element (outwards from the wall's material).
                const Vec3 normal = (m.nodes[size_t(t[1])] - m.nodes[size_t(t[0])]).cross(m.nodes[size_t(t[2])] - m.nodes[size_t(t[0])]);
                if (normal.dot(faceCentre - centre) < 0.0)
                    std::swap(t[1], t[2]);
                out.triangles.push_back(t);
            }
            ++out.faces;
        }
    }
    return out;
}

json StruckBellOptions::toJson() const
{
    return {{"duration", quantity(ringing.duration, "s")},
            {"sampleRate", quantity(ringing.sampleRate, "Hz")},
            {"partials", ringing.modes},
            {"height", quantity(ringing.height, "m")},
            {"offset", quantity(ringing.offset, "m")},
            {"resolutionCheck", ringing.resolutionCheck},
            {"listener", json::array({ringing.listener.x(), ringing.listener.y(), ringing.listener.z()})},
            {"field", {{"cells", json::array({fieldU, fieldV, fieldW})}, {"thickness", quantity(fieldThickness, "m")}}},
            {"loadFactor", loadFactor},
            {"detail", {{"duration", quantity(detailSeconds, "s")}, {"samples", detailSamples}}}};
}

Vec3 StruckBellPreview::strikePoint() const
{
    const auto& nodes = motion.modes.mesh.structure.nodes;
    const int k = motion.modes.strikeNode;
    return placement.world(k >= 0 && size_t(k) < nodes.size() ? nodes[size_t(k)] : Vec3::Zero());
}

Vec3 StruckBellPreview::strikeNormal() const
{
    return placement.worldVector(motion.modes.strikeNormal).normalized();
}

Vec3 StruckBellPreview::clapperAt(double t, double scale) const
{
    const HandBellStrike& s = motion.strike;
    const double radius = motion.bell.clapperRadius;
    // At first touch the ball's surface meets the inner wall: its centre one radius inside it.
    const Vec3 touch = strikePoint() - radius * strikeNormal();
    if (t <= 0.0)
        return touch + motion.bell.strikeSpeed * t * strikeNormal();  // on its way at the stated speed
    if (t > s.contactDuration || s.time.empty())
        return touch + s.clapperVelocityOut * (t - s.contactDuration) * strikeNormal();  // leaving (negative: it rebounds)
    const auto at = std::lower_bound(s.time.begin(), s.time.end(), t);
    const size_t i = std::min(size_t(at - s.time.begin()), s.indentation.size() - 1);
    return touch + scale * s.indentation[i] * strikeNormal();
}

Result<StruckBellPreview> computeStruckBellPreview(const ElectricBellSystem& system, const HandBell& bell, const StruckBellOptions& options,
                                                   JobContext* context)
{
    using R = Result<StruckBellPreview>;
    // A part that failed because the job asked to stop says only that.
    const auto failed = [context](const std::string& message) { return R::failure(isCancelled(context) ? std::string("cancelled") : message); };
    const auto started = std::chrono::steady_clock::now();
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    StruckBellPreview p;
    p.modeCount = handBellRingingModeCount(options.ringing);  // as coupling::ringHandBell computes them
    JobPart modesPart(context, 0.0, 0.95, "the bell's modes");
    modesPart.reportProgress(0.0, "the eigensolve (sparse factorization, then Lanczos)");
    auto modes = handBellModes(bell, p.modeCount, modesPart.context());
    if (!modes)
        return failed("the bell's modes: " + modes.message());
    p.motion.bell = bell;
    p.motion.modes = modes.take();
    if (context)
        context->reportProgress(0.95, "the clapper's strike");
    auto strike = strikeHandBell(bell, p.motion.modes, context);
    if (!strike)
        return failed("the strike: " + strike.message());
    p.motion.strike = strike.take();
    p.surface = handBellSurface(p.motion.modes);
    if (p.surface.triangles.empty())
        return R::failure("the bell's mesh has no surface to draw");
    p.placement = handBellPlacement(system, options.ringing);
    // The prime as the ringing tunes the chain to it (coupling::handBellPrime: the first (2, 0) mode from the minimum
    // frequency on), when the strike excites it among the partials the ringing keeps; the cantilever retuned to it
    // as the ringing retunes it (coupling::tunedToPartial). computeStruckBellDemonstration checks both against the ringing.
    const HandBellModes& bellModes = p.motion.modes;
    const HandBellStrike& blow = p.motion.strike;
    const int prime = handBellPrime(bellModes, options.ringing.minimumFrequency);
    if (prime >= 0) {
        std::vector<double> energy(bellModes.modes.size(), 0.0);
        double most = 0.0;
        for (size_t k = 0; k < bellModes.modes.size() && Eigen::Index(k) < blow.displacement.size(); ++k) {
            const double w = 2.0 * kPi * bellModes.modes[k].frequency;
            const double q = blow.displacement[Eigen::Index(k)], v = blow.velocity[Eigen::Index(k)];
            energy[k] = 0.5 * (v * v + w * w * q * q);
            most = std::max(most, energy[k]);
        }
        int kept = 0;
        for (size_t k = 0; k < bellModes.modes.size() && kept < options.ringing.modes; ++k) {
            const HandBellMode& m = bellModes.modes[k];
            if (m.kind != "bending" || !(energy[k] > 1e-4 * most) || m.frequency < options.ringing.minimumFrequency)
                continue;
            ++kept;
            if (int(k) == prime) {
                p.primeFrequency = m.frequency;
                break;
            }
        }
    }
    p.driven = system;
    if (isCancelled(context))
        return R::failure("cancelled");
    if (context)
        context->reportProgress(0.97, "the cantilever and the resonator tuned to the prime");
    if (p.primeFrequency > 0.0 && options.ringing.chain) {
        auto tuned = tunedToPartial(system, p.primeFrequency);
        if (!tuned)
            return R::failure("tuning the cantilever to the bell: " + tuned.message());
        p.driven = tuned.take();
        if (options.ringing.helmholtz) {
            auto spec = options.ringing.helmholtzSpec ? Result<manipulators::HelmholtzSpec>(*options.ringing.helmholtzSpec)
                                                      : tunedCavityForLoad(p.driven, p.primeFrequency);
            if (!spec)
                return R::failure("the Helmholtz resonator: " + spec.message());
            p.resonator = spec.take();
        }
    }
    p.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return p;
}

Result<StruckBellDemonstration> computeStruckBellDemonstration(const ElectricBellSystem& system, const HandBell& bell, const StruckBellOptions& options,
                                                               JobContext* context)
{
    // The bell's modes are about a quarter of the whole on the reference mesh.
    JobPart previewPart(context, 0.0, 0.25);
    auto preview = computeStruckBellPreview(system, bell, options, previewPart.context());
    if (!preview)
        return Result<StruckBellDemonstration>::failure(preview.message());
    JobPart rest(context, 0.25, 1.0);
    return computeStruckBellDemonstration(system, preview.value(), options, rest.context());
}


Result<StruckBellDemonstration> computeStruckBellDemonstration(const ElectricBellSystem& system, const StruckBellPreview& preview, const StruckBellOptions& options,
                                                               JobContext* context)
{
    using R = Result<StruckBellDemonstration>;
    // A part that failed because the job asked to stop says only that.
    const auto failed = [context](const std::string& message) { return R::failure(isCancelled(context) ? std::string("cancelled") : message); };
    const auto cancelled = [context] { return isCancelled(context); };
    const auto started = std::chrono::steady_clock::now();
    if (options.fieldU < 2 || options.fieldW < 2 || options.fieldV < 1 || options.fieldU * options.fieldV * options.fieldW > 40000 || !(options.fieldThickness > 0.0))
        return R::failure("the display grid needs at least 2 x 1 x 2 points, at most 40000, and a positive thickness");
    if (!(options.loadFactor > 0.0) || options.detailSeconds < 0.0 || options.detailSamples < 100)
        return R::failure("the comparison needs a positive load factor and the detail a duration of zero or more and at least 100 samples");
    StruckBellDemonstration d;
    d.preview = preview;
    d.system = system;
    d.options = options;
    const HandBellPlacement& place = preview.placement;
    const HandBell& bell = preview.bell();
    // The display grid: a slab through the bell's axis and the face's centre, from beyond the bell's
    // far side to beyond the face, from just above the wall to above the crown.
    const double lip = bell.profile.front()[0], crown = bell.profile.back()[1];
    const Vec3 side = place.rotation.col(0), across = place.rotation.col(1), up = place.rotation.col(2);
    const double behind = lip + 0.06, beyond = options.ringing.offset + std::max(0.06, system.resonator.length);
    const double top = options.ringing.height + crown + 0.05;
    acoustics::GridFrame g;
    const Vec3 wallBelowAxis = place.origin - options.ringing.height * up;
    g.origin = wallBelowAxis - behind * side - 0.5 * options.fieldThickness * across + 0.002 * up;
    g.axisU = (behind + beyond) * side;
    g.axisV = options.fieldThickness * across;
    g.axisW = (top - 0.002) * up;
    g.nu = options.fieldU;
    g.nv = options.fieldV;
    g.nw = options.fieldW;
    d.field = g;
    HandBellRingingOptions ro = options.ringing;
    ro.field = g;
    // The preview's modes are the ones the ringing would compute (the same bell and count): reused, not solved again.
    const bool previewModes = int(preview.motion.modes.modes.size()) == handBellRingingModeCount(ro);
    JobPart ringingPart(context, 0.0, 0.85);
    auto ringing = previewModes ? ringHandBell(bell, preview.motion.modes, system, ro, ringingPart.context()) : ringHandBell(bell, system, ro, ringingPart.context());
    if (!ringing)
        return failed("the struck bell: " + ringing.message());
    d.ringing = ringing.take();
    if (!d.ringing.chained)
        return R::failure("the struck bell did not drive the chain (its options.chain is off)");
    // The bell is drawn where it rang: the ringing's own frame (the preview's placement is the same formula).
    if ((d.ringing.origin - place.origin).norm() > 1e-9 || (d.ringing.rotation - place.rotation).norm() > 1e-9)
        return R::failure("the bell's placement differs from the ringing's own frame");
    d.preview.placement.origin = d.ringing.origin;
    d.preview.placement.rotation = d.ringing.rotation;
    d.bellCentre = place.world(Vec3(0.0, 0.0, 0.5 * crown));  // where the partials' onsets are counted from (as the ringing's probes)
    // The chain as driven, and its readings.
    d.driven = d.ringing.chainSystem;
    // What the first scenes drew before the ringing is what it drove.
    if (preview.primeFrequency > 0.0) {
        if (std::abs(d.driven.resonator.length - preview.driven.resonator.length) > 1e-12 || d.driven.source.frequency != preview.primeFrequency)
            return R::failure("the ringing tuned the cantilever otherwise than the preview drew it");
        const bool same = preview.resonator.has_value() == d.ringing.helmholtz.has_value() &&
                          (!preview.resonator || (preview.resonator->cavityLength == d.ringing.helmholtz->spec.cavityLength &&
                                                  preview.resonator->cavityRadius == d.ringing.helmholtz->spec.cavityRadius &&
                                                  preview.resonator->neckRadius == d.ringing.helmholtz->spec.neckRadius &&
                                                  preview.resonator->neckLength == d.ringing.helmholtz->spec.neckLength));
        if (!same)
            return R::failure("the ringing's Helmholtz resonator differs from the one the preview drew");
    }
    for (size_t k = 0; k < d.ringing.partials.size() && d.tunedPartial < 0; ++k)
        if (d.ringing.partials[k].frequency == d.driven.source.frequency)
            d.tunedPartial = int(k);
    if (d.tunedPartial < 0)
        return R::failure("the chain was not tuned to one of the bell's kept partials");
    if (context)
        context->reportProgress(0.85, "the chain's readings on the cantilever as driven");
    if (cancelled())
        return R::failure("cancelled");
    auto readings = computeBellDemonstration(d.driven, options.readings, context);
    if (!readings)
        return failed("the chain's readings on the cantilever as driven: " + readings.message());
    d.readings = readings.take();
    d.blockedPerSource = std::abs(d.readings.acoustic.load.blockedPressure);
    // The same sound that drove the ringing's chain, solved the same way: with the resonator the cavity and the
    // cantilever together from the mouth's pressure (coupling::solveCavityChain, two-way), else the face's pressure.
    BellPressureInput mouth;
    mouth.time = d.ringing.time;
    mouth.pressure = d.ringing.facePressure;
    mouth.origin = "the struck hand bell's sound at the mouth, computed by the full-wave solver per partial (the ringing's own)";
    const double tunedTo = d.driven.source.frequency;
    BellTransientOptions to;
    to.duration = options.ringing.duration;
    to.stepsPerPeriod = 100.0;  // as the ringing drives the chain
    to.samples = 4000;
    const int fineSamples = options.detailSamples;
    // One chain of the comparison: the given system, the ringing's resonator (when there is one), the mouth's sound.
    const auto solve = [&](const ElectricBellSystem& sys, int samples, double* workOnBeam) -> Result<BellTransientResult> {
        if (cancelled())
            return Result<BellTransientResult>::failure("cancelled");
        if (d.ringing.helmholtz) {
            auto c = solveCavityChain(sys, d.ringing.helmholtz->spec, mouth, tunedTo, samples, 100.0, context);
            if (!c)
                return Result<BellTransientResult>::failure(c.message());
            if (workOnBeam)
                *workOnBeam = c.value().helmholtz.workOnBeam;
            return c.value().chain;
        }
        BellTransientOptions o = to;
        o.samples = samples;
        if (workOnBeam)
            *workOnBeam = 0.0;
        return solveBellTransient(sys, o, mouth);
    };
    d.drivePressure = d.ringing.helmholtz ? d.ringing.helmholtz->cavityPressure : d.ringing.facePressure;
    if (context)
        context->reportProgress(0.88, "the chain finely sampled, the given cantilever and the heavier load fed the bell's sound");
    auto detail = solve(d.driven, fineSamples, &d.detailWorkOnBeam);
    if (!detail)
        return failed("the chain, finely sampled: " + detail.message());
    d.detail = detail.take();
    ElectricBellSystem untuned = system;
    untuned.source.frequency = tunedTo;  // the face's radiation resistance at the same partial
    auto u = solve(untuned, 4000, &d.untunedWorkOnBeam);
    if (!u)
        return failed("the given cantilever fed the bell's sound: " + u.message());
    d.untuned = u.take();
    ElectricBellSystem heavier = d.driven;
    heavier.circuit.resistance *= options.loadFactor;
    auto h = solve(heavier, 4000, &d.heavierWorkOnBeam);
    if (!h)
        return failed("the heavier load fed the bell's sound: " + h.message());
    d.heavierLoad = h.take();
    if (context)
        context->reportProgress(0.97, "the resonator and the cantilever across the band; the cantilever without the resonator");
    if (d.ringing.helmholtz) {
        // The coupled pair in the steady state across the readings' band.
        for (const BellFrequencyPoint& x : d.readings.response) {
            if (cancelled())
                return R::failure("cancelled");
            auto c = cavityChainHarmonic(d.driven, d.ringing.helmholtz->spec, x.frequency);
            if (!c)
                return R::failure("the resonator and the cantilever at " + std::to_string(x.frequency) + " Hz: " + c.message());
            d.coupledResponse.push_back(c.value());
        }
        for (size_t i = 1; i + 1 < d.coupledResponse.size(); ++i)
            if (d.coupledResponse[i].tipPerPascal > d.coupledResponse[i - 1].tipPerPascal && d.coupledResponse[i].tipPerPascal >= d.coupledResponse[i + 1].tipPerPascal)
                d.coupledPeaks.push_back(d.coupledResponse[i].frequency);
        // Without the resonator: the cantilever flush in the wall at the mouth, the bell's blocked pressure on its face.
        if (cancelled())
            return R::failure("cancelled");
        auto w = solveBellTransient(d.driven, to, mouth);
        if (!w)
            return R::failure("the cantilever without the resonator: " + w.message());
        d.withoutResonator = w.take();
    } else {
        d.withoutResonator = d.ringing.chain;
    }
    for (size_t i = 0; i < d.ringing.time.size(); ++i) {
        d.peakFacePressure = std::max(d.peakFacePressure, std::abs(d.ringing.facePressure[i]));
        d.peakListenerPressure = std::max(d.peakListenerPressure, std::abs(d.ringing.listenerPressure[i]));
    }
    // The chain's peaks from the finely sampled start where it holds them, else from the whole run.
    for (const BellTransientResult* t : {&d.detail, &d.ringing.chain})
        for (const BellTransientSample& x : t->samples) {
            if (std::abs(x.tipDisplacement) > d.peakTip) {
                d.peakTip = std::abs(x.tipDisplacement);
                d.peakTipTime = x.time;
            }
            d.peakVoltage = std::max(d.peakVoltage, std::abs(x.voltage));
            d.peakLoadPower = std::max(d.peakLoadPower, x.loadPower);
        }
    d.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return d;
}

double struckBellPartialEnvelope(const StruckBellDemonstration& d, size_t partial, double t)
{
    const HandBellRinging& r = d.ringing;
    if (partial >= r.partials.size())
        return 0.0;
    const HandBellPartial& p = r.partials[partial];
    const double delay = (r.time.empty() ? 0.0 : (d.options.ringing.listener - d.bellCentre).norm() / d.system.medium.soundSpeed);
    const double tau = t - r.strike.contactDuration - delay;
    if (tau < 0.0)
        return 0.0;
    const double omega = 2.0 * kPi * p.frequency;
    const std::complex<double> s(-p.dampingRatio * omega, omega * std::sqrt(1.0 - p.dampingRatio * p.dampingRatio));
    return std::abs(p.listenerTransfer * s * p.amplitude) * std::exp(-p.dampingRatio * omega * tau);
}

double struckBellToneEnvelope(const StruckBellDemonstration& d, double frequency, double t)
{
    const HandBellRinging& r = d.ringing;
    const double delay = (d.options.ringing.listener - d.bellCentre).norm() / d.system.medium.soundSpeed;
    const double tau = t - r.strike.contactDuration - delay;
    if (tau < 0.0)
        return 0.0;
    std::complex<double> sum = 0.0;
    double decay = 0.0;
    for (const HandBellPartial& p : r.partials) {
        if (std::abs(p.frequency - frequency) > 1e-9 * frequency)
            continue;
        const double omega = 2.0 * kPi * p.frequency;
        const std::complex<double> s(-p.dampingRatio * omega, omega * std::sqrt(1.0 - p.dampingRatio * p.dampingRatio));
        sum += p.listenerTransfer * s * p.amplitude;
        decay = p.dampingRatio * omega;
    }
    return std::abs(sum) * std::exp(-decay * tau);
}

json StruckBellDemonstration::toJson() const
{
    json partials = json::array();
    for (size_t k = 0; k < ringing.partials.size(); ++k) {
        const HandBellPartial& p = ringing.partials[k];
        const HandBellMode& m = ringing.modes.modes[size_t(p.mode)];
        partials.push_back({{"frequency", quantity(p.frequency, "Hz")}, {"nodalDiameters", m.nodalDiameters}, {"nodalCircles", m.nodalCircles},
                            {"tunedTo", int(k) == tunedPartial}});
    }
    const auto transient = [](const BellTransientResult& t) {
        return json{{"work", quantity(t.work, "J")}, {"useful", quantity(t.useful, "J")}, {"structuralLoss", quantity(t.structuralLoss, "J")},
                    {"radiated", quantity(t.radiated, "J")}, {"peakLoadPower", quantity(t.peakLoadPower, "W")}, {"relativeResidual", t.relativeResidual},
                    {"verified", t.verified}};
    };
    return {{"ringing", ringing.toJson(false)},
            {"options", options.toJson()},
            {"partials", partials},
            {"driven", {{"cantileverLength", quantity(driven.resonator.length, "m")}, {"tunedTo", quantity(driven.source.frequency, "Hz")},
                        {"givenLength", quantity(system.resonator.length, "m")}}},
            {"peaks", {{"facePressure", quantity(peakFacePressure, "Pa")}, {"listenerPressure", quantity(peakListenerPressure, "Pa")},
                       {"tip", quantity(peakTip, "m")}, {"tipTime", quantity(peakTipTime, "s")}, {"voltage", quantity(peakVoltage, "V")},
                       {"loadPower", quantity(peakLoadPower, "W")}}},
            {"comparisons", {{"untuned", transient(untuned)}, {"heavierLoad", transient(heavierLoad)}, {"withoutResonator", transient(withoutResonator)},
                             {"loadFactor", options.loadFactor},
                             {"workOnBeam", {{"asDesigned", detailWorkOnBeam}, {"untuned", untunedWorkOnBeam}, {"heavierLoad", heavierWorkOnBeam}, {"unit", "J"}}}}},
            {"coupled", {{"peaks", coupledPeaks}, {"unit", "Hz"},
                         {"source", "coupling::cavityChainHarmonic: the resonator and the cantilever together, per pascal of blocked pressure at the mouth"}}},
            {"readings", readings.toJson()},
            {"field", {{"cells", json::array({field.nu, field.nv, field.nw})},
                       {"size", json::array({field.axisU.norm(), field.axisV.norm(), field.axisW.norm()})},
                       {"source", "the kept partials' full-wave transfers on the grid, each point from its onset at its travel time from the bell's centre"}}},
            {"seconds", quantity(seconds, "s")}};
}

}  // namespace resonant::coupling
