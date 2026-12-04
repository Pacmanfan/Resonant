#include "coupling/DistributedCan1.h"

#include "acoustics/FocusMetrics.h"
#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedMaterials.h"
#include "coupling/DistributedOptimization.h"
#include "coupling/DistributedResilience.h"
#include "coupling/DistributedSensing.h"
#include "project/Project.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;
using distributed::System;

namespace {

constexpr double kPi = std::numbers::pi;

std::string num(double v, int digits = 3)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.*g", digits, v);
    return b;
}

Status cancelled(JobContext* context)
{
    if (context && context->cancelRequested())
        return Status::failure("cancelled");
    return Status::success();
}

void progress(JobContext* context, double fraction, const std::string& message)
{
    if (context)
        context->reportProgress(fraction, message);
}

std::string nodeOf(const std::string& id) { return id.substr(0, id.find('/')); }

Can1Experiment experiment(const std::string& id, const std::string& title)
{
    Can1Experiment e;
    e.id = id;
    e.title = title;
    return e;
}

// The policy of a node set to a law (the declaration otherwise kept).
void setPolicy(distributed::Node& n, const std::string& law, const std::string& kind, double rate, std::vector<distributed::MessageKind> sends)
{
    distributed::PolicyDeclaration p = n.control.policy.value_or(distributed::PolicyDeclaration{});
    p.id = law;
    p.controlLaw = law;
    p.kind = kind;
    p.updateRateHz = rate;
    p.sends = std::move(sends);
    p.status = "implemented";
    if (p.failureBehaviour.empty())
        p.failureBehaviour = "holds its last command";
    n.control.policy = p;
}

struct RunSummary {
    double finalEfficiency = 0.0, meanEfficiency = 0.0, convergence = -1.0, minimumEfficiency = 0.0;
    long messages = 0;
    double latency = 0.0, communicationEnergy = 0.0, controlEnergy = 0.0, syncError = 0.0;
    std::map<std::string, Complex> drive;
    json toJson() const
    {
        return {{"finalEfficiency", finalEfficiency},
                {"meanEfficiency", meanEfficiency},
                {"convergenceTime", convergence},
                {"messages", messages},
                {"meanLatency", latency},
                {"communicationEnergy", communicationEnergy},
                {"controlEnergy", controlEnergy},
                {"synchronizationError", syncError},
                {"units", {{"time", "s"}, {"energy", "J"}}}};
    }
};

double efficiencyAt(const CoordinationRecord& r, size_t i)
{
    return i < r.optimum.size() && r.optimum[i] > 0.0 ? std::pow(r.targetTrue[i] / r.optimum[i], 2) : 0.0;
}

RunSummary summarize(const System& s, const CoordinationRecord& r, double from = -1.0, double to = -1.0)
{
    RunSummary out;
    out.finalEfficiency = r.finalEfficiency;
    out.meanEfficiency = r.meanEfficiency;
    out.minimumEfficiency = std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < r.time.size(); ++i) {
        const double e = efficiencyAt(r, i);
        if (out.convergence < 0.0 && e >= 0.9)
            out.convergence = r.time[i];
        if (from >= 0.0 && r.time[i] >= from && r.time[i] <= to)
            out.minimumEfficiency = std::min(out.minimumEfficiency, e);
    }
    if (!std::isfinite(out.minimumEfficiency))
        out.minimumEfficiency = r.finalEfficiency;
    int channels = 0;
    for (const auto& [id, c] : r.channels) {
        out.messages += c.sent;
        if (c.delivered > 0) {
            out.latency += c.meanLatency;
            ++channels;
        }
    }
    out.latency = channels ? out.latency / channels : 0.0;
    out.communicationEnergy = r.communicationEnergy;
    out.controlEnergy = r.controlEnergy;
    for (const NodeTrace& t : r.nodes) {
        if (!t.clockOffset.empty())
            out.syncError = std::max(out.syncError, std::abs(t.clockOffset.back()));
        const distributed::Node* n = s.node(t.node);
        if (n && !n->control.actuators.empty() && !t.applied.empty())
            out.drive[t.node + "/" + n->control.actuators.front().id] = t.applied.back();
    }
    return out;
}

}  // namespace

// --- options ----------------------------------------------------------------------------------------------

json Can1Options::toJson() const
{
    json sh = json::array();
    for (const auto& x : shunts)
        sh.push_back({{"kind", x.kind}, {"capacitance", x.capacitance}, {"resistance", x.resistance}});
    return {{"system", system},           {"frequencyHz", frequencyHz},   {"target", target},
            {"unwanted", unwanted},       {"targetRegion", targetRegion}, {"quietRegion", quietRegion},
            {"coordinator", coordinator}, {"duration", duration},         {"epoch", epoch},
            {"latencies", latencies},     {"losses", losses},             {"clockOffsets", clockOffsets},
            {"driftPpm", driftPpm},       {"faultNode", faultNode},       {"faultStart", faultStart},
            {"faultEnd", faultEnd},       {"sweep", sweep},               {"mapHalfSize", mapHalfSize},
            {"mapPoints", mapPoints},     {"shunts", sh}};
}

Result<Can1Options> can1OptionsFromJson(const json& j)
{
    using R = Result<Can1Options>;
    Can1Options o;
    if (j.is_null())
        return o;
    if (!j.is_object())
        return R::failure("the CAN-1 options are an object");
    o.system = j.value("system", o.system);
    o.frequencyHz = j.value("frequencyHz", o.frequencyHz);
    o.target = j.value("target", o.target);
    o.unwanted = j.value("unwanted", o.unwanted);
    o.targetRegion = j.value("targetRegion", o.targetRegion);
    o.quietRegion = j.value("quietRegion", o.quietRegion);
    o.coordinator = j.value("coordinator", o.coordinator);
    o.duration = j.value("duration", o.duration);
    o.epoch = j.value("epoch", o.epoch);
    o.latencies = j.value("latencies", o.latencies);
    o.losses = j.value("losses", o.losses);
    o.clockOffsets = j.value("clockOffsets", o.clockOffsets);
    o.driftPpm = j.value("driftPpm", o.driftPpm);
    o.faultNode = j.value("faultNode", o.faultNode);
    o.faultStart = j.value("faultStart", o.faultStart);
    o.faultEnd = j.value("faultEnd", o.faultEnd);
    o.sweep = j.value("sweep", o.sweep);
    o.mapHalfSize = j.value("mapHalfSize", o.mapHalfSize);
    o.mapPoints = j.value("mapPoints", o.mapPoints);
    if (j.contains("shunts")) {
        o.shunts.clear();
        for (const auto& x : j["shunts"])
            o.shunts.push_back(x.is_string() ? FpcmShunt{x.get<std::string>(), 0.0, 0.0}
                                             : FpcmShunt{x.value("kind", std::string("open")), x.value("capacitance", 0.0), x.value("resistance", 0.0)});
    }
    if (!(o.frequencyHz > 0.0) || !(o.duration > 0.0) || !(o.epoch > 0.0) || o.epoch >= o.duration)
        return R::failure("CAN-1 needs a positive frequency, a positive run duration and an epoch shorter than it");
    if (o.mapPoints < 5 || o.mapPoints > 81 || !(o.mapHalfSize > 0.0))
        return R::failure("the field map needs 5 to 81 points across and a positive half-size");
    if (!(o.faultEnd > o.faultStart) || o.faultEnd >= o.duration)
        return R::failure("the fault ends after it starts and before the run does");
    return o;
}

// --- one field --------------------------------------------------------------------------------------------

json Can1Field::toJson() const
{
    return {{"targetPressure", targetPressure},
            {"unwantedPressure", unwantedPressure},
            {"targetMeanSquare", targetMeanSquare},
            {"quietMeanSquare", quietMeanSquare},
            {"concentration", concentration},
            {"peak", {peakX, peakY}},
            {"spotWidth", {spotWidthX, spotWidthY}},
            {"spotBounded", spotBounded},
            {"sidelobeDb", sidelobeDb},
            {"energy", {{"injected", injected}, {"radiated", radiated}, {"dissipated", dissipated}, {"residual", residual}}},
            {"sweep", sweep},
            {"units", {{"pressure", "Pa"}, {"meanSquare", "Pa^2"}, {"length", "m"}, {"power", "W"}, {"sidelobe", "dB"}}}};
}

Result<Can1Field> measureCan1Field(const System& s, const Can1Options& o, const std::map<std::string, Complex>& drive, const NetworkOptions& network)
{
    using R = Result<Can1Field>;
    const distributed::Node* tn = s.node(nodeOf(o.target));
    if (!tn)
        return R::failure("the system has no target node '" + nodeOf(o.target) + "'");
    Vec3 centre = tn->position;
    for (const auto& i : tn->interfaces)
        if (i.domain == distributed::Domain::Acoustic) {
            centre = tn->interfacePosition(i);
            break;
        }
    // The map: square cells centred on a grid around the target, in its plane.
    const int n = o.mapPoints;
    const double dx = 2.0 * o.mapHalfSize / n;
    const Vec3 origin = centre - Vec3(o.mapHalfSize, o.mapHalfSize, 0.0);
    NetworkOptions opts = network;
    opts.fieldPoints.clear();
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i)
            opts.fieldPoints.push_back(origin + Vec3((i + 0.5) * dx, (j + 0.5) * dx, 0.0));
    auto sol = solveNetwork(s, o.frequencyHz, drive, opts);
    if (!sol)
        return R::failure(sol.message());
    Can1Field f;
    acoustics::ScalarMap map;
    map.nx = n;
    map.ny = n;
    map.dx = dx;
    map.origin = origin;
    map.quantity = "squared pressure";
    map.unit = "Pa^2";
    for (size_t k = 0; k < sol.value().outputs.size(); ++k) {
        const auto& out = sol.value().outputs[k];
        const Complex y = sol.value().y[Eigen::Index(k)];
        if (out.id == o.target)
            f.targetPressure = std::abs(y);
        else if (!o.unwanted.empty() && out.id == o.unwanted)
            f.unwantedPressure = std::abs(y);
        else if (out.id.rfind("point:", 0) == 0)
            map.values.push_back(std::norm(y));
    }
    if (int(map.values.size()) != n * n)
        return R::failure("the field map is incomplete");
    acoustics::MeasureRegion target{"target", "circle", centre, 0.25 * sol.value().medium.soundSpeed / o.frequencyHz, Vec3::Zero()};
    acoustics::MeasureRegion whole{"map", "rectangle", centre, 0.0, Vec3(o.mapHalfSize, o.mapHalfSize, 1.0)};
    auto fm = acoustics::focusMetrics(map, target, whole);
    if (!fm)
        return R::failure(fm.message());
    f.peakX = fm.value().peakPosition.x();
    f.peakY = fm.value().peakPosition.y();
    f.spotWidthX = fm.value().spotWidthX;
    f.spotWidthY = fm.value().spotWidthY;
    f.spotBounded = fm.value().spotBoundedX && fm.value().spotBoundedY;
    f.concentration = fm.value().concentrationRatio;
    // Sidelobes: the largest value outside the main lobe (a circle of the spot's larger width about the peak).
    const double lobe = std::max({f.spotWidthX, f.spotWidthY, 2.0 * dx});
    double side = 0.0;
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i)
            if ((map.centre(i, j) - fm.value().peakPosition).norm() > lobe)
                side = std::max(side, map.at(i, j));
    f.sidelobeDb = fm.value().peak > 0.0 && side > 0.0 ? 10.0 * std::log10(side / fm.value().peak) : 0.0;
    const auto& e = sol.value().energy;
    f.injected = e.injected;
    f.radiated = e.radiated;
    f.dissipated = e.absorbed + e.ductLoss;
    f.residual = e.residual;
    if (s.region(o.targetRegion)) {
        auto ra = analyzeRegion(s, o.targetRegion, o.frequencyHz, drive, 3, network);
        if (!ra)
            return R::failure(ra.message());
        f.targetMeanSquare = ra.value().meanSquarePressure;
    }
    if (!o.quietRegion.empty() && s.region(o.quietRegion)) {
        auto ra = analyzeRegion(s, o.quietRegion, o.frequencyHz, drive, 3, network);
        if (!ra)
            return R::failure(ra.message());
        f.quietMeanSquare = ra.value().meanSquarePressure;
    }
    for (double fr : o.sweep) {
        auto sw = solveNetwork(s, fr, drive, network);
        if (!sw)
            return R::failure(sw.message());
        for (size_t k = 0; k < sw.value().outputs.size(); ++k)
            if (sw.value().outputs[k].id == o.target)
                f.sweep.push_back(std::abs(sw.value().y[Eigen::Index(k)]));
    }
    return f;
}

// --- the study ----------------------------------------------------------------------------------------------

json Can1Experiment::toJson() const { return {{"id", id}, {"title", title}, {"status", status}, {"results", results}, {"findings", findings}, {"notes", notes}}; }

json Can1Study::toJson() const
{
    json ex = json::array();
    for (const auto& e : experiments)
        ex.push_back(e.toJson());
    return {{"format", kCan1StudyFormat},
            {"system", system},
            {"options", options.toJson()},
            {"cooperating", cooperating},
            {"experiments", ex},
            {"table", table},
            {"conclusions", conclusions},
            {"limitations", limitations},
            {"note", "every number is calculated by the distributed models in this run; a simulation of illustrative values, nothing measured"}};
}

Result<Can1Study> runCan1(const Project& project, const Can1Options& o, JobContext* context)
{
    using R = Result<Can1Study>;
    auto ws = distributed::workspaceOf(project);
    if (!ws)
        return R::failure(ws.message());
    const System* found = ws.value().system(o.system);
    if (!found)
        return R::failure("the project has no distributed system '" + o.system + "'");
    const System base = *found;
    const std::string targetNode = nodeOf(o.target), quietNode = o.unwanted.empty() ? std::string() : nodeOf(o.unwanted);
    if (!base.node(targetNode))
        return R::failure("the system has no target node '" + targetNode + "'");
    if (!base.node(o.coordinator))
        return R::failure("the system has no coordinator '" + o.coordinator + "'");
    auto materials = networkMaterials(base, project);
    if (!materials)
        return R::failure(materials.message());
    NetworkOptions network;
    network.materials = materials.value();
    Can1Study study;
    study.system = base.identity.id;
    study.options = o;
    // The cooperating actuators: every acoustic actuator but the target's and the monitor's.
    std::map<std::string, Complex> maximum;
    for (const auto& in : networkInputs(base))
        if (in.domain == distributed::Domain::Acoustic && in.node != targetNode && in.node != quietNode) {
            const distributed::Node* n = base.node(in.node);
            double a = 1e-3;
            for (const auto& act : n->control.actuators)
                if (act.id == in.actuator && act.maximum)
                    a = *act.maximum;
            maximum[in.id] = Complex(a, 0.0);
            study.cooperating.push_back(in.id);
        }
    if (study.cooperating.size() < 2)
        return R::failure("CAN-1 needs at least two cooperating acoustic actuators");
    std::map<std::string, Complex> targetDrive;
    for (const auto& [id, v] : maximum)
        targetDrive[id] = v;
    // The systems of the experiments: the same nodes, couplings and channels, another architecture and policies.
    auto variant = [&](const std::string& architecture) {
        System s = base;
        distributed::Coordination c = s.coordination.value_or(distributed::Coordination{});
        c.architecture = architecture;
        c.central = o.coordinator;
        c.target = targetNode;
        s.coordination = c;
        for (auto& n : s.nodes) {
            const bool cooperating = std::any_of(study.cooperating.begin(), study.cooperating.end(), [&](const std::string& id) { return nodeOf(id) == n.identity.id; });
            if (n.identity.id == targetNode)
                setPolicy(n, "pilot", "fixed-rule", 50.0, {distributed::MessageKind::Measurement});
            else if (cooperating && architecture == "centralized")
                setPolicy(n, "hold", "fixed-rule", 20.0, {distributed::MessageKind::HealthStatus});
            else if (cooperating)
                setPolicy(n, "phase-conjugation", "state-dependent", 20.0, {distributed::MessageKind::HealthStatus});
            else if (n.identity.id == o.coordinator)
                setPolicy(n, architecture == "centralized" ? "phase-stepping" : "supervise", "cooperative-rule", 20.0, {});
        }
        return s;
    };
    auto runOptions = [&]() {
        CoordinationOptions c;
        c.frequencyHz = o.frequencyHz;
        c.duration = o.duration;
        c.epoch = o.epoch;
        c.initialCommands = maximum;
        c.network = network;
        return c;
    };
    auto run = [&](const System& s, CoordinationOptions c) -> Result<CoordinationRecord> {
        if (Status v = s.validate(); !v)
            return Result<CoordinationRecord>::failure(v.message());
        // Local conjugation needs the target's pilot: it sounds every second (two epochs).
        if (s.coordination && s.coordination->architecture == "decentralized" && c.pilotPeriod <= 0.0)
            c.pilotPeriod = 1.0;
        return runCoordination(s, c);
    };
    const System centralized = variant("centralized"), decentralized = variant("decentralized");
    const int steps = 7;

    // A - independent operation.
    progress(context, 0.0, "A: independent operation");
    OptimizationStudyOptions oo;
    oo.target = o.target;
    oo.protectedOutput = o.unwanted;
    oo.starts = 2;
    oo.iterations = 200;
    oo.seed = 1;
    auto comparison = compareOptimization(base, o.frequencyHz, oo, network);
    if (!comparison)
        return R::failure("the optimization comparison: " + comparison.message());
    const auto& outcomes = comparison.value().outcomes;
    if (outcomes.size() < 3)
        return R::failure("the optimization comparison gave fewer than three strategies");
    auto fieldA = measureCan1Field(base, o, maximum, network);
    if (!fieldA)
        return R::failure("A: " + fieldA.message());
    Can1Experiment A = experiment("A", "Independent operation");
    A.results = {{"field", fieldA.value().toJson()},
                 {"optimum", comparison.value().optimum},
                 {"fractionOfOptimum", outcomes[0].fractionOfOptimum},
                 {"controlPower", outcomes[0].controlPower},
                 {"drive", "every cooperating actuator at its maximum, phase zero: no information from the others"}};
    A.findings.push_back("Independent operation reaches " + num(100.0 * outcomes[0].fractionOfOptimum) + " % of the target power the nodes could reach together (" +
                         num(fieldA.value().targetPressure) + " Pa at the target, " + num(fieldA.value().unwantedPressure) + " Pa in the quiet zone).");
    study.experiments.push_back(A);

    // B - centralized coordination.
    if (Status st = cancelled(context); !st)
        return R::failure(st.message());
    progress(context, 1.0 / steps, "B: centralized coordination");
    auto recB = run(centralized, runOptions());
    if (!recB)
        return R::failure("B: " + recB.message());
    const RunSummary B0 = summarize(centralized, recB.value());
    auto fieldB = measureCan1Field(base, o, B0.drive, network);
    if (!fieldB)
        return R::failure("B: " + fieldB.message());
    Can1Experiment B = experiment("B", "Centralized coordination");
    B.results = {{"run", B0.toJson()},
                 {"field", fieldB.value().toJson()},
                 {"optimization",
                  {{"method", outcomes[1].method}, {"fractionOfOptimum", outcomes[1].fractionOfOptimum}, {"evaluations", outcomes[1].evaluations},
                   {"messages", outcomes[1].messages}, {"convergedAt", outcomes[1].convergedAt}, {"controlPower", outcomes[1].controlPower}}}};
    B.findings.push_back("The coordinator's phase stepping ends at " + num(100.0 * B0.finalEfficiency) + " % of the optimum (90 % after " +
                         (B0.convergence >= 0.0 ? num(B0.convergence) + " s" : std::string("never")) + ", " + std::to_string(B0.messages) +
                         " messages): " + num(fieldB.value().targetPressure) + " Pa at the target, " +
                         num(fieldA.value().targetPressure > 0.0 ? fieldB.value().targetPressure / fieldA.value().targetPressure : 0.0) +
                         " times independent operation's.");
    study.experiments.push_back(B);

    // C - decentralized cooperation, its sensitivity to latency and loss.
    if (Status st = cancelled(context); !st)
        return R::failure(st.message());
    progress(context, 2.0 / steps, "C: decentralized cooperation");
    auto recC = run(decentralized, runOptions());
    if (!recC)
        return R::failure("C: " + recC.message());
    const RunSummary C0 = summarize(decentralized, recC.value());
    auto fieldC = measureCan1Field(base, o, C0.drive, network);
    if (!fieldC)
        return R::failure("C: " + fieldC.message());
    json latency = json::array(), loss = json::array();
    for (double L : o.latencies) {
        for (const System* s0 : {&centralized, &decentralized}) {
            System s = *s0;
            for (auto& ch : s.channels)
                ch.latency = computing::Quantity{L, "s"};
            auto r = run(s, runOptions());
            if (!r)
                return R::failure("C (latency): " + r.message());
            const RunSummary x = summarize(s, r.value());
            latency.push_back({{"latency", L}, {"architecture", s0 == &centralized ? "centralized" : "decentralized"}, {"finalEfficiency", x.finalEfficiency},
                               {"meanEfficiency", x.meanEfficiency}, {"convergenceTime", x.convergence}});
        }
    }
    for (double p : o.losses) {
        for (const System* s0 : {&centralized, &decentralized}) {
            System s = *s0;
            for (auto& ch : s.channels)
                ch.lossProbability = p;
            auto r = run(s, runOptions());
            if (!r)
                return R::failure("C (loss): " + r.message());
            const RunSummary x = summarize(s, r.value());
            loss.push_back({{"lossProbability", p}, {"architecture", s0 == &centralized ? "centralized" : "decentralized"}, {"finalEfficiency", x.finalEfficiency},
                            {"meanEfficiency", x.meanEfficiency}, {"messages", x.messages}});
        }
    }
    Can1Experiment C = experiment("C", "Decentralized cooperation");
    C.results = {{"run", C0.toJson()},
                 {"field", fieldC.value().toJson()},
                 {"optimization",
                  {{"method", outcomes[2].method}, {"fractionOfOptimum", outcomes[2].fractionOfOptimum}, {"evaluations", outcomes[2].evaluations},
                   {"iterations", outcomes[2].iterations}, {"messages", outcomes[2].messages}, {"convergedAt", outcomes[2].convergedAt},
                   {"underClockUncertainty", outcomes[2].underUncertainty}}},
                 {"latency", latency},
                 {"loss", loss}};
    C.findings.push_back("Local phase conjugation of the target's pilot ends at " + num(100.0 * C0.finalEfficiency) + " % of the optimum with " +
                         std::to_string(C0.messages) + " messages (the coordinator's stepping: " + std::to_string(B0.messages) +
                         "); the searching decentralized strategy (SPSA) needs " + std::to_string(outcomes[2].messages) + " broadcasts against " +
                         std::to_string(outcomes[1].messages) + " for the centralized search.");
    C.notes.push_back("latency and message loss are applied to every channel of a copy of the system, one value at a time, for both architectures");
    study.experiments.push_back(C);

    // D - material-state cooperation.
    if (Status st = cancelled(context); !st)
        return R::failure(st.message());
    progress(context, 3.0 / steps, "D: material-state cooperation");
    std::vector<std::string> ports;
    for (const auto& n : base.nodes)
        for (const auto& i : n.interfaces)
            if (i.port && !i.port->material.empty() &&
                std::any_of(study.cooperating.begin(), study.cooperating.end(), [&](const std::string& id) { return nodeOf(id) == n.identity.id; }))
                ports.push_back(n.identity.id + "." + i.id);
    Can1Experiment D = experiment("D", "Material-state cooperation");
    if (ports.empty()) {
        D.status = "deferred";
        D.notes.push_back("no cooperating node carries a field-programmable material port: the experiment needs one");
    } else {
        std::vector<FpcmShunt> candidates = o.shunts;
        if (candidates.empty())
            candidates = {{"open", 0, 0}, {"short", 0, 0}, {"resistance", 0, 2e3}, {"resistance", 0, 8e3}, {"resistance", 0, 3e4}};
        std::vector<MaterialChoice> choices;
        for (const auto& p : ports)
            choices.push_back({p, candidates});
        MaterialObjective objective;
        objective.kind = "output";
        objective.output = o.target;
        objective.sense = "maximize";
        auto mc = compareMaterialCoordination(base, o.frequencyHz, B0.drive, network, choices, objective);
        if (!mc)
            return R::failure("D: " + mc.message());
        // The same states chosen to quieten the quiet zone at the same drive.
        json quiet = nullptr;
        std::string quietFinding;
        if (!o.unwanted.empty()) {
            MaterialObjective q;
            q.kind = "output";
            q.output = o.unwanted;
            q.sense = "minimize";
            auto mq = compareMaterialCoordination(base, o.frequencyHz, B0.drive, network, choices, q);
            if (!mq)
                return R::failure("D (quiet zone): " + mq.message());
            quiet = mq.value().toJson();
            quietFinding = ("Chosen together to quieten the quiet zone, the shunts take its pressure from " + num(mq.value().initialObjective) + " to " +
                                 num(mq.value().cooperativeObjective) + " Pa (independently chosen: " + num(mq.value().independentObjective) + " Pa).");
        }
        NetworkOptions fixed = network, chosen = network;
        for (size_t k = 0; k < ports.size(); ++k) {
            fixed.shunts[ports[k]] = mc.value().initial[k];
            chosen.shunts[ports[k]] = mc.value().cooperative[k];
        }
        auto fieldFixed = measureCan1Field(base, o, B0.drive, fixed);
        auto fieldChosen = measureCan1Field(base, o, B0.drive, chosen);
        if (!fieldFixed || !fieldChosen)
            return R::failure("D: " + (fieldFixed ? fieldChosen.message() : fieldFixed.message()));
        json chains = json::array();
        for (const auto& c : mc.value().chains)
            chains.push_back(c.toJson());
        D.results = {{"ports", ports},
                     {"comparison", mc.value().toJson()},
                     {"fixedField", fieldFixed.value().toJson()},
                     {"cooperativeField", fieldChosen.value().toJson()},
                     {"chains", chains},
                     {"quietZone", quiet},
                     {"drive", "the centralized run's final commands (B)"}};
        const double gain = fieldFixed.value().targetPressure > 0.0 ? fieldChosen.value().targetPressure / fieldFixed.value().targetPressure : 0.0;
        D.findings.push_back("Choosing the membranes' shunts together changes the target pressure by " + num(100.0 * (gain - 1.0)) +
                             " % against fixed open shunts (independently chosen: " + num(mc.value().independentObjective) + " Pa, jointly: " +
                             num(mc.value().cooperativeObjective) + " Pa), and the quiet zone's by " +
                             num(100.0 * (fieldFixed.value().unwantedPressure > 0.0 ? fieldChosen.value().unwantedPressure / fieldFixed.value().unwantedPressure - 1.0 : 0.0)) +
                             " %.");
        if (!quietFinding.empty())
            D.findings.push_back(quietFinding);
        D.notes.push_back("the chain from each shunt (the control input) to the strip's stiffness (the material state) to the network's field is in 'chains'");
    }
    study.experiments.push_back(D);

    // E - fault and recovery.
    if (Status st = cancelled(context); !st)
        return R::failure(st.message());
    progress(context, 4.0 / steps, "E: fault and recovery");
    auto resilience = analyzeResilience(base, o.frequencyHz, o.target, 0.5, network);
    if (!resilience)
        return R::failure("E: " + resilience.message());
    std::string faultNode = o.faultNode;
    if (faultNode.empty()) {
        double best = -1.0;
        for (const auto& n : resilience.value().nodes)
            if (std::any_of(study.cooperating.begin(), study.cooperating.end(), [&](const std::string& id) { return nodeOf(id) == n.node; }) &&
                n.contribution > best)
                best = n.contribution, faultNode = n.node;
    }
    CoordinationOptions fo = runOptions();
    fo.faults = {{o.faultStart, o.faultEnd, "node-shutdown", faultNode, "", 0.0}};
    auto recE = run(centralized, fo);
    if (!recE)
        return R::failure("E: " + recE.message());
    const RunSummary E0 = summarize(centralized, recE.value(), o.faultStart, o.faultEnd);
    CoordinationOptions co = runOptions();
    co.faults = {{o.faultStart, o.faultEnd, "communication-loss", "", "radio-" + faultNode, 0.0}};
    auto recEc = run(centralized, co);
    if (!recEc)
        return R::failure("E (communication): " + recEc.message());
    const RunSummary Ec = summarize(centralized, recEc.value(), o.faultStart, o.faultEnd);
    double detection = -1.0;
    for (const auto& d : recE.value().detections)
        if (d.node == faultNode) {
            detection = d.latency;
            break;
        }
    json decisions = json::array();
    for (const auto& d : recE.value().decisions)
        if (d.find(faultNode) != std::string::npos)
            decisions.push_back(d);
    Can1Experiment E = experiment("E", "Fault and recovery");
    E.results = {{"faultNode", faultNode},
                 {"window", {o.faultStart, o.faultEnd}},
                 {"shutdown",
                  {{"detectionLatency", detection},
                   {"minimumEfficiency", E0.minimumEfficiency},
                   {"finalEfficiency", E0.finalEfficiency},
                   {"additionalControlEnergy", E0.controlEnergy - B0.controlEnergy},
                   {"decisions", decisions},
                   {"faultLog", recE.value().faultLog}}},
                 {"communicationLoss", {{"minimumEfficiency", Ec.minimumEfficiency}, {"finalEfficiency", Ec.finalEfficiency}}},
                 {"resilience", resilience.value().toJson()},
                 {"units", {{"time", "s"}, {"energy", "J"}}}};
    E.findings.push_back("Shutting " + faultNode + " down from " + num(o.faultStart) + " s to " + num(o.faultEnd) + " s: detected after " +
                         (detection >= 0.0 ? num(detection) + " s" : std::string("no detection")) + ", the efficiency falls to " +
                         num(100.0 * E0.minimumEfficiency) + " % and ends at " + num(100.0 * E0.finalEfficiency) + " %; the control energy changes by " +
                         num(E0.controlEnergy - B0.controlEnergy) + " J. Losing its radio instead: " + num(100.0 * Ec.minimumEfficiency) + " %, then " +
                         num(100.0 * Ec.finalEfficiency) + " %.");
    study.experiments.push_back(E);

    // F - synchronization sensitivity.
    if (Status st = cancelled(context); !st)
        return R::failure(st.message());
    progress(context, 5.0 / steps, "F: synchronization");
    auto plain = solveNetwork(base, o.frequencyHz, maximum, network);
    if (!plain)
        return R::failure("F: " + plain.message());
    std::vector<double> weights;
    std::vector<std::string> order;
    for (size_t k = 0; k < plain.value().inputs.size(); ++k) {
        const std::string& id = plain.value().inputs[k].id;
        if (!maximum.count(id))
            continue;
        for (size_t i = 0; i < plain.value().outputs.size(); ++i)
            if (plain.value().outputs[i].id == o.target)
                weights.push_back(std::abs(plain.value().H(Eigen::Index(i), Eigen::Index(k))) * std::abs(maximum.at(id)));
        order.push_back(nodeOf(id));
    }
    const double pattern[] = {1.0, -1.0, 0.5, -0.5};
    json sync = json::array();
    // Clock offsets alone (the closed form: the coherence the offsets give the conjugated phases), then drift alone.
    std::vector<std::pair<double, double>> cases;
    for (double sigma : o.clockOffsets)
        cases.push_back({sigma, 0.0});
    if (o.driftPpm > 0.0)
        cases.push_back({0.0, o.driftPpm});
    for (const auto& [sigma, drift] : cases) {
        for (const char* mode : {"none", "reference"}) {
            System s = decentralized;
            std::vector<double> offsets;
            for (size_t k = 0; k < order.size(); ++k)
                for (auto& n : s.nodes)
                    if (n.identity.id == order[k]) {
                        n.control.clock.offset = sigma * pattern[k % 4];
                        n.control.clock.driftPpm = drift * pattern[k % 4];
                        offsets.push_back(n.control.clock.offset);
                    }
            CoordinationOptions c = runOptions();
            c.idealClocks = false;
            c.synchronization = mode;
            if (std::string(mode) == "reference") {
                c.referenceClock = o.coordinator;
                c.synchronizationPeriod = 1.0;
            }
            auto r = run(s, c);
            if (!r)
                return R::failure("F: " + r.message());
            const RunSummary x = summarize(s, r.value());
            const double predicted = drift == 0.0 && offsets.size() == weights.size() ? conjugationCoherence(weights, offsets, o.frequencyHz) : -1.0;
            sync.push_back({{"offsetScale", sigma},
                            {"driftPpm", drift},
                            {"synchronization", mode},
                            {"finalEfficiency", x.finalEfficiency},
                            {"synchronizationError", x.syncError},
                            {"predictedCoherence", predicted}});
        }
    }
    Can1Experiment F = experiment("F", "Synchronization sensitivity");
    F.results = {{"runs", sync}, {"weights", weights}, {"units", {{"offset", "s"}, {"drift", "ppm"}}}};
    if (!o.clockOffsets.empty()) {
        const size_t last = 2 * (o.clockOffsets.size() - 1);  // the largest offset, unsynchronized; then synchronized
        F.findings.push_back("With clock offsets up to " + num(o.clockOffsets.back() * 1e6) + " us, unsynchronized conjugation ends at " +
                             num(100.0 * sync[last].value("finalEfficiency", 0.0)) + " % of the optimum (the offsets' coherence predicts " +
                             num(100.0 * sync[last].value("predictedCoherence", 0.0)) + " %); synchronized to the coordinator, " +
                             num(100.0 * sync[last + 1].value("finalEfficiency", 0.0)) + " %.");
    }
    if (o.driftPpm > 0.0)
        F.findings.push_back("A drift of " + num(o.driftPpm) + " ppm alone: " + num(100.0 * sync[sync.size() - 2].value("finalEfficiency", 0.0)) +
                             " % unsynchronized, " + num(100.0 * sync.back().value("finalEfficiency", 0.0)) + " % synchronized.");
    F.notes.push_back("the nodes' offsets and drifts are the scale times 1, -1, 0.5, -0.5 in turn; the delay is experiment C's latency");
    study.experiments.push_back(F);

    // The table of outcomes and the conclusions.
    progress(context, 6.0 / steps, "the table");
    auto row = [&](const std::string& id, const Can1Field& f, const RunSummary* r) {
        json j{{"experiment", id},
               {"targetPressure", f.targetPressure},
               {"unwantedPressure", f.unwantedPressure},
               {"targetMeanSquare", f.targetMeanSquare},
               {"concentration", f.concentration},
               {"spotWidth", {f.spotWidthX, f.spotWidthY}},
               {"sidelobeDb", f.sidelobeDb},
               {"injected", f.injected},
               {"dissipated", f.dissipated},
               {"residual", f.residual}};
        if (r)
            j.update({{"finalEfficiency", r->finalEfficiency},
                      {"convergenceTime", r->convergence},
                      {"messages", r->messages},
                      {"meanLatency", r->latency},
                      {"communicationEnergy", r->communicationEnergy},
                      {"controlEnergy", r->controlEnergy},
                      {"synchronizationError", r->syncError}});
        study.table.push_back(j);
    };
    row("A", fieldA.value(), nullptr);
    row("B", fieldB.value(), &B0);
    row("C", fieldC.value(), &C0);
    for (const auto& e : study.experiments)
        for (const auto& f : e.findings)
            study.conclusions.push_back(e.id + ". " + f);
    const double gainB = fieldA.value().targetPressure > 0.0 ? std::pow(fieldB.value().targetPressure / fieldA.value().targetPressure, 2) : 0.0;
    study.conclusions.push_back(gainB > 1.0 ? "The coordinated network delivers " + num(gainB) +
                                                  " times the target power of the same nodes operating independently - an improvement demonstrated by "
                                                  "these runs, not assumed."
                                            : "Coordination did not raise the target power above independent operation in these runs.");
    study.limitations = {
        "The network operator is a free-field model of point apertures with multiple scattering: no walls, floor or room, no aperture directivity; "
        "between epochs the field is a steady state (the coordination is quasi-static).",
        "The membranes are lumped pistons on shunted 31-mode strips; their effect on the field is that of point scatterers.",
        "The clocks, channels, faults and sensors are the coordination engine's models; latency and loss are applied uniformly to every channel.",
        "Experiments A-C compare the coordination engine's laws and the optimization comparison's strategies; the field maps use each run's final "
        "commands.",
        "Illustrative values, nothing measured: CAN-1 has not been built."};
    progress(context, 1.0, "done");
    return study;
}

}  // namespace resonant::coupling
