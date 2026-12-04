#include "coupling/DistributedAnalysis.h"

#include "coupling/DistributedMaterials.h"
#include "coupling/DistributedMessaging.h"
#include "coupling/DistributedResilience.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <deque>
#include <limits>
#include <queue>

namespace resonant::coupling {

using distributed::Domain;
using distributed::MessageKind;
using distributed::Node;
using distributed::System;
using nlohmann::json;

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

json vec(const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); }
json cplx(Complex c) { return json::array({c.real(), c.imag()}); }
json finite(double v) { return std::isfinite(v) ? json(v) : json(nullptr); }
json quantity(const computing::Quantity& q) { return json{{"value", q.value}, {"unit", q.unit}}; }

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

const NodeTrace* traceIn(const CoordinationRecord* r, const std::string& node)
{
    if (!r)
        return nullptr;
    for (const auto& t : r->nodes)
        if (t.node == node)
            return &t;
    return nullptr;
}

std::optional<MessageNetwork> messagingFor(const System& system, double frequencyHz, const NetworkOptions* network)
{
    MessagingOptions mo;
    mo.frequencyHz = frequencyHz;
    if (network)
        mo.network = *network;
    auto m = MessageNetwork::create(system, mo);
    if (!m)
        return std::nullopt;
    return m.take();
}

std::string modeName(int mode)
{
    using distributed::OperatingMode;
    for (OperatingMode m : {OperatingMode::Off, OperatingMode::Standby, OperatingMode::Autonomous, OperatingMode::Coordinated, OperatingMode::Fallback,
                            OperatingMode::Failed})
        if (static_cast<int>(m) == mode)
            return std::string(distributed::nameOf(m));
    return "unknown";
}

}  // namespace

std::string pressureOutputOf(const System& system, const std::string& node)
{
    const Node* n = system.node(node);
    if (!n)
        return {};
    for (const auto& s : n->control.sensors) {
        const auto* i = n->interface(s.interface);
        if (i && i->domain == Domain::Acoustic && s.quantity == "pressure")
            return node + "/" + s.id;
    }
    return {};
}

// --- the drive -------------------------------------------------------------------------------------

Result<DriveSpec> networkDrive(const System& system, double frequencyHz, const json& spec, const NetworkOptions& options)
{
    using R = Result<DriveSpec>;
    DriveSpec d;
    const auto inputs = networkInputs(system);
    auto maximumOf = [&](const NetworkInput& in) {
        const Node* n = system.node(in.node);
        for (const auto& a : n->control.actuators)
            if (a.id == in.actuator) {
                double m = a.maximum ? std::abs(*a.maximum) : 0.0;
                if (a.minimum)
                    m = std::max(m, std::abs(*a.minimum));
                return m;
            }
        return 0.0;
    };
    if (spec.is_null() || (spec.is_string() && spec.get<std::string>() == "maximum")) {
        for (const auto& in : inputs)
            d.drive[in.id] = Complex(maximumOf(in), 0.0);
        d.description = "every actuator at its declared maximum, in phase";
        return d;
    }
    if (spec.is_string() && spec.get<std::string>() == "none") {
        d.description = "no input: the passive network";
        return d;
    }
    std::string output;
    if (spec.is_string() && spec.get<std::string>() == "focused")
        output = system.coordination ? pressureOutputOf(system, system.coordination->target) : std::string();
    else if (spec.is_object() && spec.contains("focused"))
        output = spec["focused"].get<std::string>();
    else if (spec.is_object()) {
        for (const auto& [id, value] : spec.items()) {
            if (std::none_of(inputs.begin(), inputs.end(), [&](const NetworkInput& in) { return in.id == id; }))
                return R::failure("the system has no actuator input '" + id + "' (inputs are node/actuator)");
            if (value.is_number())
                d.drive[id] = Complex(value.get<double>(), 0.0);
            else if (value.is_array() && value.size() == 2)
                d.drive[id] = Complex(value[0].get<double>(), value[1].get<double>());
            else if (value.is_object())
                d.drive[id] = std::polar(value.value("magnitude", 0.0), value.value("phase", 0.0));
            else
                return R::failure("the drive of " + id + ": a number, [re, im] or {\"magnitude\", \"phase\"}");
        }
        d.description = "the phasors given";
        return d;
    } else {
        return R::failure("a drive is \"maximum\", \"focused\", {\"focused\": \"node/sensor\"}, \"none\" or {\"node/actuator\": phasor}");
    }
    if (output.empty())
        return R::failure("a focused drive needs an output to focus on (the coordination target has no pressure sensor; give {\"focused\": \"node/sensor\"})");
    auto base = solveNetwork(system, frequencyHz, {}, options);
    if (!base)
        return R::failure(base.message());
    const NetworkSolution& s = base.value();
    int row = -1;
    for (size_t r = 0; r < s.outputs.size(); ++r)
        if (s.outputs[r].id == output)
            row = static_cast<int>(r);
    if (row < 0)
        return R::failure("the system has no output '" + output + "'");
    for (size_t k = 0; k < s.inputs.size(); ++k) {
        const Complex h = s.H(row, static_cast<int>(k));
        const double m = maximumOf(s.inputs[k]);
        // The node whose sensor is the output does not focus on itself.
        if (s.inputs[k].node == s.outputs[static_cast<size_t>(row)].node)
            continue;
        d.drive[s.inputs[k].id] = std::abs(h) > 0.0 ? std::polar(m, -std::arg(h)) : Complex(m, 0.0);
    }
    d.description = "every actuator at its declared maximum, phased to add coherently at " + output + " (the coherent optimum)";
    return d;
}

// --- filtered views ----------------------------------------------------------------------------------

Result<NetworkFilter> networkFilterFromJson(const json& j)
{
    using R = Result<NetworkFilter>;
    NetworkFilter f;
    if (j.is_null())
        return f;
    if (!j.is_object())
        return R::failure("a filter is an object");
    static const std::set<std::string> keys{"physical", "information", "nodeKinds", "modes", "mechanisms", "transports", "messageKinds", "around",
                                            "depth", "search"};
    for (const auto& [k, v] : j.items())
        if (!keys.count(k))
            return R::failure("filter: unknown key '" + k + "'");
    f.physical = j.value("physical", true);
    f.information = j.value("information", true);
    auto set = [&](const char* key) {
        std::set<std::string> s;
        for (const auto& v : j.value(key, json::array()))
            s.insert(v.get<std::string>());
        return s;
    };
    f.nodeKinds = set("nodeKinds");
    f.modes = set("modes");
    f.mechanisms = set("mechanisms");
    f.transports = set("transports");
    f.messageKinds = set("messageKinds");
    f.around = j.value("around", std::string());
    f.depth = j.value("depth", 1);
    f.search = j.value("search", std::string());
    if (f.depth < 0)
        return R::failure("filter: the depth is not negative");
    return f;
}

json NetworkView::toJson() const
{
    return {{"nodes", nodes}, {"couplings", couplings}, {"channels", channels}, {"hidden", {{"nodes", hiddenNodes}, {"couplings", hiddenCouplings}, {"channels", hiddenChannels}}}};
}

NetworkView filterNetwork(const System& s, const NetworkFilter& f)
{
    NetworkView v;
    std::set<std::string> near;
    if (!f.around.empty()) {
        // Breadth-first over both relations (the view's neighbourhood, not a physical claim).
        std::deque<std::pair<std::string, int>> q{{f.around, 0}};
        near.insert(f.around);
        while (!q.empty()) {
            auto [n, d] = q.front();
            q.pop_front();
            if (d >= f.depth)
                continue;
            std::vector<std::string> next;
            if (f.physical)
                for (const auto& c : s.couplings) {
                    if (c.from.node == n)
                        next.push_back(c.to.node);
                    if (c.to.node == n)
                        next.push_back(c.from.node);
                }
            if (f.information)
                for (const auto& c : s.channels) {
                    if (c.from == n)
                        next.insert(next.end(), c.to.begin(), c.to.end());
                    if (std::find(c.to.begin(), c.to.end(), n) != c.to.end())
                        next.push_back(c.from);
                }
            for (const auto& m : next)
                if (near.insert(m).second)
                    q.push_back({m, d + 1});
        }
    }
    const std::string needle = lower(f.search);
    std::set<std::string> shown;
    for (const auto& n : s.nodes) {
        bool ok = f.nodeKinds.empty() || f.nodeKinds.count(std::string(distributed::nameOf(n.kind)));
        ok = ok && (f.modes.empty() || f.modes.count(std::string(distributed::nameOf(n.control.mode))));
        ok = ok && (f.around.empty() || near.count(n.identity.id));
        ok = ok && (needle.empty() || lower(n.identity.id).find(needle) != std::string::npos || lower(n.name).find(needle) != std::string::npos);
        if (ok) {
            shown.insert(n.identity.id);
            v.nodes.push_back(n.identity.id);
        } else {
            ++v.hiddenNodes;
        }
    }
    for (const auto& c : s.couplings) {
        const bool ok = f.physical && shown.count(c.from.node) && shown.count(c.to.node)
                        && (f.mechanisms.empty() || f.mechanisms.count(std::string(distributed::nameOf(c.mechanism))));
        if (ok)
            v.couplings.push_back(c.identity.id);
        else
            ++v.hiddenCouplings;
    }
    for (const auto& c : s.channels) {
        bool kinds = f.messageKinds.empty();
        for (MessageKind k : c.carries)
            kinds = kinds || f.messageKinds.count(std::string(distributed::nameOf(k)));
        const bool ends = shown.count(c.from) && std::any_of(c.to.begin(), c.to.end(), [&](const std::string& t) { return shown.count(t) > 0; });
        const bool ok = f.information && ends && kinds && (f.transports.empty() || f.transports.count(std::string(distributed::nameOf(c.transport))));
        if (ok)
            v.channels.push_back(c.identity.id);
        else
            ++v.hiddenChannels;
    }
    return v;
}

// --- inspection ------------------------------------------------------------------------------------

Result<json> inspectNode(const System& s, const std::string& id, const InspectionContext& ctx)
{
    using R = Result<json>;
    const Node* n = s.node(id);
    if (!n)
        return R::failure("the system has no node '" + id + "'");
    const NetworkSolution* sol = ctx.solution;
    const CoordinationRecord* rec = ctx.record;
    const NodeTrace* trace = traceIn(rec, id);
    json out{{"node", id}, {"name", n->name}, {"kind", distributed::nameOf(n->kind)}, {"revision", n->identity.revision}};
    out["available"] = {{"solution", sol != nullptr}, {"run", rec != nullptr}, {"project", ctx.project != nullptr}};

    // The network context: where the node sits among the others.
    json relations = json::object();
    for (const auto& m : s.nodes)
        if (m.identity.id != id)
            relations[m.identity.id] = distributed::nameOf(distributed::relation(s, id, m.identity.id));
    std::vector<std::string> destinations;
    for (const auto& c : s.channels)
        if (c.from == id)
            for (const auto& t : c.to)
                if (std::find(destinations.begin(), destinations.end(), t) == destinations.end())
                    destinations.push_back(t);
    std::string role = "none";
    if (s.coordination) {
        const auto& co = *s.coordination;
        if (co.target == id)
            role = "target (its sensor measures the shared objective)";
        else if (co.central == id)
            role = co.architecture == "hierarchical" || co.architecture == "hybrid" ? "supervisor" : "central controller";
        for (const auto& g : co.groups)
            if (!g.empty() && std::find(g.begin(), g.end(), id) != g.end())
                role = g.front() == id ? "regional controller of its group" : "member of " + g.front() + "'s group";
    }
    out["context"] = {{"position", vec(n->position)},
                      {"physicalNeighbours", distributed::physicalNeighbours(s, id)},
                      {"informationSources", distributed::informationSources(s, id)},
                      {"informationDestinations", destinations},
                      {"relations", relations},
                      {"coordinationRole", role},
                      {"architecture", s.coordination ? s.coordination->architecture : std::string("none")}};

    // Geometry and what the node is made of (references, resolved against the project when given).
    std::vector<std::string> unresolved;
    if (ctx.project)
        unresolved = distributed::unresolvedReferences(s, *ctx.project);
    json interfaces = json::array(), references = json::array();
    for (const auto& i : n->interfaces) {
        json x{{"id", i.id}, {"name", i.name}, {"domain", distributed::nameOf(i.domain)}, {"kind", i.kind}, {"position", vec(n->interfacePosition(i))},
               {"normal", vec(i.normal)}, {"area", i.area ? quantity(*i.area) : json(nullptr)}, {"portModel", i.port ? i.port->model : std::string()}};
        interfaces.push_back(x);
    }
    for (const auto& m : n->models) {
        std::string state = "not checked (no project)";
        if (ctx.project) {
            state = "resolved";
            for (const auto& u : unresolved)
                if (u.find("node '" + id + "': " + m.kind + " '" + m.id + "'") != std::string::npos)
                    state = u.find("cannot be checked") != std::string::npos ? "not checkable: the project keeps no store of this kind" : "not in the project";
        }
        references.push_back({{"kind", m.kind}, {"id", m.id}, {"revision", m.revision}, {"role", m.role}, {"state", state}});
    }
    out["geometry"] = {{"position", vec(n->position)}, {"interfaces", interfaces}, {"references", references}};

    // Materials: what the node references as material, and the material ports with their chain.
    json materialRefs = json::array(), materialPorts = json::array();
    for (const auto& m : n->models)
        if (m.kind == "fpcm-material" || m.kind == "fpcm-region" || m.role == "material")
            materialRefs.push_back({{"kind", m.kind}, {"id", m.id}, {"role", m.role}});
    for (const auto& i : n->interfaces) {
        if (!i.port || i.port->material.empty())
            continue;
        json x{{"port", id + "." + i.id}, {"model", i.port->model}, {"material", i.port->material}};
        if (sol)
            for (const auto& p : sol->ports)
                if (p.id == id + "." + i.id)
                    x["state"] = {{"shunt", p.shunt}, {"modulus", cplx(p.modulus)}, {"modulusUnit", "Pa"}, {"layerStiffness", p.layerStiffness},
                                  {"lossFactor", p.lossFactor}, {"shuntPower", p.shuntPower}, {"layerVoltage", p.layerVoltage}};
        materialPorts.push_back(x);
    }
    out["materials"] = {{"references", materialRefs}, {"ports", materialPorts},
                        {"note", materialPorts.empty() ? "no interface of this node is a field-programmable material port"
                                                       : "the chain command -> actual shunt -> Y_eff -> network (RES-DPS-021); the state is the solved one"}};

    // Internal state: kept by origin, never mixed.
    json simulated = json::array(), measured = json::array(), estimated = json::array();
    for (const auto& v : n->state) {
        json x{{"quantity", v.quantity}, {"value", quantity(v.value)}, {"time", v.time}, {"source", v.source}};
        (v.origin == distributed::Origin::Simulated ? simulated : v.origin == distributed::Origin::Measured ? measured : estimated).push_back(x);
    }
    out["state"] = {{"simulated", simulated}, {"measured", measured}, {"estimated", estimated},
                    {"note", "declared state values by origin; a run's true, measured and estimated values are under sensors"}};

    // The constitutive configuration: the ports' models and the boundaries.
    json ports = json::array(), boundaries = json::array();
    for (const auto& i : n->interfaces) {
        if (i.domain == Domain::Information)
            continue;
        const std::string model = i.port ? i.port->model : (i.domain == Domain::Acoustic ? "acoustic.rigid" : std::string());
        json params = json::object();
        if (i.port)
            for (const auto& [k, q] : i.port->parameters)
                params[k] = quantity(q);
        json x{{"interface", i.id}, {"model", model}, {"parameters", params}, {"stated", i.port.has_value()}};
        if (const auto* spec = distributed::portModelSpec(model))
            x["spec"] = {{"implementation", spec->implementation}, {"status", spec->status}, {"limits", spec->limits}};
        if (sol)
            for (const auto& p : sol->ports)
                if (p.id == id + "." + i.id)
                    x["solved"] = {{"radiating", p.radiating}, {"ka", p.ka}};
        ports.push_back(x);
    }
    for (const auto& b : n->boundaries)
        boundaries.push_back({{"interface", b.interface}, {"kind", b.kind}, {"value", b.value ? quantity(*b.value) : json(nullptr)}, {"note", b.note}});
    out["constitutive"] = {{"ports", ports}, {"boundaries", boundaries}};

    // Sensors: their declaration, the solved value, and the run's true, measured and estimated values.
    json sensors = json::array();
    for (const auto& sd : n->control.sensors) {
        json x{{"id", sd.id}, {"quantity", sd.quantity}, {"unit", sd.unit}, {"interface", sd.interface},
               {"instrument", sd.characteristics ? "with stated characteristics" : "ideal (no characteristics stated)"}};
        if (sd.characteristics) {
            const auto& c = *sd.characteristics;
            x["characteristics"] = {{"sampleRateHz", c.sampleRateHz}, {"bandwidthHz", c.bandwidthHz}, {"noiseRms", c.noiseRms}, {"bias", c.bias},
                                    {"driftPerSecond", c.driftPerSecond}, {"latency", c.latency}, {"failsAt", c.failsAt ? json(*c.failsAt) : json(nullptr)}};
        }
        if (sol)
            for (size_t r = 0; r < sol->outputs.size(); ++r)
                if (sol->outputs[r].id == id + "/" + sd.id)
                    x["solved"] = {{"value", cplx(sol->y(static_cast<int>(r)))}, {"magnitude", std::abs(sol->y(static_cast<int>(r)))}, {"unit", sol->outputs[r].unit}};
        if (trace && !trace->truePressure.empty() && sd.quantity == "pressure") {
            const size_t k = trace->truePressure.size() - 1;
            x["run"] = {{"time", rec->time[k]},
                        {"true", cplx(trace->truePressure[k])},
                        {"measured", std::isfinite(trace->measured[k].real()) ? cplx(trace->measured[k]) : json(nullptr)},
                        {"estimated", std::isfinite(trace->estimated[k].real()) ? cplx(trace->estimated[k]) : json(nullptr)},
                        {"note", "true against the network's time; measured and estimated against the node's clock"}};
        }
        sensors.push_back(x);
    }
    out["sensors"] = sensors;

    json actuators = json::array();
    for (const auto& a : n->control.actuators) {
        json x{{"id", a.id}, {"quantity", a.quantity}, {"unit", a.unit}, {"interface", a.interface}, {"minimum", a.minimum ? json(*a.minimum) : json(nullptr)},
               {"maximum", a.maximum ? json(*a.maximum) : json(nullptr)}, {"idealized", a.idealized}, {"responseTime", a.responseTime}};
        if (sol)
            for (size_t k = 0; k < sol->inputs.size(); ++k)
                if (sol->inputs[k].id == id + "/" + a.id)
                    x["solved"] = {{"input", cplx(sol->x(static_cast<int>(k)))}, {"power", k < sol->inputPower.size() ? sol->inputPower[k] : 0.0}};
        if (trace && !trace->command.empty()) {
            const size_t k = trace->command.size() - 1;
            x["run"] = {{"command", std::isfinite(trace->command[k].real()) ? cplx(trace->command[k]) : json(nullptr)},
                        {"applied", std::isfinite(trace->applied[k].real()) ? cplx(trace->applied[k]) : json(nullptr)},
                        {"note", "the first actuator's command and output against the node's clock"}};
        }
        actuators.push_back(x);
    }
    out["actuators"] = actuators;

    // The local controller.
    json controller{{"mode", distributed::nameOf(n->control.mode)}};
    if (const auto& p = n->control.policy) {
        json law = nullptr;
        for (const auto& l : distributed::coordinationLaws())
            if (l.id == p->controlLaw)
                law = {{"id", l.id}, {"kind", l.kind}, {"description", l.description}, {"measurements", l.measurements}, {"communication", l.communication}};
        json sends = json::array(), needs = json::array();
        for (MessageKind k : p->sends)
            sends.push_back(distributed::nameOf(k));
        for (MessageKind k : p->messages)
            needs.push_back(distributed::nameOf(k));
        controller["policy"] = {{"id", p->id}, {"kind", p->kind}, {"law", law}, {"executable", !p->controlLaw.empty()}, {"updateRateHz", p->updateRateHz},
                                {"measurements", p->measurements}, {"actuators", p->actuators}, {"needs", needs}, {"sends", sends},
                                {"objective", p->objective}, {"failureBehaviour", p->failureBehaviour}, {"status", p->status}, {"envelope", p->envelope}};
    } else {
        controller["policy"] = nullptr;
    }
    controller["clock"] = {{"offset", n->control.clock.offset}, {"driftPpm", n->control.clock.driftPpm}, {"jitterRms", n->control.clock.jitterRms}};
    if (trace && !trace->mode.empty()) {
        controller["runMode"] = modeName(trace->mode.back());
        controller["clockOffsetNow"] = trace->clockOffset.back();
    }
    json decisions = json::array();
    if (rec)
        for (const auto& d : rec->decisions)
            if (d.find(", " + id + ":") != std::string::npos || d.find(" " + id + " ") != std::string::npos)
                decisions.push_back(d);
    json history = json::array();
    for (const auto& h : n->control.history)
        history.push_back({{"time", h.time}, {"action", h.action}, {"reason", h.reason}});
    controller["decisions"] = decisions;
    controller["history"] = history;
    out["controller"] = controller;

    // Objectives: its own and the network's.
    json local = json::array(), network = json::array();
    for (const auto& o : s.objectives) {
        json x{{"id", o.identity.id}, {"name", o.name}, {"kind", o.kind}, {"sense", o.sense}, {"metrics", o.metrics}, {"region", o.region},
               {"target", o.target ? quantity(*o.target) : json(nullptr)}};
        if (o.scope == id)
            local.push_back(x);
        else if (o.scope == "network")
            network.push_back(x);
    }
    out["objectives"] = {{"local", local}, {"network", network}, {"declared", n->control.objectives}};

    // Communication: its channels and their status in the run.
    json outgoing = json::array(), incoming = json::array();
    for (const auto& c : s.channels) {
        const bool from = c.from == id, to = std::find(c.to.begin(), c.to.end(), id) != c.to.end();
        if (!from && !to)
            continue;
        json kinds = json::array();
        for (MessageKind k : c.carries)
            kinds.push_back(distributed::nameOf(k));
        json x{{"channel", c.identity.id}, {"from", c.from}, {"to", c.to}, {"carries", kinds}, {"transport", distributed::nameOf(c.transport)},
               {"latency", c.latency ? quantity(*c.latency) : json(nullptr)}, {"lossProbability", c.lossProbability}, {"couplings", c.couplings}};
        if (rec) {
            const auto it = rec->channels.find(c.identity.id);
            if (it != rec->channels.end())
                x["run"] = {{"sent", it->second.sent}, {"delivered", it->second.delivered}, {"lost", it->second.lost}, {"duplicates", it->second.duplicates},
                            {"expired", it->second.expired}, {"meanLatency", it->second.meanLatency}, {"energy", it->second.energy}};
        }
        (from ? outgoing : incoming).push_back(x);
    }
    json flow = json::object();
    if (rec)
        for (const auto& [k, count] : rec->messageFlow)
            if (k.rfind(id + " -> ", 0) == 0 || k.find("-> " + id + ":") != std::string::npos)
                flow[k] = count;
    out["communication"] = {{"messagePort", n->communicates()}, {"outgoing", outgoing}, {"incoming", incoming}, {"messageFlow", flow},
                            {"note", "information only: messages and their latency, never power"}};

    // Physical couplings at this node.
    json couplings = json::array();
    for (const auto& c : s.couplings) {
        if (c.from.node != id && c.to.node != id)
            continue;
        json x{{"coupling", c.identity.id}, {"model", c.model}, {"mechanism", distributed::nameOf(c.mechanism)},
               {"from", c.from.node + "." + c.from.interface}, {"to", c.to.node + "." + c.to.interface}, {"bidirectional", c.bidirectional}};
        if (sol)
            for (const auto& cs : sol->couplings)
                if (cs.id == c.identity.id)
                    x["solved"] = {{"computedBy", cs.computedBy}, {"computed", cs.computed}, {"length", cs.length}, {"delay", cs.delay}, {"phase", cs.phase},
                                   {"attenuation", cs.attenuation}, {"transfer", cplx(cs.transfer)}, {"power", cs.power}, {"powerReverse", cs.powerReverse},
                                   {"dissipated", cs.dissipated}, {"inBand", cs.inBand}, {"fidelity", cs.fidelity}};
        couplings.push_back(x);
    }
    out["coupling"] = {{"couplings", couplings}, {"note", "physical only: power (W) and travel time, never messages"}};

    // Energy balance of the node's ports in the solved state (W), and over a run (J).
    json energy = json::object();
    if (sol) {
        double injected = 0.0, radiated = 0.0, absorbed = 0.0, shunt = 0.0;
        json portsJson = json::array();
        for (const auto& p : sol->ports) {
            if (p.node != id)
                continue;
            portsJson.push_back({{"port", p.id}, {"injected", p.injected}, {"radiated", p.radiated}, {"absorbed", p.absorbed}, {"shuntPower", p.shuntPower}});
            injected += p.injected;
            radiated += p.radiated;
            absorbed += p.absorbed;
            shunt += p.shuntPower;
        }
        bool ducts = false;
        for (const auto& c : s.couplings)
            ducts = ducts || ((c.from.node == id || c.to.node == id) && c.model == "acoustic.duct.plane-wave");
        energy["solved"] = {{"basis", "W, time-averaged over a period of the solved steady state"},
                            {"ports", portsJson},
                            {"injected", injected},
                            {"radiatedIntoMedium", radiated},
                            {"absorbedByDevices", absorbed},
                            {"shuntPower", shunt},
                            {"remainder", injected - radiated - absorbed},
                            {"remainderMeans", ducts ? "what the node's ports pass into its ducts (and the numerical residual)"
                                                     : "the numerical residual of the node's balance (no duct joins it)"},
                            {"note", "a negative radiated power is power the node takes from the medium"}};
    }
    if (rec) {
        double absorbedRun = 0.0;
        for (const auto& [port, e] : rec->absorbedEnergy)
            if (port.rfind(id + ".", 0) == 0)
                absorbedRun += e;
        energy["run"] = {{"basis", "J over the run"}, {"absorbedByDevices", absorbedRun}};
    }
    if (energy.empty())
        energy["note"] = "no solved state and no run: no energy is reported";
    out["energy"] = energy;

    // Fidelity: what computes what, and what nothing computes.
    json couplingFidelity = json::array(), portFidelity = json::array();
    for (const auto& c : s.couplings) {
        if (c.from.node != id && c.to.node != id)
            continue;
        const auto* m = distributed::couplingModel(c.model);
        couplingFidelity.push_back({{"coupling", c.identity.id}, {"model", c.model}, {"fidelity", m ? std::string(distributed::nameOf(m->fidelity)) : "unknown"},
                                    {"status", m ? m->status : "unknown"}, {"limits", m ? m->limits : std::string()}});
    }
    for (const auto& i : n->interfaces)
        if (i.port)
            if (const auto* spec = distributed::portModelSpec(i.port->model))
                portFidelity.push_back({{"interface", i.id}, {"model", spec->id}, {"status", spec->status}, {"limits", spec->limits}});
    out["fidelity"] = {{"node", distributed::nameOf(n->fidelity)},
                       {"solvers", n->solvers},
                       {"ports", portFidelity},
                       {"couplings", couplingFidelity},
                       {"network", sol ? sol->fidelity : std::string("not solved")},
                       {"assumptions", sol ? json(sol->assumptions) : json::array()},
                       {"notComputed", sol ? json(sol->notComputed) : json::array()}};
    return out;
}

// --- network analysis ----------------------------------------------------------------------------

Result<json> analyzeNetwork(const System& s, double frequencyHz, const std::map<std::string, Complex>& drive, const InspectionContext& ctx,
                            const AnalysisOptions& o)
{
    using R = Result<json>;
    const NetworkOptions network = ctx.network ? *ctx.network : NetworkOptions{};
    std::optional<NetworkSolution> own;
    const NetworkSolution* sol = ctx.solution;
    if (!sol) {
        auto solved = solveNetwork(s, frequencyHz, drive, network);
        if (!solved)
            return R::failure(solved.message());
        own = solved.take();
        sol = &*own;
    }
    const CoordinationRecord* rec = ctx.record;
    json out{{"system", s.identity.id}, {"frequency", sol->frequency}};

    // Physical connectivity: the graph of couplings, its components.
    std::map<std::string, std::set<std::string>> adj;
    json edges = json::array();
    for (const auto& n : s.nodes)
        adj[n.identity.id];
    for (const auto& c : s.couplings) {
        adj[c.from.node].insert(c.to.node);
        adj[c.to.node].insert(c.from.node);
        const auto* m = distributed::couplingModel(c.model);
        edges.push_back({{"coupling", c.identity.id}, {"from", c.from.node}, {"to", c.to.node}, {"mechanism", distributed::nameOf(c.mechanism)},
                         {"model", c.model}, {"bidirectional", c.bidirectional}, {"status", m ? m->status : "unknown"}});
    }
    json components = json::array();
    std::set<std::string> seen;
    for (const auto& n : s.nodes) {
        if (seen.count(n.identity.id))
            continue;
        std::vector<std::string> comp;
        std::deque<std::string> q{n.identity.id};
        seen.insert(n.identity.id);
        while (!q.empty()) {
            const std::string x = q.front();
            q.pop_front();
            comp.push_back(x);
            for (const auto& y : adj[x])
                if (seen.insert(y).second)
                    q.push_back(y);
        }
        components.push_back(comp);
    }
    json degree = json::object();
    for (const auto& [n, a] : adj)
        degree[n] = a.size();
    out["physicalConnectivity"] = {{"edges", edges}, {"components", components}, {"degree", degree},
                                   {"note", "nodes joined by physical couplings (a node in its own component acts on no other)"}};

    // Information connectivity: directed reachability over the channels.
    std::optional<MessageNetwork> ownMessaging;
    const MessageNetwork* messaging = ctx.messaging;
    if (!messaging) {
        ownMessaging = messagingFor(s, frequencyHz, &network);
        messaging = ownMessaging ? &*ownMessaging : nullptr;
    }
    std::map<std::string, std::vector<std::pair<std::string, std::pair<std::string, double>>>> out_;  // from -> (to, (channel, latency))
    json channelEdges = json::array();
    for (const auto& c : s.channels) {
        const double latency = messaging ? messaging->latencyOf(c.identity.id, 64) : (c.latency ? c.latency->value : 0.0);
        json kinds = json::array();
        for (MessageKind k : c.carries)
            kinds.push_back(distributed::nameOf(k));
        for (const auto& t : c.to) {
            out_[c.from].push_back({t, {c.identity.id, latency}});
            channelEdges.push_back({{"channel", c.identity.id}, {"from", c.from}, {"to", t}, {"transport", distributed::nameOf(c.transport)}, {"carries", kinds},
                                    {"latency", latency}});
        }
    }
    // Lowest-latency routes (Dijkstra) between every ordered pair.
    json reach = json::object(), routes = json::array();
    bool strongly = true;
    for (const auto& a : s.nodes) {
        std::map<std::string, double> dist;
        std::map<std::string, std::pair<std::string, std::string>> prev;  // node -> (previous node, channel)
        using Item = std::pair<double, std::string>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
        dist[a.identity.id] = 0.0;
        pq.push({0.0, a.identity.id});
        while (!pq.empty()) {
            auto [d, x] = pq.top();
            pq.pop();
            if (d > dist[x])
                continue;
            for (const auto& [y, cl] : out_[x]) {
                const double nd = d + cl.second;
                if (!dist.count(y) || nd < dist[y]) {
                    dist[y] = nd;
                    prev[y] = {x, cl.first};
                    pq.push({nd, y});
                }
            }
        }
        std::vector<std::string> reachable;
        for (const auto& b : s.nodes) {
            if (b.identity.id == a.identity.id)
                continue;
            if (!dist.count(b.identity.id)) {
                strongly = false;
                continue;
            }
            reachable.push_back(b.identity.id);
            std::vector<std::string> hops{b.identity.id}, via;
            for (std::string x = b.identity.id; x != a.identity.id; x = prev[x].first) {
                via.insert(via.begin(), prev[x].second);
                hops.insert(hops.begin(), prev[x].first);
            }
            routes.push_back({{"from", a.identity.id}, {"to", b.identity.id}, {"route", hops}, {"channels", via}, {"latency", dist[b.identity.id]}});
        }
        reach[a.identity.id] = reachable;
    }
    out["informationConnectivity"] = {{"edges", channelEdges}, {"reachable", reach}, {"stronglyConnected", strongly},
                                      {"note", "who can tell whom what, over the channels (directed); a channel is not a physical path"}};

    // Coupling strength and propagation delay (physical), latency (information).
    json strength = json::array(), delays = json::array(), latencies = json::array();
    for (const auto& c : sol->couplings) {
        strength.push_back({{"coupling", c.id}, {"model", c.model}, {"computed", c.computed}, {"computedBy", c.computedBy}, {"transfer", cplx(c.transfer)},
                            {"transferMagnitude", std::abs(c.transfer)}, {"attenuation", c.attenuation}, {"power", c.power}, {"powerReverse", c.powerReverse},
                            {"dissipated", c.dissipated}, {"inBand", c.inBand}});
        delays.push_back({{"coupling", c.id}, {"length", c.length}, {"delay", c.delay}, {"phase", c.phase}, {"oneWay", c.oneWay}});
    }
    for (const auto& c : s.channels)
        latencies.push_back({{"channel", c.identity.id}, {"transport", distributed::nameOf(c.transport)},
                             {"stated", c.latency ? quantity(*c.latency) : json(nullptr)},
                             {"nominal64bit", messaging ? json(messaging->latencyOf(c.identity.id, 64)) : json(nullptr)}});
    out["couplingStrength"] = {{"couplings", strength},
                               {"units", "transfer: Pa per m^3/s (free field), p_to / p_from (duct), N/m (spring, damper); power W"}};
    out["propagationDelay"] = {{"couplings", delays}, {"channels", latencies},
                               {"note", "physical travel time of a coupling (length / c) apart from the latency of a message"}};

    // Signal paths: physical (each input's way to each output through the whole network) and information routes.
    json physicalPaths = json::array();
    for (int r = 0; r < sol->H.rows(); ++r)
        for (int k = 0; k < sol->H.cols(); ++k) {
            const Complex h = sol->H(r, k);
            if (std::abs(h) == 0.0)
                continue;
            physicalPaths.push_back({{"input", sol->inputs[static_cast<size_t>(k)].id}, {"output", sol->outputs[static_cast<size_t>(r)].id},
                                     {"transfer", cplx(h)}, {"magnitude", std::abs(h)}, {"phase", std::arg(h)},
                                     {"unit", sol->outputs[static_cast<size_t>(r)].unit + " per " + sol->inputs[static_cast<size_t>(k)].unit}});
        }
    json orders = json::array();
    for (const auto& d : sol->detail)
        if (d.output.domain == Domain::Acoustic)
            orders.push_back({{"output", d.output.id}, {"direct", std::abs(d.direct)}, {"singleScattering", std::abs(d.singleScattering)},
                              {"multipleScattering", std::abs(d.multipleScattering)}});
    out["signalPaths"] = {{"physical", physicalPaths}, {"scatteringOrders", orders}, {"information", routes},
                          {"note", "physical paths: H(output, input) of the coupled network; information paths: the lowest-latency route of a 64-bit message"}};

    // Node health: declared, and from a run.
    json health = json::array();
    for (const auto& n : s.nodes) {
        json x{{"node", n.identity.id}, {"declaredMode", distributed::nameOf(n.control.mode)}};
        if (const NodeTrace* t = traceIn(rec, n.identity.id); t && !t->mode.empty()) {
            std::map<std::string, double> timeIn;
            for (int m : t->mode)
                timeIn[modeName(m)] += rec->epoch;
            x["finalMode"] = modeName(t->mode.back());
            x["timeInMode"] = timeIn;
            json det = json::array();
            for (const auto& d : rec->detections)
                if (d.node == n.identity.id)
                    det.push_back({{"time", d.time}, {"diagnosis", d.diagnosis}, {"latency", finite(d.latency)}});
            x["detections"] = det;
        }
        health.push_back(x);
    }
    out["nodeHealth"] = {{"nodes", health}, {"faultLog", rec ? json(rec->faultLog) : json::array()},
                         {"note", rec ? "from the run" : "declared modes only: no run"}};

    // Synchronization: the clocks, the loops' stability, and the offsets a run reached.
    json clocks = json::array();
    double lo = kInf, hi = -kInf;
    for (const auto& n : s.nodes) {
        clocks.push_back({{"node", n.identity.id}, {"offset", n.control.clock.offset}, {"driftPpm", n.control.clock.driftPpm},
                          {"jitterRms", n.control.clock.jitterRms}});
        lo = std::min(lo, n.control.clock.offset);
        hi = std::max(hi, n.control.clock.offset);
    }
    std::vector<std::string> order;
    const Eigen::MatrixXd L = informationLaplacian(s, MessageKind::Synchronization, &order);
    const StabilityResult consensus = consensusStability(L, ctx.consensusStep);
    const StabilityResult reference = delayedCorrectionStability(ctx.synchronizationGain, 1);
    json sync{{"clocks", clocks}, {"initialSpread", s.nodes.empty() ? 0.0 : hi - lo},
              {"consensus", {{"step", ctx.consensusStep}, {"established", consensus.established}, {"stable", consensus.stable},
                             {"spectralRadius", consensus.spectralRadius}, {"scope", consensus.scope}}},
              {"reference", {{"gain", ctx.synchronizationGain}, {"delayEpochs", 1}, {"established", reference.established}, {"stable", reference.stable},
                             {"spectralRadius", reference.spectralRadius}, {"scope", reference.scope}}}};
    if (rec && !rec->nodes.empty() && !rec->nodes.front().clockOffset.empty()) {
        double a = kInf, b = -kInf;
        for (const auto& t : rec->nodes) {
            a = std::min(a, t.clockOffset.back());
            b = std::max(b, t.clockOffset.back());
        }
        sync["finalSpread"] = b - a;
    }
    out["synchronization"] = sync;

    // Energy transfer: the network ledger and its statement.
    NetworkLedgerOptions lo_;
    lo_.useful = o.useful;
    const std::string target = !o.target.empty() ? o.target : (s.coordination ? pressureOutputOf(s, s.coordination->target) : std::string());
    if (lo_.useful.empty() && !target.empty()) {
        const std::string node = target.substr(0, target.find('/'));
        if (const Node* tn = s.node(node))
            for (const auto& i : tn->interfaces)
                if (i.domain == Domain::Acoustic)
                    lo_.useful.insert(node + "." + i.id);
    }
    lo_.communicationPower = o.communicationPower;
    if (lo_.communicationPower == 0.0 && rec && !rec->time.empty()) {
        lo_.communicationPower = rec->communicationEnergy / (static_cast<double>(rec->time.size()) * rec->epoch);
        lo_.communicationNote = "the run's communication energy over its duration";
    }
    const accounting::Ledger ledger = networkLedger(*sol, lo_);
    json transfers = json::array();
    for (const auto& e : ledger.exchanges)
        if (e.from.rfind("node:", 0) == 0 || e.to.rfind("node:", 0) == 0)
            transfers.push_back({{"from", e.from}, {"to", e.to}, {"amount", e.amount}, {"category", e.category}, {"note", e.note}});
    out["energyTransfer"] = {{"exchanges", transfers}, {"statement", energyStatement(*sol, lo_).toJson()},
                             {"useful", std::vector<std::string>(lo_.useful.begin(), lo_.useful.end())}, {"unit", "W"}};

    // Objective performance.
    json perf{{"target", target}};
    if (!target.empty()) {
        int row = -1;
        for (size_t r = 0; r < sol->outputs.size(); ++r)
            if (sol->outputs[r].id == target)
                row = static_cast<int>(r);
        if (row >= 0) {
            double optimum = 0.0;
            const std::string tnode = target.substr(0, target.find('/'));
            for (size_t k = 0; k < sol->inputs.size(); ++k) {
                if (sol->inputs[k].node == tnode)
                    continue;
                double m = 0.0;
                if (const Node* n = s.node(sol->inputs[k].node))
                    for (const auto& a : n->control.actuators)
                        if (a.id == sol->inputs[k].actuator)
                            m = a.maximum ? std::abs(*a.maximum) : 0.0;
                optimum += m * std::abs(sol->H(row, static_cast<int>(k)));
            }
            const double now = std::abs(sol->y(row));
            perf["solved"] = {{"pressure", now}, {"optimum", optimum}, {"efficiency", optimum > 0.0 ? json(std::pow(now / optimum, 2)) : json(nullptr)},
                              {"unit", "Pa"}, {"optimumMeans", "every driven node at its declared maximum with the ideal phases (RES-DPS-019)"}};
        }
    }
    if (rec)
        perf["run"] = {{"meanEfficiency", rec->meanEfficiency}, {"finalEfficiency", rec->finalEfficiency}, {"controlEnergy", rec->controlEnergy},
                       {"communicationEnergy", rec->communicationEnergy}};
    json declared = json::array();
    for (const auto& ob : s.objectives)
        declared.push_back({{"id", ob.identity.id}, {"kind", ob.kind}, {"scope", ob.scope}, {"metrics", ob.metrics}, {"sense", ob.sense}});
    perf["objectives"] = declared;
    out["objectivePerformance"] = perf;

    // Fault impact: criticality recalculated on the network (RES-DPS-028).
    if (o.resilience && !target.empty()) {
        auto r = analyzeResilience(s, frequencyHz, target, o.operatingFraction, network);
        out["faultImpact"] = r ? r.value().toJson() : json{{"error", r.message()}};
    } else {
        out["faultImpact"] = {{"note", target.empty() ? "no target output: nothing to recalculate" : "not asked for"}};
    }
    out["scale"] = {{"nodes", s.nodes.size()}, {"couplings", s.couplings.size()}, {"channels", s.channels.size()}, {"inputs", sol->inputs.size()},
                    {"outputs", sol->outputs.size()}, {"ports", sol->ports.size()},
                    {"cost", "one solve of the network operator (a dense linear system over the apertures); the fault impact solves it again once per "
                             "driven node; the routes are Dijkstra over the channels from every node"}};
    out["fidelity"] = sol->fidelity;
    out["assumptions"] = sol->assumptions;
    out["warnings"] = sol->warnings;
    return out;
}

}  // namespace resonant::coupling
