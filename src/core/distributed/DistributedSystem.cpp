#include "distributed/DistributedSystem.h"

#include "foundation/Dimensions.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "matter/MatterArchitecture.h"
#include "programmable/ProgrammableStructure.h"
#include "programmable/Serialization.h"
#include "project/Project.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

namespace resonant::distributed {

using nlohmann::json;

namespace {

template <class E, std::size_t N>
std::string_view lookup(E value, const std::array<std::pair<E, const char*>, N>& names)
{
    for (const auto& [e, n] : names)
        if (e == value)
            return n;
    return "?";
}

template <class E, std::size_t N>
std::optional<E> parse(const std::string& text, const std::array<std::pair<E, const char*>, N>& names)
{
    for (const auto& [e, n] : names)
        if (text == n)
            return e;
    return std::nullopt;
}

constexpr std::array<std::pair<Domain, const char*>, 7> kDomains{{
    {Domain::Acoustic, "acoustic"}, {Domain::Elastic, "elastic"}, {Domain::Mechanical, "mechanical"},
    {Domain::Thermal, "thermal"}, {Domain::Electrical, "electrical"}, {Domain::Electromagnetic, "electromagnetic"},
    {Domain::Information, "information"}}};
constexpr std::array<std::pair<NodeKind, const char*>, 9> kNodeKinds{{
    {NodeKind::AcousticStructure, "acoustic-structure"}, {NodeKind::ElasticProcessor, "elastic-processor"},
    {NodeKind::ResonatorAssembly, "resonator-assembly"}, {NodeKind::MaterialRegion, "material-region"},
    {NodeKind::Metamaterial, "metamaterial"}, {NodeKind::SignalProcessor, "signal-processor"},
    {NodeKind::SensorStation, "sensor-station"}, {NodeKind::ActuatorStation, "actuator-station"},
    {NodeKind::Assembly, "assembly"}}};
constexpr std::array<std::pair<Fidelity, const char*>, 6> kFidelities{{
    {Fidelity::Analytical, "analytical"}, {Fidelity::ReducedOrder, "reduced-order"}, {Fidelity::Lumped, "lumped"},
    {Fidelity::FullWave, "full-wave"}, {Fidelity::Measured, "measured"}, {Fidelity::Descriptive, "descriptive"}}};
constexpr std::array<std::pair<Mechanism, const char*>, 9> kMechanisms{{
    {Mechanism::AcousticPropagation, "acoustic-propagation"}, {Mechanism::AcousticWaveguide, "acoustic-waveguide"},
    {Mechanism::ElasticTransmission, "elastic-transmission"}, {Mechanism::MechanicalConnection, "mechanical-connection"},
    {Mechanism::SharedStructure, "shared-structure"}, {Mechanism::Electrical, "electrical"},
    {Mechanism::Thermal, "thermal"}, {Mechanism::Electromagnetic, "electromagnetic"}, {Mechanism::NearField, "near-field"}}};
constexpr std::array<std::pair<MessageKind, const char*>, 9> kMessages{{
    {MessageKind::Measurement, "measurement"}, {MessageKind::StateEstimate, "state-estimate"},
    {MessageKind::Synchronization, "synchronization"}, {MessageKind::ObjectiveUpdate, "objective-update"},
    {MessageKind::ControlProposal, "control-proposal"}, {MessageKind::ConfigurationUpdate, "configuration-update"},
    {MessageKind::HealthStatus, "health-status"}, {MessageKind::FaultNotification, "fault-notification"},
    {MessageKind::Acknowledgment, "acknowledgment"}}};
constexpr std::array<std::pair<Transport, const char*>, 4> kTransports{{
    {Transport::Digital, "digital"}, {Transport::Acoustic, "acoustic"}, {Transport::Mechanical, "mechanical"},
    {Transport::Hybrid, "hybrid"}}};
constexpr std::array<std::pair<OperatingMode, const char*>, 6> kModes{{
    {OperatingMode::Off, "off"}, {OperatingMode::Standby, "standby"}, {OperatingMode::Autonomous, "autonomous"},
    {OperatingMode::Coordinated, "coordinated"}, {OperatingMode::Fallback, "fallback"}, {OperatingMode::Failed, "failed"}}};
constexpr std::array<std::pair<Origin, const char*>, 3> kOrigins{{
    {Origin::Simulated, "simulated"}, {Origin::Measured, "measured"}, {Origin::Estimated, "estimated"}}};
constexpr std::array<std::pair<Relation, const char*>, 4> kRelations{{
    {Relation::Independent, "independent"}, {Relation::PhysicalOnly, "physical-only"},
    {Relation::InformationOnly, "information-only"}, {Relation::Both, "physical-and-information"}}};

const std::set<std::string> kPolicyKinds{"fixed-rule", "state-dependent", "cooperative-rule", "model-predictive",
                                         "optimization", "learned"};
const std::set<std::string> kObjectiveKinds{"focus", "route", "suppress", "distribution", "capture", "decouple",
                                            "response", "reconfigure"};

// --- json helpers -------------------------------------------------------------------------

json vec(const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); }

Result<Vec3> vecFrom(const json& j, const std::string& what)
{
    if (!j.is_array() || j.size() != 3 || !j[0].is_number() || !j[1].is_number() || !j[2].is_number())
        return Result<Vec3>::failure(what + " is not [x, y, z]");
    return Vec3(j[0].get<double>(), j[1].get<double>(), j[2].get<double>());
}

json quantity(const Quantity& q) { return json{{"value", q.value}, {"unit", q.unit}}; }

Result<Quantity> quantityFrom(const json& j, const std::string& what)
{
    if (!j.is_object() || !j.contains("value") || !j["value"].is_number())
        return Result<Quantity>::failure(what + " is not {value, unit}");
    Quantity q;
    q.value = j["value"].get<double>();
    q.unit = j.value("unit", std::string("1"));
    return q;
}

json optionalQuantity(const std::optional<Quantity>& q) { return q ? quantity(*q) : json(nullptr); }

Result<std::optional<Quantity>> optionalQuantityFrom(const json& j, const char* key, const std::string& what)
{
    using R = Result<std::optional<Quantity>>;
    if (!j.contains(key) || j[key].is_null())
        return std::optional<Quantity>{};
    auto q = quantityFrom(j[key], what + " " + key);
    if (!q)
        return R::failure(q.message());
    return std::optional<Quantity>(q.take());
}

json idJson(const Identity& i) { return json{{"id", i.id}, {"revision", i.revision}, {"parentKey", i.parentKey}}; }

Identity identityFrom(const json& j)
{
    Identity i;
    i.id = j.value("id", std::string());
    i.revision = j.value("revision", 1);
    i.parentKey = j.value("parentKey", std::string());
    return i;
}

json provJson(const Provenance& p)
{
    return json{{"origin", p.origin}, {"author", p.author}, {"tool", p.tool}, {"created", p.created},
                {"derivedFrom", p.derivedFrom}, {"note", p.note}};
}

Provenance provenanceFrom(const json& j)
{
    Provenance p;
    if (!j.is_object())
        return p;
    p.origin = j.value("origin", std::string("authored"));
    p.author = j.value("author", std::string());
    p.tool = j.value("tool", std::string());
    p.created = j.value("created", std::string());
    p.derivedFrom = j.value("derivedFrom", std::vector<std::string>{});
    p.note = j.value("note", std::string());
    return p;
}

template <class E, std::size_t N>
Result<E> enumFrom(const json& j, const char* key, E fallback, const std::array<std::pair<E, const char*>, N>& names,
                   const std::string& what)
{
    if (!j.contains(key))
        return fallback;
    const auto text = j[key].is_string() ? j[key].get<std::string>() : std::string();
    if (auto e = parse(text, names))
        return *e;
    return Result<E>::failure(what + ": '" + text + "' is not a known " + key);
}

std::optional<double> optionalNumber(const json& j, const char* key)
{
    if (j.contains(key) && j[key].is_number())
        return j[key].get<double>();
    return std::nullopt;
}

json optionalNumberJson(const std::optional<double>& v) { return v ? json(*v) : json(nullptr); }

bool finite(const Vec3& v) { return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z()); }

Status fail(const std::string& message) { return Status::failure(message); }

// The unit is understood and has the dimension of `reference`.
Status sameDimension(const Quantity& q, const std::string& reference, const std::string& what)
{
    auto u = parseUnit(q.unit.empty() ? "1" : q.unit);
    if (!u)
        return fail(what + ": the unit '" + q.unit + "' is not understood");
    auto r = parseUnit(reference);
    if (!r)
        return fail(what + ": the reference unit '" + reference + "' is not understood");
    if (u.value().dimension != r.value().dimension)
        return fail(what + ": '" + q.unit + "' is not a unit of " + reference);
    if (!std::isfinite(q.value))
        return fail(what + " is not finite");
    return Status::success();
}

}  // namespace

std::string_view nameOf(Domain value) { return lookup(value, kDomains); }
std::string_view nameOf(NodeKind value) { return lookup(value, kNodeKinds); }
std::string_view nameOf(Fidelity value) { return lookup(value, kFidelities); }
std::string_view nameOf(Mechanism value) { return lookup(value, kMechanisms); }
std::string_view nameOf(MessageKind value) { return lookup(value, kMessages); }
std::string_view nameOf(Transport value) { return lookup(value, kTransports); }
std::string_view nameOf(OperatingMode value) { return lookup(value, kModes); }
std::string_view nameOf(Origin value) { return lookup(value, kOrigins); }
std::string_view nameOf(Relation value) { return lookup(value, kRelations); }

// --- catalogues ---------------------------------------------------------------------------

const std::vector<CouplingModel>& couplingModels()
{
    static const std::vector<CouplingModel> models{
        {"acoustic.freefield.point", Mechanism::AcousticPropagation, Domain::Acoustic, Fidelity::Analytical,
         "acoustics::FreeFieldModel and acoustics::propagationMatrix: the monopole Green's function "
         "D e^(-alpha r) e^(-jkr) / r in the system's medium",
         {},
         "available",
         "free field between point-like apertures: no reflection, scattering or structure in the path; "
         "the aperture must be small against the wavelength"},
        {"acoustic.duct.plane-wave", Mechanism::AcousticWaveguide, Domain::Acoustic, Fidelity::ReducedOrder,
         "acoustics::DuctNetwork (solveNetwork): plane-wave transfer matrices of ducts",
         {{"length", "m", "the duct's length along its axis"}, {"area", "m^2", "the duct's cross-section"}},
         "available",
         "plane waves only: below the duct's first cross mode; rigid walls; losses only through the medium"},
        {"acoustic.fdtd", Mechanism::AcousticPropagation, Domain::Acoustic, Fidelity::FullWave,
         "fdtd::run on a region of the scene: reflection, scattering and transmission through modelled structures",
         {},
         "available",
         "transient, on a grid: cost grows with the volume and the frequency; accuracy set by the cells per wavelength"},
        {"mechanical.spring", Mechanism::MechanicalConnection, Domain::Mechanical, Fidelity::Lumped,
         "oscillators::Network spring between two coordinates",
         {{"stiffness", "N/m", "the connection's stiffness"}},
         "available",
         "a massless linear spring between two lumped coordinates"},
        {"mechanical.damper", Mechanism::MechanicalConnection, Domain::Mechanical, Fidelity::Lumped,
         "oscillators::Network damper between two coordinates",
         {{"damping", "N s/m", "the connection's viscous damping"}},
         "available",
         "a massless linear viscous damper between two lumped coordinates"},
        {"elastic.shared-structure", Mechanism::SharedStructure, Domain::Elastic, Fidelity::ReducedOrder,
         "mechanics::StructuralModel (frames, beams and plates by modes)",
         {},
         "interface",
         "no node-to-node transfer through a shared structure is computed yet"},
        {"thermal.conductance", Mechanism::Thermal, Domain::Thermal, Fidelity::Lumped,
         "a thermal conductance between two node temperatures",
         {{"conductance", "W/K", "heat flow per kelvin of temperature difference"}},
         "interface",
         "no network thermal calculation uses it yet"},
        {"electrical.circuit", Mechanism::Electrical, Domain::Electrical, Fidelity::Lumped,
         "conversion::LoadCircuit (lumped electrical ports)",
         {},
         "interface",
         "no node-to-node electrical network is computed yet"},
        {"electromagnetic.near-field", Mechanism::NearField, Domain::Electromagnetic, Fidelity::Descriptive,
         "none",
         {},
         "interface",
         "no near-field coupling solver exists in RESONANT"},
    };
    return models;
}

const std::vector<CoordinationLaw>& coordinationLaws()
{
    static const std::vector<CoordinationLaw> laws{
        {"hold", "fixed-rule", "keeps the actuator at its declared command", "none", "none"},
        {"report", "fixed-rule", "sends the node's measurements to the nodes its channels reach", "its sensors", "a channel to the receivers"},
        {"pilot", "fixed-rule", "emits a pilot tone at the operating frequency in the pilot slots", "none", "none"},
        {"phase-conjugation", "state-dependent",
         "measures the pilot's phasor at its own sensor with its own clock and emits its complex conjugate at the actuator's largest "
         "amplitude (focusing by reciprocity)",
         "its pressure sensor during the pilot slots", "none: the pilot is a physical wave"},
        {"phase-stepping", "cooperative-rule",
         "steps each commanded node's phase by 0, pi/2, pi, 3 pi/2 in turn, reads the target's reported |p|^2 and sets the phase that "
         "maximizes it",
         "the target's measurement messages", "measurement messages in, configuration updates out"},
        {"model-phase", "model-predictive",
         "sets each node's phase to -arg(H_target,i) of the network operator of the system as described (open loop)",
         "none", "configuration updates out"},
        {"supervise", "cooperative-rule",
         "watches the target's reported |p|^2, switches a node to fallback (silent) when the objective falls and does not recover, and "
         "re-issues objectives",
         "the target's measurement messages and the nodes' health status", "configuration and objective updates out"},
    };
    return laws;
}

const std::vector<std::string>& coordinationArchitectures()
{
    static const std::vector<std::string> a{"centralized", "hierarchical", "decentralized", "hybrid"};
    return a;
}

const std::vector<PortModelSpec>& portModels()
{
    static const std::vector<PortModelSpec> models{
        {"acoustic.rigid", Domain::Acoustic,
         "none: a compact rigid aperture takes no volume flow except its actuator's",
         {},
         "available",
         "the scattering of a compact rigid body (of order (ka)^3) is neglected",
         ""},
        {"acoustic.impedance", Domain::Acoustic,
         "a lumped acoustic impedance behind the aperture: the flow into it is p / (R + jX)",
         {{"resistance", "Pa s/m^3", "the impedance's real part (not negative: a passive port)"},
          {"reactance", "Pa s/m^3", "the impedance's imaginary part at the solved frequency"}},
         "available",
         "one frequency: the reactance is a value, not a model of mass or stiffness",
         ""},
        {"acoustic.helmholtz", Domain::Acoustic,
         "manipulators::helmholtzImpedance: the lumped neck inertance (with the unflanged outer and the inner end "
         "corrections), the cavity compliance and the neck's viscous resistance; the network supplies the radiation",
         {{"cavity-radius", "m", "the cylindrical cavity's radius"},
          {"cavity-length", "m", "the cavity's length"},
          {"neck-radius", "m", "the circular neck's radius"},
          {"neck-length", "m", "the neck's length"}},
         "available",
         "lumped: ka, kL and the cavity's size times k small; the neck opens into the free medium (unflanged)",
         ""},
        {"mechanical.lumped", Domain::Mechanical,
         "oscillators::Network: one coordinate with its mass, its own spring and damper to ground",
         {{"mass", "kg", "the coordinate's mass"},
          {"stiffness", "N/m", "its own spring to ground"},
          {"damping", "N s/m", "its own viscous damper to ground"}},
         "available",
         "one translational coordinate along the interface's normal",
         ""},
        {"mechanical.piezo-shunted", Domain::Mechanical,
         "oscillators::Network with the suspension's stiffness from coupling::evaluateMechanism (piezoelectric.shunt-stiffness): a "
         "piezoelectric strip loaded along its length in the 31 mode, k = Y_eff(shunt) w t / L, beside a structural spring and damper",
         {{"mass", "kg", "the coordinate's mass"},
          {"stiffness", "N/m", "the structural spring beside the layer"},
          {"damping", "N s/m", "the structural damper"},
          {"layer-length", "m", "the strip's length along the load"},
          {"layer-width", "m", "its width"},
          {"layer-thickness", "m", "its thickness, between the face electrodes"}},
         "available",
         "a thin strip in uniaxial stress; a linear passive shunt; the material's state is its shunt",
         "piezoelectric.shunt-stiffness"},
        {"acoustic.piezo-membrane", Domain::Acoustic,
         "a piston of area S on a piezoelectric strip suspension: Z = (c + j w m + (k + Y_eff(shunt) w t / L) / (j w)) / S^2, the "
         "modulus from coupling::evaluateMechanism (piezoelectric.shunt-stiffness); the network supplies the radiation",
         {{"area", "m^2", "the piston's area"},
          {"mass", "kg", "the piston's mass"},
          {"stiffness", "N/m", "the structural suspension beside the layer"},
          {"damping", "N s/m", "the structural damping"},
          {"layer-length", "m", "the strip's length along the load"},
          {"layer-width", "m", "its width"},
          {"layer-thickness", "m", "its thickness"}},
         "available",
         "a rigid piston small against the wavelength; a thin strip in uniaxial stress; a linear passive shunt",
         "piezoelectric.shunt-stiffness"},
    };
    return models;
}

const PortModelSpec* portModelSpec(std::string_view id)
{
    for (const auto& m : portModels())
        if (m.id == id)
            return &m;
    return nullptr;
}

const CouplingModel* couplingModel(std::string_view id)
{
    for (const auto& m : couplingModels())
        if (m.id == id)
            return &m;
    return nullptr;
}

const std::vector<MetricSpec>& objectiveMetrics()
{
    static const std::vector<MetricSpec> metrics{
        {"target-pressure", "Pa", "pressure amplitude in the target region"},
        {"target-intensity", "W/m^2", "time-averaged intensity in the target region"},
        {"focal-size", "m", "extent of the region within 3 dB of the peak"},
        {"sidelobe-level", "1", "highest secondary peak relative to the main one"},
        {"unwanted-exposure", "Pa", "pressure amplitude in a protected region"},
        {"energy-delivered", "J", "energy delivered to the target over the reporting interval"},
        {"energy-dissipated", "J", "energy dissipated in the network"},
        {"control-energy", "J", "energy spent by actuators, material control and communication"},
        {"transmission", "1", "transmitted over incident power along a route"},
        {"reflection", "1", "reflected over incident power at an interface"},
        {"uniformity", "1", "spread of the field over a region (standard deviation over mean)"},
        {"frequency-error", "Hz", "difference between a resonance and its target"},
    };
    return metrics;
}

const std::vector<std::string>& modelReferenceKinds()
{
    static const std::vector<std::string> kinds{"scene-object", "programmable-structure", "programmable-component",
                                                "fpcm-region", "fpcm-material", "matter-architecture",
                                                "computing-device"};
    return kinds;
}

// --- lookups ------------------------------------------------------------------------------

const Interface* Node::interface(std::string_view id) const
{
    for (const auto& i : interfaces)
        if (i.id == id)
            return &i;
    return nullptr;
}

bool Node::communicates() const
{
    return std::any_of(interfaces.begin(), interfaces.end(), [](const Interface& i) { return i.domain == Domain::Information; });
}

template <class T>
static const T* byId(const std::vector<T>& items, std::string_view id)
{
    for (const auto& item : items)
        if (item.identity.id == id)
            return &item;
    return nullptr;
}

const Node* System::node(std::string_view id) const { return byId(nodes, id); }
const PhysicalCoupling* System::coupling(std::string_view id) const { return byId(couplings, id); }
const InformationChannel* System::channel(std::string_view id) const { return byId(channels, id); }
const Objective* System::objective(std::string_view id) const { return byId(objectives, id); }
const Region* System::region(std::string_view id) const
{
    for (const auto& r : regions)
        if (r.id == id)
            return &r;
    return nullptr;
}

const System* Workspace::system(std::string_view id) const { return byId(systems, id); }

// --- validation ---------------------------------------------------------------------------

namespace {

Status validateNode(const Node& n, const System& s)
{
    const std::string what = "node '" + n.identity.id + "'";
    if (!finite(n.position))
        return fail(what + ": the position is not finite");
    std::set<std::string> ids;
    for (const auto& i : n.interfaces) {
        if (i.id.empty() || !ids.insert(i.id).second)
            return fail(what + ": interface ids must be unique and not empty ('" + i.id + "')");
        if (!finite(i.position) || !finite(i.normal) || i.normal.norm() == 0.0)
            return fail(what + ": interface '" + i.id + "' needs a finite position and a non-zero normal");
        if (i.area) {
            if (auto st = sameDimension(*i.area, "m^2", what + " interface " + i.id + " area"); !st.ok())
                return st;
            if (i.area->value <= 0.0)
                return fail(what + ": interface '" + i.id + "' has an area that is not positive");
        }
        if (i.port) {
            const std::string where = what + " interface '" + i.id + "'";
            const PortModelSpec* spec = portModelSpec(i.port->model);
            if (!spec)
                return fail(where + ": '" + i.port->model + "' is not a port model");
            if (spec->domain != i.domain)
                return fail(where + ": the port model '" + spec->id + "' is " + std::string(nameOf(spec->domain)) + ", the interface "
                            + std::string(nameOf(i.domain)));
            for (const auto& p : spec->parameters) {
                const auto it = i.port->parameters.find(p.name);
                if (it == i.port->parameters.end())
                    return fail(where + ": the port model '" + spec->id + "' needs the parameter '" + p.name + "' (" + p.unit + ")");
                if (auto st = sameDimension(it->second, p.unit, where + " " + p.name); !st.ok())
                    return st;
                // Sizes and masses are positive; a resistance, stiffness or damping is not negative; a reactance is any value.
                const bool positive = p.unit == "m" || p.unit == "kg" || p.unit == "m^2";
                if (positive ? it->second.value <= 0.0 : (p.name != "reactance" && it->second.value < 0.0))
                    return fail(where + ": '" + p.name + "' must be " + (positive ? "positive" : "zero or positive"));
            }
            for (const auto& [name, q] : i.port->parameters)
                if (std::none_of(spec->parameters.begin(), spec->parameters.end(), [&](const ParameterSpec& p) { return p.name == name; }))
                    return fail(where + ": '" + name + "' is not a parameter of the port model '" + spec->id + "'");
            if (!spec->material.empty() && i.port->material.empty())
                return fail(where + ": the port model '" + spec->id + "' needs a field-programmable material (" + spec->material + ")");
            if (spec->material.empty() && !i.port->material.empty())
                return fail(where + ": the port model '" + spec->id + "' takes no material");
        }
    }
    const auto& kinds = modelReferenceKinds();
    for (const auto& m : n.models) {
        if (std::find(kinds.begin(), kinds.end(), m.kind) == kinds.end())
            return fail(what + ": '" + m.kind + "' is not a kind of model a node can reference");
        if (m.id.empty())
            return fail(what + ": a model reference without an id");
    }
    for (const auto& b : n.boundaries)
        if (!b.interface.empty() && !n.interface(b.interface))
            return fail(what + ": a boundary condition names the unknown interface '" + b.interface + "'");
    for (const auto& v : n.state) {
        if (v.quantity.empty())
            return fail(what + ": a state value without its quantity");
        if (auto u = parseUnit(v.value.unit.empty() ? "1" : v.value.unit); !u)
            return fail(what + ": state '" + v.quantity + "' has the unit '" + v.value.unit + "', which is not understood");
    }
    std::set<std::string> controls;
    for (const auto& sensor : n.control.sensors) {
        if (sensor.id.empty() || !controls.insert(sensor.id).second)
            return fail(what + ": sensor and actuator ids must be unique and not empty ('" + sensor.id + "')");
        if (!sensor.interface.empty() && !n.interface(sensor.interface))
            return fail(what + ": sensor '" + sensor.id + "' measures at the unknown interface '" + sensor.interface + "'");
        if (auto u = parseUnit(sensor.unit.empty() ? "1" : sensor.unit); !u)
            return fail(what + ": sensor '" + sensor.id + "' has the unit '" + sensor.unit + "', which is not understood");
        if (const auto& c = sensor.characteristics) {
            const std::string where = what + ": sensor '" + sensor.id + "'";
            for (double v : {c->sampleRateHz, c->bandwidthHz, c->noiseRms, c->resolution, c->latency})
                if (!std::isfinite(v) || v < 0.0)
                    return fail(where + ": sample rate, bandwidth, noise, resolution and latency must be finite and not negative");
            for (double v : {c->bias, c->gainError, c->driftPerSecond, c->calibrationGain, c->calibrationOffset})
                if (!std::isfinite(v))
                    return fail(where + ": bias, gain error, drift and calibration must be finite");
            if (c->gainError <= -1.0)
                return fail(where + ": a gain error of -100 % or less leaves no signal");
            if (c->rangeMin && c->rangeMax && *c->rangeMin >= *c->rangeMax)
                return fail(where + ": the range's minimum is not below its maximum");
            for (const auto& [from, to] : c->dropouts)
                if (!(from < to))
                    return fail(where + ": a dropout must end after it starts");
            if (c->failsAt && (!std::isfinite(*c->failsAt) || *c->failsAt < 0.0))
                return fail(where + ": the failure time must be finite and not negative");
            if (c->failureMode != "dead" && c->failureMode != "stuck")
                return fail(where + ": the failure mode is dead or stuck");
        }
    }
    for (const auto& a : n.control.actuators) {
        if (a.id.empty() || !controls.insert(a.id).second)
            return fail(what + ": sensor and actuator ids must be unique and not empty ('" + a.id + "')");
        if (!a.interface.empty() && !n.interface(a.interface))
            return fail(what + ": actuator '" + a.id + "' acts at the unknown interface '" + a.interface + "'");
        if (a.minimum && a.maximum && *a.minimum > *a.maximum)
            return fail(what + ": actuator '" + a.id + "' has its minimum above its maximum");
        if (auto u = parseUnit(a.unit.empty() ? "1" : a.unit); !u)
            return fail(what + ": actuator '" + a.id + "' has the unit '" + a.unit + "', which is not understood");
        if (!std::isfinite(a.responseTime) || a.responseTime < 0.0)
            return fail(what + ": actuator '" + a.id + "' needs a finite response time that is not negative");
    }
    {
        const ClockModel& c = n.control.clock;
        if (!std::isfinite(c.offset) || !std::isfinite(c.driftPpm) || !std::isfinite(c.jitterRms) || c.jitterRms < 0.0)
            return fail(what + ": the clock needs a finite offset and drift and a jitter that is not negative");
    }
    for (const auto& o : n.control.objectives)
        if (!s.objective(o))
            return fail(what + ": the unknown objective '" + o + "'");
    if (const auto& p = n.control.policy) {
        if (!kPolicyKinds.count(p->kind))
            return fail(what + ": '" + p->kind + "' is not a kind of local policy");
        for (const auto& m : p->measurements)
            if (std::none_of(n.control.sensors.begin(), n.control.sensors.end(), [&](const SensorDeclaration& x) { return x.id == m; }))
                return fail(what + ": the policy needs the measurement '" + m + "', which no sensor of the node provides");
        for (const auto& a : p->actuators)
            if (std::none_of(n.control.actuators.begin(), n.control.actuators.end(), [&](const ActuatorDeclaration& x) { return x.id == a; }))
                return fail(what + ": the policy drives '" + a + "', which is not an actuator of the node");
        if (!p->messages.empty() && !n.communicates())
            return fail(what + ": the policy needs messages but the node has no message port");
        if (p->updateRateHz < 0.0 || !std::isfinite(p->updateRateHz))
            return fail(what + ": the policy's update rate must be finite and not negative");
        if (!p->sends.empty() && !n.communicates())
            return fail(what + ": the policy sends messages but the node has no message port");
        if (!p->controlLaw.empty()) {
            const auto& laws = coordinationLaws();
            const auto law = std::find_if(laws.begin(), laws.end(), [&](const CoordinationLaw& l) { return l.id == p->controlLaw; });
            if (law == laws.end())
                return fail(what + ": '" + p->controlLaw + "' is not an executable control law");
            if (p->kind == "learned")
                return fail(what + ": a learned policy has no executable law: no training or validation data exists for one");
            if (law->kind != p->kind)
                return fail(what + ": the law '" + law->id + "' is a " + law->kind + " policy, not " + p->kind);
            if (p->updateRateHz <= 0.0)
                return fail(what + ": an executable policy needs an update rate");
        }
    }
    return Status::success();
}

Status validateCoupling(const PhysicalCoupling& c, const System& s)
{
    const std::string what = "coupling '" + c.identity.id + "'";
    const CouplingModel* model = couplingModel(c.model);
    if (!model)
        return fail(what + ": '" + c.model + "' is not a coupling model; a coupling is computed by a physical model, never by a free gain");
    if (model->mechanism != c.mechanism)
        return fail(what + ": the model '" + c.model + "' is a " + std::string(nameOf(model->mechanism)) + " model, not "
                    + std::string(nameOf(c.mechanism)));
    for (const auto* end : {&c.from, &c.to}) {
        const Node* n = s.node(end->node);
        if (!n)
            return fail(what + ": the unknown node '" + end->node + "'");
        const Interface* i = n->interface(end->interface);
        if (!i)
            return fail(what + ": node '" + end->node + "' has no interface '" + end->interface + "'");
        if (i->domain != model->domain)
            return fail(what + ": interface '" + end->node + "." + end->interface + "' is " + std::string(nameOf(i->domain))
                        + ", the model '" + c.model + "' joins " + std::string(nameOf(model->domain)) + " interfaces");
    }
    if (c.from.node == c.to.node && c.from.interface == c.to.interface)
        return fail(what + ": joins an interface to itself");
    for (const auto& spec : model->parameters) {
        const auto it = c.parameters.find(spec.name);
        if (it == c.parameters.end())
            return fail(what + ": the model '" + c.model + "' needs the parameter '" + spec.name + "' (" + spec.unit + ")");
        if (auto st = sameDimension(it->second, spec.unit, what + " " + spec.name); !st.ok())
            return st;
        if (it->second.value <= 0.0)
            return fail(what + ": '" + spec.name + "' must be positive");
    }
    for (const auto& [name, q] : c.parameters)
        if (std::none_of(model->parameters.begin(), model->parameters.end(), [&](const ParameterSpec& p) { return p.name == name; }))
            return fail(what + ": '" + name + "' is not a parameter of the model '" + c.model + "'");
    for (const auto& p : c.path)
        if (!finite(p))
            return fail(what + ": a path point is not finite");
    for (const auto& t : c.through)
        if (!s.node(t))
            return fail(what + ": the path passes through the unknown node '" + t + "'");
    for (const auto* band : {&c.bandMin, &c.bandMax})
        if (*band)
            if (auto st = sameDimension(**band, "Hz", what + " band"); !st.ok())
                return st;
    if (c.bandMin && c.bandMax && c.bandMin->si().value() > c.bandMax->si().value())
        return fail(what + ": the band's lower edge is above its upper edge");
    return Status::success();
}

// A physical coupling carries signals from `a` to `b`.
bool carries(const PhysicalCoupling& c, const std::string& a, const std::string& b)
{
    return (c.from.node == a && c.to.node == b) || (c.bidirectional && c.from.node == b && c.to.node == a);
}

bool transportMatches(Transport t, Mechanism m)
{
    switch (t) {
    case Transport::Acoustic:
        return m == Mechanism::AcousticPropagation || m == Mechanism::AcousticWaveguide;
    case Transport::Mechanical:
        return m == Mechanism::MechanicalConnection || m == Mechanism::ElasticTransmission || m == Mechanism::SharedStructure;
    case Transport::Hybrid:
        return true;
    case Transport::Digital:
        return false;
    }
    return false;
}

Status validateChannel(const InformationChannel& ch, const System& s)
{
    const std::string what = "channel '" + ch.identity.id + "'";
    if (ch.to.empty())
        return fail(what + ": has no destination");
    std::vector<std::string> ends{ch.from};
    ends.insert(ends.end(), ch.to.begin(), ch.to.end());
    for (const auto& id : ends) {
        const Node* n = s.node(id);
        if (!n)
            return fail(what + ": the unknown node '" + id + "'");
        if (!n->communicates())
            return fail(what + ": node '" + id + "' has no message port (an interface of domain information)");
    }
    if (std::find(ch.to.begin(), ch.to.end(), ch.from) != ch.to.end())
        return fail(what + ": sends to its own source");
    if (ch.carries.empty())
        return fail(what + ": carries no kind of message");
    if (ch.lossProbability < 0.0 || ch.lossProbability > 1.0 || !std::isfinite(ch.lossProbability))
        return fail(what + ": the loss probability is not within [0, 1]");
    if (ch.latency)
        if (auto st = sameDimension(*ch.latency, "s", what + " latency"); !st.ok())
            return st;
    if (ch.bandwidth)
        if (auto st = sameDimension(*ch.bandwidth, "Hz", what + " bandwidth"); !st.ok())
            return st;
    if (ch.energyPerBit)
        if (auto st = sameDimension(*ch.energyPerBit, "J", what + " energy per bit"); !st.ok())
            return st;
    if (const auto& w = ch.signalling) {
        if (ch.transport == Transport::Digital)
            return fail(what + ": a digital channel does not signal through a wave field");
        if (!(w->carrierHz > 0.0) || !(w->symbolRateHz > 0.0) || w->alphabet < 2 || !(w->sourceAmplitude > 0.0)
            || !std::isfinite(w->carrierHz + w->symbolRateHz + w->sourceAmplitude))
            return fail(what + ": the signalling needs a positive carrier, symbol rate and source amplitude and an alphabet of at least 2");
    }
    if (ch.transport == Transport::Digital) {
        if (!ch.couplings.empty())
            return fail(what + ": a digital channel is not a physical coupling and names none");
        return Status::success();
    }
    // A wave-mediated channel: its signal travels through physical couplings of its kind that
    // join its source to every destination.
    if (ch.couplings.empty())
        return fail(what + ": a " + std::string(nameOf(ch.transport)) + " channel must name the physical couplings its signal travels through");
    for (const auto& id : ch.couplings) {
        const PhysicalCoupling* c = s.coupling(id);
        if (!c)
            return fail(what + ": the unknown coupling '" + id + "'");
        if (!transportMatches(ch.transport, c->mechanism))
            return fail(what + ": a " + std::string(nameOf(ch.transport)) + " signal cannot travel through the "
                        + std::string(nameOf(c->mechanism)) + " coupling '" + id + "'");
    }
    for (const auto& dest : ch.to) {
        const bool reached = std::any_of(ch.couplings.begin(), ch.couplings.end(),
                                         [&](const std::string& id) { return carries(*s.coupling(id), ch.from, dest); });
        if (!reached)
            return fail(what + ": none of its couplings carries a signal from '" + ch.from + "' to '" + dest + "'");
    }
    return Status::success();
}

Status validateObjective(const Objective& o, const System& s)
{
    const std::string what = "objective '" + o.identity.id + "'";
    if (o.scope != "network" && !s.node(o.scope))
        return fail(what + ": its scope '" + o.scope + "' is neither the network nor a node");
    if (!kObjectiveKinds.count(o.kind))
        return fail(what + ": '" + o.kind + "' is not a kind of objective");
    if (!o.region.empty() && !s.region(o.region))
        return fail(what + ": the unknown region '" + o.region + "'");
    if (o.metrics.empty())
        return fail(what + ": an objective must be measurable: name at least one metric");
    for (const auto& m : o.metrics) {
        const auto& all = objectiveMetrics();
        if (std::none_of(all.begin(), all.end(), [&](const MetricSpec& x) { return x.id == m; }))
            return fail(what + ": '" + m + "' is not a metric");
    }
    if (o.sense != "maximize" && o.sense != "minimize" && o.sense != "target")
        return fail(what + ": the sense must be maximize, minimize or target");
    if (o.sense == "target" && !o.target)
        return fail(what + ": a target objective needs its target value");
    if (o.frequency)
        if (auto st = sameDimension(*o.frequency, "Hz", what + " frequency"); !st.ok())
            return st;
    return Status::success();
}

}  // namespace

Status System::validate() const
{
    if (identity.id.empty())
        return fail("a distributed system needs an id");
    std::set<std::string> ids;
    auto unique = [&](const std::string& id, const char* what) -> Status {
        if (id.empty() || !ids.insert(id).second)
            return fail(std::string(what) + " ids must be unique within the system and not empty ('" + id + "')");
        return Status::success();
    };
    for (const auto& n : nodes)
        if (auto st = unique(n.identity.id, "node"); !st.ok())
            return st;
    for (const auto& c : couplings)
        if (auto st = unique(c.identity.id, "coupling"); !st.ok())
            return st;
    for (const auto& c : channels)
        if (auto st = unique(c.identity.id, "channel"); !st.ok())
            return st;
    for (const auto& r : regions)
        if (auto st = unique(r.id, "region"); !st.ok())
            return st;
    for (const auto& o : objectives)
        if (auto st = unique(o.identity.id, "objective"); !st.ok())
            return st;
    for (const auto& [key, q] : environment.properties)
        if (auto u = parseUnit(q.unit.empty() ? "1" : q.unit); !u || !std::isfinite(q.value))
            return fail("the environment's '" + key + "' has an invalid value or unit");
    for (const auto& r : regions)
        if (!finite(r.min) || !finite(r.max) || (r.min.array() > r.max.array()).any())
            return fail("region '" + r.id + "': its minimum corner must not exceed its maximum");
    for (const auto& n : nodes)
        if (auto st = validateNode(n, *this); !st.ok())
            return st;
    for (const auto& c : couplings)
        if (auto st = validateCoupling(c, *this); !st.ok())
            return st;
    for (const auto& c : channels)
        if (auto st = validateChannel(c, *this); !st.ok())
            return st;
    for (const auto& o : objectives)
        if (auto st = validateObjective(o, *this); !st.ok())
            return st;
    if (coordination) {
        const Coordination& c = *coordination;
        const auto& archs = coordinationArchitectures();
        if (std::find(archs.begin(), archs.end(), c.architecture) == archs.end())
            return fail("coordination: '" + c.architecture + "' is not an architecture (centralized, hierarchical, decentralized, hybrid)");
        const bool needsCentral = c.architecture != "decentralized";
        if (needsCentral) {
            const Node* central = node(c.central);
            if (!central)
                return fail("coordination: the " + c.architecture + " architecture needs a central node that exists ('" + c.central + "')");
            if (!central->communicates())
                return fail("coordination: the central node '" + c.central + "' has no message port");
        }
        if (!c.target.empty() && !node(c.target))
            return fail("coordination: the unknown target node '" + c.target + "'");
        if (c.architecture == "hierarchical" && c.groups.empty())
            return fail("coordination: a hierarchical architecture needs groups, each led by its regional controller");
        std::set<std::string> grouped;
        for (const auto& g : c.groups) {
            if (g.empty())
                return fail("coordination: an empty group");
            for (const auto& id : g) {
                if (!node(id))
                    return fail("coordination: a group names the unknown node '" + id + "'");
                if (!grouped.insert(id).second)
                    return fail("coordination: node '" + id + "' is in two groups");
            }
            if (!node(g.front())->communicates())
                return fail("coordination: the regional controller '" + g.front() + "' has no message port");
        }
    }
    return Status::success();
}

Status Workspace::validate() const
{
    std::set<std::string> ids;
    for (const auto& s : systems) {
        if (!ids.insert(s.identity.id).second)
            return fail("two distributed systems have the id '" + s.identity.id + "'");
        if (auto st = s.validate(); !st.ok())
            return fail("system '" + s.identity.id + "': " + st.message());
    }
    return Status::success();
}

// --- relations ----------------------------------------------------------------------------

Relation relation(const System& system, std::string_view a, std::string_view b)
{
    const std::string x(a), y(b);
    const bool physical = std::any_of(system.couplings.begin(), system.couplings.end(),
                                      [&](const PhysicalCoupling& c) { return carries(c, x, y) || carries(c, y, x); });
    const bool information = std::any_of(system.channels.begin(), system.channels.end(), [&](const InformationChannel& c) {
        const auto reaches = [&](const std::string& from, const std::string& to) {
            return c.from == from && std::find(c.to.begin(), c.to.end(), to) != c.to.end();
        };
        return reaches(x, y) || reaches(y, x);
    });
    if (physical && information)
        return Relation::Both;
    if (physical)
        return Relation::PhysicalOnly;
    if (information)
        return Relation::InformationOnly;
    return Relation::Independent;
}

std::vector<std::string> physicalNeighbours(const System& system, std::string_view node)
{
    std::set<std::string> out;
    const std::string n(node);
    for (const auto& c : system.couplings) {
        if (c.from.node == n && c.to.node != n)
            out.insert(c.to.node);
        if (c.bidirectional && c.to.node == n && c.from.node != n)
            out.insert(c.from.node);
    }
    return {out.begin(), out.end()};
}

std::vector<std::string> informationSources(const System& system, std::string_view node)
{
    std::set<std::string> out;
    const std::string n(node);
    for (const auto& c : system.channels)
        if (std::find(c.to.begin(), c.to.end(), n) != c.to.end())
            out.insert(c.from);
    return {out.begin(), out.end()};
}

std::vector<std::string> unresolvedReferences(const System& system, const Project& project)
{
    std::vector<std::string> out;
    auto structures = programmable::structuresOf(project);
    auto fpcmWorkspace = fpcm::workspaceOf(project);
    auto matterWorkspace = matter::workspaceOf(project);
    for (const auto& n : system.nodes) {
        for (const auto& m : n.models) {
            const std::string where = "node '" + n.identity.id + "': " + m.kind + " '" + m.id + "'";
            bool found = false;
            if (m.kind == "scene-object") {
                found = project.scene.find(Id(m.id)) != nullptr;
            } else if (m.kind == "programmable-structure" || m.kind == "programmable-component") {
                if (structures)
                    for (const auto& st : structures.value())
                        found = found || (m.kind == "programmable-structure" ? st.id == m.id : st.component(m.id) != nullptr);
            } else if (m.kind == "fpcm-region") {
                found = fpcmWorkspace && fpcmWorkspace.value().region(m.id) != nullptr;
            } else if (m.kind == "fpcm-material") {
                found = fpcmWorkspace && fpcmWorkspace.value().material(m.id) != nullptr;
            } else if (m.kind == "matter-architecture") {
                found = matterWorkspace && matterWorkspace.value().find(m.id) != nullptr;
            } else {
                out.push_back(where + " cannot be checked: the project keeps no store of this kind");
                continue;
            }
            if (!found)
                out.push_back(where + " is not in the project");
        }
        for (const auto& i : n.interfaces)
            if (i.port && !i.port->material.empty() && !(fpcmWorkspace && fpcmWorkspace.value().material(i.port->material)))
                out.push_back("node '" + n.identity.id + "': interface '" + i.id + "': fpcm-material '" + i.port->material + "' is not in the project");
    }
    return out;
}

// --- json ---------------------------------------------------------------------------------

namespace {

json nodeToJson(const Node& n)
{
    json interfaces = json::array();
    for (const auto& i : n.interfaces) {
        json x{{"id", i.id}, {"name", i.name}, {"domain", nameOf(i.domain)}, {"kind", i.kind},
               {"position", vec(i.position)}, {"normal", vec(i.normal)}, {"area", optionalQuantity(i.area)}};
        if (i.port) {
            json parameters = json::object();
            for (const auto& [name, q] : i.port->parameters)
                parameters[name] = quantity(q);
            x["port"] = {{"model", i.port->model}, {"parameters", parameters}, {"material", i.port->material}, {"note", i.port->note}};
        }
        interfaces.push_back(x);
    }
    json models = json::array();
    for (const auto& m : n.models)
        models.push_back({{"kind", m.kind}, {"id", m.id}, {"revision", m.revision}, {"role", m.role}});
    json boundaries = json::array();
    for (const auto& b : n.boundaries)
        boundaries.push_back({{"interface", b.interface}, {"kind", b.kind}, {"value", optionalQuantity(b.value)}, {"note", b.note}});
    json state = json::array();
    for (const auto& v : n.state)
        state.push_back({{"quantity", v.quantity}, {"value", quantity(v.value)}, {"origin", nameOf(v.origin)},
                         {"time", v.time}, {"source", v.source}});
    json sensors = json::array();
    for (const auto& s : n.control.sensors) {
        json x{{"id", s.id}, {"quantity", s.quantity}, {"unit", s.unit}, {"interface", s.interface}, {"note", s.note}};
        if (const auto& c = s.characteristics) {
            json dropouts = json::array();
            for (const auto& [from, to] : c->dropouts)
                dropouts.push_back(json::array({from, to}));
            x["characteristics"] = {{"sampleRateHz", c->sampleRateHz}, {"bandwidthHz", c->bandwidthHz}, {"noiseRms", c->noiseRms},
                                    {"resolution", c->resolution}, {"bias", c->bias}, {"gainError", c->gainError},
                                    {"driftPerSecond", c->driftPerSecond}, {"latency", c->latency},
                                    {"rangeMin", optionalNumberJson(c->rangeMin)}, {"rangeMax", optionalNumberJson(c->rangeMax)},
                                    {"calibrationGain", c->calibrationGain}, {"calibrationOffset", c->calibrationOffset},
                                    {"dropouts", dropouts}, {"failsAt", optionalNumberJson(c->failsAt)}, {"failureMode", c->failureMode}};
        }
        sensors.push_back(x);
    }
    json actuators = json::array();
    for (const auto& a : n.control.actuators)
        actuators.push_back({{"id", a.id}, {"quantity", a.quantity}, {"unit", a.unit}, {"interface", a.interface},
                             {"minimum", optionalNumberJson(a.minimum)}, {"maximum", optionalNumberJson(a.maximum)},
                             {"idealized", a.idealized}, {"responseTime", a.responseTime}});
    json history = json::array();
    for (const auto& d : n.control.history)
        history.push_back({{"time", d.time}, {"action", d.action}, {"reason", d.reason}});
    json policy = nullptr;
    if (const auto& p = n.control.policy) {
        json messages = json::array();
        for (auto m : p->messages)
            messages.push_back(nameOf(m));
        json sends = json::array();
        for (auto m : p->sends)
            sends.push_back(nameOf(m));
        policy = {{"id", p->id}, {"kind", p->kind}, {"measurements", p->measurements}, {"actuators", p->actuators},
                  {"messages", messages}, {"updateRateHz", p->updateRateHz}, {"failureBehaviour", p->failureBehaviour},
                  {"status", p->status}, {"controlLaw", p->controlLaw}, {"objective", p->objective}, {"estimates", p->estimates},
                  {"sends", sends}, {"constraints", p->constraints}, {"calibration", p->calibration}, {"envelope", p->envelope}};
    }
    return {{"identity", idJson(n.identity)}, {"name", n.name}, {"kind", nameOf(n.kind)}, {"position", vec(n.position)},
            {"models", models}, {"interfaces", interfaces}, {"boundaries", boundaries}, {"fidelity", nameOf(n.fidelity)},
            {"solvers", n.solvers}, {"state", state},
            {"control", {{"sensors", sensors}, {"actuators", actuators}, {"objectives", n.control.objectives},
                         {"policy", policy}, {"mode", nameOf(n.control.mode)}, {"history", history},
                         {"clock", {{"offset", n.control.clock.offset}, {"driftPpm", n.control.clock.driftPpm},
                                    {"jitterRms", n.control.clock.jitterRms}}}}},
            {"provenance", provJson(n.provenance)}};
}

Result<Node> nodeFromJson(const json& j)
{
    using R = Result<Node>;
    if (!j.is_object())
        return R::failure("a node is an object");
    Node n;
    n.identity = identityFrom(j.value("identity", json::object()));
    const std::string what = "node '" + n.identity.id + "'";
    n.name = j.value("name", std::string());
    auto kind = enumFrom(j, "kind", NodeKind::AcousticStructure, kNodeKinds, what);
    if (!kind)
        return R::failure(kind.message());
    n.kind = kind.value();
    if (j.contains("position")) {
        auto p = vecFrom(j["position"], what + " position");
        if (!p)
            return R::failure(p.message());
        n.position = p.value();
    }
    const json models = j.value("models", json::array());
    for (const auto& m : models)
        n.models.push_back({m.value("kind", std::string()), m.value("id", std::string()), m.value("revision", 0),
                            m.value("role", std::string())});
    const json interfaces = j.value("interfaces", json::array());
    for (const auto& x : interfaces) {
        Interface i;
        i.id = x.value("id", std::string());
        i.name = x.value("name", std::string());
        auto d = enumFrom(x, "domain", Domain::Acoustic, kDomains, what + " interface " + i.id);
        if (!d)
            return R::failure(d.message());
        i.domain = d.value();
        i.kind = x.value("kind", std::string());
        if (x.contains("position")) {
            auto p = vecFrom(x["position"], what + " interface position");
            if (!p)
                return R::failure(p.message());
            i.position = p.value();
        }
        if (x.contains("normal")) {
            auto p = vecFrom(x["normal"], what + " interface normal");
            if (!p)
                return R::failure(p.message());
            i.normal = p.value();
        }
        auto area = optionalQuantityFrom(x, "area", what + " interface " + i.id);
        if (!area)
            return R::failure(area.message());
        i.area = area.value();
        if (x.contains("port") && x["port"].is_object()) {
            const json& port = x["port"];
            PortModel pm;
            pm.model = port.value("model", std::string());
            pm.material = port.value("material", std::string());
            pm.note = port.value("note", std::string());
            const json parameters = port.value("parameters", json::object());
            for (const auto& [name, value] : parameters.items()) {
                auto q = quantityFrom(value, what + " interface " + i.id + " " + name);
                if (!q)
                    return R::failure(q.message());
                pm.parameters[name] = q.value();
            }
            i.port = pm;
        }
        n.interfaces.push_back(i);
    }
    const json boundaries = j.value("boundaries", json::array());
    for (const auto& x : boundaries) {
        BoundaryCondition b;
        b.interface = x.value("interface", std::string());
        b.kind = x.value("kind", std::string());
        b.note = x.value("note", std::string());
        auto v = optionalQuantityFrom(x, "value", what + " boundary");
        if (!v)
            return R::failure(v.message());
        b.value = v.value();
        n.boundaries.push_back(b);
    }
    auto fidelity = enumFrom(j, "fidelity", Fidelity::Descriptive, kFidelities, what);
    if (!fidelity)
        return R::failure(fidelity.message());
    n.fidelity = fidelity.value();
    n.solvers = j.value("solvers", std::vector<std::string>{});
    const json state = j.value("state", json::array());
    for (const auto& x : state) {
        StateValue v;
        v.quantity = x.value("quantity", std::string());
        auto q = quantityFrom(x.value("value", json()), what + " state " + v.quantity);
        if (!q)
            return R::failure(q.message());
        v.value = q.value();
        auto origin = enumFrom(x, "origin", Origin::Simulated, kOrigins, what + " state " + v.quantity);
        if (!origin)
            return R::failure(origin.message());
        v.origin = origin.value();
        v.time = x.value("time", 0.0);
        v.source = x.value("source", std::string());
        n.state.push_back(v);
    }
    const json control = j.value("control", json::object());
    const json sensors = control.value("sensors", json::array());
    for (const auto& x : sensors) {
        SensorDeclaration sd;
        sd.id = x.value("id", std::string());
        sd.quantity = x.value("quantity", std::string());
        sd.unit = x.value("unit", std::string());
        sd.interface = x.value("interface", std::string());
        sd.note = x.value("note", std::string());
        if (x.contains("characteristics") && x["characteristics"].is_object()) {
            const json& c = x["characteristics"];
            SensorCharacteristics sc;
            sc.sampleRateHz = c.value("sampleRateHz", 0.0);
            sc.bandwidthHz = c.value("bandwidthHz", 0.0);
            sc.noiseRms = c.value("noiseRms", 0.0);
            sc.resolution = c.value("resolution", 0.0);
            sc.bias = c.value("bias", 0.0);
            sc.gainError = c.value("gainError", 0.0);
            sc.driftPerSecond = c.value("driftPerSecond", 0.0);
            sc.latency = c.value("latency", 0.0);
            sc.rangeMin = optionalNumber(c, "rangeMin");
            sc.rangeMax = optionalNumber(c, "rangeMax");
            sc.calibrationGain = c.value("calibrationGain", 1.0);
            sc.calibrationOffset = c.value("calibrationOffset", 0.0);
            const json dropouts = c.value("dropouts", json::array());
            for (const auto& d : dropouts)
                if (d.is_array() && d.size() == 2 && d[0].is_number() && d[1].is_number())
                    sc.dropouts.emplace_back(d[0].get<double>(), d[1].get<double>());
            sc.failsAt = optionalNumber(c, "failsAt");
            sc.failureMode = c.value("failureMode", std::string("dead"));
            sd.characteristics = sc;
        }
        n.control.sensors.push_back(sd);
    }
    const json actuators = control.value("actuators", json::array());
    for (const auto& x : actuators) {
        ActuatorDeclaration a;
        a.id = x.value("id", std::string());
        a.quantity = x.value("quantity", std::string());
        a.unit = x.value("unit", std::string());
        a.interface = x.value("interface", std::string());
        a.minimum = optionalNumber(x, "minimum");
        a.maximum = optionalNumber(x, "maximum");
        a.idealized = x.value("idealized", false);
        a.responseTime = x.value("responseTime", 0.0);
        n.control.actuators.push_back(a);
    }
    n.control.objectives = control.value("objectives", std::vector<std::string>{});
    if (control.contains("policy") && control["policy"].is_object()) {
        const json& p = control["policy"];
        PolicyDeclaration d;
        d.id = p.value("id", std::string());
        d.kind = p.value("kind", std::string());
        d.measurements = p.value("measurements", std::vector<std::string>{});
        d.actuators = p.value("actuators", std::vector<std::string>{});
        const json messages = p.value("messages", json::array());
        for (const auto& m : messages) {
            auto messageKind = parse(m.is_string() ? m.get<std::string>() : std::string(), kMessages);
            if (!messageKind)
                return R::failure(what + ": the policy names an unknown kind of message");
            d.messages.push_back(*messageKind);
        }
        d.updateRateHz = p.value("updateRateHz", 0.0);
        d.failureBehaviour = p.value("failureBehaviour", std::string());
        d.status = p.value("status", std::string("declared"));
        d.controlLaw = p.value("controlLaw", std::string());
        d.objective = p.value("objective", std::string());
        d.estimates = p.value("estimates", std::vector<std::string>{});
        const json sends = p.value("sends", json::array());
        for (const auto& m : sends) {
            auto messageKind = parse(m.is_string() ? m.get<std::string>() : std::string(), kMessages);
            if (!messageKind)
                return R::failure(what + ": the policy sends an unknown kind of message");
            d.sends.push_back(*messageKind);
        }
        d.constraints = p.value("constraints", std::vector<std::string>{});
        d.calibration = p.value("calibration", std::string());
        d.envelope = p.value("envelope", std::string());
        n.control.policy = d;
    }
    if (control.contains("clock") && control["clock"].is_object()) {
        const json& c = control["clock"];
        n.control.clock.offset = c.value("offset", 0.0);
        n.control.clock.driftPpm = c.value("driftPpm", 0.0);
        n.control.clock.jitterRms = c.value("jitterRms", 0.0);
    }
    auto mode = enumFrom(control, "mode", OperatingMode::Standby, kModes, what);
    if (!mode)
        return R::failure(mode.message());
    n.control.mode = mode.value();
    const json history = control.value("history", json::array());
    for (const auto& x : history)
        n.control.history.push_back({x.value("time", 0.0), x.value("action", std::string()), x.value("reason", std::string())});
    n.provenance = provenanceFrom(j.value("provenance", json::object()));
    return n;
}

json couplingToJson(const PhysicalCoupling& c)
{
    json parameters = json::object();
    for (const auto& [name, q] : c.parameters)
        parameters[name] = quantity(q);
    json path = json::array();
    for (const auto& p : c.path)
        path.push_back(vec(p));
    return {{"identity", idJson(c.identity)}, {"name", c.name}, {"mechanism", nameOf(c.mechanism)},
            {"from", {{"node", c.from.node}, {"interface", c.from.interface}}},
            {"to", {{"node", c.to.node}, {"interface", c.to.interface}}}, {"bidirectional", c.bidirectional},
            {"model", c.model}, {"parameters", parameters}, {"path", path}, {"through", c.through},
            {"bandMin", optionalQuantity(c.bandMin)}, {"bandMax", optionalQuantity(c.bandMax)},
            {"provenance", provJson(c.provenance)}, {"note", c.note}};
}

Result<PhysicalCoupling> couplingFromJson(const json& j)
{
    using R = Result<PhysicalCoupling>;
    if (!j.is_object())
        return R::failure("a coupling is an object");
    PhysicalCoupling c;
    c.identity = identityFrom(j.value("identity", json::object()));
    const std::string what = "coupling '" + c.identity.id + "'";
    c.name = j.value("name", std::string());
    auto mechanism = enumFrom(j, "mechanism", Mechanism::AcousticPropagation, kMechanisms, what);
    if (!mechanism)
        return R::failure(mechanism.message());
    c.mechanism = mechanism.value();
    const json from = j.value("from", json::object()), to = j.value("to", json::object());
    c.from = {from.value("node", std::string()), from.value("interface", std::string())};
    c.to = {to.value("node", std::string()), to.value("interface", std::string())};
    c.bidirectional = j.value("bidirectional", true);
    c.model = j.value("model", std::string());
    const json parameters = j.value("parameters", json::object());
    for (const auto& [name, value] : parameters.items()) {
        auto q = quantityFrom(value, what + " " + name);
        if (!q)
            return R::failure(q.message());
        c.parameters[name] = q.value();
    }
    const json path = j.value("path", json::array());
    for (const auto& p : path) {
        auto v = vecFrom(p, what + " path point");
        if (!v)
            return R::failure(v.message());
        c.path.push_back(v.value());
    }
    c.through = j.value("through", std::vector<std::string>{});
    auto bandMin = optionalQuantityFrom(j, "bandMin", what);
    auto bandMax = optionalQuantityFrom(j, "bandMax", what);
    if (!bandMin)
        return R::failure(bandMin.message());
    if (!bandMax)
        return R::failure(bandMax.message());
    c.bandMin = bandMin.value();
    c.bandMax = bandMax.value();
    c.provenance = provenanceFrom(j.value("provenance", json::object()));
    c.note = j.value("note", std::string());
    return c;
}

json channelToJson(const InformationChannel& c)
{
    json carriesJson = json::array();
    for (auto m : c.carries)
        carriesJson.push_back(nameOf(m));
    json out{{"identity", idJson(c.identity)}, {"name", c.name}, {"from", c.from}, {"to", c.to},
             {"carries", carriesJson}, {"transport", nameOf(c.transport)}, {"couplings", c.couplings},
             {"latency", optionalQuantity(c.latency)}, {"bandwidth", optionalQuantity(c.bandwidth)},
             {"lossProbability", c.lossProbability}, {"energyPerBit", optionalQuantity(c.energyPerBit)},
             {"provenance", provJson(c.provenance)}, {"note", c.note}};
    if (const auto& w = c.signalling)
        out["signalling"] = {{"carrierHz", w->carrierHz}, {"symbolRateHz", w->symbolRateHz}, {"alphabet", w->alphabet},
                             {"sourceAmplitude", w->sourceAmplitude}};
    return out;
}

Result<InformationChannel> channelFromJson(const json& j)
{
    using R = Result<InformationChannel>;
    if (!j.is_object())
        return R::failure("a channel is an object");
    InformationChannel c;
    c.identity = identityFrom(j.value("identity", json::object()));
    const std::string what = "channel '" + c.identity.id + "'";
    c.name = j.value("name", std::string());
    c.from = j.value("from", std::string());
    c.to = j.value("to", std::vector<std::string>{});
    const json carriesJson = j.value("carries", json::array());
    for (const auto& m : carriesJson) {
        auto kind = parse(m.is_string() ? m.get<std::string>() : std::string(), kMessages);
        if (!kind)
            return R::failure(what + ": carries an unknown kind of message");
        c.carries.push_back(*kind);
    }
    auto transport = enumFrom(j, "transport", Transport::Digital, kTransports, what);
    if (!transport)
        return R::failure(transport.message());
    c.transport = transport.value();
    c.couplings = j.value("couplings", std::vector<std::string>{});
    auto latency = optionalQuantityFrom(j, "latency", what);
    auto bandwidth = optionalQuantityFrom(j, "bandwidth", what);
    if (!latency)
        return R::failure(latency.message());
    if (!bandwidth)
        return R::failure(bandwidth.message());
    c.latency = latency.value();
    c.bandwidth = bandwidth.value();
    c.lossProbability = j.value("lossProbability", 0.0);
    auto energy = optionalQuantityFrom(j, "energyPerBit", what);
    if (!energy)
        return R::failure(energy.message());
    c.energyPerBit = energy.value();
    if (j.contains("signalling") && j["signalling"].is_object()) {
        const json& w = j["signalling"];
        c.signalling = WaveSignalling{w.value("carrierHz", 0.0), w.value("symbolRateHz", 0.0), w.value("alphabet", 2),
                                      w.value("sourceAmplitude", 0.0)};
    }
    c.provenance = provenanceFrom(j.value("provenance", json::object()));
    c.note = j.value("note", std::string());
    return c;
}

}  // namespace

json System::toJson() const
{
    json env = json::object();
    for (const auto& [key, q] : environment.properties)
        env[key] = quantity(q);
    json nodesJson = json::array(), couplingsJson = json::array(), channelsJson = json::array(),
         regionsJson = json::array(), objectivesJson = json::array();
    for (const auto& n : nodes)
        nodesJson.push_back(nodeToJson(n));
    for (const auto& c : couplings)
        couplingsJson.push_back(couplingToJson(c));
    for (const auto& c : channels)
        channelsJson.push_back(channelToJson(c));
    for (const auto& r : regions)
        regionsJson.push_back({{"id", r.id}, {"name", r.name}, {"min", vec(r.min)}, {"max", vec(r.max)}});
    for (const auto& o : objectives)
        objectivesJson.push_back({{"identity", idJson(o.identity)}, {"name", o.name}, {"scope", o.scope}, {"kind", o.kind},
                                  {"region", o.region}, {"metrics", o.metrics}, {"sense", o.sense},
                                  {"target", optionalQuantity(o.target)}, {"frequency", optionalQuantity(o.frequency)}});
    json out{{"identity", idJson(identity)}, {"name", name}, {"description", description},
             {"environment", {{"properties", env}, {"note", environment.note}}}, {"nodes", nodesJson},
             {"couplings", couplingsJson}, {"channels", channelsJson}, {"regions", regionsJson},
             {"objectives", objectivesJson}, {"provenance", provJson(provenance)}};
    if (coordination)
        out["coordination"] = {{"architecture", coordination->architecture}, {"central", coordination->central},
                               {"groups", coordination->groups}, {"target", coordination->target}, {"note", coordination->note}};
    return out;
}

Result<System> System::fromJson(const json& j)
{
    using R = Result<System>;
    if (!j.is_object())
        return R::failure("a distributed system is an object");
    System s;
    s.identity = identityFrom(j.value("identity", json::object()));
    s.name = j.value("name", std::string());
    s.description = j.value("description", std::string());
    const json env = j.value("environment", json::object());
    const json properties = env.value("properties", json::object());
    for (const auto& [name, value] : properties.items()) {
        auto q = quantityFrom(value, "environment " + name);
        if (!q)
            return R::failure(q.message());
        s.environment.properties[name] = q.value();
    }
    s.environment.note = env.value("note", std::string());
    const json nodesJson = j.value("nodes", json::array());
    for (const auto& x : nodesJson) {
        auto n = nodeFromJson(x);
        if (!n)
            return R::failure(n.message());
        s.nodes.push_back(n.take());
    }
    const json couplingsJson = j.value("couplings", json::array());
    for (const auto& x : couplingsJson) {
        auto c = couplingFromJson(x);
        if (!c)
            return R::failure(c.message());
        s.couplings.push_back(c.take());
    }
    const json channelsJson = j.value("channels", json::array());
    for (const auto& x : channelsJson) {
        auto c = channelFromJson(x);
        if (!c)
            return R::failure(c.message());
        s.channels.push_back(c.take());
    }
    const json regionsJson = j.value("regions", json::array());
    for (const auto& x : regionsJson) {
        Region r;
        r.id = x.value("id", std::string());
        r.name = x.value("name", std::string());
        auto mn = vecFrom(x.value("min", json()), "region " + r.id + " min");
        auto mx = vecFrom(x.value("max", json()), "region " + r.id + " max");
        if (!mn)
            return R::failure(mn.message());
        if (!mx)
            return R::failure(mx.message());
        r.min = mn.value();
        r.max = mx.value();
        s.regions.push_back(r);
    }
    const json objectivesJson = j.value("objectives", json::array());
    for (const auto& x : objectivesJson) {
        Objective o;
        o.identity = identityFrom(x.value("identity", json::object()));
        o.name = x.value("name", std::string());
        o.scope = x.value("scope", std::string("network"));
        o.kind = x.value("kind", std::string());
        o.region = x.value("region", std::string());
        o.metrics = x.value("metrics", std::vector<std::string>{});
        o.sense = x.value("sense", std::string("maximize"));
        auto target = optionalQuantityFrom(x, "target", "objective " + o.identity.id);
        auto frequency = optionalQuantityFrom(x, "frequency", "objective " + o.identity.id);
        if (!target)
            return R::failure(target.message());
        if (!frequency)
            return R::failure(frequency.message());
        o.target = target.value();
        o.frequency = frequency.value();
        s.objectives.push_back(o);
    }
    if (j.contains("coordination") && j["coordination"].is_object()) {
        const json& c = j["coordination"];
        Coordination co;
        co.architecture = c.value("architecture", std::string("decentralized"));
        co.central = c.value("central", std::string());
        co.groups = c.value("groups", std::vector<std::vector<std::string>>{});
        co.target = c.value("target", std::string());
        co.note = c.value("note", std::string());
        s.coordination = co;
    }
    s.provenance = provenanceFrom(j.value("provenance", json::object()));
    return s;
}

json Workspace::toJson() const
{
    json list = json::array();
    for (const auto& s : systems)
        list.push_back(s.toJson());
    return {{"format", kFormat}, {"version", kSchemaVersion}, {"systems", list}};
}

Result<Workspace> Workspace::fromJson(const json& j)
{
    using R = Result<Workspace>;
    if (!j.is_object())
        return R::failure("the distributed systems are an object");
    if (j.value("format", std::string(kFormat)) != kFormat)
        return R::failure("not a distributed physical systems document");
    if (j.value("version", kSchemaVersion) > kSchemaVersion)
        return R::failure("the distributed systems were written by a newer version (schema "
                          + std::to_string(j.value("version", 0)) + ")");
    Workspace w;
    const json list = j.value("systems", json::array());
    for (const auto& x : list) {
        auto s = System::fromJson(x);
        if (!s)
            return R::failure(s.message());
        w.systems.push_back(s.take());
    }
    return w;
}

Result<Workspace> workspaceOf(const Project& project)
{
    const auto it = project.extensions.find(kExtension);
    if (it == project.extensions.end())
        return Workspace{};
    return Workspace::fromJson(*it);
}

Status storeWorkspace(Project& project, const Workspace& workspace)
{
    if (auto st = workspace.validate(); !st.ok())
        return st;
    if (workspace.systems.empty()) {
        project.extensions.erase(kExtension);
        return Status::success();
    }
    project.extensions[kExtension] = workspace.toJson();
    return Status::success();
}

}  // namespace resonant::distributed
