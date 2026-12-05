#include "coupling/DistributedOperations.h"

#include "coupling/DistributedAnalysis.h"
#include "coupling/DistributedCan1.h"
#include "coupling/DistributedLaboratory.h"
#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedFullWave.h"
#include "coupling/DistributedIntegrity.h"
#include "coupling/DistributedMaterials.h"
#include "coupling/DistributedOptimization.h"
#include "coupling/DistributedResilience.h"
#include "coupling/DistributedSession.h"
#include "coupling/DistributedVisualization.h"
#include "laboratory/Sha256.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::coupling {

using distributed::Domain;
using distributed::MessageKind;
using distributed::Node;
using distributed::System;
using nlohmann::json;

namespace {

using R = Result<json>;

json cplx(Complex c) { return json::array({c.real(), c.imag()}); }

// --- the catalogue ---------------------------------------------------------------------------------

json names(std::initializer_list<std::string_view> list)
{
    json a = json::array();
    for (auto s : list)
        a.push_back(std::string(s));
    return a;
}

}  // namespace

json distributedCatalog()
{
    using namespace distributed;
    json kinds = json::array(), domains = json::array(), mechanisms = json::array(), messages = json::array(), transports = json::array(),
         modes = json::array(), fidelities = json::array();
    for (NodeKind k : {NodeKind::AcousticStructure, NodeKind::ElasticProcessor, NodeKind::ResonatorAssembly, NodeKind::MaterialRegion,
                       NodeKind::Metamaterial, NodeKind::SignalProcessor, NodeKind::SensorStation, NodeKind::ActuatorStation, NodeKind::Assembly})
        kinds.push_back(std::string(nameOf(k)));
    for (Domain d : {Domain::Acoustic, Domain::Elastic, Domain::Mechanical, Domain::Thermal, Domain::Electrical, Domain::Electromagnetic, Domain::Information})
        domains.push_back(std::string(nameOf(d)));
    for (Mechanism m : {Mechanism::AcousticPropagation, Mechanism::AcousticWaveguide, Mechanism::ElasticTransmission, Mechanism::MechanicalConnection,
                        Mechanism::SharedStructure, Mechanism::Electrical, Mechanism::Thermal, Mechanism::Electromagnetic, Mechanism::NearField})
        mechanisms.push_back(std::string(nameOf(m)));
    for (MessageKind m : {MessageKind::Measurement, MessageKind::StateEstimate, MessageKind::Synchronization, MessageKind::ObjectiveUpdate,
                          MessageKind::ControlProposal, MessageKind::ConfigurationUpdate, MessageKind::HealthStatus, MessageKind::FaultNotification,
                          MessageKind::Acknowledgment})
        messages.push_back(std::string(nameOf(m)));
    for (Transport t : {Transport::Digital, Transport::Acoustic, Transport::Mechanical, Transport::Hybrid})
        transports.push_back(std::string(nameOf(t)));
    for (OperatingMode m : {OperatingMode::Off, OperatingMode::Standby, OperatingMode::Autonomous, OperatingMode::Coordinated, OperatingMode::Fallback,
                            OperatingMode::Failed})
        modes.push_back(std::string(nameOf(m)));
    for (Fidelity f : {Fidelity::Analytical, Fidelity::ReducedOrder, Fidelity::Lumped, Fidelity::FullWave, Fidelity::Measured, Fidelity::Descriptive})
        fidelities.push_back(std::string(nameOf(f)));
    auto params = [](const std::vector<ParameterSpec>& ps) {
        json a = json::array();
        for (const auto& p : ps)
            a.push_back({{"name", p.name}, {"unit", p.unit}, {"meaning", p.meaning}});
        return a;
    };
    json couplings = json::array(), ports = json::array(), metrics = json::array(), laws = json::array();
    for (const auto& m : couplingModels())
        couplings.push_back({{"id", m.id}, {"mechanism", nameOf(m.mechanism)}, {"domain", nameOf(m.domain)}, {"fidelity", nameOf(m.fidelity)},
                             {"implementation", m.implementation}, {"parameters", params(m.parameters)}, {"status", m.status}, {"limits", m.limits}});
    for (const auto& p : portModels())
        ports.push_back({{"id", p.id}, {"domain", nameOf(p.domain)}, {"implementation", p.implementation}, {"parameters", params(p.parameters)},
                         {"status", p.status}, {"limits", p.limits}, {"material", p.material}});
    for (const auto& m : objectiveMetrics())
        metrics.push_back({{"id", m.id}, {"unit", m.unit}, {"meaning", m.meaning}});
    for (const auto& l : coordinationLaws())
        laws.push_back({{"id", l.id}, {"kind", l.kind}, {"description", l.description}, {"measurements", l.measurements}, {"communication", l.communication}});
    const json faults = json::array({
        {{"kind", "sensor-failure"}, {"names", "node"}, {"effect", "its sensor gives no reading"}},
        {{"kind", "actuator-failure"}, {"names", "node"}, {"effect", "its actuator gives nothing, whatever the command"}},
        {{"kind", "node-shutdown"}, {"names", "node"}, {"effect", "silent, deaf and idle; it restarts at 'until' (recovery)"}},
        {{"kind", "communication-loss"}, {"names", "channel"}, {"effect", "every message on it is lost"}},
        {{"kind", "delayed-information"}, {"names", "channel"}, {"effect", "every message arrives 'value' s late"}},
        {{"kind", "stale-measurements"}, {"names", "channel"}, {"effect", "delayed by 'value' s and flagged stale by the receiver's age check"}},
        {{"kind", "reduced-authority"}, {"names", "node"}, {"effect", "its actuator's maximum times 'value'"}},
        {{"kind", "controller-instability"}, {"names", "node"}, {"effect", "its synchronization gain becomes 'value'"}},
        {{"kind", "coupling-degradation"}, {"names", "coupling"}, {"effect", "the coupling is gone from the physics"}},
        {{"kind", "material-failure"}, {"names", "port (node.interface)"}, {"effect", "its shunt sticks open"}}});
    return {{"format", "resonant.distributed-catalog"},
            {"nodeKinds", kinds},
            {"domains", domains},
            {"mechanisms", mechanisms},
            {"messageKinds", messages},
            {"transports", transports},
            {"modes", modes},
            {"fidelities", fidelities},
            {"couplingModels", couplings},
            {"portModels", ports},
            {"objectiveMetrics", metrics},
            {"objectiveKinds", names({"focus", "route", "suppress", "distribution", "capture", "decouple", "response", "reconfigure"})},
            {"policyKinds", names({"fixed-rule", "state-dependent", "cooperative-rule", "model-predictive", "optimization", "learned"})},
            {"coordinationLaws", laws},
            {"architectures", coordinationArchitectures()},
            {"synchronization", names({"none", "reference", "consensus"})},
            {"modelReferenceKinds", modelReferenceKinds()},
            {"faults", faults},
            {"mediumProperties", {{"density", "kg/m^3"}, {"sound-speed", "m/s"}, {"attenuation", "1/m"}, {"temperature", "K"}}},
            {"edits", names({"setSystem", "addNode", "replaceNode", "removeNode", "positionNode", "setKind", "setMode", "setClock", "addInterface", "setPort",
                             "addSensor", "removeSensor", "addActuator", "removeActuator", "setPolicy", "addCoupling", "replaceCoupling", "removeCoupling",
                             "addChannel", "replaceChannel", "removeChannel", "addRegion", "removeRegion", "addObjective", "replaceObjective",
                             "removeObjective", "setEnvironment", "setCoordination"})},
            {"evaluations", names({"describe", "view", "solve", "sweep", "region", "influence", "inspect", "analyze", "resilience", "energy", "coordinate",
                                   "compareStrategies", "compareOptimization", "stability", "validation", "scene", "export", "replay", "can1",
                                   "laboratory", "integrity"})},
            // Every model with its equations, assumptions, resolution, solver, stability, convergence,
            // fidelity and limitations, and the run's integrity checks (RES-DPS-042).
            {"modelCards", distributedModelCards()},
            {"integrityChecks", distributedIntegrityCheckIds()},
            {"referenceApplications", json::array({json{{"id", "CAN-1"}, {"title", "Cooperative Acoustic Network"}, {"evaluation", "can1"},
                                                        {"experiments", names({"A independent", "B centralized", "C decentralized", "D material-state",
                                                                               "E fault and recovery", "F synchronization"})},
                                                        {"options", Can1Options{}.toJson()}}})},
            {"laboratory", names({"associate", "align", "nodes", "field", "channels", "report", "synthetic"})},
            {"operations", names({"initialize", "start", "pause", "step", "resume", "stop", "reset", "run", "fault", "environment", "move", "mode", "extend",
                                  "status", "record", "inspect", "analyze", "scene"})},
            {"drives", names({"maximum", "focused", "none", "{\"focused\": \"node/sensor\"}", "{\"node/actuator\": phasor}"})},
            {"limitations",
             names({"the network operator is reduced order: compact monopole apertures in a homogeneous free medium, plane-wave ducts, lumped devices; "
                    "walls and obstacles do not reflect",
                    "elastic, thermal, electrical and near-field couplings between separate nodes are interfaces without a solver",
                    "a coordination epoch is a steady state of the operator (quasi-static); no transient wave field between epochs",
                    "a learned policy is declared only: none is trained or validated",
                    "edits of the system act on a running operation only from its next initialization",
                    "the material state is lumped (a strip in the 31 mode per port): no anisotropy or orientation"})}};
}

// --- edits -----------------------------------------------------------------------------------------

namespace {

json normalized(json item)
{
    if (item.is_object() && item.contains("id") && !item.contains("identity"))
        item["identity"] = {{"id", item["id"]}, {"revision", 1}};
    return item;
}

std::string idOf(const json& item)
{
    if (item.contains("identity"))
        return item["identity"].value("id", std::string());
    return item.value("id", std::string());
}

Result<json*> nodeIn(json& doc, const std::string& id)
{
    for (auto& n : doc["nodes"])
        if (idOf(n) == id)
            return &n;
    return Result<json*>::failure("the system has no node '" + id + "'");
}

Status addTo(json& list, const json& item, const std::string& what, bool replace)
{
    const std::string id = idOf(item);
    if (id.empty())
        return Status::failure("the " + what + " needs an id");
    for (auto& x : list)
        if (idOf(x) == id) {
            if (!replace)
                return Status::failure("the system already has a " + what + " '" + id + "' (replace it instead)");
            x = item;
            return Status::success();
        }
    if (replace)
        return Status::failure("the system has no " + what + " '" + id + "' to replace");
    list.push_back(item);
    return Status::success();
}

Status removeFrom(json& list, const std::string& id, const std::string& what)
{
    for (auto it = list.begin(); it != list.end(); ++it)
        if (idOf(*it) == id) {
            list.erase(it);
            return Status::success();
        }
    return Status::failure("the system has no " + what + " '" + id + "'");
}

Status removeById(json& list, const std::string& id, const std::string& what)
{
    for (auto it = list.begin(); it != list.end(); ++it)
        if (it->value("id", std::string()) == id) {
            list.erase(it);
            return Status::success();
        }
    return Status::failure("there is no " + what + " '" + id + "'");
}

}  // namespace

Result<System> editDistributed(const System& system, const json& edit)
{
    using RS = Result<System>;
    if (!edit.is_object())
        return RS::failure("an edit is an object with an \"operation\"");
    const std::string op = edit.value("operation", std::string());
    json doc = system.toJson();
    const json item = normalized(edit.value("item", json()));
    const std::string id = edit.value("id", std::string());
    const std::string node = edit.value("node", std::string());
    Status st = Status::success();
    auto nodeDoc = [&]() -> json* {
        auto n = nodeIn(doc, node);
        if (!n) {
            st = Status::failure(n.message());
            return nullptr;
        }
        return n.value();
    };
    if (op == "setSystem") {
        if (edit.contains("name"))
            doc["name"] = edit["name"];
        if (edit.contains("description"))
            doc["description"] = edit["description"];
    } else if (op == "addNode" || op == "replaceNode") {
        st = addTo(doc["nodes"], item, "node", op == "replaceNode");
    } else if (op == "removeNode") {
        std::vector<std::string> users;
        for (const auto& c : system.couplings)
            if (c.from.node == id || c.to.node == id)
                users.push_back("coupling " + c.identity.id);
        for (const auto& c : system.channels)
            if (c.from == id || std::find(c.to.begin(), c.to.end(), id) != c.to.end())
                users.push_back("channel " + c.identity.id);
        if (system.coordination) {
            const auto& co = *system.coordination;
            bool named = co.central == id || co.target == id;
            for (const auto& g : co.groups)
                named = named || std::find(g.begin(), g.end(), id) != g.end();
            if (named)
                users.push_back("the coordination");
        }
        if (!users.empty()) {
            std::string list;
            for (const auto& u : users)
                list += (list.empty() ? "" : ", ") + u;
            return RS::failure("node '" + id + "' is still named by " + list + ": remove or change those first");
        }
        st = removeFrom(doc["nodes"], id, "node");
    } else if (op == "positionNode") {
        if (json* n = nodeDoc())
            (*n)["position"] = edit.value("position", json());
    } else if (op == "setKind") {
        if (json* n = nodeDoc())
            (*n)["kind"] = edit.value("kind", std::string());
    } else if (op == "setMode") {
        if (json* n = nodeDoc())
            (*n)["control"]["mode"] = edit.value("mode", std::string());
    } else if (op == "setClock") {
        if (json* n = nodeDoc()) {
            const json c = edit.value("clock", json::object());
            json& clock = (*n)["control"]["clock"];
            for (const char* k : {"offset", "driftPpm", "jitterRms"})
                if (c.contains(k))
                    clock[k] = c[k];
        }
    } else if (op == "addInterface") {
        if (json* n = nodeDoc())
            st = addTo((*n)["interfaces"], item, "interface", false);
    } else if (op == "setPort") {
        if (json* n = nodeDoc()) {
            bool found = false;
            for (auto& i : (*n)["interfaces"])
                if (i.value("id", std::string()) == edit.value("interface", std::string())) {
                    found = true;
                    if (edit.value("port", json()).is_null())
                        i.erase("port");
                    else
                        i["port"] = edit["port"];
                }
            if (!found)
                st = Status::failure("node '" + node + "' has no interface '" + edit.value("interface", std::string()) + "'");
        }
    } else if (op == "addSensor" || op == "addActuator") {
        if (json* n = nodeDoc())
            st = addTo((*n)["control"][op == "addSensor" ? "sensors" : "actuators"], edit.value("item", json()), op == "addSensor" ? "sensor" : "actuator",
                       false);
    } else if (op == "removeSensor" || op == "removeActuator") {
        if (json* n = nodeDoc())
            st = removeById((*n)["control"][op == "removeSensor" ? "sensors" : "actuators"], id, op == "removeSensor" ? "sensor" : "actuator");
    } else if (op == "setPolicy") {
        if (json* n = nodeDoc())
            (*n)["control"]["policy"] = edit.value("policy", json());
    } else if (op == "addCoupling" || op == "replaceCoupling") {
        st = addTo(doc["couplings"], item, "coupling", op == "replaceCoupling");
    } else if (op == "removeCoupling") {
        for (const auto& c : system.channels)
            if (std::find(c.couplings.begin(), c.couplings.end(), id) != c.couplings.end())
                return RS::failure("coupling '" + id + "' carries channel " + c.identity.id + ": change the channel first");
        st = removeFrom(doc["couplings"], id, "coupling");
    } else if (op == "addChannel" || op == "replaceChannel") {
        st = addTo(doc["channels"], item, "channel", op == "replaceChannel");
    } else if (op == "removeChannel") {
        st = removeFrom(doc["channels"], id, "channel");
    } else if (op == "addRegion") {
        st = addTo(doc["regions"], edit.value("item", json()), "region", false);
    } else if (op == "removeRegion") {
        st = removeById(doc["regions"], id, "region");
    } else if (op == "addObjective" || op == "replaceObjective") {
        st = addTo(doc["objectives"], item, "objective", op == "replaceObjective");
    } else if (op == "removeObjective") {
        st = removeFrom(doc["objectives"], id, "objective");
    } else if (op == "setEnvironment") {
        if (edit.contains("properties"))
            doc["environment"]["properties"] = edit["properties"];
        if (edit.contains("note"))
            doc["environment"]["note"] = edit["note"];
    } else if (op == "setCoordination") {
        if (edit.value("coordination", json()).is_null())
            doc.erase("coordination");
        else
            doc["coordination"] = edit["coordination"];
    } else {
        return RS::failure("'" + op + "' is not an edit of a distributed system (see the catalog's edits)");
    }
    if (!st)
        return RS::failure(st.message());
    auto changed = System::fromJson(doc);
    if (!changed)
        return RS::failure(changed.message());
    if (Status v = changed.value().validate(); !v)
        return RS::failure(v.message());
    return changed;
}

// --- evaluations -----------------------------------------------------------------------------------

Result<System> requestedSystem(const json& request, const Project* project)
{
    using RS = Result<System>;
    if (request.contains("inline")) {
        auto s = System::fromJson(request["inline"]);
        if (!s)
            return RS::failure(s.message());
        if (Status v = s.value().validate(); !v)
            return RS::failure(v.message());
        return s;
    }
    const std::string id = request.value("system", std::string());
    if (id.empty())
        return RS::failure("name the system (\"system\": an id in the project) or give it (\"inline\": a document)");
    if (!project)
        return RS::failure("no project to find the system '" + id + "' in");
    auto w = distributed::workspaceOf(*project);
    if (!w)
        return RS::failure(w.message());
    if (const System* s = w.value().system(id))
        return *s;
    return RS::failure("the project has no distributed system '" + id + "'");
}

Result<NetworkOptions> requestedNetwork(const System& system, const json& request, const Project* project)
{
    using RN = Result<NetworkOptions>;
    NetworkOptions o;
    bool materials = false;
    for (const auto& n : system.nodes)
        for (const auto& i : n.interfaces)
            materials = materials || (i.port && !i.port->material.empty());
    if (materials) {
        if (!project)
            return RN::failure("the system's material ports need the project's field-programmable materials");
        auto m = networkMaterials(system, *project);
        if (!m)
            return RN::failure(m.message());
        o.materials = m.take();
    }
    const json shunts = request.value("shunts", json::object());
    for (const auto& [port, v] : shunts.items()) {
        FpcmShunt s;
        s.kind = v.value("kind", std::string("open"));
        s.capacitance = v.value("capacitance", 0.0);
        s.resistance = v.value("resistance", 0.0);
        o.shunts[port] = s;
    }
    o.includeAttenuation = request.value("attenuation", true);
    return o;
}

namespace {

Result<double> frequencyOf(const json& request)
{
    const double f = request.value("frequencyHz", 0.0);
    if (!(f > 0.0) || !std::isfinite(f))
        return Result<double>::failure("give the operating frequency (\"frequencyHz\" > 0)");
    return f;
}

std::set<std::string> stringSet(const json& j)
{
    std::set<std::string> out;
    if (j.is_array())
        for (const auto& v : j)
            out.insert(v.get<std::string>());
    return out;
}

// The energy statement of a run with the target's acoustic ports as the useful ones.
std::set<std::string> targetPorts(const System& s)
{
    std::set<std::string> useful;
    if (!s.coordination)
        return useful;
    if (const Node* n = s.node(s.coordination->target))
        for (const auto& i : n->interfaces)
            if (i.domain == Domain::Acoustic)
                useful.insert(n->identity.id + "." + i.id);
    return useful;
}

Result<CoordinationOptions> runOptions(const json& j, const NetworkOptions& network)
{
    auto o = coordinationOptionsFromJson(j);
    if (!o)
        return o;
    o.value().network = network;
    return o;
}

json runSummary(const CoordinationRecord& r, const System& s)
{
    long sent = 0, delivered = 0, lost = 0;
    for (const auto& [id, c] : r.channels) {
        sent += c.sent;
        delivered += c.delivered;
        lost += c.lost;
    }
    return {{"architecture", r.architecture}, {"epochs", r.time.size()}, {"duration", r.time.empty() ? 0.0 : r.time.back() + r.epoch},
            {"meanEfficiency", r.meanEfficiency}, {"finalEfficiency", r.finalEfficiency}, {"targetOptimum", r.targetOptimum},
            {"controlEnergy", r.controlEnergy}, {"communicationEnergy", r.communicationEnergy}, {"radiatedEnergy", r.radiatedEnergy},
            {"messagesSent", sent}, {"messagesDelivered", delivered}, {"messagesLost", lost}, {"detections", r.detections.size()},
            {"decisions", r.decisions.size()}, {"estimationError", r.estimationError}, {"measurementError", r.measurementError},
            {"energy", runEnergyStatement(r, targetPorts(s)).toJson()}, {"warnings", r.warnings}, {"notExecuted", r.notExecuted}};
}

Result<json> studyResults(const System& system, double f, const DriveSpec& drive, const NetworkOptions& network, const json& options)
{
    auto sol = solveNetwork(system, f, drive.drive, network);
    if (!sol)
        return R::failure(sol.message());
    json outputs = json::object();
    for (size_t r = 0; r < sol.value().outputs.size(); ++r)
        outputs[sol.value().outputs[r].id] = cplx(sol.value().y(static_cast<int>(r)));
    const auto& e = sol.value().energy;
    json results{{"outputs", outputs},
                 {"energy", {{"injected", e.injected}, {"radiated", e.radiated}, {"absorbed", e.absorbed}, {"ductLoss", e.ductLoss}, {"residual", e.residual}}}};
    if (!options.is_null() && !options.empty()) {
        auto o = runOptions(options, network);
        if (!o)
            return R::failure(o.message());
        auto run = runCoordination(system, o.value());
        if (!run)
            return R::failure(run.message());
        results["run"] = runSummary(run.value(), system);
        results["run"].erase("warnings");
        results["run"].erase("notExecuted");
        results["run"]["targetTrue"] = run.value().targetTrue;
    }
    return results;
}

// Every number of two result documents compared; the largest relative difference.
double largestDifference(const json& a, const json& b, std::string path, std::string& where)
{
    double worst = 0.0;
    if (a.is_number() && b.is_number()) {
        const double x = a.get<double>(), y = b.get<double>();
        const double d = std::abs(x - y) / std::max({std::abs(x), std::abs(y), 1e-300});
        if (d > worst) {
            worst = d;
            where = path;
        }
        return worst;
    }
    if (a.type() != b.type() || a.size() != b.size()) {
        where = path + " (shape)";
        return std::numeric_limits<double>::infinity();
    }
    if (a.is_object()) {
        for (const auto& [k, v] : a.items()) {
            if (!b.contains(k)) {
                where = path + "." + k + " (missing)";
                return std::numeric_limits<double>::infinity();
            }
            std::string w;
            const double d = largestDifference(v, b[k], path + "." + k, w);
            if (d > worst) {
                worst = d;
                where = w;
            }
        }
    } else if (a.is_array()) {
        for (size_t i = 0; i < a.size(); ++i) {
            std::string w;
            const double d = largestDifference(a[i], b[i], path + "[" + std::to_string(i) + "]", w);
            if (d > worst) {
                worst = d;
                where = w;
            }
        }
    }
    return worst;
}

}  // namespace

Result<json> evaluateDistributed(const json& request, const Project* project)
{
    if (!request.is_object())
        return R::failure("an evaluation is an object with an \"operation\"");
    const std::string op = request.value("operation", std::string());
    if (op == "can1") {
        // CAN-1, the reference study (RES-DPS-040, -041): the options' changes to the reference, on a stored system.
        if (!project)
            return R::failure("CAN-1 runs on a system stored in the project");
        json options = request.value("options", json::object());
        if (request.contains("system") && request["system"].is_string())
            options["system"] = request["system"];
        auto o = can1OptionsFromJson(options);
        if (!o)
            return R::failure(o.message());
        auto study = runCan1(*project, o.value());
        if (!study)
            return R::failure(study.message());
        return json{{"operation", op}, {"result", study.value().toJson()}};
    }
    if (op == "laboratory") {
        // Measurements of the nodes against the network models (RES-DPS-038, -039).
        auto r = distributedLaboratory(request, project);
        if (!r)
            return R::failure(r.message());
        return json{{"operation", op}, {"result", r.value()}};
    }
    if (op == "replay") {
        const json study = request.value("study", json());
        if (study.value("format", std::string()) != kDistributedStudyFormat)
            return R::failure("not a distributed study (format " + std::string(kDistributedStudyFormat) + ")");
        auto s = System::fromJson(study.value("system", json()));
        if (!s)
            return R::failure(s.message());
        const json inputs = study.value("inputs", json::object());
        auto network = requestedNetwork(s.value(), inputs, project);
        if (!network)
            return R::failure(network.message());
        DriveSpec drive;
        const json phasors = inputs.value("drive", json::object());
        for (const auto& [id, v] : phasors.items())
            drive.drive[id] = Complex(v[0].get<double>(), v[1].get<double>());
        auto results = studyResults(s.value(), inputs.value("frequencyHz", 0.0), drive, network.value(), inputs.value("options", json()));
        if (!results)
            return R::failure(results.message());
        std::string where;
        const double worst = largestDifference(study.value("results", json()), results.value(), "results", where);
        const bool sameModel = study.value("models", json()).value("network", std::string()) == kDistributedNetworkModelVersion;
        return json{{"reproduced", worst <= 1e-9}, {"largestRelativeDifference", worst}, {"where", where}, {"sameModelVersion", sameModel},
                    {"key", laboratory::sha256Hex(study.value("system", json()).dump() + inputs.dump()).substr(0, 16)},
                    {"results", results.value()}};
    }
    auto sys = requestedSystem(request, project);
    if (!sys)
        return R::failure(sys.message());
    const System& s = sys.value();
    auto network = requestedNetwork(s, request, project);
    if (!network)
        return R::failure(network.message());
    const NetworkOptions& net = network.value();
    json out{{"operation", op}, {"system", s.identity.id}, {"revision", s.identity.revision}};
    auto driveOf = [&](double f) { return networkDrive(s, f, request.value("drive", json()), net); };

    if (op == "describe") {
        json relations = json::object();
        for (size_t a = 0; a < s.nodes.size(); ++a)
            for (size_t b = a + 1; b < s.nodes.size(); ++b)
                relations[s.nodes[a].identity.id + " | " + s.nodes[b].identity.id] =
                    distributed::nameOf(distributed::relation(s, s.nodes[a].identity.id, s.nodes[b].identity.id));
        json nodes = json::array();
        for (const auto& n : s.nodes)
            nodes.push_back({{"id", n.identity.id}, {"name", n.name}, {"kind", distributed::nameOf(n.kind)}, {"position", {n.position.x(), n.position.y(), n.position.z()}},
                             {"mode", distributed::nameOf(n.control.mode)}, {"communicates", n.communicates()}, {"sensors", n.control.sensors.size()},
                             {"actuators", n.control.actuators.size()}, {"policy", n.control.policy ? n.control.policy->controlLaw : std::string()}});
        out["result"] = {{"valid", true},
                         {"name", s.name},
                         {"nodes", nodes},
                         {"counts", {{"nodes", s.nodes.size()}, {"couplings", s.couplings.size()}, {"channels", s.channels.size()},
                                     {"regions", s.regions.size()}, {"objectives", s.objectives.size()}}},
                         {"relations", relations},
                         {"coordination", s.coordination ? json{{"architecture", s.coordination->architecture}, {"central", s.coordination->central},
                                                                {"target", s.coordination->target}, {"groups", s.coordination->groups}}
                                                         : json(nullptr)},
                         {"unresolvedReferences", project ? json(distributed::unresolvedReferences(s, *project)) : json("no project")},
                         {"document", s.toJson()}};
        return out;
    }
    if (op == "view") {
        auto f = networkFilterFromJson(request.value("filter", json()));
        if (!f)
            return R::failure(f.message());
        out["result"] = filterNetwork(s, f.value()).toJson();
        return out;
    }
    if (op == "stability") {
        const std::string kind = request.value("kind", std::string("reference"));
        StabilityResult st;
        if (kind == "reference") {
            st = delayedCorrectionStability(request.value("gain", 1.0), request.value("delay", 1));
        } else if (kind == "consensus") {
            std::vector<std::string> order;
            st = consensusStability(informationLaplacian(s, MessageKind::Synchronization, &order), request.value("step", 0.3));
            out["order"] = order;
        } else {
            return R::failure("stability: kind is reference or consensus");
        }
        json roots = json::array();
        for (const auto& r : st.roots)
            roots.push_back(cplx(r));
        out["result"] = {{"established", st.established}, {"stable", st.stable}, {"spectralRadius", st.spectralRadius}, {"roots", roots}, {"scope", st.scope}};
        return out;
    }
    if (op == "integrity") {
        auto o = runOptions(request.value("options", json::object()), net);
        if (!o)
            return R::failure(o.message());
        DistributedIntegrityOptions io;
        io.run = request.value("run", true);
        auto r = checkDistributedIntegrity(s, o.value(), io);
        if (!r)
            return R::failure(r.message());
        out["result"] = r.take();
        return out;
    }
    if (op == "coordinate" || op == "compareStrategies") {
        auto base = runOptions(request.value("options", json::object()), net);
        if (!base)
            return R::failure(base.message());
        if (op == "coordinate") {
            auto run = runCoordination(s, base.value());
            if (!run)
                return R::failure(run.message());
            out["result"] = {{"summary", runSummary(run.value(), s)}, {"record", run.value().toJson()}};
            return out;
        }
        const json variants = request.value("variants", json::array());
        if (!variants.is_array() || variants.empty())
            return R::failure("compareStrategies: give the variants ([{\"name\", \"edits\", \"options\"}])");
        json rows = json::array();
        for (const auto& v : variants) {
            System variant = s;
            for (const auto& e : v.value("edits", json::array())) {
                auto changed = editDistributed(variant, e);
                if (!changed)
                    return R::failure("variant " + v.value("name", std::string()) + ": " + changed.message());
                variant = changed.take();
            }
            json merged = toJson(base.value());
            const json overrides = v.value("options", json::object());
            for (const auto& [k, x] : overrides.items())
                merged[k] = x;
            auto o = runOptions(merged, net);
            if (!o)
                return R::failure("variant " + v.value("name", std::string()) + ": " + o.message());
            auto run = runCoordination(variant, o.value());
            if (!run)
                return R::failure("variant " + v.value("name", std::string()) + ": " + run.message());
            json row = runSummary(run.value(), variant);
            row["name"] = v.value("name", std::string());
            row["edits"] = v.value("edits", json::array());
            row["options"] = v.value("options", json::object());
            rows.push_back(row);
        }
        out["result"] = {{"variants", rows},
                         {"measures", "the same for every variant: efficiency against the coherent optimum, control and communication energy, messages, "
                                      "detections and the run's energy statement (RES-DPS-019, -031)"},
                         {"note", "variants that edit couplings, ports or positions change the physics as well as the strategy; their edits are listed"}};
        return out;
    }
    if (op == "validation") {
        // What is checked and how: the description's rules, the references, the energy balance with the
        // far-field integral, the reduced-order statement, and on request the full-wave reference.
        out["result"]["description"] = {{"valid", true}, {"rules", "RES-DPS-002..007 (System::validate)"}};
        out["result"]["unresolvedReferences"] = project ? json(distributed::unresolvedReferences(s, *project)) : json("no project");
        auto f = frequencyOf(request);
        if (!f) {
            out["result"]["network"] = "no frequency: the network checks are not run";
            return out;
        }
        auto d = driveOf(f.value());
        if (!d)
            return R::failure(d.message());
        auto sol = solveNetwork(s, f.value(), d.value().drive, net);
        if (!sol)
            return R::failure(sol.message());
        const auto& e = sol.value().energy;
        json balance{{"injected", e.injected}, {"radiated", e.radiated}, {"absorbed", e.absorbed}, {"ductLoss", e.ductLoss}, {"residual", e.residual},
                     {"relativeResidual", e.injected > 0.0 ? std::abs(e.residual) / e.injected : 0.0}};
        if (e.farFieldComparable) {
            const double far = farFieldPower(sol.value(), 50.0 * sol.value().medium.soundSpeed / f.value());
            balance["farField"] = {{"radiated", e.radiated}, {"farFieldIntegral", far}, {"relativeDifference", e.radiated > 0.0 ? std::abs(far - e.radiated) / e.radiated : 0.0},
                                   {"radius", 50.0 * sol.value().medium.soundSpeed / f.value()}};
        } else {
            balance["farField"] = "not comparable: some pair of radiating apertures is uncoupled, a coupling is one-way, or the medium attenuates";
        }
        out["result"]["energyBalance"] = balance;
        out["result"]["reducedOrder"] = {{"fidelity", sol.value().fidelity}, {"assumptions", sol.value().assumptions}, {"warnings", sol.value().warnings},
                                         {"independentResponseError", sol.value().independentResponseError},
                                         {"singleScatteringError", sol.value().singleScatteringError}, {"notComputed", sol.value().notComputed}};
        if (request.value("fullWave", false)) {
            FullWaveOptions fo;
            fo.cellsPerWavelength = request.value("cellsPerWavelength", 12.0);
            for (const auto& p : request.value("fieldPoints", json::array()))
                fo.fieldPoints.push_back(Vec3(p[0].get<double>(), p[1].get<double>(), p[2].get<double>()));
            auto fw = fullWaveCheck(s, f.value(), d.value().drive, fo);
            out["result"]["fullWave"] = fw ? fw.value().toJson() : json{{"refused", fw.message()}};
        } else {
            out["result"]["fullWave"] = "not run (ask with \"fullWave\": true; it is a transient FDTD run and costly)";
        }
        out["result"]["references"] = "the network operator's closed-form checks are in the registry of tests/core/test_reference_results.cpp";
        return out;
    }
    if (op == "compareOptimization") {
        auto f = frequencyOf(request);
        if (!f)
            return R::failure(f.message());
        OptimizationStudyOptions o;
        o.target = request.value("target", s.coordination ? pressureOutputOf(s, s.coordination->target) : std::string());
        o.protectedOutput = request.value("protectedOutput", std::string());
        o.fraction = request.value("fraction", 1.0);
        o.budget = request.value("budget", 400);
        o.starts = request.value("starts", 3);
        o.seed = request.value("seed", std::uint64_t{1});
        o.iterations = request.value("iterations", 300);
        o.failNode = request.value("failNode", std::string());
        o.clockSigma = request.value("clockSigma", 0.0);
        auto c = compareOptimization(s, f.value(), o, net);
        if (!c)
            return R::failure(c.message());
        out["result"] = c.value().toJson();
        return out;
    }

    // Everything below works on a solved steady state.
    auto f = frequencyOf(request);
    if (!f)
        return R::failure(f.message());
    if (op == "sweep") {
        std::vector<double> fs;
        for (const auto& x : request.value("frequencies", json::array()))
            fs.push_back(x.get<double>());
        if (fs.empty())
            return R::failure("sweep: give the frequencies (Hz)");
        auto d = driveOf(fs.front());
        if (!d)
            return R::failure(d.message());
        auto sw = sweepNetwork(s, fs, d.value().drive, net);
        if (!sw)
            return R::failure(sw.message());
        json outputs = json::object();
        for (const auto& sol : sw.value())
            for (size_t r = 0; r < sol.outputs.size(); ++r)
                outputs[sol.outputs[r].id].push_back(std::abs(sol.y(static_cast<int>(r))));
        out["result"] = {{"frequencies", fs}, {"magnitude", outputs}, {"drive", d.value().description}};
        return out;
    }
    auto d = driveOf(f.value());
    if (!d)
        return R::failure(d.message());
    const auto& drive = d.value().drive;
    out["drive"] = d.value().description;
    std::vector<Vec3> points;
    for (const auto& p : request.value("fieldPoints", json::array()))
        points.push_back(Vec3(p[0].get<double>(), p[1].get<double>(), p[2].get<double>()));
    NetworkOptions withPoints = net;
    withPoints.fieldPoints = points;
    if (op == "solve") {
        auto sol = solveNetwork(s, f.value(), drive, withPoints);
        if (!sol)
            return R::failure(sol.message());
        out["result"] = sol.value().toJson();
        return out;
    }
    if (op == "region") {
        auto r = analyzeRegion(s, request.value("region", std::string()), f.value(), drive, request.value("samples", 3), net);
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value().toJson();
        return out;
    }
    if (op == "influence") {
        auto r = portInfluence(s, f.value(), drive, net);
        if (!r)
            return R::failure(r.message());
        json list = json::array();
        for (const auto& p : r.value())
            list.push_back({{"port", p.port}, {"change", p.change}, {"outputs", p.outputs}, {"with", p.with}, {"without", p.without}, {"changeDb", p.changeDb},
                            {"injectedWith", p.injectedWith}, {"injectedWithout", p.injectedWithout}});
        out["result"] = list;
        return out;
    }
    if (op == "resilience") {
        const std::string target = request.value("target", s.coordination ? pressureOutputOf(s, s.coordination->target) : std::string());
        auto r = analyzeResilience(s, f.value(), target, request.value("operatingFraction", 0.5), net);
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value().toJson();
        return out;
    }
    if (op == "energy") {
        auto sol = solveNetwork(s, f.value(), drive, net);
        if (!sol)
            return R::failure(sol.message());
        NetworkLedgerOptions lo;
        lo.useful = stringSet(request.value("useful", json::array()));
        if (lo.useful.empty())
            lo.useful = targetPorts(s);
        lo.communicationPower = request.value("communicationPower", 0.0);
        DistributedSceneOptions so;
        so.frequencyHz = f.value();
        so.solution = &sol.value();
        so.wave = false;
        so.useful = lo.useful;
        so.communicationPower = lo.communicationPower;
        so.driveDescription = d.value().description;
        auto scene = distributedScene(s, so);
        out["result"] = {{"statement", energyStatement(sol.value(), lo).toJson()}, {"ledger", networkLedger(sol.value(), lo).toJson()},
                         {"pathway", scene ? scene.value().toJson()["pathway"] : json(nullptr)},
                         {"useful", std::vector<std::string>(lo.useful.begin(), lo.useful.end())}};
        return out;
    }
    // inspect, analyze, scene and export may include a run.
    std::optional<CoordinationRecord> record;
    std::optional<CoordinationEngine> engine;
    if (request.contains("run")) {
        auto o = runOptions(request["run"], net);
        if (!o)
            return R::failure(o.message());
        auto e = CoordinationEngine::create(s, o.value());
        if (!e)
            return R::failure(e.message());
        engine.emplace(e.take());
        while (!engine->finished())
            if (Status st = engine->step(); !st)
                return R::failure(st.message());
        record = engine->record();
    }
    // With a run, the network shown is the run's last true field; otherwise the steady state of the drive.
    std::optional<NetworkSolution> solved;
    const NetworkSolution* sol = engine && engine->lastField() ? engine->lastField() : nullptr;
    if (!sol) {
        auto x = solveNetwork(s, f.value(), drive, net);
        if (!x)
            return R::failure(x.message());
        solved = x.take();
        sol = &*solved;
    }
    InspectionContext ctx;
    ctx.solution = sol;
    ctx.record = record ? &*record : nullptr;
    ctx.project = project;
    ctx.network = &net;
    if (op == "inspect") {
        auto r = inspectNode(s, request.value("node", std::string()), ctx);
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value();
        return out;
    }
    if (op == "analyze") {
        AnalysisOptions ao;
        ao.target = request.value("target", std::string());
        ao.resilience = request.value("resilience", true);
        ao.operatingFraction = request.value("operatingFraction", 0.5);
        ao.useful = stringSet(request.value("useful", json::array()));
        ao.communicationPower = request.value("communicationPower", 0.0);
        if (record) {
            ctx.synchronizationGain = engine->options().synchronizationGain;
            ctx.consensusStep = engine->options().consensusStep;
        }
        auto r = analyzeNetwork(s, f.value(), drive, ctx, ao);
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value();
        return out;
    }
    if (op == "scene") {
        DistributedSceneOptions so;
        so.frequencyHz = f.value();
        so.drive = drive;
        so.driveDescription = record ? "the run's last epoch" : d.value().description;
        so.network = net;
        so.solution = sol;
        so.physical = engine ? &engine->physicalSystem() : nullptr;
        so.record = ctx.record;
        so.wave = request.value("wave", true);
        so.useful = targetPorts(s);
        if (request.contains("plane")) {
            auto p = fieldPlaneFromJson(request["plane"]);
            if (!p)
                return R::failure(p.message());
            so.plane = p.value();
        }
        if (request.contains("switching")) {
            const json& sw = request["switching"];
            SwitchingView v;
            v.port = sw.value("port", std::string());
            auto shunt = [](const json& j) {
                FpcmShunt x;
                x.kind = j.value("kind", std::string("open"));
                x.capacitance = j.value("capacitance", 0.0);
                x.resistance = j.value("resistance", 0.0);
                return x;
            };
            v.from = shunt(sw.value("from", json::object()));
            v.to = shunt(sw.value("to", json::object()));
            v.duration = sw.value("duration", 0.0);
            v.samples = sw.value("samples", 40);
            so.switching = v;
        }
        auto scene = distributedScene(s, so);
        if (!scene)
            return R::failure(scene.message());
        out["result"] = scene.value().toJson(request.value("values", false));
        return out;
    }
    if (op == "export") {
        json inputs{{"frequencyHz", f.value()}, {"drive", json::object()}, {"options", request.value("options", json())},
                    {"shunts", request.value("shunts", json::object())}, {"attenuation", net.includeAttenuation}};
        for (const auto& [id, c] : drive)
            inputs["drive"][id] = cplx(c);
        auto results = studyResults(s, f.value(), d.value(), net, inputs["options"]);
        if (!results)
            return R::failure(results.message());
        const json system = s.toJson();
        out["result"] = {{"format", kDistributedStudyFormat},
                         {"version", 1},
                         {"system", system},
                         {"inputs", inputs},
                         {"driveDescription", d.value().description},
                         {"models", {{"network", kDistributedNetworkModelVersion}, {"engine", "coupling.CoordinationEngine (RES-DPS-034)"}}},
                         {"key", laboratory::sha256Hex(system.dump() + inputs.dump()).substr(0, 16)},
                         {"results", results.value()},
                         {"reproduce", "evaluate {\"operation\": \"replay\", \"study\": <this document>}: the same system, inputs and seeds give the same "
                                       "results with the same model version"}};
        return out;
    }
    return R::failure("'" + op + "' is not an evaluation of a distributed system (see the catalog's evaluations)");
}

}  // namespace resonant::coupling
