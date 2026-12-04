// Distributed physical systems as a service (REQ-CHAT-20261128-178, RES-DPS-037, ADR-000303): the
// systems a project keeps, every evaluation and edit by name, and the network operations. Evaluations
// read the project and change nothing; every edit is an undoable change of the project, made by the
// same core functions - and checks - as the studio's. An operation is a run held by this service for
// the session (it is not project data); its system is the one stored when it was initialized.
#include "services/Services.h"

#include "coupling/DistributedAnalysis.h"
#include "coupling/DistributedOperations.h"
#include "coupling/DistributedSession.h"
#include "coupling/DistributedVisualization.h"
#include "distributed/DistributedSystem.h"
#include "project/ProjectSerializer.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::services {

using nlohmann::json;
using namespace distributed;

DistributedSystemService::DistributedSystemService(Session& s) : s_(s) {}
DistributedSystemService::~DistributedSystemService() = default;

Outcome<Mutation> DistributedSystemService::change(const CallContext& c, const std::string& operation, const std::string& description,
                                                   const std::function<Outcome<bool>(Project&)>& apply)
{
    if (auto a = s_.authorize(c, Permission::Modify); !a)
        return a.error();
    auto copy = deserializeProject(serializeProject(s_.project()));
    if (!copy)
        return ServiceError::make(ErrorCode::Internal, "the project could not be copied: " + copy.message());
    Project& changed = *copy.value().project;
    auto ok = apply(changed);
    if (!ok)
        return ok.error();
    return s_.applyCopy(c, operation, changed, description);
}

namespace {

Outcome<Workspace> workspace(const Project& p)
{
    auto w = workspaceOf(p);
    if (!w)
        return invalid(w.message(), "project");
    return w.take();
}

Outcome<bool> store(Project& p, Workspace w)
{
    if (Status st = storeWorkspace(p, w); !st)
        return invalid(st.message(), "system");
    return true;
}

Outcome<bool> replace(Project& p, const System& s)
{
    auto w = workspace(p);
    if (!w)
        return w.error();
    Workspace ws = w.value();
    bool found = false;
    for (auto& x : ws.systems)
        if (x.identity.id == s.identity.id) {
            x = s;
            found = true;
        }
    if (!found)
        ws.systems.push_back(s);
    return store(p, ws);
}

std::string name(const System& s) { return s.name.empty() ? s.identity.id : s.name; }

}  // namespace

Outcome<json> DistributedSystemService::catalog(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    return coupling::distributedCatalog();
}

Outcome<json> DistributedSystemService::systems(const CallContext& c)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto w = workspace(s_.project());
    if (!w)
        return w.error();
    json list = json::array();
    for (const System& s : w.value().systems)
        list.push_back(s.toJson());
    return json{{"systems", list}};
}

Outcome<json> DistributedSystemService::evaluate(const CallContext& c, const json& request)
{
    if (auto a = s_.authorize(c, Permission::Read); !a)
        return a.error();
    auto r = coupling::evaluateDistributed(request, &s_.project());
    if (!r)
        return invalid(r.message(), "request");
    return r.take();
}

Outcome<Mutation> DistributedSystemService::setSystem(const CallContext& c, const json& document)
{
    auto s = System::fromJson(document);
    if (!s)
        return invalid(s.message(), "system");
    if (Status v = s.value().validate(); !v)
        return invalid(v.message(), "system");
    const System value = s.take();
    return change(c, "DistributedSystemService.SetSystem", "Set distributed system " + name(value), [value](Project& p) { return replace(p, value); });
}

Outcome<Mutation> DistributedSystemService::deleteSystem(const CallContext& c, const std::string& id)
{
    if (id.empty())
        return invalid("name the system to delete", "system_id");
    auto m = change(c, "DistributedSystemService.DeleteSystem", "Delete distributed system " + id, [id](Project& p) -> Outcome<bool> {
        auto w = workspace(p);
        if (!w)
            return w.error();
        Workspace ws = w.value();
        const auto before = ws.systems.size();
        ws.systems.erase(std::remove_if(ws.systems.begin(), ws.systems.end(), [&](const System& s) { return s.identity.id == id; }), ws.systems.end());
        if (ws.systems.size() == before)
            return ServiceError::make(ErrorCode::NotFound, "the project has no distributed system '" + id + "'");
        return store(p, ws);
    });
    if (m)
        operations_.erase(id);
    return m;
}

Outcome<Mutation> DistributedSystemService::edit(const CallContext& c, const json& request)
{
    const std::string id = request.value("system", std::string());
    const std::string op = request.value("operation", std::string());
    return change(c, "DistributedSystemService.EditSystem", "Edit distributed system " + id + " (" + op + ")", [id, request](Project& p) -> Outcome<bool> {
        auto w = workspace(p);
        if (!w)
            return w.error();
        const System* s = w.value().system(id);
        if (!s)
            return ServiceError::make(ErrorCode::NotFound, "the project has no distributed system '" + id + "'");
        auto edited = coupling::editDistributed(*s, request);
        if (!edited)
            return invalid(edited.message(), "edit");
        auto r = edited.take();
        r.identity.revision = s->identity.revision + 1;
        return replace(p, r);
    });
}

const coupling::NetworkOperation* DistributedSystemService::operation(const std::string& system) const
{
    const auto it = operations_.find(system);
    return it == operations_.end() ? nullptr : it->second.get();
}

Outcome<json> DistributedSystemService::operate(const CallContext& c, const json& request)
{
    using coupling::NetworkOperation;
    const std::string action = request.value("action", std::string());
    static const std::set<std::string> reads{"status", "record", "inspect", "analyze", "scene"};
    if (auto a = s_.authorize(c, reads.count(action) ? Permission::Read : Permission::Modify); !a)
        return a.error();
    const std::string id = request.value("system", std::string());
    if (id.empty())
        return invalid("name the system whose network to operate", "system");
    auto fail = [](const std::string& m) -> Outcome<json> { return invalid(m, "action"); };

    if (action == "initialize") {
        auto s = coupling::requestedSystem(json{{"system", id}}, &s_.project());
        if (!s)
            return invalid(s.message(), "system");
        auto net = coupling::requestedNetwork(s.value(), request, &s_.project());
        if (!net)
            return invalid(net.message(), "shunts");
        auto o = coupling::coordinationOptionsFromJson(request.value("options", json::object()));
        if (!o)
            return invalid(o.message(), "options");
        o.value().network = net.take();
        auto op = std::make_unique<NetworkOperation>();
        if (Status st = op->initialize(s.value(), o.value()); !st)
            return fail(st.message());
        operations_[id] = std::move(op);
        return json{{"action", action}, {"status", operations_[id]->status()}};
    }
    const auto it = operations_.find(id);
    if (it == operations_.end())
        return ServiceError::make(ErrorCode::NotFound, "no network operation of '" + id + "' is initialized (action \"initialize\" first)");
    NetworkOperation& op = *it->second;
    const double now = op.simulatedTime();
    json result = nullptr;
    // Start and resume can advance in the same call: {"until": s} or {"epochs": n} or {"toEnd": true}; the call
    // returns with the run paused there (or stopped at its planned end). Without them only the state changes.
    auto advance = [&]() -> Status {
        Result<long> done = 0L;
        if (request.contains("until"))
            done = op.runUntil(request["until"].get<double>());
        else if (request.contains("epochs"))
            done = op.step(request["epochs"].get<long>());
        else if (request.value("toEnd", false))
            done = op.step(std::max<long>(1, op.epochs() - op.epoch()));
        else
            return Status::success();
        if (!done)
            return Status::failure(done.message());
        result = {{"epochsComputed", done.value()}};
        if (op.state() == coupling::OperationState::Running)
            return op.pause();
        return Status::success();
    };
    Status st = Status::success();
    if (action == "start") {
        st = op.start();
        if (st)
            st = advance();
    } else if (action == "resume") {
        st = op.resume();
        if (st)
            st = advance();
    } else if (action == "pause") {
        st = op.pause();
    } else if (action == "step") {
        auto done = op.step(request.value("epochs", 1L));
        if (!done)
            st = Status::failure(done.message());
        else
            result = {{"epochsComputed", done.value()}};
    } else if (action == "run") {
        if (!request.contains("until"))
            return invalid("run: give the simulated time to run to (\"until\", s)", "until");
        auto done = op.runUntil(request["until"].get<double>());
        if (!done)
            st = Status::failure(done.message());
        else
            result = {{"epochsComputed", done.value()}};
    } else if (action == "stop") {
        st = op.stop();
    } else if (action == "reset") {
        st = op.reset();
    } else if (action == "extend") {
        st = op.extend(request.value("duration", 0.0));
    } else if (action == "fault") {
        json f = request.value("fault", json::object());
        if (!f.contains("time"))
            f["time"] = now;
        if (f.contains("duration")) {
            f["until"] = f["time"].get<double>() + f["duration"].get<double>();
            f.erase("duration");
        }
        auto fault = coupling::faultFromJson(f);
        st = fault ? op.injectFault(fault.value()) : Status::failure(fault.message());
    } else if (action == "environment") {
        json e{{"time", request.value("time", now)}, {"properties", request.value("properties", json::object())}, {"note", request.value("note", std::string())}};
        auto change = coupling::environmentChangeFromJson(e);
        st = change ? op.changeEnvironment(change.value()) : Status::failure(change.message());
    } else if (action == "move") {
        const json p = request.value("position", json::array());
        if (!p.is_array() || p.size() != 3)
            return invalid("move: a position [x, y, z] (m)", "position");
        st = op.moveNode({request.value("time", now), request.value("node", std::string()), Vec3(p[0].get<double>(), p[1].get<double>(), p[2].get<double>())});
    } else if (action == "mode") {
        json m{{"time", request.value("time", now)}, {"node", request.value("node", std::string())}, {"mode", request.value("mode", std::string())},
               {"reason", request.value("reason", std::string())}};
        auto change = coupling::modeChangeFromJson(m);
        st = change ? op.setMode(change.value()) : Status::failure(change.message());
    } else if (action == "status") {
    } else if (action == "record") {
        if (!op.engine())
            return fail("no run");
        const auto r = op.engine()->record();
        result = r.toJson();
    } else if (action == "inspect" || action == "analyze" || action == "scene") {
        if (!op.engine() || !op.system())
            return fail("no run");
        const auto record = op.engine()->record();
        const coupling::NetworkSolution* field = op.engine()->lastField();
        std::optional<coupling::NetworkSolution> own;
        if (!field) {
            auto solved = coupling::solveNetwork(op.engine()->physicalSystem(), op.options().frequencyHz, {}, op.options().network);
            if (!solved)
                return fail(solved.message());
            own = solved.take();
            field = &*own;
        }
        coupling::InspectionContext ctx;
        ctx.solution = field;
        ctx.record = record.time.empty() ? nullptr : &record;
        ctx.project = &s_.project();
        ctx.network = &op.options().network;
        ctx.synchronizationGain = op.options().synchronizationGain;
        ctx.consensusStep = op.options().consensusStep;
        if (action == "inspect") {
            auto r = coupling::inspectNode(*op.system(), request.value("node", std::string()), ctx);
            if (!r)
                return invalid(r.message(), "node");
            result = r.take();
        } else if (action == "analyze") {
            coupling::AnalysisOptions ao;
            ao.target = request.value("target", std::string());
            ao.resilience = request.value("resilience", true);
            auto r = coupling::analyzeNetwork(op.engine()->physicalSystem(), op.options().frequencyHz, {}, ctx, ao);
            if (!r)
                return fail(r.message());
            result = r.take();
        } else {
            coupling::DistributedSceneOptions so;
            so.frequencyHz = op.options().frequencyHz;
            so.network = op.options().network;
            so.solution = field;
            so.physical = &op.engine()->physicalSystem();
            so.record = ctx.record;
            so.driveDescription = ctx.record ? "the actuators' outputs of the run's last epoch" : "no epoch yet: the passive network";
            so.wave = request.value("wave", true);
            if (request.contains("plane")) {
                auto p = coupling::fieldPlaneFromJson(request["plane"]);
                if (!p)
                    return invalid(p.message(), "plane");
                so.plane = p.value();
            }
            auto scene = coupling::distributedScene(*op.system(), so);
            if (!scene)
                return fail(scene.message());
            result = scene.value().toJson(request.value("values", false));
        }
    } else {
        return invalid("'" + action + "' is not an action of a network operation (see the catalog's operations)", "action");
    }
    if (!st)
        return fail(st.message());
    return json{{"action", action}, {"status", op.status()}, {"result", result}};
}

}  // namespace resonant::services
