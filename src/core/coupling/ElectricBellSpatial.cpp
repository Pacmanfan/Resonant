#include "coupling/ElectricBellSpatial.h"

#include "mechanics/PiezoelectricMaterials.h"

#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

mechanics::LayerInterface bond()
{
    mechanics::LayerInterface i;
    i.name = "bond";
    i.mechanical = mechanics::InterfaceMechanics::PerfectBonding;
    i.provenance = "perfect bonding, as in the reduced model";
    return i;
}

}  // namespace

json BellSpatialFrame::toJson() const
{
    auto vec = [](const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); };
    return {{"origin", vec(origin)}, {"x", vec(Vec3(rotation.col(0)))}, {"y", vec(Vec3(rotation.col(1)))}, {"z", vec(Vec3(rotation.col(2)))}, {"unit", "m"},
            {"meaning", "body x along the axis from the root, y across the width, z along the exposed face's normal from the shielded back face"}};
}

BellSpatialFrame bellSpatialFrame(const ElectricBellSystem& system)
{
    const Vec3 a = system.resonator.axis.normalized(), n = system.resonator.normal.normalized();
    BellSpatialFrame f;
    f.rotation.col(0) = a;
    f.rotation.col(1) = n.cross(a);
    f.rotation.col(2) = n;
    // The system's position is the middle of the exposed face's root edge.
    f.origin = system.resonator.position - 0.5 * system.resonator.width * Vec3(n.cross(a)) - system.resonator.thickness() * n;
    return f;
}

json BellSpatialOptions::toJson() const
{
    return {{"elementsAlong", elementsAlong}, {"elementsAcross", elementsAcross}, {"elementsThrough", elementsThrough}, {"maxNonUniformity", maxNonUniformity}};
}

Result<BellSpatialModel> bellSpatialModel(const ElectricBellSystem& system, const BellSpatialOptions& options)
{
    using R = Result<BellSpatialModel>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    if (options.elementsAlong < 2 || options.elementsAcross < 1 || options.elementsThrough < 1 || options.elementsAlong > 200 || options.elementsAcross > 40 ||
        options.elementsThrough > 8)
        return R::failure("the mesh needs 2 to 200 elements along, 1 to 40 across and 1 to 8 through each layer");
    if (system.resonator.rootStiffness > 0.0)
        return R::failure("the finite-element model clamps the root: a support of finite stiffness is in the modal model only");
    if (system.resonator.tipMass > 0.0)
        return R::failure("the finite-element model has no tip mass: use the reduced-order or modal model");
    if (system.transducers.size() != 1)
        return R::failure("the finite-element model wires one transducer layer; a bimorph's two layers are in the reduced-order model only");
    const std::string& kind = system.circuit.kind;
    if (kind != "resistive" && kind != "open" && kind != "short")
        return R::failure("the finite-element terminals are open, shorted or loaded by a resistor, not '" + kind + "'");
    auto description = describeBell(system);
    if (!description.ok())
        return R::failure(description.message());
    const BellTransducer& t = system.transducers.front();
    auto constants = mechanics::piezoelectricMaterial(t.material);
    if (!constants.ok())
        return R::failure("the finite-element model needs the transducer's full tensor: " + constants.message());
    BellSpatialModel m;
    mechanics::LayeredBody& body = m.body.body;
    body.name = system.name.empty() ? "electric-bell resonator" : system.name;
    body.surface.kind = mechanics::ReferenceSurface::Kind::Plane;
    body.surface.length = system.resonator.length;
    body.surface.width = system.resonator.width;
    body.elementsU = options.elementsAlong;
    body.elementsV = options.elementsAcross;
    for (size_t i = 0; i < system.resonator.layers.size(); ++i) {
        const BellLayer& l = system.resonator.layers[i];
        mechanics::BodyLayer layer;
        layer.name = l.name;
        layer.material.base.name = l.material.empty() ? l.name : l.material;
        layer.material.base.youngsModulus = l.youngsModulus;
        layer.material.base.poissonsRatio = l.poissonRatio;
        layer.material.base.density = int(i) == t.layer ? constants.value().density : l.density;
        layer.material.base.provenance = "the electric-bell system's layer";
        layer.thickness.start = l.thickness;
        layer.elementsThrough = options.elementsThrough;
        body.layers.push_back(std::move(layer));
        if (i > 0)
            body.interfaces.push_back(bond());
    }
    mechanics::PiezoLayer3D piezo;
    piezo.layer = t.layer;
    piezo.constants = constants.take();
    piezo.poling = t.poling;
    m.body.piezo = {piezo};
    std::optional<mechanics::ParameterBox> region;
    if (t.electrodeStart > 0.0 || t.electrodeEnd < 1.0)
        region = mechanics::ParameterBox{t.electrodeStart, t.electrodeEnd, 0.0, 1.0};
    m.loadTerminal = kind == "short" ? "" : "load";
    m.body.electrodes = {{"inner", t.layer, false, region, "ground"}, {"outer", t.layer, true, region, kind == "short" ? "ground" : "load"}};
    if (kind == "resistive")
        m.body.terminals = {{"load", mechanics::Terminal::Kind::Load, 0.0, system.circuit.resistance}};
    else if (kind == "open")
        m.body.terminals = {{"load", mechanics::Terminal::Kind::Floating, 0.0, 0.0}};
    m.supports.clamped = {mechanics::BodyEdge::U0};
    m.lossFactor = 2.0 * description.value().model.dampingRatio;
    if (Status v = m.body.validate(); !v)
        return R::failure(v.message());
    m.assumptions = {"the resonator as a three-dimensional layered body of 20-node elements, clamped over the whole root face",
                     "the transducer layer with the full stress-charge tensor of " + t.material + " (c^E, e, eps^S), poled across its thickness; the other "
                     "layers isotropic",
                     "a structural loss factor of twice the reduced model's damping ratio in every layer (the same damping at resonance)",
                     "perfect bonding between the layers; electrodes as equipotential faces without thickness"};
    return m;
}

Result<BellSpatialModes> bellSpatialModes(const ElectricBellSystem& system, int count, const BellSpatialOptions& options)
{
    using R = Result<BellSpatialModes>;
    if (count < 1 || count > 10)
        return R::failure("between 1 and 10 modes can be computed");
    // Modes are a property of the body with its terminals shorted or open: wire the load terminal for both.
    ElectricBellSystem loaded = system;
    loaded.circuit.kind = "resistive";
    if (!(loaded.circuit.resistance > 0.0))
        loaded.circuit.resistance = 1.0;
    auto model = bellSpatialModel(loaded, options);
    if (!model.ok())
        return R::failure(model.message());
    auto shorted = mechanics::solvePiezoModal(model.value().body, model.value().supports, count, false);
    if (!shorted.ok())
        return R::failure(shorted.message());
    auto open = mechanics::solvePiezoModal(model.value().body, model.value().supports, count, true);
    if (!open.ok())
        return R::failure(open.message());
    BellSpatialModes out;
    out.shortCircuitHz = shorted.value().frequencies;
    out.openCircuitHz = open.value().frequencies;
    const double ratio = out.openCircuitHz.front() / out.shortCircuitHz.front();
    out.couplingSquared = ratio * ratio - 1.0;
    return out;
}

Result<BellSpatialResult> solveBellSpatial(const ElectricBellSystem& system, double frequencyHz, const BellSpatialOptions& options)
{
    using R = Result<BellSpatialResult>;
    auto model = bellSpatialModel(system, options);
    if (!model.ok())
        return R::failure(model.message());
    const double f = frequencyHz > 0.0 ? frequencyHz : system.source.frequency;
    auto acoustic = bellAcousticLoad(system, f);
    if (!acoustic.ok())
        return R::failure(acoustic.message());
    BellSpatialResult out;
    out.frequency = f;
    out.blockedPressure = acoustic.value().load.blockedPressure;
    out.nonUniformity = acoustic.value().load.nonUniformity;
    if (out.nonUniformity > options.maxNonUniformity)
        return R::failure("the sound pressure varies by " + std::to_string(100.0 * out.nonUniformity) +
                          " % over the face: the finite-element load is a uniform pressure, which would misstate it (the reduced-order and modal "
                          "solutions integrate the field)");
    const double amplitude = std::abs(out.blockedPressure);
    const Complex phase = amplitude > 0.0 ? out.blockedPressure / amplitude : Complex(1.0, 0.0);
    mechanics::PiezoHarmonicSettings settings;
    settings.frequency = f;
    settings.loads.outerPressure = amplitude;  // on the exposed (outer) face, pushing into the body
    settings.lossFactor = model.value().lossFactor;
    auto solved = mechanics::solvePiezoHarmonic(model.value().body, model.value().supports, settings);
    if (!solved.ok())
        return R::failure(solved.message());
    mechanics::PiezoHarmonicResult& h = solved.value();
    out.mesh = h.mesh;
    out.displacement = phase * h.displacement;
    const auto& structure = out.mesh.structure;
    out.nodes = int(structure.nodes.size());
    out.elements = int(out.mesh.elementLayer.size());
    // The tip: the nodes on the free end's face (x = L in the body frame).
    Complex tip = 0.0;
    int tipNodes = 0;
    const double length = system.resonator.length;
    for (size_t n = 0; n < structure.nodes.size(); ++n) {
        const Complex w = out.displacement[Eigen::Index(structure.dof(n, 2))];
        out.maxDisplacement = std::max({out.maxDisplacement, std::abs(out.displacement[Eigen::Index(structure.dof(n, 0))]),
                                        std::abs(out.displacement[Eigen::Index(structure.dof(n, 1))]), std::abs(w)});
        if (std::abs(structure.nodes[n].x() - length) < 1e-9 * length) {
            tip += w;
            ++tipNodes;
        }
    }
    if (tipNodes == 0)
        return R::failure("the mesh has no node on the free end");
    out.tipDisplacement = tip / double(tipNodes);
    if (!model.value().loadTerminal.empty()) {
        const auto it = h.terminals.find(model.value().loadTerminal);
        if (it != h.terminals.end()) {
            out.voltage = phase * it->second.voltage;
            out.current = phase * it->second.current;
            out.charge = phase * it->second.charge;
        }
    }
    out.frame = bellSpatialFrame(system);
    out.potential.reserve(h.potential.size());
    for (const Complex& v : h.potential)
        out.potential.push_back(phase * v);
    out.fields = h.elements;
    for (auto& e : out.fields) {
        e.strain *= phase;
        e.stress *= phase;
        e.electricField *= phase;
        e.electricDisplacement *= phase;
        e.polarization *= phase;
        out.maxStrain = std::max(out.maxStrain, std::abs(e.strain[0]));
        out.maxStress = std::max(out.maxStress, std::abs(e.stress[0]));
        out.maxElectricField = std::max(out.maxElectricField, e.electricField.norm());
        out.maxPolarization = std::max(out.maxPolarization, e.polarization.norm());
    }
    out.inputPower = h.inputPower;
    out.dampingPower = h.dampingPower;
    out.loadPower = h.loadPower;
    out.residual = h.residual();
    out.balanced = std::abs(out.residual) <= 1e-6 * std::abs(out.inputPower);

    // The static picture under the same pressure amplitude, electrodes open: the potential and
    // the coupled fields (the stress with the piezoelectric layer's field acting back).
    mechanics::LayeredLoads loads;
    loads.outerPressure = amplitude;
    {
        mechanics::PiezoelectricBody open = model.value().body;
        open.electrodes.back().terminal = "open";
        open.terminals = {{"open", mechanics::Terminal::Kind::Floating, 0.0, 0.0}};
        auto s = mechanics::solvePiezoStatic(open, model.value().supports, loads);
        if (!s.ok())
            return R::failure(s.message());
        out.staticPotential = s.value().potential;
        out.staticOpenVoltage = std::real(s.value().terminals.at("open").voltage);
        out.staticFields = s.value().elements;
        for (const auto& e : out.staticFields) {
            const Eigen::Matrix<double, 6, 1> t = e.stress.real();
            const double vm = std::sqrt(0.5 * ((t[0] - t[1]) * (t[0] - t[1]) + (t[1] - t[2]) * (t[1] - t[2]) + (t[2] - t[0]) * (t[2] - t[0])) +
                                        3.0 * (t[3] * t[3] + t[4] * t[4] + t[5] * t[5]));
            out.maxVonMises = std::max(out.maxVonMises, vm);
        }
    }
    out.assumptions = model.value().assumptions;
    out.assumptions.push_back("the pressure on the face is uniform: the blocked pressure at its middle (the source's field varies by " +
                              std::to_string(100.0 * out.nonUniformity) + " % over the face)");
    out.assumptions.push_back("the structure does not load the air: the face's radiation is not in this solution");
    out.assumptions.push_back("the static fields are those of open electrodes under the pressure amplitude; the element fields are evaluated at the "
                              "elements' centres, in the resonator's frame");
    for (const auto& a : acoustic.value().load.assumptions)
        out.assumptions.push_back(a);
    out.outsideBoundary = {"the air around the structure (not solved: the prescribed source's field is evaluated, not scattered)",
                           "the sound radiated by the moving face", "the source's own dynamics", "dielectric and piezoelectric losses"};
    if (!out.balanced)
        out.warnings.push_back("the finite-element energy balance does not close within 1e-6 of the input: the result is not verified");
    for (const auto& w : acoustic.value().warnings)
        out.warnings.push_back(w);
    return out;
}

json BellSpatialResult::toJson() const
{
    auto phasor = [](const Complex& v, const char* unit) {
        return json{{"amplitude", std::abs(v)}, {"phase", std::arg(v)}, {"unit", unit}};
    };
    auto quantity = [](double v, const char* unit) { return json{{"value", v}, {"unit", unit}}; };
    return {{"frequency", quantity(frequency, "Hz")},
            {"fidelity", std::string(toString(fidelity))},
            {"fidelityStatement", std::string(fidelityStatement(fidelity))},
            {"mesh", {{"nodes", nodes}, {"elements", elements}}},
            {"blockedPressure", phasor(blockedPressure, "Pa")},
            {"nonUniformity", nonUniformity},
            {"tipDisplacement", phasor(tipDisplacement, "m")},
            {"maxDisplacement", quantity(maxDisplacement, "m")},
            {"voltage", phasor(voltage, "V")},
            {"current", phasor(current, "A")},
            {"charge", phasor(charge, "C")},
            {"powers", {{"input", quantity(inputPower, "W")}, {"damping", quantity(dampingPower, "W")}, {"load", quantity(loadPower, "W")},
                        {"residual", quantity(residual, "W")}}},
            {"balanced", balanced},
            {"fields",
             {{"elements", fields.size()},
              {"maxStrain", maxStrain},
              {"maxStress", quantity(maxStress, "Pa")},
              {"maxElectricField", quantity(maxElectricField, "V/m")},
              {"maxPolarization", quantity(maxPolarization, "C/m^2")},
              {"evaluated", "at each element's centre; strain and stress in every layer, electric field, electric displacement and polarization in the piezoelectric layer"}}},
            {"frame", frame.toJson()},
            {"static", {{"openVoltage", quantity(staticOpenVoltage, "V")}, {"maxVonMises", quantity(maxVonMises, "Pa")}}},
            {"assumptions", assumptions},
            {"outsideBoundary", outsideBoundary},
            {"warnings", warnings}};
}

// --- the source's field in space ---------------------------------------------------------

namespace {

// The image of the source in the baffle's plane: mirrored position and direction.
acoustics::Excitation imageOf(const acoustics::Excitation& excitation, const Vec3& origin, const Vec3& n)
{
    acoustics::Excitation image = excitation;
    image.position = excitation.position - 2.0 * (excitation.position - origin).dot(n) * n;
    image.direction = excitation.direction - 2.0 * excitation.direction.dot(n) * n;
    return image;
}

}  // namespace

acoustics::Excitation bellImageExcitation(const ElectricBellSystem& system)
{
    return imageOf(bellExcitation(system), system.resonator.position, system.resonator.normal.normalized());
}

Result<std::shared_ptr<acoustics::FieldResult>> bellPressureField(const ElectricBellSystem& system, double frequencyHz, const acoustics::GridFrame& frame,
                                                                  const std::string& name)
{
    using R = Result<std::shared_ptr<acoustics::FieldResult>>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    const double f = frequencyHz > 0.0 ? frequencyHz : system.source.frequency;
    if (frame.nu < 1 || frame.nv < 1 || frame.nw < 1 || frame.pointCount() > 50000000)
        return R::failure("the grid needs at least one sample along each axis and at most 5e7 samples");
    const acoustics::Excitation excitation = bellExcitation(system);
    const acoustics::Medium medium = bellMedium(system);
    const bool baffle = system.resonator.mounting == "baffle";
    const Vec3 n = system.resonator.normal.normalized();
    const Vec3 origin = system.resonator.position;
    const acoustics::Excitation image = imageOf(excitation, origin, n);
    auto field = std::make_shared<acoustics::FieldResult>();
    field->id = Id::generate();
    field->name = name;
    field->frame = frame;
    field->frequencyHz = f;
    field->medium = medium;
    field->pressure.resize(frame.pointCount());
    field->nearSource.assign(frame.pointCount(), 0);
    double sum = 0.0;
    size_t counted = 0;
    const double nearLimit = 1e-3;  // m: closer to a point source its field is not shown
    for (int w = 0; w < frame.nw; ++w)
        for (int v = 0; v < frame.nv; ++v)
            for (int u = 0; u < frame.nu; ++u) {
                const size_t index = frame.index(u, v, w);
                const Vec3 x = frame.point(u, v, w);
                const bool behind = baffle && (x - origin).dot(n) < 0.0;
                const bool near = excitation.model != acoustics::Excitation::Model::PlaneWave && (x - excitation.position).norm() < nearLimit;
                if (behind || near) {
                    field->nearSource[index] = 1;
                    field->pressure[index] = {0.0f, 0.0f};
                    ++field->statistics.nearSourceSamples;
                    continue;
                }
                Complex p = acoustics::excitationPressure(excitation, medium, f, x);
                if (baffle)
                    p += acoustics::excitationPressure(image, medium, f, x);
                field->pressure[index] = {static_cast<float>(p.real()), static_cast<float>(p.imag())};
                const double magnitude = std::abs(p);
                sum += magnitude;
                ++counted;
                if (magnitude > field->statistics.maxMagnitude) {
                    field->statistics.maxMagnitude = magnitude;
                    field->statistics.maxPoint = x;
                }
            }
    field->statistics.meanMagnitude = counted ? sum / double(counted) : 0.0;
    field->assumptions = {"The field of a prescribed " + system.source.model + " source in a homogeneous medium at rest" +
                              (baffle ? ", with its image in the rigid baffle (an infinite plane); nothing is calculated behind the baffle."
                                      : "; the small housing does not disturb the field (it is short against the wavelength)."),
                          "The resonator does not scatter or radiate into this field: the air is not solved around the structure.",
                          "Linear acoustics; time convention e^{+j omega t}, peak amplitudes."};
    field->metadata.domain = PhysicsDomain::Acoustic;
    field->metadata.solverId = "coupling.electric-bell.source-field";
    field->metadata.solverVersion = "1";
    field->metadata.assumptions = field->assumptions;
    return field;
}


Result<BellPressureSnapshot> bellPressureSnapshot(const ElectricBellSystem& system, double time, const acoustics::GridFrame& frame)
{
    using R = Result<BellPressureSnapshot>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    if (!std::isfinite(time))
        return R::failure("the instant must be finite");
    if (frame.nu < 1 || frame.nv < 1 || frame.nw < 1 || frame.pointCount() > 50000000)
        return R::failure("the grid needs at least one sample along each axis and at most 5e7 samples");
    const acoustics::Excitation excitation = bellExcitation(system);
    const acoustics::Medium medium = bellMedium(system);
    const bool baffle = system.resonator.mounting == "baffle";
    const Vec3 n = system.resonator.normal.normalized();
    const Vec3 origin = system.resonator.position;
    auto direct = acoustics::ExcitationSignal::create(excitation, medium);
    if (!direct.ok())
        return R::failure(direct.message());
    auto mirrored = acoustics::ExcitationSignal::create(imageOf(excitation, origin, n), medium);
    if (!mirrored.ok())
        return R::failure(mirrored.message());
    BellPressureSnapshot out;
    out.frame = frame;
    out.time = time;
    out.pressure.assign(frame.pointCount(), 0.0f);
    out.calculated.assign(frame.pointCount(), 0);
    const double nearLimit = 1e-3;  // m: closer to a point source its field is not shown
    for (int w = 0; w < frame.nw; ++w)
        for (int v = 0; v < frame.nv; ++v)
            for (int u = 0; u < frame.nu; ++u) {
                const size_t index = frame.index(u, v, w);
                const Vec3 x = frame.point(u, v, w);
                if ((baffle && (x - origin).dot(n) < 0.0) ||
                    (excitation.model != acoustics::Excitation::Model::PlaneWave && (x - excitation.position).norm() < nearLimit))
                    continue;
                double p = direct.value().pressure(x, time);
                if (baffle)
                    p += mirrored.value().pressure(x, time);
                out.pressure[index] = static_cast<float>(p);
                out.calculated[index] = 1;
                out.maxMagnitude = std::max(out.maxMagnitude, std::abs(p));
            }
    out.assumptions = {"The field of the prescribed " + system.source.model + " source switched on at t = 0 in a homogeneous lossless medium at rest" +
                           (baffle ? ", with its image in the rigid baffle; nothing is calculated behind the baffle." : "; the small housing does not disturb it."),
                       "The resonator does not scatter or radiate into this field: the air is not solved around the structure.",
                       "Instantaneous pressure, Pa."};
    return out;
}

Result<BellIntensityField> bellIntensityField(const ElectricBellSystem& system, double frequencyHz, const acoustics::GridFrame& frame)
{
    using R = Result<BellIntensityField>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    const double f = frequencyHz > 0.0 ? frequencyHz : system.source.frequency;
    if (frame.nu < 1 || frame.nv < 1 || frame.nw < 1 || frame.pointCount() > 50000000)
        return R::failure("the grid needs at least one sample along each axis and at most 5e7 samples");
    const acoustics::Excitation excitation = bellExcitation(system);
    const acoustics::Medium medium = bellMedium(system);
    const bool baffle = system.resonator.mounting == "baffle";
    const Vec3 n = system.resonator.normal.normalized();
    const Vec3 origin = system.resonator.position;
    const acoustics::Excitation image = imageOf(excitation, origin, n);
    BellIntensityField out;
    out.frame = frame;
    out.frequency = f;
    out.intensity.assign(frame.pointCount(), Vec3::Zero());
    out.calculated.assign(frame.pointCount(), 0);
    const double nearLimit = 1e-3;  // m, as the pressure field
    for (int w = 0; w < frame.nw; ++w)
        for (int v = 0; v < frame.nv; ++v)
            for (int u = 0; u < frame.nu; ++u) {
                const size_t index = frame.index(u, v, w);
                const Vec3 x = frame.point(u, v, w);
                if ((baffle && (x - origin).dot(n) < 0.0) ||
                    (excitation.model != acoustics::Excitation::Model::PlaneWave && (x - excitation.position).norm() < nearLimit))
                    continue;
                Complex p = acoustics::excitationPressure(excitation, medium, f, x);
                Eigen::Vector3cd velocity = acoustics::excitationVelocity(excitation, medium, f, x);
                if (baffle) {
                    p += acoustics::excitationPressure(image, medium, f, x);
                    velocity += acoustics::excitationVelocity(image, medium, f, x);
                }
                const Vec3 i = 0.5 * (p * velocity.conjugate()).real();
                out.intensity[index] = i;
                out.calculated[index] = 1;
                out.maxMagnitude = std::max(out.maxMagnitude, i.norm());
            }
    out.assumptions = {"The time-averaged intensity 1/2 Re(p v*) of the prescribed source" + std::string(baffle ? " and its image in the rigid baffle" : "") +
                           " in a homogeneous medium at rest; peak amplitudes, e^{+j omega t}.",
                       "The resonator does not scatter or radiate into this field: the air is not solved around the structure."};
    return out;
}

}  // namespace resonant::coupling
