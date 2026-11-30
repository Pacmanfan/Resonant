#include "coupling/HarvesterOptimization.h"

#include "coupling/EnergyHarvesterWorkspace.h"
#include "coupling/HarvesterComparison.h"
#include "coupling/HarvesterMaterials.h"
#include "coupling/HarvesterStructures.h"
#include "manipulators/Helmholtz.h"
#include "mechanics/PiezoelectricMaterials.h"
#include "optimization/Persistence.h"
#include "optimization/SceneBindings.h"
#include "project/Project.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

namespace opt = optimization;
using nlohmann::json;

namespace {

constexpr const char* kPrefix = "harvester/";
constexpr const char* kMaterialBinding = "harvester/material";
constexpr const char* kModel = "harvester.reduced-order";
constexpr double kPi = std::numbers::pi;

struct Limits {
    double maxStress = 0.0, maxStrain = 0.0, maxTipDisplacement = 0.0, maxVoltage = 0.0, maxCurrent = 0.0;
    double minNeckRadius = 0.0, minLayerThickness = 0.0, maxCavityVolume = 0.0;
    double resonanceLow = 0.0, resonanceHigh = 0.0;
    bool any() const
    {
        return maxStress > 0.0 || maxStrain > 0.0 || maxTipDisplacement > 0.0 || maxVoltage > 0.0 || maxCurrent > 0.0 || minNeckRadius > 0.0 ||
               minLayerThickness > 0.0 || maxCavityVolume > 0.0 || resonanceHigh > 0.0;
    }
};

// The collector's and the structure's air volume, m^3 (0 for a face in the wall without a structure).
double collectorVolume(const HarvesterDevice& d)
{
    double v = 0.0;
    if (d.collector.kind == "helmholtz")
        v += d.collector.helmholtz.volume() + d.collector.helmholtz.neckArea() * d.collector.helmholtz.neckLength;
    if (d.structure.kind != "none")
        if (auto net = structureNetwork(d.structure, d.system.medium); net.ok())
            for (const auto& e : net.value().elements) {
                const double r = 0.5 * (e.inRadius + e.outRadius);
                v += kPi * r * r * e.length;
            }
    return v;
}

class HarvesterAdapter final : public opt::SnapshotAdapter {
public:
    HarvesterAdapter(json snapshot, json configuration, HarvesterDevice device)
        : SnapshotAdapter(std::move(snapshot), std::move(configuration)), device_(std::move(device))
    {
        const json l = configuration_.value("limits", json::object());
        limits_.maxStress = l.value("maxStress", 0.0);
        limits_.maxStrain = l.value("maxStrain", 0.0);
        limits_.maxTipDisplacement = l.value("maxTipDisplacement", 0.0);
        limits_.maxVoltage = l.value("maxVoltage", 0.0);
        limits_.maxCurrent = l.value("maxCurrent", 0.0);
        limits_.minNeckRadius = l.value("minNeckRadius", 0.0);
        limits_.minLayerThickness = l.value("minLayerThickness", 0.0);
        limits_.maxCavityVolume = l.value("maxCavityVolume", 0.0);
        const std::vector<double> range = l.value("resonanceRange", std::vector<double>{});
        if (range.size() == 2) {
            limits_.resonanceLow = range[0];
            limits_.resonanceHigh = range[1];
        }
        const std::vector<double> sweep = configuration_.value("range", std::vector<double>{});
        start_ = sweep.size() == 2 ? sweep[0] : 0.5 * device_.system.source.frequency;
        end_ = sweep.size() == 2 ? sweep[1] : 1.5 * device_.system.source.frequency;
        points_ = configuration_.value("points", 121);
        fraction_ = configuration_.value("bandwidthFraction", 0.5);
        interval_ = configuration_.value("interval", 1.0);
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
        if (modelId != kModel)
            return fail(opt::Evaluation::Status::Refused, std::string("the energy harvester is evaluated by ") + kModel + ", not '" + modelId + "'");
        auto project = build(bindings);
        if (!project)
            return fail(opt::Evaluation::Status::InvalidDesign, project.message());
        auto workspace = harvesterWorkspaceOf(*project.value());
        if (!workspace)
            return fail(opt::Evaluation::Status::Failed, workspace.message());
        const HarvesterDevice* design = workspace.value().find(device_.id);
        if (!design)
            return fail(opt::Evaluation::Status::Failed, "the device is not in the design");
        auto response = harvesterFrequencyResponse(*design, start_, end_, points_);
        if (!response)
            return fail(opt::Evaluation::Status::InvalidDesign, response.message());
        const double f = response.value().powerResonance;
        auto solved = solveHarvesterHarmonic(*design, f);
        if (!solved)
            return fail(opt::Evaluation::Status::InvalidDesign, solved.message());
        const HarvesterHarmonicResult& r = solved.value();
        const HarvesterBandwidth band = harvesterBandwidth(response.value(), fraction_);
        double mass = 0.0, maxStress = 0.0, maxStrain = 0.0, tip = 0.0, voltage = 0.0, current = 0.0, thinnest = 1e300;
        auto system = harvesterSystem(*design);
        if (!system)
            return fail(opt::Evaluation::Status::InvalidDesign, system.message());
        std::vector<ElectricBellSystem> all = {system.value()};
        all.insert(all.end(), design->cavityResonators.begin(), design->cavityResonators.end());
        for (const auto& s : all) {
            for (const auto& l : s.resonator.layers) {
                mass += l.density * l.thickness * s.resonator.length * s.resonator.width;
                thinnest = std::min(thinnest, l.thickness);
            }
            mass += s.resonator.tipMass;
        }
        for (const auto& rr : r.resonators) {
            maxStress = std::max(maxStress, rr.maxStress);
            maxStrain = std::max(maxStrain, rr.maxStrain);
            tip = std::max(tip, std::abs(rr.tipDisplacement));
            voltage = std::max(voltage, std::abs(rr.voltage));
            current = std::max(current, std::abs(rr.current));
        }
        const double volume = collectorVolume(*design);
        auto ratio = [](double a, double b) { return b > 0.0 ? a / b : 0.0; };
        e.quantities = {{"loadPower", r.loadPower},
                        {"usefulEnergy", r.loadPower * interval_},
                        {"overallEfficiency", ratio(r.loadPower, r.availablePower)},
                        {"captureEfficiency", ratio(r.mechanicalInput, r.availablePower)},
                        {"conversionEfficiency", ratio(r.transferred, r.mechanicalInput)},
                        {"absorbedPower", r.absorbed},
                        {"availablePower", r.availablePower},
                        {"powerResonance", f},
                        {"bandwidth", band.width},
                        {"bandAboveThreshold", band.total},
                        {"mass", mass},
                        {"powerPerMass", ratio(r.loadPower, mass)},
                        {"collectorVolume", volume},
                        {"powerDensity", ratio(r.loadPower, volume)},
                        {"maxStress", maxStress},
                        {"maxStrain", maxStrain},
                        {"tipDisplacement", tip},
                        {"voltage", voltage},
                        {"current", current}};
        // The stated limits: every violation named.
        std::vector<std::string> violations;
        auto over = [&](double limit, double value, const std::string& what) {
            if (limit > 0.0 && value > limit)
                violations.push_back(what + " " + std::to_string(value) + " exceeds the stated " + std::to_string(limit));
        };
        over(limits_.maxStress, maxStress, "the root stress (Pa)");
        over(limits_.maxStrain, maxStrain, "the root strain");
        over(limits_.maxTipDisplacement, tip, "the tip deflection (m)");
        over(limits_.maxVoltage, voltage, "the voltage (V)");
        over(limits_.maxCurrent, current, "the current (A)");
        over(limits_.maxCavityVolume, volume, "the collector's volume (m^3)");
        if (limits_.minNeckRadius > 0.0 && design->collector.kind == "helmholtz" && design->collector.helmholtz.neckRadius < limits_.minNeckRadius)
            violations.push_back("the neck is narrower than the stated minimum feature");
        if (limits_.minLayerThickness > 0.0 && thinnest < limits_.minLayerThickness)
            violations.push_back("a layer is thinner than the stated minimum");
        if (limits_.resonanceHigh > 0.0 && (f < limits_.resonanceLow || f > limits_.resonanceHigh))
            violations.push_back("the power resonance " + std::to_string(f) + " Hz lies outside the required range");
        e.quantities["constraint.violations"] = double(violations.size());
        // The reduced-order model's own validity, always required: a candidate outside it is not a prediction of the model.
        std::vector<std::string> invalid;
        const double k = 2.0 * kPi * f / design->system.medium.soundSpeed;
        if (design->collector.kind == "helmholtz") {
            const auto& h = design->collector.helmholtz;
            if (k * std::max(2.0 * h.cavityRadius, h.cavityLength) > 0.5)
                invalid.push_back("the cavity is not small against the wavelength (k times its size above 0.5): the lumped resonator does not hold");
            auto a = manipulators::analyzeHelmholtz(h);
            if (a.ok() && k * a.value().effectiveLength > 0.5)
                invalid.push_back("the neck is not short against the wavelength (k L_eff above 0.5)");
            if (h.neckRadius > 0.4 * h.cavityRadius)
                invalid.push_back("the neck is wide against the cavity: the inner end correction is outside its range");
        }
        if (!r.availableKnown)
            invalid.push_back("the aperture's available power is not known (the aperture is not compact)");
        for (const auto& w : r.warnings)
            if (w.find("first cross mode") != std::string::npos)
                invalid.push_back(w);
        e.quantities["validity.violations"] = double(invalid.size());
        json details = {{"powerResonance", f}, {"band", {{"lower", band.lower}, {"upper", band.upper}, {"truncated", band.truncated}}},
                        {"violations", violations}, {"validity", invalid}, {"ratios", json::array()}};
        for (const auto& x : r.ratios)
            details["ratios"].push_back(x.toJson());
        if (!violations.empty() && manufacturingMode() == "report")
            e.warnings.push_back("the stated limits are reported, not enforced (mode 'report'): this design violates " + std::to_string(violations.size()) +
                                 " of them, first: " + violations.front());
        if (!r.verified)
            e.warnings.push_back("the energy accounting of this design's solution is not verified");
        if (band.truncated)
            e.warnings.push_back("the useful band reaches an end of the swept range: widen the range");
        for (const auto& w : r.warnings)
            e.warnings.push_back(w);
        e.warnings.push_back("an optimized design is a prediction of the reduced-order model, not a validated device");
        e.model.modelId = kModel;
        e.model.modelName = "Energy harvester, reduced-order";
        e.model.version = "1";
        e.model.fidelity = opt::Fidelity::Reduced;
        e.model.assumptions = {std::string(fidelityStatement(HarvesterFidelity::ReducedOrder)),
                               "each design is evaluated at its own power resonance between " + std::to_string(start_) + " and " + std::to_string(end_) + " Hz"};
        e.model.settings = {{"range", {start_, end_}}, {"points", points_}, {"bandwidthFraction", fraction_}, {"interval", interval_}};
        e.model.adapterId = kHarvesterAdapterId;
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
        auto workspace = harvesterWorkspaceOf(project);
        if (!workspace)
            return Result<bool>::failure(workspace.message());
        HarvesterWorkspace w = workspace.take();
        const HarvesterDevice* design = w.find(device_.id);
        if (!design)
            return Result<bool>::failure("the project has no energy harvester '" + device_.id + "'");
        Result<HarvesterDevice> changed = *design;
        if (key == kMaterialBinding) {
            const long index = std::lround(value);
            if (index < 0 || index >= long(materials_.size()))
                return Result<bool>::failure("the material choice is out of range");
            auto system = withTransducerMaterial(design->system, 0, materials_[size_t(index)]);
            if (!system)
                return Result<bool>::failure(system.message());
            HarvesterDevice d = *design;
            d.system = system.take();
            if (Status v = d.validate(); !v)
                return Result<bool>::failure(v.message());
            changed = d;
        } else {
            changed = withHarvesterParameter(*design, std::string(key.substr(std::string_view(kPrefix).size())), value);
        }
        if (!changed)
            return Result<bool>::failure(changed.message());
        if (Status s = w.put(changed.take()); !s)
            return Result<bool>::failure(s.message());
        storeHarvesterWorkspace(project, w);
        return true;
    }

private:
    std::string manufacturingMode() const { return configuration_.value("manufacturing", std::string("constrain")); }

    void describe()
    {
        opt::Capabilities& c = capabilities_;
        c.adapterId = kHarvesterAdapterId;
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
        for (const HarvesterParameter& hp : harvesterParameters(device_)) {
            const BellParameter& p = hp.parameter;
            // Design variables: the collector, the cantilever, the transducer's electrodes and the load. Not the incident wave,
            // the medium, the boundary, a sign or a tabulated constant of the transducer (its material is a choice of its own).
            const bool design = hp.stage == "collection" || hp.stage == "resonator" || hp.stage == "load" ||
                                (hp.stage == "transducer" && p.path.find("electrode") != std::string::npos);
            if (!design || !(p.value > 0.0) || p.path.find("viscosity") != std::string::npos || p.path.find("rootStiffness") != std::string::npos)
                continue;
            opt::DesignVariable v;
            v.id = p.path;
            v.label = p.label;
            v.binding = std::string(kPrefix) + p.path;
            v.unit = p.unit;
            v.group = hp.stage;
            v.initial = p.value;
            v.lower = p.value / 4.0;
            v.upper = p.value * 4.0;
            if (p.path.find("electrode") != std::string::npos || p.path.find("poissonRatio") != std::string::npos ||
                p.path.find("dampingRatio") != std::string::npos || p.path.find("lossFactor") != std::string::npos) {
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
            const auto it = std::find(materials_.begin(), materials_.end(), device_.system.transducers.front().material);
            m.initial = it == materials_.end() ? 0.0 : double(it - materials_.begin());
            m.group = "transducer";
            offer(m);
        }
        c.quantities = {
            {"loadPower", "Power in the load", "W", "the time-averaged power in the load resistors at the design's power resonance", {}, {}, false},
            {"usefulEnergy", "Useful energy", "J", "the load's average power over the stated interval (steady state)", {}, {}, false},
            {"overallEfficiency", "Overall useful efficiency", "", "load power over the aperture's available power", "the available power", {}, false},
            {"captureEfficiency", "Acoustic capture efficiency", "", "the cantilevers' input over the aperture's available power", "the available power", {}, false},
            {"conversionEfficiency", "Electromechanical conversion efficiency", "", "the piezoelectric transfer over the cantilevers' input", "the cantilevers' input", {}, false},
            {"absorbedPower", "Absorbed power", "W", "the aperture's work less its re-radiation", {}, {}, false},
            {"availablePower", "Available power", "W", "the most a passive receiver of the aperture takes from the wave", {}, {}, false},
            {"powerResonance", "Power resonance", "Hz", "where the design delivers most in the swept range", {}, {}, false},
            {"bandwidth", "Useful band", "Hz", "the contiguous band around the peak where the load power is at least the stated fraction of it", {}, {}, false},
            {"bandAboveThreshold", "Band above the threshold", "Hz", "all of the swept range above the stated fraction of the peak", {}, {}, false},
            {"mass", "Mass", "kg", "the cantilevers (layers and tip masses)", {}, {}, false},
            {"powerPerMass", "Power per mass", "W/kg", "load power over the cantilevers' mass", "the cantilevers' mass", {}, false},
            {"collectorVolume", "Collector volume", "m^3", "the air in the neck, the cavity and the structure", {}, {}, false},
            {"powerDensity", "Power density", "W/m^3", "load power over the collector's volume (0 without one)", "the collector's volume", {}, false},
            {"maxStress", "Largest root stress", "Pa", "the largest root strain times the stiffest layer's modulus", {}, {}, false},
            {"maxStrain", "Largest root strain", "", "at the root's outer fibre", {}, {}, false},
            {"tipDisplacement", "Largest tip deflection", "m", "the amplitude", {}, {}, false},
            {"voltage", "Largest load voltage", "V", "the amplitude", {}, {}, false},
            {"current", "Largest load current", "A", "the amplitude", {}, {}, false},
            {"constraint.violations", "Violated limits", "", "the number of stated limits the design violates", {}, {}, false},
            {"validity.violations", "Outside the model", "", "the number of the reduced-order model's validity conditions the design violates", {}, {}, false},
        };
        c.models = {{kModel, "Energy harvester, reduced-order", "1", opt::Fidelity::Reduced, {std::string(fidelityStatement(HarvesterFidelity::ReducedOrder))}, true, {},
                     0.05}};
        c.constants = {{"referenceFrequency", device_.system.source.frequency}};
        {
            opt::DesignConstraint k;
            k.id = "model-validity";
            k.label = "Within the reduced-order model's validity (a compact cavity, neck and aperture; plane waves in a structure)";
            k.quantity = "validity.violations";
            k.relation = opt::Relation::AtMost;
            k.limit = 0.0;
            k.hard = true;
            k.category = opt::ConstraintCategory::Physical;
            c.requiredConstraints.push_back({k, "a candidate outside the model's validity is not a prediction of it"});
        }
        if (limits_.any() && manufacturingMode() == "constrain") {
            opt::DesignConstraint k;
            k.id = "limits";
            k.label = "Within the stated limits (stress, strain, deflection, voltage, current, features, volume, resonance range)";
            k.quantity = "constraint.violations";
            k.relation = opt::Relation::AtMost;
            k.limit = 0.0;
            k.hard = true;
            k.category = opt::ConstraintCategory::Manufacturing;
            c.requiredConstraints.push_back({k, "the configuration states these limits; mode 'constrain'"});
        }
        c.limitations = {"every candidate is evaluated on its own copy of the device, at its own power resonance in the stated range",
                         "an optimized design is a prediction of the reduced-order model, not a validated device",
                         "the incident wave and the medium are the device's; the cantilevers are reduced-order and rigidly clamped"};
        if (limits_.any() && manufacturingMode() == "report")
            c.limitations.push_back("the stated limits are reported, not enforced (mode 'report'): violating designs can be among the results, and each says so");
    }

    HarvesterDevice device_;
    Limits limits_;
    std::vector<std::string> materials_;
    double start_ = 0.0, end_ = 0.0, fraction_ = 0.5, interval_ = 1.0;
    int points_ = 121;
};

}  // namespace

Result<std::shared_ptr<const opt::DesignEvaluator>> bindHarvesterAdapter(const json& snapshot, const json& configuration)
{
    using R = Result<std::shared_ptr<const opt::DesignEvaluator>>;
    auto project = opt::projectFromSnapshot(snapshot);
    if (!project)
        return R::failure(project.message());
    auto workspace = harvesterWorkspaceOf(*project.value());
    if (!workspace)
        return R::failure(workspace.message());
    const std::string id = configuration.value("device", std::string());
    const HarvesterDevice* device = workspace.value().find(id);
    if (!device)
        return R::failure("the project has no energy harvester '" + id + "'");
    if (!device->system.circuit.linear())
        return R::failure("a device with a rectifier has no steady figures of merit to optimize: use a linear load");
    const std::string mode = configuration.value("manufacturing", std::string("constrain"));
    if (mode != "constrain" && mode != "report")
        return R::failure("the limits' mode is 'constrain' or 'report' (a silent relaxation is not offered), not '" + mode + "'");
    const std::vector<double> range = configuration.value("range", std::vector<double>{});
    if (!range.empty() && (range.size() != 2 || !(range[0] > 0.0) || !(range[1] > range[0])))
        return R::failure("the range is [start, end] with 0 < start < end");
    const double fraction = configuration.value("bandwidthFraction", 0.5);
    if (!(fraction > 0.0 && fraction < 1.0))
        return R::failure("the useful band's threshold is a fraction between 0 and 1");
    for (const json& name : configuration.value("materialChoices", json::array())) {
        if (!name.is_string())
            return R::failure("material choices are names of tabulated piezoelectric materials");
        if (auto known = mechanics::piezoelectricMaterial(name.get<std::string>()); !known)
            return R::failure(known.message());
    }
    return R(std::make_shared<HarvesterAdapter>(snapshot, configuration, *device));
}

void registerHarvesterOptimization(opt::AdapterRegistry& registry)
{
    registry.add(kHarvesterAdapterId, "The energy harvester (incident sound to electrical load)", bindHarvesterAdapter);
    // A starting point: the load and the collector's tuning of the project's first device for the most power at its power
    // resonance, the model's validity required. The objective's scale is the device's available power, so the value the
    // engine sees is the fraction of it that the load receives.
    registry.addTemplate(
        {"harvester.load-and-tuning", "Energy harvester: load and tuning for the most power",
         "Maximize the load's time-averaged power at the device's power resonance (in 0.7 to 1.3 times the source's frequency) by "
         "the load resistance and, behind a Helmholtz resonator, the cavity's length; candidates outside the lumped model's "
         "validity are rejected with the reason.",
         kHarvesterAdapterId, [](const Project& project) -> Result<json> {
             using R = Result<json>;
             auto w = harvesterWorkspaceOf(project);
             if (!w)
                 return R::failure(w.message());
             if (w.value().devices.empty())
                 return R::failure("the project holds no energy harvester: add the reference device first");
             const HarvesterDevice& d = w.value().devices.front();
             const double f = d.system.source.frequency;
             const json config = {{"device", d.id}, {"range", {0.7 * f, 1.3 * f}}, {"points", 69}};
             auto ev = bindHarvesterAdapter(opt::designSnapshot(project), config);
             if (!ev)
                 return R::failure(ev.message());
             auto described = describeHarvester(d);
             if (!described)
                 return R::failure(described.message());
             opt::OptimizationProblem p;
             p.id = "harvester-load-and-tuning";
             p.name = "Load and tuning of " + (d.name.empty() ? d.id : d.name);
             p.adapterId = kHarvesterAdapterId;
             p.adapterConfig = config;
             p.modelId = "harvester.reduced-order";
             std::vector<std::string> bindings = {"harvester/circuit.resistance"};
             if (d.collector.kind == "helmholtz")
                 bindings.push_back("harvester/collector.helmholtz.cavityLength");
             for (const auto& b : bindings) {
                 const opt::DesignVariable* v = ev.value()->capabilities().variable(b);
                 if (!v)
                     return R::failure("the adapter offers no variable '" + b + "'");
                 p.space.variables.push_back(*v);
             }
             opt::Objective o;
             o.id = "power";
             o.label = "Load power (time-averaged)";
             o.quantity = "loadPower";
             o.sense = opt::Sense::Maximize;
             o.scale = described.value().availablePower;
             o.unit = "W";
             p.objectives.push_back(o);
             p.algorithm.algorithm = "nelder-mead";
             p.algorithm.maxEvaluations = 120;
             return R(opt::toJson(p));
         }});
}

}  // namespace resonant::coupling
