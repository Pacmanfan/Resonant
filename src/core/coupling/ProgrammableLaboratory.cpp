#include "coupling/ProgrammableLaboratory.h"

#include "coupling/ProgrammableTransitions.h"
#include "coupling/ProgrammableWaves.h"
#include "optimization/Evaluator.h"
#include "programmable/Configurations.h"
#include "programmable/Serialization.h"
#include "programmable/TransitionPlanning.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

namespace ex = experiments;
using namespace programmable;
using nlohmann::json;

namespace {

Result<Structure> structureIn(const Project& project, const json& cfg)
{
    const std::string id = cfg.value("structure", std::string());
    auto all = structuresOf(project);
    if (!all)
        return Result<Structure>::failure(all.message());
    for (Structure& s : all.value())
        if (s.id == id)
            return std::move(s);
    return Result<Structure>::failure("the project has no programmable structure '" + id + "'");
}

// Linear interpolation of a sampled history at the requested times (clamped to its ends).
double at(const std::vector<double>& t, const std::vector<double>& v, double x)
{
    if (t.empty())
        return 0.0;
    if (x <= t.front())
        return v.front();
    if (x >= t.back())
        return v.back();
    const auto it = std::upper_bound(t.begin(), t.end(), x);
    const std::size_t k = static_cast<std::size_t>(it - t.begin());
    const double w = (x - t[k - 1]) / (t[k] - t[k - 1]);
    return (1 - w) * v[k - 1] + w * v[k];
}

}  // namespace

std::vector<LabModel> programmableLabModels()
{
    return {{"programmable.transmission", "Programmable structure: transmission to a port", "acoustic", "transmitted / incident power to a port",
             "frequency (Hz)", "one configuration's plane-wave waveguide network, below its channels' first cross mode", false, false, {},
             {"structure", "configuration", "ports", "port", "wallLosses"}},
            {"programmable.joint-trajectory", "Programmable structure: a joint over a transition", "mechanical", "the joint's coordinate (m or rad)",
             "time (s) from the transition's start", "the planned and simulated transition (rigid bodies, the actuators' stated limits)", false, false, {},
             {"structure", "from", "to", "joint"}},
            {"programmable.transition-energy", "Programmable structure: the energy of a transition", "general", "electrical and switching energy (J)", "-",
             "the simulated transition's drives and stated switching energies", false, true, {}, {"structure", "from", "to"}}};
}

json acquisitionState(const Structure& s, const ConfigurationState& state)
{
    const auto c = matchingConfiguration(s, state);
    return {{"structure", s.id},
            {"configuration", c ? *c : std::string()},
            {"state", toJson(state)},
            {"geometryRevision", geometryRevision(s, state)},
            {"materialRevision", materialRevision(s, state)},
            {"topologyRevision", topologyRevision(s, state)}};
}

json acquisitionTransition(const Structure& s, const std::string& from, const std::string& to)
{
    json out{{"structure", s.id}, {"transition", {{"from", from}, {"to", to}}}};
    if (const Configuration* c = s.configuration(from))
        out["state"] = toJson(c->state), out["geometryRevision"] = geometryRevision(s, c->state);
    return out;
}

Result<json> checkAcquisition(const ex::MeasurementRecord& record, const std::string& id, const json& cfg, const Project& project)
{
    using R = Result<json>;
    // What the record says: a structured state, or the metadata of an imported file.
    json said = record.acquisition.value("programmable", json::object());
    const json meta = record.acquisition.value("metadata", json::object());
    auto metaText = [&](const char* key) { return meta.contains(key) && meta[key].is_string() ? meta[key].get<std::string>() : std::string(); };
    if (said.empty() && !metaText("structure").empty()) {
        said["structure"] = metaText("structure");
        said["configuration"] = metaText("configuration");
        said["geometryRevision"] = metaText("geometry revision");
        const std::string t = metaText("transition");
        if (const auto arrow = t.find("->"); arrow != std::string::npos) {
            auto trim = [](std::string x) {
                const auto a = x.find_first_not_of(" \t"), b = x.find_last_not_of(" \t");
                return a == std::string::npos ? std::string() : x.substr(a, b - a + 1);
            };
            said["transition"] = {{"from", trim(t.substr(0, arrow))}, {"to", trim(t.substr(arrow + 2))}};
        }
    }
    const std::string structure = cfg.value("structure", std::string());
    if (said.empty())
        return R::failure("the measurement " + record.id + " does not record the configuration state of " + structure
                          + " during its acquisition: it cannot be compared with a prediction for one configuration");
    if (said.value("structure", std::string()) != structure)
        return R::failure("the measurement " + record.id + " was acquired on '" + said.value("structure", std::string()) + "', not on '" + structure + "'");
    auto sr = structureIn(project, cfg);
    if (!sr)
        return R::failure(sr.message());
    const Structure& s = sr.value();
    json checked{{"structure", structure}, {"recorded", said}};
    if (id == "programmable.transmission") {
        const std::string want = cfg.value("configuration", std::string());
        const std::string was = said.value("configuration", std::string());
        if (was != want)
            return R::failure("the measurement " + record.id + " was acquired in configuration '" + (was.empty() ? std::string("(not a saved one)") : was)
                              + "', the prediction is for '" + want + "'");
        const Configuration* c = s.configuration(want);
        const std::string rev = said.value("geometryRevision", std::string());
        if (c && !rev.empty() && rev != geometryRevision(s, c->state))
            return R::failure("the measurement " + record.id + " was acquired in geometry " + rev + "; configuration '" + want + "' is now geometry "
                              + geometryRevision(s, c->state));
        checked["configuration"] = want;
        if (rev.empty())
            checked["notes"] = json::array({"the measurement names its configuration but not its geometry revision"});
        return checked;
    }
    const json t = said.value("transition", json::object());
    const std::string from = cfg.value("from", std::string()), to = cfg.value("to", std::string());
    if (t.value("from", std::string()) != from || t.value("to", std::string()) != to)
        return R::failure("the measurement " + record.id + " does not record the transition " + from + " -> " + to + " during its acquisition");
    checked["transition"] = {{"from", from}, {"to", to}};
    return checked;
}

std::string programmableRevision(const Project& project, const std::string& structureId)
{
    auto s = structureIn(project, json{{"structure", structureId}});
    if (!s)
        return {};
    json configurations = json::array();
    for (const Configuration& c : s.value().configurations)
        configurations.push_back({{"id", c.id}, {"state", toJson(c.state)}});
    return optimization::contentKey({{"design", designKey(s.value())}, {"configurations", configurations}});
}

Result<Prediction> predictProgrammable(const std::string& id, const json& cfg, const std::vector<double>& axis, const Project& project)
{
    using R = Result<Prediction>;
    auto sr = structureIn(project, cfg);
    if (!sr)
        return R::failure(sr.message());
    const Structure& s = sr.value();
    Prediction out;
    out.model = id;
    out.details = {{"designKey", designKey(s)}, {"provenance", "computed"}};
    if (id == "programmable.transmission") {
        const Configuration* c = s.configuration(cfg.value("configuration", std::string()));
        if (!c)
            return R::failure("the structure has no configuration '" + cfg.value("configuration", std::string()) + "'");
        WaveSettings w;
        w.wallLosses = cfg.value("wallLosses", true);
        for (const json& p : cfg.value("ports", json::array()))
            w.ports.push_back({p.value("id", std::string()), p.value("channel", std::string()), p.value("end", 0), p.value("kind", std::string("anechoic")),
                               p.value("amplitude", 1.0)});
        auto r = waveResponse(s, c->state, w, axis);
        if (!r)
            return R::failure(r.message());
        const std::string port = cfg.value("port", std::string());
        auto it = r.value().transmission.find(port);
        if (it == r.value().transmission.end())
            return R::failure("'" + port + "' is not an output port of the analysis");
        out.axis = axis;
        for (double x : it->second)
            out.values.push_back(x);
        out.axisQuantity = "frequency";
        out.axisUnit = "Hz";
        out.unit = "1";
        out.quantity.quantity = ex::Quantity::Power;
        out.quantity.per = ex::Quantity::Power;
        out.statesQuantity = true;
        out.solver = "acoustics.duct-network (plane-wave network of the configuration)";
        out.details["geometryRevision"] = geometryRevision(s, c->state);
        out.details["configuration"] = c->id;
        return out;
    }
    auto plan = planTransition(s, cfg.value("from", std::string()), cfg.value("to", std::string()));
    if (!plan)
        return R::failure(plan.message());
    auto t = simulateTransition(s, plan.value());
    if (!t)
        return R::failure(t.message());
    out.details["feasible"] = t.value().feasible;
    out.details["fidelity"] = t.value().fidelity;
    if (id == "programmable.transition-energy") {
        out.scalar = true;
        out.axis = {0.0};
        out.values = {t.value().energy.electricalInput + t.value().energy.switchingEnergy};
        out.unit = "J";
        out.quantity.quantity = ex::Quantity::Energy;
        out.statesQuantity = true;
        out.solver = "programmable.transition (" + t.value().fidelity + ")";
        return out;
    }
    if (id == "programmable.joint-trajectory") {
        const std::string joint = cfg.value("joint", std::string());
        const Joint* j = s.joint(joint);
        if (!j)
            return R::failure("the structure has no joint '" + joint + "'");
        std::vector<double> times, values;
        for (std::size_t k = 0; k < t.value().states.size(); ++k) {
            times.push_back(t.value().time[k]);  // the plan's clock: 0 at the transition's start
            values.push_back(t.value().states[k].joints.at(joint));
        }
        out.axis = axis;
        for (double x : axis)
            out.values.push_back(at(times, values, x));
        out.axisQuantity = "time";
        out.axisUnit = "s";
        out.unit = j->kind == JointKind::Revolute ? "rad" : "m";
        out.quantity.quantity = j->kind == JointKind::Revolute ? ex::Quantity::Angle : ex::Quantity::Displacement;
        out.statesQuantity = true;
        out.solver = "programmable.transition (" + t.value().fidelity + ")";
        return out;
    }
    return R::failure("unknown programmable laboratory model '" + id + "'");
}

}  // namespace resonant::coupling
