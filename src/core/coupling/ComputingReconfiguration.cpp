// Field-programmable computational networks and programmable operations (Prompt 37, sections 5 and
// 10; REQ-CHAT-20261128-166, RES-PHC-082..086, ADR-000314): see the header.
#include "coupling/ComputingReconfiguration.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingMaterialState.h"
#include "coupling/ComputingOperations.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/ComputingTopology.h"
#include "coupling/FpcmMechanisms.h"
#include "fpcm/Mechanisms.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <functional>
#include <map>
#include <numbers>
#include <set>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr const char* kVersion = "1";

// The states every programmable element's cells can take that matter for the ranges: the shunt
// extremes and the ends of a declared capacitor bank.
struct NamedState {
    std::string id;  // short, open, bank-min, bank-max, resistive
    computing::MaterialShunt shunt;
};

// A number of a JSON object, written plainly or as a normalized quantity {"value", "unit"}.
double numberOf(const json& j, const char* name, double fallback = 0.0)
{
    if (!j.is_object() || !j.contains(name))
        return fallback;
    const json& v = j[name];
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    return v.is_number() ? v.get<double>() : fallback;
}

const computing::PhysicalComputingDevice* deviceOf(const computing::PhysicalComputingDesign& d, std::string_view id)
{
    for (const auto& x : d.devices)
        if (x.identity.id == id)
            return &x;
    return nullptr;
}

// The configurations of a device, in the design's order.
std::vector<const computing::Configuration*> configurationsOf(const computing::PhysicalComputingDesign& d, std::string_view device)
{
    std::vector<const computing::Configuration*> out;
    for (const auto& c : d.configurations)
        if (c.device == device)
            out.push_back(&c);
    return out;
}

// A configuration of `device` with every programmable element's region in one shunt state, on the
// base configuration's other settings (or the device's own values without one).
computing::Configuration stateConfiguration(const computing::PhysicalComputingDevice& dev, const computing::Configuration* base,
                                            const fpcm::Workspace& w, const std::string& id, const computing::MaterialShunt& shunt)
{
    computing::Configuration c;
    if (base)
        c = *base;
    c.identity = {};
    c.identity.id = id;
    c.device = dev.identity.id;
    c.name = "every programmable cell " + shunt.kind;
    c.materialStates.clear();
    std::set<std::string> regions;
    for (const auto& e : dev.programmableElements)
        regions.insert(e.region);
    for (const auto& r : regions) {
        computing::MaterialStateSetting s;
        s.region = r;
        s.shunt = shunt;
        const fpcm::ProgrammableRegion* region = w.region(r);
        const fpcm::FieldResponsiveMaterial* m = region ? w.material(region->material) : nullptr;
        s.materialRevision = m ? m->revision() : std::string();
        c.materialStates.push_back(s);
    }
    return c;
}

// The model of a configuration through its materials (a programmed device) or as it is.
struct Built {
    ComputingModel model;
    json material;    // the programmed configuration (empty for a fixed device)
    std::string key;  // the configuration's own content key (its material state included), not the resolved network's
};
Result<Built> buildThrough(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* w, const std::string& configuration,
                           double frequencyHz = 0.0)
{
    using R = Result<Built>;
    Built out;
    if (computing::hasMaterialConfiguration(design)) {
        if (!w)
            return R::failure("the design has a material configuration: it is computed with the project's field-programmable materials");
        auto resolved = resolveMaterialConfiguration(design, *w, frequencyHz);
        if (!resolved)
            return R::failure(resolved.message());
        if (resolved.value().unresolved.contains(configuration))
            return R::failure("the configuration " + configuration + " has no network without a frequency (" +
                              resolved.value().unresolved[configuration].get<std::string>() + ")");
        auto m = buildComputingModel(resolved.value().design, configuration);
        if (!m)
            return R::failure(m.message());
        out.model = m.take();
        out.key = out.model.configurationKey;
        if (resolved.value().materials.contains(configuration)) {
            out.material = resolved.value().materials[configuration];
            out.key = out.material.value("configurationKey", out.key);
        }
        return out;
    }
    auto m = buildComputingModel(design, configuration);
    if (!m)
        return R::failure(m.message());
    out.model = m.take();
    out.key = out.model.configurationKey;
    return out;
}

json modesJson(const std::vector<oscillators::NetworkMode>& modes)
{
    json out = json::array();
    for (const auto& m : modes)
        out.push_back({{"frequencyHz", m.frequencyHz},
                       {"undampedHz", m.undampedHz},
                       {"decayRate", m.decayRate},
                       {"dampingRatio", m.undampedHz > 0.0 ? m.decayRate / (2.0 * kPi * m.undampedHz) : 0.0},
                       {"quality", std::isfinite(m.quality) ? json(m.quality) : json()}});
    return out;
}

// A logarithmic grid from a to b.
std::vector<double> logGrid(double a, double b, int n)
{
    std::vector<double> f(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        f[static_cast<size_t>(i)] = a * std::pow(b / a, static_cast<double>(i) / (n - 1));
    return f;
}

// The frequency and magnitude of the largest |H(output, input)| near the model's modes: a grid
// search refined on a finer grid around the best point.
Result<ResponsePeak> largestResponseIn(const ComputingModel& m, size_t out, size_t in, double lo, double hi)
{
    using R = Result<ResponsePeak>;
    std::vector<double> f = logGrid(lo, hi, 601);
    for (int pass = 0; pass < 3; ++pass) {
        auto t = computingTransfer(m, f);
        if (!t)
            return R::failure(t.message());
        size_t best = 0;
        double mag = -1.0;
        for (size_t k = 0; k < f.size(); ++k) {
            const double a = std::abs(t.value().H[k](static_cast<long>(out), static_cast<long>(in)));
            if (a > mag) {
                mag = a;
                best = k;
            }
        }
        if (pass == 2)
            return ResponsePeak{f[best], mag};
        const double a = f[best > 0 ? best - 1 : 0], b = f[std::min(best + 1, f.size() - 1)];
        f = logGrid(a, b, 201);
    }
    return R::failure("unreachable");
}

// The range of the model's modes, for grids that span them.
std::pair<double, double> modeSpan(const ComputingModel& m)
{
    auto modes = computingModes(m);
    double lo = 0.0, hi = 0.0;
    if (modes)
        for (const auto& x : modes.value()) {
            lo = lo > 0.0 ? std::min(lo, x.undampedHz) : x.undampedHz;
            hi = std::max(hi, x.undampedHz);
        }
    if (!(lo > 0.0)) {
        lo = 10.0;
        hi = 10000.0;
    }
    return {lo, hi};
}

// Sum and extremes of a value over states, for a range entry.
json range(double from, double to, const std::string& unit, const std::string& fromState, const std::string& toState)
{
    return {{"from", from}, {"to", to}, {"unit", unit}, {"fromState", fromState}, {"toState", toState}, {"ratio", from != 0.0 ? json(to / from) : json()}};
}

// The stiffness matrix entries of a lumped model, for coupling coefficients.
double couplingCoefficient(const ComputingModel& m, const std::string& a, const std::string& b)
{
    const auto& names = m.network.names;
    const auto ia = std::find(names.begin(), names.end(), a), ib = std::find(names.begin(), names.end(), b);
    if (ia == names.end() || ib == names.end())
        return std::numeric_limits<double>::quiet_NaN();
    const Eigen::MatrixXd K = m.network.K();
    const long i = static_cast<long>(ia - names.begin()), j = static_cast<long>(ib - names.begin());
    return -K(i, j) / std::sqrt(K(i, i) * K(j, j));
}

// Interface mechanisms of the catalogue whose stated changes match a predicate (named in a reason).
std::string interfacesThat(const std::function<bool(const fpcm::PropertyChange&)>& matches)
{
    std::string out;
    for (const auto& m : fpcm::mechanisms())
        if (m.status != "implemented")
            for (const auto& c : m.changes)
                if (matches(c)) {
                    out += (out.empty() ? "" : ", ") + m.id;
                    break;
                }
    return out.empty() ? "none in the catalogue" : out;
}

json change(const char* id, const char* title, const char* supported, const std::string& how, json rangeValue, const std::string& reason)
{
    return {{"id", id}, {"title", title}, {"supported", supported}, {"how", how}, {"range", rangeValue}, {"reason", reason}};
}

computing::ComputationRecord reducedOrder(const std::string& producedBy, const std::string& key = {})
{
    computing::ComputationRecord rec;
    rec.computation = computing::ComputationClass::ReducedOrder;
    rec.label = computing::DataLabel::Simulated;
    rec.producedBy = producedBy;
    rec.producedByVersion = kVersion;
    rec.configurationKey = key;
    rec.assumptions = {"the programmed elements' cells at material points, the strips quasi-static (RES-PHC-060)", "the lumped network of the device's backend"};
    rec.omittedEffects = {"the strips' longitudinal dynamics above half their first resonance (refused)", "end fixtures and bonding layers",
                          "the shunt circuit's own dynamics (an ideal switch)"};
    return rec;
}

}  // namespace

// --- what the materials can change (RES-PHC-082) ----------------------------------------------------

Result<json> programmableChanges(const computing::PhysicalComputingDesign& source, const fpcm::Workspace& w, std::string_view deviceId, double frequencyHz)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& design = normalized.value();
    const computing::PhysicalComputingDevice* dev = deviceOf(design, deviceId);
    if (!dev)
        return R::failure("the design has no device '" + std::string(deviceId) + "'");
    json out = {{"format", "resonant.computing-programmability"}, {"device", dev->identity.id}, {"backend", dev->backend}};
    const std::string anisotropic = interfacesThat([](const fpcm::PropertyChange& c) { return c.relation.find("anisotrop") != std::string::npos; });
    const std::string couplingChangers = interfacesThat([](const fpcm::PropertyChange& c) { return c.property == "piezoelectric.coupling"; });
    if (dev->programmableElements.empty()) {
        json changes = json::array();
        for (const auto& [id, title] : std::vector<std::pair<const char*, const char*>>{
                 {"local-stiffness", "Local stiffness"}, {"electromechanical-effective-stiffness", "Effective stiffness through electromechanical coupling"},
                 {"material-anisotropy", "Material anisotropy"}, {"orientation-response", "Orientation-dependent response"},
                 {"local-damping", "Local damping"}, {"electromechanical-coupling", "Electromechanical coupling"},
                 {"resonant-frequencies", "Resonant frequencies"}, {"wave-impedance", "Local wave impedance"},
                 {"coupling-paths", "Physical coupling paths"}, {"boundary-conditions", "Boundary conditions"}})
            changes.push_back(change(id, title, "no", "", json(), "the device has no programmable element: its parameters are its network's"));
        out["programmable"] = false;
        out["changes"] = changes;
        return out;
    }
    out["programmable"] = true;
    const auto configs = configurationsOf(design, dev->identity.id);
    const computing::Configuration* base = configs.empty() ? nullptr : configs.front();
    // The states: short and open always; the ends of a declared capacitor bank.
    std::vector<NamedState> states = {{"short", {"short", 0.0, 0.0}}, {"open", {"open", 0.0, 0.0}}};
    json bank;
    for (const auto& e : dev->encodings)
        if (e.kind == "material-state" && e.limits.value("control", std::string()) == "shunt-capacitance") {
            const double lo = numberOf(e.limits, "minimum"), hi = numberOf(e.limits, "maximum");
            bank = {{"minimum", lo}, {"maximum", hi}, {"resolution", numberOf(e.limits, "resolution")}, {"unit", "F"}, {"elements", e.channels}};
            if (lo > 0.0)
                states.push_back({"bank-min", {"capacitance", lo, 0.0}});
            if (hi > 0.0)
                states.push_back({"bank-max", {"capacitance", hi, 0.0}});
            break;
        }
    // Program every state, and resolve its network.
    computing::PhysicalComputingDesign work = design;
    for (const auto& s : states)
        work.configurations.push_back(stateConfiguration(*dev, base, w, "__state-" + s.id, s.shunt));
    std::map<std::string, ProgrammedConfiguration> programmed;
    std::map<std::string, ComputingModel> models;
    for (const auto& s : states) {
        auto p = programConfiguration(work, w, "__state-" + s.id);
        if (!p)
            return R::failure("the state " + s.id + " cannot be programmed: " + p.message());
        programmed[s.id] = p.take();
        auto b = buildThrough(work, &w, "__state-" + s.id);
        if (!b)
            return R::failure("the state " + s.id + " has no network: " + b.message());
        models[s.id] = b.value().model;
    }
    // The frequency of the damping: the lowest mode with the cells short-circuited.
    auto shortModes = computingModes(models["short"]);
    if (!(frequencyHz > 0.0))
        frequencyHz = shortModes && !shortModes.value().empty() ? shortModes.value().front().undampedHz : 0.0;
    // Per element: the stiffness range, the effective coupling, the wave impedance, the damping.
    json elements = json::array();
    bool toGround = false, betweenNodes = false;
    json couplingRows = json::array(), boundaryRows = json::array();
    for (size_t k = 0; k < dev->programmableElements.size(); ++k) {
        const computing::ProgrammableElement& e = dev->programmableElements[k];
        const fpcm::ProgrammableRegion* region = w.region(e.region);
        const fpcm::FieldResponsiveMaterial* m = region ? w.material(region->material) : nullptr;
        if (!m)
            return R::failure("the element " + e.id + "'s region or material is not defined");
        auto constants = fpcmPiezoConstants(*m);
        if (!constants)
            return R::failure(e.id + ": " + constants.message());
        const ProgrammedElement& es = programmed["short"].elements.at(k);
        const ProgrammedElement& eo = programmed["open"].elements.at(k);
        // Per cell: the modulus in each state, the electrode area, the free capacitance.
        const json& cellShort = es.chain.at(0)["strip"];
        const json& cellOpen = eo.chain.at(0)["strip"];
        const double L = cellShort["length"], wdt = cellShort["width"], t = cellShort["thickness"];
        const double Ys = cellShort["modulus"][0], Yo = cellOpen["modulus"][0];
        const double rho = cellShort["mass"].get<double>() / (L * wdt * t);
        const double area = L * wdt, CT = constants.value().eps33T * area / t;
        // The effective coupling of the shunted element: 1 - Y^E / Y_eff, from the programmed moduli.
        json coupling = {{"open", 1.0 - Ys / Yo}, {"short", 0.0}, {"closedForm", "k31^2 C^T / (C^T + C_s)"}, {"k31Squared", constants.value().k31Squared},
                         {"freeCapacitance", CT}};
        if (programmed.count("bank-min"))
            coupling["bankMin"] = 1.0 - Ys / programmed["bank-min"].elements.at(k).chain.at(0)["strip"]["modulus"][0].get<double>();
        if (programmed.count("bank-max"))
            coupling["bankMax"] = 1.0 - Ys / programmed["bank-max"].elements.at(k).chain.at(0)["strip"]["modulus"][0].get<double>();
        // The resistive shunt that maximizes the loss at the frequency: omega R C^T = 1 / sqrt(1 - k31^2).
        json damping;
        if (frequencyHz > 0.0) {
            const double resistance = 1.0 / (std::sqrt(1.0 - constants.value().k31Squared) * 2.0 * kPi * frequencyHz * CT);
            computing::PhysicalComputingDesign lossy = design;
            lossy.configurations.push_back(stateConfiguration(*dev, base, w, "__state-resistive", {"resistance", 0.0, resistance}));
            auto p = programConfiguration(lossy, w, "__state-resistive", frequencyHz);
            if (!p)
                return R::failure("the resistive state cannot be programmed: " + p.message());
            const ProgrammedElement& er = p.value().elements.at(k);
            const json Y = er.chain.at(0)["strip"]["modulus"];
            damping = {{"frequencyHz", frequencyHz},
                       {"resistance", resistance},
                       {"cellLossFactor", Y[1].get<double>() / Y[0].get<double>()},
                       {"elementLossFactor", er.value.real() != 0.0 ? er.value.imag() / er.value.real() : 0.0},
                       {"closedFormMaximum", constants.value().k31Squared / (2.0 * std::sqrt(1.0 - constants.value().k31Squared))},
                       {"note", "frequency dependent: computed through the transfer relationship at each frequency, not by an operation (RES-PHC-063)"}};
        }
        // The strips' wave impedance A sqrt(rho Y_eff) (longitudinal waves along a strip).
        const double Zs = wdt * t * std::sqrt(rho * Ys), Zo = wdt * t * std::sqrt(rho * Yo);
        // Where the element sits: a coupling between two nodes, a support to the ground, a node's own spring.
        std::string place = "node";
        std::string a, b;
        for (const auto& c : dev->network.couplings)
            if (c.id == e.target) {
                place = c.to.empty() ? "support" : "path";
                a = c.from;
                b = c.to;
            }
        json row = {{"id", e.id},
                    {"target", e.target},
                    {"parameter", e.parameter},
                    {"region", e.region},
                    {"material", m->id},
                    {"mechanism", m->mechanism},
                    {"cells", es.cells.size()},
                    {"place", place},
                    {"stiffness", range(es.value.real(), eo.value.real(), "N/m", "short", "open")},
                    {"effectiveCoupling", coupling},
                    {"waveImpedance", range(Zs, Zo, "N s/m", "short", "open")},
                    {"density", rho},
                    {"longitudinalResonanceHz", std::min(es.longitudinalResonanceHz, eo.longitudinalResonanceHz)}};
        if (programmed.count("bank-max")) {
            // A bank from 0 F starts at the open circuit.
            const std::string low = programmed.count("bank-min") ? "bank-min" : "open";
            row["stiffnessOnTheBank"] = range(programmed[low].elements.at(k).value.real(), programmed["bank-max"].elements.at(k).value.real(), "N/m", low,
                                              "bank-max");
        }
        if (!damping.is_null())
            row["damping"] = damping;
        elements.push_back(row);
        if (place == "path" && dev->backend == "mechanical.lumped-network") {
            betweenNodes = true;
            couplingRows.push_back({{"element", e.id}, {"between", {a, b}},
                                    {"couplingCoefficient", range(couplingCoefficient(models["short"], a, b), couplingCoefficient(models["open"], a, b), "1", "short", "open")}});
        } else if (place == "path") {
            betweenNodes = true;
            couplingRows.push_back({{"element", e.id}, {"between", {a, b}}, {"stiffness", range(es.value.real(), eo.value.real(), "N/m", "short", "open")}});
        } else {
            toGround = true;
            boundaryRows.push_back({{"element", e.id}, {"support", place == "support" ? "a spring to the ground" : "the node's own spring to the ground"},
                                    {"node", place == "support" ? a : e.target}, {"stiffness", range(es.value.real(), eo.value.real(), "N/m", "short", "open")}});
        }
    }
    // The network's modes in every state.
    json modes = json::object();
    for (const auto& s : states) {
        auto md = computingModes(models[s.id]);
        modes[s.id] = md ? modesJson(md.value()) : json::array();
    }
    json shifts = json::array();
    for (size_t i = 0; i < modes["short"].size() && i < modes["open"].size(); ++i)
        shifts.push_back(range(modes["short"][i]["undampedHz"].get<double>(), modes["open"][i]["undampedHz"].get<double>(), "Hz", "short", "open"));
    // The ten changes of section 5.
    const fpcm::Mechanism* mech = fpcm::findMechanism(elements[0]["mechanism"].get<std::string>());
    const std::string mechName = mech ? mech->id : std::string("?");
    json changes = json::array();
    changes.push_back(change("local-stiffness", "Local stiffness", "yes",
                             "the cells' shunt sets their effective modulus Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)) through " + mechName +
                                 "; each element's parameter follows (RES-PHC-060)",
                             elements, ""));
    changes.push_back(change("electromechanical-effective-stiffness", "Effective stiffness through electromechanical coupling", "yes",
                             "the same shunt law: the electrical boundary of the electrodes changes the stiffness the network sees; c^E is unchanged "
                             "(an effective change, not an intrinsic one)",
                             json(), ""));
    changes.push_back(change("material-anisotropy", "Material anisotropy", "no", "", json(),
                             "the implemented mechanisms are transversely isotropic in plane (d31 = d32) and leave c^E unchanged; a mechanism that changes "
                             "anisotropy is a catalogue interface (" + anisotropic + "), never approximated"));
    changes.push_back(change("orientation-response", "Orientation-dependent response", "no", "", json(),
                             "the strips' axis (x or y) is the device's geometry: a change of it is a new device revision, not a material state; no "
                             "implemented mechanism rotates a response"));
    changes.push_back(change("local-damping", "Local damping", std::any_of(elements.begin(), elements.end(), [](const json& x) { return x.contains("damping"); }) ? "partly" : "no",
                             "a resistive shunt dissipates: the loss factor k31^2 x / (1 + (1 - k31^2) x^2), x = omega R C^T, at most at the resistance given",
                             json(), "frequency dependent: it is resolved at each frequency for a transfer relationship, refused by operations and transients"));
    changes.push_back(change("electromechanical-coupling", "Electromechanical coupling", "partly",
                             "the effective coupling of the shunted element, k31^2 C^T / (C^T + C_s): k31^2 open, 0 short (per element above)", json(),
                             "the material's own k31 (its poling) is not a state of the implemented mechanisms; changing it is a catalogue interface (" +
                                 couplingChangers + ")"));
    changes.push_back(change("resonant-frequencies", "Resonant frequencies", "yes",
                             "the modes of the network resolved with every cell short-circuited and open (and at the bank's ends)",
                             {{"modes", modes}, {"shifts", shifts}}, ""));
    changes.push_back(change("wave-impedance", "Local wave impedance", "partly",
                             "the strips' characteristic impedance A sqrt(rho Y_eff) follows the modulus (per element above)", json(),
                             "the strips are quasi-static in the lumped network: the impedance enters the network only through their stiffness; no wave "
                             "propagates through a programmed material in a computing backend"));
    changes.push_back(change("coupling-paths", "Physical coupling paths", betweenNodes ? "partly" : "no",
                             betweenNodes ? "a programmed coupling between two nodes changes that path's strength within its range" : "", couplingRows,
                             betweenNodes ? "a path is never switched off by a material state: a coupling left out is a structural change (a configuration's "
                                            "disabled coupling, a programmable structure's connection)"
                                          : "no programmable element sits on a coupling between two nodes"));
    changes.push_back(change("boundary-conditions", "Boundary conditions", toGround ? "partly" : "no",
                             toGround ? "a programmed spring to the ground is an elastic support whose stiffness the material state sets" : "", boundaryRows,
                             toGround ? "an elastic support within its range; a clamped or free end is not a material state"
                                      : "no programmable element sits on a support to the ground"));
    out["states"] = json::array();
    for (const auto& s : states)
        out["states"].push_back({{"id", s.id}, {"shunt", s.shunt.kind}, {"capacitance", s.shunt.capacitance}, {"configurationKey", programmed[s.id].configurationKey}});
    out["bank"] = bank;
    out["base"] = base ? base->identity.id : std::string();
    out["elements"] = elements;
    out["changes"] = changes;
    out["record"] = computing::toJson(reducedOrder("coupling/ComputingReconfiguration (programmed temporary configurations through coupling/ComputingProgrammable)"));
    out["note"] = "every figure is the material stage and the element parameter of a configuration programmed with a state the materials can take; "
                  "nothing is assigned";
    return out;
}


Result<ResponsePeak> largestResponse(const ComputingModel& m, size_t output, size_t input)
{
    if (output >= m.outputs.size() || input >= m.inputs.size())
        return Result<ResponsePeak>::failure("no such input or output in use");
    const auto [lo, hi] = modeSpan(m);
    return largestResponseIn(m, output, input, lo / 4.0, hi * 4.0);
}

// --- the network-response stage (RES-PHC-083) -----------------------------------------------------

Result<json> networkResponseStage(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* w, std::string_view configuration,
                                  double frequencyHz)
{
    using R = Result<json>;
    auto b = buildThrough(design, w, std::string(configuration), frequencyHz);
    if (!b)
        return R::failure(b.message());
    const ComputingModel& m = b.value().model;
    json out = {{"stage", "network response"},
                {"configuration", m.configuration},
                {"configurationKey", b.value().key},
                {"resolvedNetworkKey", m.configurationKey},
                {"backend", m.backend}};
    if (m.backend != "mechanical.lumped-network" && m.backend != "acoustic.helmholtz-network") {
        out["calculated"] = false;
        out["reason"] = "the network response of a field backend is computed by the transfer and field requests, not as modes";
        return out;
    }
    auto modes = computingModes(m);
    if (!modes)
        return R::failure(modes.message());
    out["modes"] = modesJson(modes.value());
    const auto [lo, hi] = modeSpan(m);
    json peaks = json::array();
    for (size_t i = 0; i < m.inputs.size(); ++i)
        for (size_t o = 0; o < m.outputs.size(); ++o) {
            auto p = largestResponseIn(m, o, i, lo / 4.0, hi * 4.0);
            if (!p)
                return R::failure(p.message());
            peaks.push_back({{"input", m.inputs[i]},
                             {"output", m.outputs[o]},
                             {"frequencyHz", p.value().frequencyHz},
                             {"magnitude", p.value().magnitude},
                             {"unit", m.outputUnits[o] + " per " + m.inputUnits[i]}});
        }
    out["largestResponses"] = peaks;
    out["frequencyHz"] = frequencyHz;
    out["calculated"] = true;
    out["how"] = "the backend's model of the network the configuration's material state resolves: its natural modes (complex eigenvalues) and "
                 "its transfer searched for the largest response between a quarter of the lowest and four times the highest mode";
    out["record"] = computing::toJson(m.record);
    return out;
}

// --- what a response does (RES-PHC-084) ------------------------------------------------------------

json classifyResponse(const std::vector<double>& f, const std::vector<std::complex<double>>& H)
{
    const size_t n = std::min(f.size(), H.size());
    if (n < 8)
        return {{"class", "undetermined"}, {"reason", "too few points"}};
    std::vector<double> db(n);
    for (size_t k = 0; k < n; ++k)
        db[k] = 20.0 * std::log10(std::max(std::abs(H[k]), 1e-300));
    // The asymptotic slopes over the first and the last half decade of the grid (dB per decade).
    auto slopeOver = [&](size_t a, bool fromStart) {
        size_t b = a;
        if (fromStart) {
            while (b + 1 < n && f[b] < f[a] * std::sqrt(10.0))
                ++b;
        } else {
            while (b > 0 && f[b] > f[a] / std::sqrt(10.0))
                --b;
        }
        return (db[std::max(a, b)] - db[std::min(a, b)]) / std::log10(f[std::max(a, b)] / f[std::min(a, b)]);
    };
    const double low = slopeOver(0, true), high = slopeOver(n - 1, false);
    auto kind = [](double s) { return s >= 10.0 ? 1 : (s <= -10.0 ? -1 : (std::abs(s) < 6.0 ? 0 : 2)); };
    const int kl = kind(low), kh = kind(high);
    const size_t best = static_cast<size_t>(std::max_element(db.begin(), db.end()) - db.begin());
    const size_t worst = static_cast<size_t>(std::min_element(db.begin(), db.end()) - db.begin());
    std::string cls = "undetermined", reason;
    if (kl == 0 && kh == -1)
        cls = "low-pass";
    else if (kl == 1 && kh == -1)
        cls = "band-pass";
    else if (kl == 1 && kh == 0)
        cls = "high-pass";
    else if (kl == 0 && kh == 0)
        cls = db[worst] < std::min(db.front(), db.back()) - 10.0 ? "band-stop" : "flat";
    else
        reason = "the grid does not reach both asymptotes (slopes " + std::to_string(low) + " and " + std::to_string(high) + " dB per decade)";
    // The -3 dB band around the largest response (interpolated in log frequency; null at a grid end).
    auto crossing = [&](size_t from, int dir, double level) -> json {
        for (size_t k = from; dir < 0 ? k > 0 : k + 1 < n; k = dir < 0 ? k - 1 : k + 1) {
            const size_t j = dir < 0 ? k - 1 : k + 1;
            if (db[j] < level) {
                const double x = (db[k] - level) / (db[k] - db[j]);
                return std::exp(std::log(f[k]) + x * (std::log(f[j]) - std::log(f[k])));
            }
        }
        return json();
    };
    json peaks = json::array();
    for (size_t k = 1; k + 1 < n; ++k)
        if (db[k] > db[k - 1] && db[k] >= db[k + 1])
            peaks.push_back({{"frequencyHz", f[k]}, {"magnitudeDb", db[k]}});
    json out = {{"class", cls},
                {"lowSlopeDbPerDecade", low},
                {"highSlopeDbPerDecade", high},
                {"largest", {{"frequencyHz", f[best]}, {"magnitude", std::abs(H[best])}, {"magnitudeDb", db[best]}}},
                {"band", {{"lowerHz", crossing(best, -1, db[best] - 3.0103)}, {"upperHz", crossing(best, 1, db[best] - 3.0103)}}},
                {"peaks", peaks},
                {"how", "the asymptotic slopes over the first and last half decade of the grid: flat (|s| < 6 dB per decade), rising (>= 10) or "
                        "falling (<= -10); low-pass: flat then falling; band-pass: rising then falling; high-pass: rising then flat; band-stop: flat "
                        "at both ends with a dip of more than 10 dB"}};
    if (cls == "low-pass")
        out["cutoffHz"] = crossing(0, 1, db.front() - 3.0103);
    if (cls == "high-pass")
        out["cutoffHz"] = crossing(n - 1, -1, db.back() - 3.0103);
    if (!reason.empty())
        out["reason"] = reason;
    return out;
}

// --- operation profiles and feasibility (RES-PHC-084, -085) ---------------------------------------

namespace {

double quantityOf(const json& params, const char* name, double fallback = 0.0)
{
    if (!params.contains(name))
        return fallback;
    const json& v = params[name];
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    return v.is_number() ? v.get<double>() : fallback;
}

std::string referenceOf(const std::string& kind)
{
    static const std::map<std::string, std::string> r = {
        {"frequency-selective-filter", "the second-order band-pass of the requested centre and bandwidth, and the digital band-pass of the same test signal"},
        {"band-separation", "each band's energy and the band-pass of each band"},
        {"weighted-combination", "sum w_i v_i with the requested weights"},
        {"interference-combination", "the coherent sum of the inputs at the frequency"},
        {"cancellation", "zero residual at the output"},
        {"linear-transform", "the realized matrix applied numerically (the network's own response is the reference)"},
        {"delay", "the stated delay"},
        {"phase-shift", "the stated phase"},
        {"convolution", "the digital convolution of the input with the network's own impulse response"},
        {"correlation", "the digital correlation of the measured outputs (a hybrid computation)"},
        {"feature-extraction", "the model's eigenvalues and the response's samples"},
        {"threshold", "the digital threshold"},
        {"hysteretic-memory", "the digital memory (the last state set)"}};
    const auto it = r.find(kind);
    return it == r.end() ? "none stated for this kind" : it->second;
}

std::string mechanismOf(const std::string& backend)
{
    static const std::map<std::string, std::string> r = {
        {"mechanical.lumped-network", "masses, springs and dampers driven by forces (oscillators::Network): resonance, coupling and superposition"},
        {"acoustic.helmholtz-network", "Helmholtz resonators and cavities joined by necks and pistons, driven by mouth pressures: acoustic resonance and coupling"},
        {"acoustic.free-field", "point sources superposed in the medium: interference of coherent waves"},
        {"acoustic.fdtd", "the same sources on a full-wave FDTD grid"},
        {"mechanical.nonlinear-network", "masses on polynomial springs: stable states, thresholds and hysteresis"}};
    const auto it = r.find(backend);
    return it == r.end() ? backend : it->second;
}

}  // namespace

Result<json> operationProfile(const computing::PhysicalComputingDesign& source, const fpcm::Workspace* w, std::string_view operationId,
                              std::string_view deviceId, JobContext* context)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& design = normalized.value();
    const computing::ComputationalOperation* op = design.operation(operationId);
    if (!op)
        return R::failure("the task has no operation '" + std::string(operationId) + "'");
    const computing::PhysicalComputingDevice* dev = deviceOf(design, deviceId);
    if (!dev)
        return R::failure("the design has no device '" + std::string(deviceId) + "'");
    const bool programmedDevice = !dev->programmableElements.empty();
    if (programmedDevice && !w)
        return R::failure("the device is programmed: its profile is computed with the project's field-programmable materials");
    const computing::KindSpec* kind = computing::findKind(computing::CatalogSection::Operation, op->kind);
    json out = {{"format", "resonant.computing-operation-profile"}, {"operation", op->id}, {"device", dev->identity.id}};
    // 1 The abstract task.
    out["task"] = {{"kind", op->kind},
                   {"description", kind ? kind->description : std::string()},
                   {"inputs", op->inputs},
                   {"outputs", op->outputs},
                   {"parameters", op->parameters},
                   {"precision", {{"metric", op->precision.metric}, {"tolerance", op->precision.tolerance}}},
                   {"references", op->references}};
    // 2, 3 The physical mechanism and the material family.
    json elements = json::array(), families = json::array(), controls = json::array();
    std::set<std::string> familySet;
    double quasiStaticLimit = 0.0;
    for (const auto& e : dev->programmableElements) {
        const fpcm::ProgrammableRegion* region = w ? w->region(e.region) : nullptr;
        const fpcm::FieldResponsiveMaterial* m = region && w ? w->material(region->material) : nullptr;
        const fpcm::Mechanism* mech = m ? fpcm::findMechanism(m->mechanism) : nullptr;
        elements.push_back({{"element", e.id}, {"target", e.target}, {"parameter", e.parameter}, {"region", e.region},
                            {"material", m ? m->id : std::string()}, {"mechanism", m ? m->mechanism : std::string()}});
        if (m && familySet.insert(m->mechanism).second)
            families.push_back({{"family", mech ? mech->family : std::string()},
                                {"mechanism", m->mechanism},
                                {"material", m->material.reference},
                                {"source", m->material.source}});
        json control = {{"element", e.id}, {"region", e.region}, {"cells", e.cells.empty() && region ? region->cellCount() : static_cast<int>(e.cells.size())}};
        if (m && m->mechanism == "piezoelectric.shunt-stiffness")
            control["variables"] = {"the shunt across each cell's electrodes: open, short or a capacitance (a resistive shunt only through the transfer "
                                    "relationship: it is frequency dependent)"};
        for (const auto& enc : dev->encodings)
            if (enc.kind == "material-state" && std::find(enc.channels.begin(), enc.channels.end(), e.id) != enc.channels.end())
                control["bank"] = enc.limits;
        controls.push_back(control);
    }
    out["mechanism"] = {{"backend", dev->backend}, {"model", mechanismOf(dev->backend)}, {"programmableElements", elements},
                        {"how", programmedDevice ? "the operation is the network's response; the material states set the programmed elements' parameters"
                                                 : "the operation is the network's response; the device is fixed"}};
    out["materialFamily"] = programmedDevice ? json(families) : json("none: the device has no programmable element");
    // 4 The required structure.
    std::string arity = kind && kind->extra.contains("inputs") ? kind->extra["inputs"].dump() : std::string();
    json realizable;
    for (const auto& r : computing::realizability(design, op->id))
        if (r.device == dev->identity.id)
            realizable = {{"possible", r.possible}, {"reasons", r.reasons}};
    json nodeKinds = json::object();
    for (const auto& nd : dev->network.nodes)
        nodeKinds[nd.kind] = nodeKinds.value(nd.kind, 0) + 1;
    out["structure"] = {{"operationInputs", op->inputs.size()},
                        {"operationOutputs", op->outputs.size()},
                        {"kindArity", kind ? kind->extra : json::object()},
                        {"deviceInputs", dev->network.inputs.size()},
                        {"deviceOutputs", dev->network.outputs.size()},
                        {"nodes", nodeKinds},
                        {"couplings", dev->network.couplings.size()},
                        {"realizability", realizable}};
    // 5 Encodings; 6 controls; 7 operating range.
    json encodings = json::array();
    for (const auto& e : dev->encodings)
        if (e.kind != "material-state")
            encodings.push_back({{"kind", e.kind}, {"channels", e.channels}, {"limits", e.limits}, {"note", e.note}});
    out["inputEncodings"] = encodings;
    out["controlVariables"] = programmedDevice ? json(controls) : json("none: the device is fixed");
    json channelLimits = json::object();
    for (const auto& i : dev->network.inputs)
        channelLimits[i.id] = i.limits;
    for (const auto& o : dev->network.outputs)
        channelLimits[o.id] = o.limits;
    json validated = json::array();
    if (w)
        for (const auto& e : dev->programmableElements)
            if (const fpcm::ProgrammableRegion* region = w->region(e.region))
                if (const fpcm::FieldResponsiveMaterial* m = w->material(region->material))
                    for (const auto& l : m->envelope.limits)
                        validated.push_back({{"material", m->id}, {"limit", l.toJson()}});
    // The device's configurations: what each performs, calculated.
    json rows = json::array();
    std::vector<std::string> runnable;
    for (const computing::Configuration* c : configurationsOf(design, dev->identity.id)) {
        json row = {{"configuration", c->identity.id}};
        auto b = buildThrough(design, w, c->identity.id);
        if (!b) {
            row["computed"] = false;
            row["reason"] = b.message();
            rows.push_back(row);
            continue;
        }
        const ComputingModel& m = b.value().model;
        row["computed"] = true;
        row["configurationKey"] = b.value().key;
        if (!b.value().material.is_null())
            row["materialState"] = b.value().material.value("configurationKey", std::string());
        for (const auto& pe : b.value().material.value("elements", json::array()))
            quasiStaticLimit = quasiStaticLimit > 0.0 ? std::min(quasiStaticLimit, 0.5 * pe.value("longitudinalResonanceHz", 0.0))
                                                      : 0.5 * pe.value("longitudinalResonanceHz", 0.0);
        if (m.backend == "mechanical.lumped-network" || m.backend == "acoustic.helmholtz-network") {
            const auto [lo, hi] = modeSpan(m);
            const std::vector<double> grid = logGrid(lo / 100.0, hi * 100.0, 481);
            auto t = computingTransfer(m, grid, context);
            if (!t)
                return R::failure(t.message());
            json responses = json::array();
            for (size_t i = 0; i < m.inputs.size(); ++i)
                for (size_t o = 0; o < m.outputs.size(); ++o) {
                    std::vector<std::complex<double>> h(grid.size());
                    for (size_t k = 0; k < grid.size(); ++k)
                        h[k] = t.value().H[k](static_cast<long>(o), static_cast<long>(i));
                    json cls = classifyResponse(grid, h);
                    cls["input"] = m.inputs[i];
                    cls["output"] = m.outputs[o];
                    cls["outputQuantity"] = m.outputQuantities[o];
                    responses.push_back(cls);
                }
            row["responses"] = responses;
            if (m.inputs.size() >= 2) {
                double fw = quantityOf(op->parameters, "frequency", quantityOf(op->parameters, "centerFrequency", lo));
                auto tw = computingTransfer(m, {fw});
                if (tw) {
                    json weights = json::array();
                    const std::complex<double> h0 = tw.value().H[0](0, 0);
                    for (size_t i = 0; i < m.inputs.size(); ++i) {
                        const std::complex<double> hi_ = tw.value().H[0](0, static_cast<long>(i));
                        const std::complex<double> rel = std::abs(h0) > 0.0 ? hi_ / h0 : std::complex<double>(0.0, 0.0);
                        weights.push_back({{"input", m.inputs[i]}, {"transfer", {hi_.real(), hi_.imag()}}, {"relative", {rel.real(), rel.imag()}}});
                    }
                    row["interference"] = {{"frequencyHz", fw}, {"output", m.outputs[0]}, {"weights", weights},
                                           {"note", "the weights the configuration realizes at the frequency: H(output, input_i), and relative to the first input"}};
                }
            }
        }
        runnable.push_back(c->identity.id);
        rows.push_back(row);
    }
    out["configurations"] = rows;
    out["operatingRange"] = {{"channels", channelLimits},
                             {"validatedControls", validated},
                             {"quasiStaticBelowHz", quasiStaticLimit > 0.0 ? json(quasiStaticLimit) : json()},
                             {"note", "a transfer above half the strips' first longitudinal resonance is refused (RES-PHC-060)"}};
    // 8 Output measurement; 9 decoder; 10 reference; 11 fidelity; 12 limitations.
    json outputs = json::array();
    for (const auto& o : dev->network.outputs)
        outputs.push_back({{"channel", o.id}, {"node", o.node}, {"quantity", o.quantity}});
    json readouts = json::array();
    for (const auto& r : design.readouts)
        if (r.device == dev->identity.id) {
            json sensors = json::array();
            for (const auto& s : r.sensors)
                sensors.push_back({{"id", s.id}, {"channel", s.channel}, {"kind", s.kind}});
            readouts.push_back({{"readout", r.id}, {"sensors", sensors}, {"decoding", r.decoding}});
        }
    out["outputMeasurement"] = {{"channels", outputs}, {"readouts", readouts}};
    json decoders = json::array();
    for (const auto& e : design.encodings)
        if (e.device == dev->identity.id && std::find(op->inputs.begin(), op->inputs.end(), e.representation) != op->inputs.end())
            decoders.push_back({{"encoding", e.id}, {"kind", e.kind}, {"representation", e.representation}, {"decoder", "the inverse of the " + e.kind + " encoding"}});
    for (const auto& r : design.readouts)
        if (r.device == dev->identity.id && !r.decoding.empty())
            decoders.push_back({{"readout", r.id}, {"decoding", r.decoding}});
    out["decoder"] = decoders;
    out["digitalReference"] = {{"kind", op->kind}, {"reference", referenceOf(op->kind)}, {"class", "digital"}, {"label", "reference"}};
    out["fidelity"] = {{"model", dev->modelFidelity},
                       {"class", "reduced-order"},
                       {"programmed", programmedDevice ? json("material points, quasi-static strips (RES-PHC-060)") : json()}};
    json limits = dev->limitations;
    if (programmedDevice)
        limits.push_back("the programmed elements change only through the states the mechanism produces (open, short, a capacitance; a resistive "
                         "shunt only in a transfer relationship)");
    out["limitations"] = limits;
    // The feasibility, before any optimization (RES-PHC-085).
    json feasibility = {{"structure", realizable}};
    std::vector<std::string> achieved;
    if (!realizable.is_null() && realizable.value("possible", false) && !runnable.empty()) {
        OperationRequest q;
        q.operation = op->id;
        q.timeDomain = false;
        for (const auto& in : op->inputs)
            q.inputs[in] = {1.0};
        computing::PhysicalComputingDesign on = design;
        if (computing::hasMaterialConfiguration(design)) {
            auto resolved = resolveMaterialConfiguration(design, *w, 0.0);
            if (!resolved)
                return R::failure(resolved.message());
            on = resolved.value().design;
        }
        auto compared = compareConfigurations(on, q, runnable, context);
        if (compared) {
            json runs = json::array();
            for (const auto& row : compared.value()["configurations"]) {
                runs.push_back({{"configuration", row.value("configuration", std::string())},
                                {"ran", row.value("ran", true)},
                                {"realizes", row.value("realizes", json())},
                                {"metric", row.value("metric", json())},
                                {"reason", row.value("reason", std::string())}});
                if (row.value("realizes", json()).is_boolean() && row["realizes"].get<bool>())
                    achieved.push_back(row.value("configuration", std::string()));
            }
            feasibility["runs"] = runs;
        } else {
            feasibility["runs"] = {{"error", compared.message()}};
        }
    }
    std::string verdict;
    if (realizable.is_null() || !realizable.value("possible", false)) {
        verdict = "not-realizable";
    } else if (!achieved.empty()) {
        verdict = "achieved";
    }
    // The reach of the material states for a filter: the largest response between the extreme states.
    if ((op->kind == "frequency-selective-filter" || op->kind == "band-separation") && programmedDevice && verdict != "not-realizable") {
        auto reach = programmableChanges(design, *w, dev->identity.id);
        if (!reach)
            return R::failure(reach.message());
        // The extreme states' networks, through the same temporary configurations.
        computing::PhysicalComputingDesign work = design;
        const auto configs = configurationsOf(design, dev->identity.id);
        const computing::Configuration* base = configs.empty() ? nullptr : configs.front();
        std::vector<std::pair<std::string, computing::MaterialShunt>> extremes = {{"short", {"short", 0.0, 0.0}}, {"open", {"open", 0.0, 0.0}}};
        const json bank = reach.value().value("bank", json());
        if (bank.is_object()) {
            if (bank.value("minimum", 0.0) > 0.0)
                extremes.push_back({"bank-min", {"capacitance", bank.value("minimum", 0.0), 0.0}});
            if (bank.value("maximum", 0.0) > 0.0)
                extremes.push_back({"bank-max", {"capacitance", bank.value("maximum", 0.0), 0.0}});
        }
        for (const auto& [id, s] : extremes)
            work.configurations.push_back(stateConfiguration(*dev, base, *w, "__reach-" + id, s));
        const double centre = quantityOf(op->parameters, "centerFrequency");
        double lo = std::numeric_limits<double>::infinity(), hi = 0.0;
        json reached = json::array();
        for (const auto& [id, s] : extremes) {
            auto b = buildThrough(work, w, "__reach-" + id);
            if (!b)
                return R::failure(b.message());
            const ComputingModel& m = b.value().model;
            const auto [mlo, mhi] = modeSpan(m);
            auto p = largestResponseIn(m, 0, 0, mlo / 4.0, mhi * 4.0);
            if (!p)
                return R::failure(p.message());
            lo = std::min(lo, p.value().frequencyHz);
            hi = std::max(hi, p.value().frequencyHz);
            reached.push_back({{"state", id}, {"largestResponseHz", p.value().frequencyHz}, {"input", m.inputs[0]}, {"output", m.outputs[0]}});
        }
        feasibility["reach"] = {{"quantity", "the frequency of the largest response from the first input to the first output in use"},
                                {"states", reached},
                                {"fromHz", lo},
                                {"toHz", hi},
                                {"requestedCentreHz", centre > 0.0 ? json(centre) : json()},
                                {"note", "the shunt law is monotonic in C_s: every centre between the extremes is reached by a capacitance between them"}};
        if (verdict.empty())
            verdict = centre > 0.0 && centre >= lo && centre <= hi ? "reachable" : "not-reachable";
    }
    if (verdict.empty())
        verdict = "not-achieved";
    static const std::map<std::string, std::string> meaning = {
        {"achieved", "a configuration of the device meets the operation's precision"},
        {"reachable", "no configuration meets it yet, but the target lies within what the material states reach: a search over the states (inverse "
                      "design) can find one"},
        {"not-reachable", "the target lies outside what the material states reach: inverse design over the structure's other physical variables "
                          "(masses, geometry, couplings) is the next step"},
        {"not-realizable", "the device's structure cannot realize the operation (its channels, encodings or backend)"},
        {"not-achieved", "no configuration run meets the precision; for this kind the reach of the material states is not computed"}};
    feasibility["verdict"] = verdict;
    feasibility["meaning"] = meaning.at(verdict);
    feasibility["achievedBy"] = achieved;
    out["feasibility"] = feasibility;
    out["record"] = computing::toJson(reducedOrder("coupling/ComputingReconfiguration (the backends' transfers and the operation library)"));
    return out;
}

// --- reproducible switching (RES-PHC-086) -----------------------------------------------------------

std::map<std::string, std::vector<int>> switchedCells(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w, std::string_view from,
                                                      std::string_view to)
{
    std::map<std::string, std::vector<int>> out;
    const computing::Configuration* a = design.configuration(from);
    const computing::Configuration* b = design.configuration(to);
    if (!a || !b)
        return out;
    const computing::PhysicalComputingDevice* dev = deviceOf(design, a->device);
    if (!dev)
        return out;
    std::set<std::string> regions;
    for (const auto& e : dev->programmableElements)
        regions.insert(e.region);
    for (const auto& r : regions) {
        const fpcm::ProgrammableRegion* region = w.region(r);
        if (!region)
            continue;
        for (int i = 0; i < region->cellCount(); ++i) {
            auto ca = materialCell(w, *a, r, i), cb = materialCell(w, *b, r, i);
            if (!ca || !cb)
                continue;
            if (ca.value().toJson() != cb.value().toJson())
                out[r].push_back(i);
        }
    }
    return out;
}

Result<json> switchConfigurations(const computing::PhysicalComputingDesign& source, const fpcm::Workspace* w, const std::vector<std::string>& sequence,
                                  const SwitchingOptions& o, JobContext* context)
{
    using R = Result<json>;
    if (sequence.size() < 2)
        return R::failure("a switching sequence names at least two configurations");
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& design = normalized.value();
    std::string device;
    for (const auto& id : sequence) {
        const computing::Configuration* c = design.configuration(id);
        if (!c)
            return R::failure("the design has no configuration '" + id + "'");
        if (!device.empty() && c->device != device)
            return R::failure("a switching sequence changes the configuration of one device: '" + id + "' is of " + c->device + ", not " + device);
        device = c->device;
    }
    const bool programmed = computing::hasMaterialConfiguration(design);
    if (programmed && !w)
        return R::failure("the design has a material configuration: it is switched with the project's field-programmable materials");
    // The resolved design every step's network comes from (frequency-independent states only).
    computing::PhysicalComputingDesign on = design;
    if (programmed) {
        auto resolved = resolveMaterialConfiguration(design, *w, 0.0);
        if (!resolved)
            return R::failure(resolved.message());
        for (const auto& id : sequence)
            if (resolved.value().unresolved.contains(id))
                return R::failure("the configuration " + id + " has no frequency-independent network: a resistive shunt is not switched here");
        on = resolved.value().design;
    }
    json steps = json::array();
    std::map<std::string, json> first;  // a configuration's first visit: key and response
    bool reproducible = true;
    for (size_t k = 0; k < sequence.size(); ++k) {
        const std::string& id = sequence[k];
        json step = {{"step", k}, {"configuration", id}};
        std::string key;
        if (programmed) {
            auto p = programConfiguration(design, *w, id);
            if (!p)
                return R::failure(id + ": " + p.message());
            key = p.value().configurationKey;
            json elements = json::array();
            for (const auto& e : p.value().elements)
                elements.push_back({{"element", e.id}, {"value", {e.value.real(), e.value.imag()}}, {"unit", "N/m"}});
            step["materialState"] = {{"configurationKey", key}, {"elements", elements}};
        } else {
            key = computing::configurationKey(design, *design.configuration(id));
        }
        step["configurationKey"] = key;
        auto m = buildComputingModel(on, id);
        if (!m)
            return R::failure(id + ": " + m.message());
        auto modes = computingModes(m.value());
        json response = {{"modes", modes ? modesJson(modes.value()) : json::array()}};
        std::vector<double> f = o.frequenciesHz;
        if (f.empty() && modes)
            for (const auto& x : modes.value())
                f.push_back(x.undampedHz);
        if (!f.empty()) {
            auto t = computingTransfer(m.value(), f, context);
            if (!t)
                return R::failure(t.message());
            json h = json::array();
            for (size_t q = 0; q < f.size(); ++q)
                h.push_back({t.value().H[q](0, 0).real(), t.value().H[q](0, 0).imag()});
            response["transfer"] = {{"input", m.value().inputs.at(0)}, {"output", m.value().outputs.at(0)}, {"frequenciesHz", f}, {"values", h}};
        }
        step["response"] = response;
        if (const auto it = first.find(id); it != first.end()) {
            const bool same = it->second["key"] == key && it->second["response"] == response;
            step["revisit"] = {{"of", it->second["step"]}, {"sameKey", it->second["key"] == key}, {"sameResponse", it->second["response"] == response}};
            reproducible = reproducible && same;
        } else {
            first[id] = {{"step", k}, {"key", key}, {"response", response}};
        }
        if (k > 0) {
            const std::string& prev = sequence[k - 1];
            json sw = {{"from", prev}, {"to", id}};
            int count = 0;
            json cells = json::object();
            if (programmed) {
                for (const auto& [region, list] : switchedCells(design, *w, prev, id)) {
                    cells[region] = list;
                    count += static_cast<int>(list.size());
                }
                sw["material"] = "a shunt switches at once (quasi-static, RES-PHC-058): the cells take the new electrical boundary at the switch";
            }
            sw["cellsSwitched"] = cells;
            sw["cellCount"] = count;
            sw["controlEnergy"] = {{"value", count * o.switchEnergyPerCell}, {"unit", "J"},
                                   {"note", "the stated switch energy per cell times the cells switched; the switch itself is not modelled"}};
            if (o.transient && m.value().backend == "mechanical.lumped-network" && prev != id) {
                TransitionOptions t;
                t.idealized = true;
                t.amplitude = o.amplitude;
                t.frequencyHz = o.frequencyHz;
                t.channel = o.input;
                t.output = o.output;
                t.tolerance = o.tolerance;
                auto tr = simulateTransition(on, prev, id, t, context);
                if (tr) {
                    const json& v = tr.value();
                    sw["transient"] = {{"changes", v["changes"]}, {"drive", v["drive"]}, {"steady", v["steady"]}, {"cost", v["cost"]}, {"ledger", v["ledger"]}};
                } else {
                    sw["transient"] = {{"computed", false}, {"reason", tr.message()}};
                }
            } else if (o.transient) {
                sw["transient"] = {{"computed", false},
                                   {"reason", prev == id ? "no change" : "the switching transient is computed for mechanical lumped networks (the tunable network)"}};
            }
            step["switch"] = sw;
        }
        steps.push_back(step);
    }
    json record = computing::toJson(reducedOrder("coupling/ComputingReconfiguration (programmed configurations, coupling/ComputingTopology transitions)"));
    return json{{"format", "resonant.computing-switching"},
                {"device", device},
                {"sequence", sequence},
                {"steps", steps},
                {"reproducible", reproducible},
                {"how", "every visit of a configuration is programmed and computed anew; a visit again must give the same configuration key and the "
                        "same modes and transfer, bit for bit"},
                {"record", record}};
}

}  // namespace resonant::coupling
