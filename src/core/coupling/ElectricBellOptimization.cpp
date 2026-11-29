#include "coupling/ElectricBellOptimization.h"

#include "coupling/ElectricBellStudies.h"
#include "coupling/ElectricBellWorkspace.h"
#include "mechanics/PiezoelectricMaterials.h"
#include "optimization/Persistence.h"
#include "optimization/SceneBindings.h"
#include "project/Project.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace resonant::coupling {

namespace opt = optimization;
using nlohmann::json;

namespace {

constexpr const char* kPrefix = "bell/";
constexpr const char* kMaterialBinding = "bell/material";

struct Limits {
    double minLayerThickness = 0.0, maxLength = 0.0, maxStrain = 0.0, maxMass = 0.0;
    bool any() const { return minLayerThickness > 0.0 || maxLength > 0.0 || maxStrain > 0.0 || maxMass > 0.0; }
};

class BellAdapter final : public opt::SnapshotAdapter {
public:
    BellAdapter(json snapshot, json configuration, ElectricBellSystem system)
        : SnapshotAdapter(std::move(snapshot), std::move(configuration)), system_(std::move(system))
    {
        const json l = configuration_.value("limits", json::object());
        limits_.minLayerThickness = l.value("minLayerThickness", 0.0);
        limits_.maxLength = l.value("maxLength", 0.0);
        limits_.maxStrain = l.value("maxStrain", 0.0);
        limits_.maxMass = l.value("maxMass", 0.0);
        describe();
        finishBinding();
    }

    opt::Evaluation evaluate(const std::map<std::string, double, std::less<>>& bindings, const std::string& modelId, JobContext*) const override
    {
        using clock = std::chrono::steady_clock;
        const auto start = clock::now();
        opt::Evaluation e;
        auto fail = [&](opt::Evaluation::Status status, const std::string& message) {
            e.status = status;
            e.message = message;
            return e;
        };
        if (modelId != "bell.reduced-order" && modelId != "bell.modal")
            return fail(opt::Evaluation::Status::Refused, "the electric bell is evaluated by bell.reduced-order or bell.modal, not '" + modelId + "'");
        auto project = build(bindings);
        if (!project)
            return fail(opt::Evaluation::Status::InvalidDesign, project.message());
        auto workspace = bellWorkspaceOf(*project.value());
        if (!workspace)
            return fail(opt::Evaluation::Status::Failed, workspace.message());
        const ElectricBellSystem* design = workspace.value().find(system_.id);
        if (!design)
            return fail(opt::Evaluation::Status::Failed, "the system is not in the design");
        BellSolveOptions options;
        options.fidelity = modelId == "bell.modal" ? BellFidelity::Modal : BellFidelity::ReducedOrder;
        options.modes = 3;
        double frequency = 0.0;
        const bool retune = configuration_.value("retune", true);
        if (retune) {
            auto tuned = bellPowerResonance(*design, options);
            if (!tuned)
                return fail(opt::Evaluation::Status::InvalidDesign, tuned.message());
            frequency = tuned.value();
        }
        auto metrics = bellMetrics(*design, frequency, options);
        if (!metrics)
            return fail(opt::Evaluation::Status::InvalidDesign, metrics.message());
        const BellMetrics& m = metrics.value();
        e.quantities = {{"loadPower", m.loadPower},
                        {"conversionEfficiency", m.conversionEfficiency},
                        {"captureRatio", m.captureRatio},
                        {"voltage", m.voltage},
                        {"current", m.current},
                        {"tipDisplacement", m.tipDisplacement},
                        {"maxStrain", m.maxStrain},
                        {"maxStress", m.maxStress},
                        {"driveFrequency", m.frequency},
                        {"shortCircuitFrequency", m.shortCircuitHz},
                        {"openCircuitFrequency", m.openCircuitHz},
                        {"couplingSquared", m.couplingSquared},
                        {"mass", m.mass},
                        {"piezoVolume", m.piezoVolume}};
        json details = {{"metrics", m.toJson()}, {"retuned", retune}};
        if (configuration_.value("bandwidth", false)) {
            const double centre = m.frequency;
            auto response = bellFrequencyResponse(*design, 0.8 * centre, 1.2 * centre, 81, options);
            if (!response)
                return fail(opt::Evaluation::Status::Failed, response.message());
            e.quantities["halfPowerBandwidth"] = response.value().halfPowerBandwidth;
            e.quantities["quality"] = response.value().quality;
        }
        // The stated limits.
        std::vector<std::string> violations;
        if (limits_.minLayerThickness > 0.0)
            for (const auto& layer : design->resonator.layers)
                if (layer.thickness < limits_.minLayerThickness)
                    violations.push_back("the layer '" + layer.name + "' is thinner than the stated minimum");
        if (limits_.maxLength > 0.0 && design->resonator.length > limits_.maxLength)
            violations.push_back("the resonator is longer than the stated maximum");
        if (limits_.maxStrain > 0.0 && m.maxStrain > limits_.maxStrain)
            violations.push_back("the bending strain exceeds the stated limit");
        if (limits_.maxMass > 0.0 && m.mass > limits_.maxMass)
            violations.push_back("the mass exceeds the stated limit");
        e.quantities["manufacturing.violations"] = double(violations.size());
        details["violations"] = violations;
        if (!violations.empty() && manufacturingMode() == "report")
            e.warnings.push_back("the stated limits are reported, not enforced (mode 'report'): this design violates " + std::to_string(violations.size()) +
                                 " of them, first: " + violations.front());
        for (const auto& w : m.warnings)
            e.warnings.push_back(w);
        if (!m.verified)
            e.warnings.push_back("the energy accounting of this design's solution is not verified");
        e.warnings.push_back("an optimized design is a prediction of the model, not a validated device");
        e.model.modelId = modelId;
        e.model.modelName = modelId == "bell.modal" ? "Electric bell, modal" : "Electric bell, reduced-order";
        e.model.version = "1";
        e.model.fidelity = modelId == "bell.modal" ? opt::Fidelity::Reduced : opt::Fidelity::Analytical;
        e.model.assumptions = {std::string(fidelityStatement(options.fidelity)),
                               retune ? "each design is driven at its own power resonance" : "every design is driven at the system's stated frequency"};
        e.model.settings = options.toJson();
        e.model.adapterId = kBellAdapterId;
        e.model.adapterVersion = "1";
        e.model.snapshotKey = snapshotKey();
        e.details = details;
        e.seconds = std::chrono::duration<double>(clock::now() - start).count();
        return e;
    }

protected:
    Result<bool> applyDomainBinding(Project& project, std::string_view key, double value) const override
    {
        if (key.substr(0, std::string_view(kPrefix).size()) != kPrefix)
            return false;
        auto workspace = bellWorkspaceOf(project);
        if (!workspace)
            return Result<bool>::failure(workspace.message());
        BellWorkspace w = workspace.take();
        ElectricBellSystem* design = w.find(system_.id);
        if (!design)
            return Result<bool>::failure("the project has no electric-bell system '" + system_.id + "'");
        Result<ElectricBellSystem> changed = *design;
        if (key == kMaterialBinding) {
            const long index = std::lround(value);
            if (index < 0 || index >= long(materials_.size()))
                return Result<bool>::failure("the material choice is out of range");
            changed = withTransducerMaterial(*design, 0, materials_[size_t(index)]);
        } else {
            changed = withBellParameter(*design, std::string(key.substr(std::string_view(kPrefix).size())), value);
        }
        if (!changed)
            return Result<bool>::failure(changed.message());
        *design = changed.take();
        storeBellWorkspace(project, w);
        return true;
    }

private:
    std::string manufacturingMode() const { return configuration_.value("manufacturing", std::string("constrain")); }

    void describe()
    {
        opt::Capabilities& c = capabilities_;
        c.adapterId = kBellAdapterId;
        c.domain = "conversion";
        c.version = "1";
        c.threadSafe = true;
        std::vector<std::string> wanted;
        if (configuration_.contains("variables") && configuration_["variables"].is_array())
            for (const json& v : configuration_["variables"])
                wanted.push_back(v.get<std::string>());
        auto offer = [&](opt::DesignVariable v) {
            if (wanted.empty() || std::find(wanted.begin(), wanted.end(), v.binding) != wanted.end())
                c.variables.push_back(std::move(v));
        };
        for (const BellParameter& p : bellParameters(system_)) {
            // Design variables: what a designer can change - the drive frequency, the resonator, the
            // transducer and the load. Not the source's place and strength, the fluid or a sign.
            const bool design = p.path == "source.frequency" || p.group == "mechanical" || p.group == "piezoelectric" || p.group == "electrical";
            if (!design || !(p.value > 0.0) || p.path.find(".poling") != std::string::npos || p.path.find(".d31") != std::string::npos)
                continue;
            opt::DesignVariable v;
            v.id = p.path;
            v.label = p.label;
            v.binding = std::string(kPrefix) + p.path;
            v.unit = p.unit;
            v.group = p.group;
            v.initial = p.value;
            v.lower = p.value / 4.0;
            v.upper = p.value * 4.0;
            if (p.path.find("electrode") != std::string::npos || p.path.find("poissonRatio") != std::string::npos ||
                p.path.find("dampingRatio") != std::string::npos || p.path.find("lossFactor") != std::string::npos) {
                // Fractions and ratios keep their physical range.
                v.lower = std::max(0.05 * p.value, 1e-6);
                v.upper = p.path.find("poissonRatio") != std::string::npos ? 0.49 : std::min(1.0, 4.0 * p.value);
                if (p.path.find("dampingRatio") != std::string::npos)
                    v.upper = std::min(0.5, 4.0 * p.value);
            }
            v.role = p.path.find("thickness") != std::string::npos ? opt::VariableRole::Thickness : opt::VariableRole::Other;
            offer(v);
        }
        for (const json& name : configuration_.value("materialChoices", json::array()))
            materials_.push_back(name.get<std::string>());
        if (!materials_.empty()) {
            opt::DesignVariable m;
            m.id = "material";
            m.label = "Transducer material";
            m.binding = kMaterialBinding;
            m.kind = opt::VariableKind::Categorical;
            m.role = opt::VariableRole::MaterialSelection;
            m.choices = materials_;
            m.lower = 0.0;
            m.upper = double(materials_.size() - 1);
            const auto it = std::find(materials_.begin(), materials_.end(), system_.transducers.front().material);
            m.initial = it == materials_.end() ? 0.0 : double(it - materials_.begin());
            m.group = "piezoelectric";
            offer(m);
        }
        c.quantities = {
            {"loadPower", "Power in the load", "W", "the time-averaged power in the load resistor", {}, {}, false},
            {"conversionEfficiency", "Conversion efficiency", "", "load power over the power the blocked sound pressure delivers to the moving face",
             "the power delivered to the face", {}, false},
            {"captureRatio", "Capture ratio", "", "load power over incident intensity times face area (not bounded by one)", "intensity times face area", {}, false},
            {"voltage", "Load voltage", "V", "the amplitude of the terminal voltage", {}, {}, false},
            {"current", "Load current", "A", "the amplitude of the current through the load", {}, {}, false},
            {"tipDisplacement", "Tip deflection", "m", "the amplitude of the tip's deflection", {}, {}, false},
            {"maxStrain", "Largest bending strain", "", "at the root's outer fibre", {}, {}, false},
            {"maxStress", "Largest bending stress", "Pa", "the largest strain times the stiffest layer's modulus", {}, {}, false},
            {"driveFrequency", "Drive frequency", "Hz", "the frequency the design was evaluated at (its power resonance when re-tuned)", {}, {}, false},
            {"shortCircuitFrequency", "Short-circuit resonance", "Hz", "of the first mode", {}, {}, false},
            {"openCircuitFrequency", "Open-circuit resonance", "Hz", "of the first mode", {}, {}, false},
            {"couplingSquared", "Device coupling k^2", "", "theta^2 / (k C) of the first mode", {}, {}, false},
            {"mass", "Mass", "kg", "the beam and its tip mass", {}, {}, false},
            {"piezoVolume", "Piezoelectric volume", "m^3", "the volume of the transducer layers", {}, {}, false},
            {"manufacturing.violations", "Violated limits", "", "the number of stated limits the design violates", {}, {}, false},
        };
        if (configuration_.value("bandwidth", false)) {
            c.quantities.push_back({"halfPowerBandwidth", "Half-power bandwidth", "Hz", "between the half-power points of the load power", {}, {}, false});
            c.quantities.push_back({"quality", "Quality factor", "", "power resonance over half-power bandwidth", {}, {}, false});
        }
        c.models = {{"bell.reduced-order", "Electric bell, reduced-order", "1", opt::Fidelity::Analytical,
                     {std::string(fidelityStatement(BellFidelity::ReducedOrder))}, true, {}, 0.0005},
                    {"bell.modal", "Electric bell, modal", "1", opt::Fidelity::Reduced, {std::string(fidelityStatement(BellFidelity::Modal))}, true, {}, 0.002}};
        c.constants = {{"referenceFrequency", system_.source.frequency}};
        if (limits_.any() && manufacturingMode() == "constrain") {
            opt::DesignConstraint k;
            k.id = "manufacturing";
            k.label = "Within the stated limits (layer thickness, length, strain, mass)";
            k.quantity = "manufacturing.violations";
            k.relation = opt::Relation::AtMost;
            k.limit = 0.0;
            k.hard = true;
            k.category = opt::ConstraintCategory::Manufacturing;
            c.requiredConstraints.push_back({k, "the configuration states these limits; manufacturing mode 'constrain'"});
        }
        c.limitations = {"every candidate is evaluated on its own copy of the design",
                         "an optimized design is a prediction of the reduced-order or modal model, not a validated device",
                         "the source is prescribed and the resonator is a layered cantilever: the adapter designs within that family"};
        if (limits_.any() && manufacturingMode() == "report")
            c.limitations.push_back("the stated limits are reported, not enforced (mode 'report'): violating designs can be among the results, and each says so");
    }

    ElectricBellSystem system_;
    Limits limits_;
    std::vector<std::string> materials_;
};

}  // namespace

Result<std::shared_ptr<const opt::DesignEvaluator>> bindBellAdapter(const json& snapshot, const json& configuration)
{
    using R = Result<std::shared_ptr<const opt::DesignEvaluator>>;
    auto project = opt::projectFromSnapshot(snapshot);
    if (!project)
        return R::failure(project.message());
    auto workspace = bellWorkspaceOf(*project.value());
    if (!workspace)
        return R::failure(workspace.message());
    const std::string id = configuration.value("system", std::string());
    const ElectricBellSystem* system = workspace.value().find(id);
    if (!system)
        return R::failure("the project has no electric-bell system '" + id + "'");
    if (system->circuit.kind == "rectifier-storage")
        return R::failure("a system with a rectifier has no harmonic figures of merit to optimize: use a linear load");
    const std::string mode = configuration.value("manufacturing", std::string("constrain"));
    if (mode == "ignore")
        return R::failure("the manufacturing mode 'ignore' would relax the stated limits silently: use 'report' (every violating design is flagged) or 'constrain'");
    if (mode != "constrain" && mode != "report")
        return R::failure("the manufacturing mode is 'constrain' or 'report', not '" + mode + "'");
    for (const json& name : configuration.value("materialChoices", json::array())) {
        if (!name.is_string())
            return R::failure("material choices are names of tabulated piezoelectric materials");
        if (auto known = mechanics::piezoelectricMaterial(name.get<std::string>()); !known)
            return R::failure(known.message());
    }
    return R(std::make_shared<BellAdapter>(snapshot, configuration, *system));
}

void registerBellOptimization(opt::AdapterRegistry& registry)
{
    registry.add(kBellAdapterId, "The Electric Bell (acoustic to electrical conversion)", bindBellAdapter);
}

}  // namespace resonant::coupling
