#include "coupling/ProgrammableOptimization.h"

#include "coupling/ProgrammableTransitions.h"
#include "coupling/ProgrammableWaves.h"
#include "programmable/ConfigurationCheck.h"
#include "programmable/Configurations.h"
#include "programmable/LoopClosure.h"
#include "programmable/Serialization.h"
#include "programmable/TransitionPlanning.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <chrono>
#include <cmath>

namespace resonant::coupling {

namespace opt = optimization;
using namespace programmable;
using nlohmann::json;

namespace {

class ProgrammableAdapter final : public opt::DesignEvaluator {
public:
    ProgrammableAdapter(Structure structure, json configuration) : s_(std::move(structure)), config_(std::move(configuration))
    {
        key_ = opt::contentKey(json{{"structure", toJson(s_)}, {"configuration", config_}});
        opt::Capabilities& c = capabilities_;
        c.adapterId = kProgrammableAdapterId;
        c.domain = "programmable";
        c.version = "1";
        c.threadSafe = true;
        if (!s_.configurations.empty()) {
            opt::DesignVariable v;
            v.id = v.binding = "configuration";
            v.label = "saved configuration";
            v.kind = opt::VariableKind::Categorical;
            v.role = opt::VariableRole::Configuration;
            for (const Configuration& x : s_.configurations) {
                v.choices.push_back(x.id);
                v.choiceLabels.push_back(x.name.empty() ? x.id : x.name);
            }
            v.lower = 0;
            v.upper = static_cast<double>(v.choices.size() - 1);
            c.variables.push_back(v);
        }
        for (const Joint& j : s_.joints) {
            if (j.kind == JointKind::Fixed || j.mechanism.empty())
                continue;
            opt::DesignVariable v;
            v.id = v.binding = "joint/" + j.id;
            v.label = (j.name.empty() ? j.id : j.name) + " coordinate";
            v.unit = j.kind == JointKind::Revolute ? "rad" : "m";
            v.role = j.kind == JointKind::Revolute ? opt::VariableRole::Orientation : opt::VariableRole::Position;
            v.lower = j.lower;
            v.upper = j.upper;
            v.initial = s_.current.joints.count(j.id) ? s_.current.joints.at(j.id) : j.lower;
            if (v.upper > v.lower)
                c.variables.push_back(v);
        }
        auto categorical = [&](const std::string& binding, const std::string& label, std::vector<std::string> choices, opt::VariableRole role) {
            opt::DesignVariable v;
            v.id = v.binding = binding;
            v.label = label;
            v.kind = opt::VariableKind::Categorical;
            v.role = role;
            v.choices = choices;
            v.choiceLabels = choices;
            v.lower = 0;
            v.upper = static_cast<double>(choices.size() - 1);
            c.variables.push_back(v);
        };
        for (const Connection& x : s_.connections)
            if (x.states.size() > 1) {
                std::vector<std::string> names;
                for (const ConnectionState& st : x.states)
                    names.push_back(st.name);
                categorical("connection/" + x.id, x.id + " state", names, opt::VariableRole::Activation);
            }
        for (const programmable::Component& x : s_.components) {
            if (!x.materialStates.empty()) {
                std::vector<std::string> names;
                for (const MaterialState& m : x.materialStates)
                    names.push_back(m.name);
                categorical("material/" + x.id, x.id + " material state", names, opt::VariableRole::MaterialSelection);
            }
            if (!x.stowMechanism.empty())
                categorical("service/" + x.id, x.id + " in service", {"in service", "stowed"}, opt::VariableRole::Activation);
        }
        c.quantities.push_back({"valid", "Physical configuration", "", "1 when the state passes the configuration check (closure, connection integrity, interference)", "", {}, false});
        if (config_.contains("wave")) {
            const json wave = config_.at("wave");
            for (const json& p : wave.value("ports", json::array()))
                if (p.value("kind", "anechoic") != "source" && p.value("kind", "anechoic") != "rigid")
                    c.quantities.push_back({"wave.transmission." + p.value("id", std::string()), "Transmission to " + p.value("id", std::string()), "",
                                            "transmitted / incident power, mean over the band", "", {}, false});
            c.quantities.push_back({"wave.reflection", "Reflection", "", "reflected / incident power, mean over the band", "", {}, false});
            c.quantities.push_back({"wave.absorption", "Absorption", "", "absorbed and wall-lost / incident power, mean over the band", "", {}, false});
        }
        if (config_.contains("transitionFrom")) {
            c.quantities.push_back({"transition.energy", "Transition energy", "J", "electrical input of the drives plus the stated switching energies", "", {}, false});
            c.quantities.push_back({"transition.time", "Transition time", "s", "from the start to the completed engagements", "", {}, false});
            c.quantities.push_back({"transition.feasible", "Transition feasible", "", "1 when the transition is feasible under every limit", "", {}, false});
            opt::DesignConstraint reachable;
            reachable.id = "reachable";
            reachable.quantity = "transition.feasible";
            reachable.relation = opt::Relation::AtLeast;
            reachable.limit = 1.0;
            c.requiredConstraints.push_back({reachable, "a configuration the actuators cannot reach is not a solution"});
        }
        opt::DesignConstraint valid;
        valid.id = "physical";
        valid.quantity = "valid";
        valid.relation = opt::Relation::AtLeast;
        valid.limit = 1.0;
        c.requiredConstraints.push_back({valid, "only physical configurations are candidates"});
        c.models.push_back({"programmable.configuration", "Configuration check, plane-wave network, rigid-body transition", "1", opt::Fidelity::Reduced,
                            {"plane-wave acoustic network", "rigid-body transition mechanics", "the structure's stated actuators"}, true, "", 0.05});
        c.limitations = {"candidates are states of one design: the design itself (component sizes, the number of resonators) is not a variable",
                         "wave quantities are band means of the plane-wave network",
                         "a simulation: a candidate has not been built or measured"};
    }
    const opt::Capabilities& capabilities() const override { return capabilities_; }
    const std::string& snapshotKey() const override { return key_; }

    Result<ConfigurationState> stateOf(const std::map<std::string, double, std::less<>>& bindings) const
    {
        ConfigurationState st = s_.current;
        if (auto it = bindings.find("configuration"); it != bindings.end()) {
            const auto i = static_cast<std::size_t>(std::lround(it->second));
            if (i >= s_.configurations.size())
                return Result<ConfigurationState>::failure("no configuration " + std::to_string(i));
            st = s_.configurations[i].state;
        }
        for (const auto& [key, value] : bindings) {
            const auto slash = key.find('/');
            if (slash == std::string::npos)
                continue;
            const std::string kind = key.substr(0, slash), id = key.substr(slash + 1);
            if (kind == "joint")
                st.joints[id] = value;
            else if (kind == "connection") {
                const Connection* c = s_.connection(id);
                const auto i = static_cast<std::size_t>(std::lround(value));
                if (!c || i >= c->states.size())
                    return Result<ConfigurationState>::failure(key + ": no such state");
                st.connections[id] = c->states[i].name;
            } else if (kind == "material") {
                const programmable::Component* c = s_.component(id);
                const auto i = static_cast<std::size_t>(std::lround(value));
                if (!c || i >= c->materialStates.size())
                    return Result<ConfigurationState>::failure(key + ": no such material state");
                st.materialStates[id] = c->materialStates[i].name;
            } else if (kind == "service") {
                if (std::lround(value) == 1)
                    st.stowed.insert(id);
                else
                    st.stowed.erase(id);
            }
        }
        if (std::any_of(s_.constraints.begin(), s_.constraints.end(), [](const GeometricConstraint& c) { return c.kind != ConstraintKind::Contact; })) {
            auto closed = closeLoops(s_, st);
            if (closed && closed.value().closed)
                st = closed.value().state;
        }
        return st;
    }

    opt::Evaluation evaluate(const std::map<std::string, double, std::less<>>& bindings, const std::string& modelId, JobContext*) const override
    {
        const auto start = std::chrono::steady_clock::now();
        opt::Evaluation e;
        e.model = {"programmable.configuration", "Configuration check, plane-wave network, rigid-body transition", "1", opt::Fidelity::Reduced, {},
                   config_, kProgrammableAdapterId, "1", key_};
        (void)modelId;
        auto st = stateOf(bindings);
        if (!st) {
            e.status = opt::Evaluation::Status::InvalidDesign;
            e.message = st.message();
            return e;
        }
        const ConfigurationCheck check = checkConfiguration(s_, st.value());
        e.quantities["valid"] = check.valid ? 1.0 : 0.0;
        if (!check.valid) {
            e.status = opt::Evaluation::Status::InvalidDesign;
            e.message = "not a physical configuration: " + check.summary();
            return e;
        }
        if (config_.contains("wave")) {
            const json wave = config_.at("wave");
            WaveSettings settings;
            settings.wallLosses = wave.value("wallLosses", true);
            for (const json& p : wave.value("ports", json::array()))
                settings.ports.push_back({p.value("id", std::string()), p.value("channel", std::string()), p.value("end", 0),
                                          p.value("kind", std::string("anechoic")), p.value("amplitude", 1.0)});
            const std::vector<double> frequencies = wave.value("frequencies", std::vector<double>{});
            const std::vector<double> band = wave.value("band", std::vector<double>{});
            auto r = waveResponse(s_, st.value(), settings, frequencies);
            if (!r) {
                e.status = opt::Evaluation::Status::Failed;
                e.message = r.message();
                return e;
            }
            const double low = band.size() == 2 ? band[0] : -1.0, high = band.size() == 2 ? band[1] : 1e300;
            int count = 0;
            double reflection = 0.0, absorption = 0.0;
            std::map<std::string, double> transmission;
            for (std::size_t k = 0; k < r.value().frequenciesHz.size(); ++k) {
                const double f = r.value().frequenciesHz[k];
                if (f < low || f > high)
                    continue;
                ++count;
                reflection += r.value().reflection[k];
                absorption += r.value().absorption[k];
                for (const auto& [port, list] : r.value().transmission)
                    transmission[port] += list[k];
            }
            if (count == 0) {
                e.status = opt::Evaluation::Status::Refused;
                e.message = "no frequency in the band";
                return e;
            }
            for (const auto& [port, sum] : transmission)
                e.quantities["wave.transmission." + port] = sum / count;
            e.quantities["wave.reflection"] = reflection / count;
            e.quantities["wave.absorption"] = absorption / count;
            for (const std::string& n : r.value().notes)
                e.notes.push_back(n);
        }
        if (config_.contains("transitionFrom")) {
            const Configuration* from = s_.configuration(config_.at("transitionFrom").get<std::string>());
            if (!from) {
                e.status = opt::Evaluation::Status::Refused;
                e.message = "transitionFrom is not a configuration";
                return e;
            }
            auto plan = planTransition(s_, from->state, st.value());
            if (!plan) {
                e.quantities["transition.feasible"] = 0.0;
                e.quantities["transition.energy"] = 0.0;
                e.quantities["transition.time"] = 0.0;
                e.warnings.push_back(plan.message());
            } else {
                auto r = simulateTransition(s_, plan.value());
                const bool ok = r.ok() && r.value().feasible;
                e.quantities["transition.feasible"] = ok ? 1.0 : 0.0;
                e.quantities["transition.energy"] = r.ok() ? r.value().energy.electricalInput + r.value().energy.switchingEnergy : 0.0;
                e.quantities["transition.time"] = plan.value().duration;
                if (r.ok() && !r.value().feasible && !r.value().reasons.empty())
                    e.warnings.push_back(r.value().reasons.front());
            }
        }
        e.details = {{"state", toJson(st.value())}};
        e.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        return e;
    }

    Status apply(const std::map<std::string, double, std::less<>>& bindings, Project& project) const override
    {
        auto st = stateOf(bindings);
        if (!st)
            return Status::failure(st.message());
        auto all = structuresOf(project);
        if (!all)
            return Status::failure(all.message());
        for (Structure& s : all.value())
            if (s.id == s_.id) {
                if (Status set = setCurrentState(s, st.value(), "optimization"); !set)
                    return set;
                return storeStructure(project, s);
            }
        return Status::failure("the project has no programmable structure " + s_.id);
    }

private:
    Structure s_;
    json config_;
    std::string key_;
    opt::Capabilities capabilities_;
};

}  // namespace

Result<std::shared_ptr<const opt::DesignEvaluator>> bindProgrammableAdapter(const json& snapshot, const json& configuration)
{
    using R = Result<std::shared_ptr<const opt::DesignEvaluator>>;
    if (!configuration.is_object() || !configuration.contains("structure"))
        return R::failure("the programmable adapter needs a structure");
    json doc = configuration.at("structure");
    if (doc.is_string()) {  // the id of a structure stored in the snapshot's project
        auto loaded = deserializeProject(snapshot);
        if (!loaded)
            return R::failure(loaded.message());
        auto all = structuresOf(*loaded.value().project);
        if (!all)
            return R::failure(all.message());
        const std::string id = doc.get<std::string>();
        bool found = false;
        for (const Structure& s : all.value())
            if (s.id == id) {
                doc = toJson(s);
                found = true;
            }
        if (!found)
            return R::failure("the project has no programmable structure " + id);
    }
    auto s = structureFromJson(doc);
    if (!s)
        return R::failure(s.message());
    json config = configuration;
    config.erase("structure");
    return std::shared_ptr<const opt::DesignEvaluator>(std::make_shared<ProgrammableAdapter>(s.take(), config));
}

void registerProgrammableOptimization(opt::AdapterRegistry& registry)
{
    registry.add(kProgrammableAdapterId, "Programmable structure configurations", bindProgrammableAdapter);
}

}  // namespace resonant::coupling
