#include "coupling/HarvesterLaboratory.h"

#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/EnergyHarvesterWorkspace.h"
#include "experiments/ExperimentProject.h"
#include "laboratory/Laboratory.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;
namespace ex = experiments;

namespace {

// The parameters a measurement of the harvester can inform, by parameter path.
struct Parameter {
    const char* id;
    const char* label;
    const char* unit;
    double lower, upper;
    const char* meaning;
};

const Parameter kParameters[] = {
    {"resonator.dampingRatio", "Modal damping ratio", "1", 1e-5, 0.5, "of the cantilever's bending mode (viscous)"},
    {"transducers.0.d31", "Piezoelectric constant d31", "C/N", -1e-9, 1e-9, "of the transducer layer"},
    {"transducers.0.eps33T", "Relative permittivity eps33^T", "1", 1.0, 1e5, "of the transducer layer at constant stress"},
    {"resonator.layers.0.youngsModulus", "Substrate modulus", "Pa", 1e8, 1e12, "Young's modulus of the first layer along the beam"},
    {"resonator.layers.1.youngsModulus", "Second layer's modulus", "Pa", 1e8, 1e12, "Young's modulus of the second layer along the beam (1 / s11^E for a transducer)"},
    {"collector.helmholtz.cavityLength", "Effective cavity length", "m", 1e-3, 1.0, "the Helmholtz cavity's length, its tuning"},
};

bool known(const std::string& path)
{
    for (const auto& p : kParameters)
        if (path == p.id)
            return true;
    return false;
}

std::vector<LabModelParameter> parametersOf(const HarvesterDevice& d)
{
    std::vector<LabModelParameter> out;
    for (const auto& p : kParameters)
        if (auto v = harvesterParameter(d, p.id); v.ok())  // only what the device has
            out.push_back({p.id, p.label, p.unit, p.meaning, v.value(), p.lower, p.upper});
    return out;
}

std::string deviceIdOf(const json& cfg, const Project& project)
{
    if (cfg.contains("inline"))
        return cfg["inline"].value("id", std::string());
    if (cfg.contains("revision")) {
        auto w = harvesterWorkspaceOf(project);
        if (w)
            if (const HarvesterRevision* r = w.value().revision(cfg.value("revision", std::string())))
                return r->device.id;
        return {};
    }
    return cfg.value("device", std::string());
}

}  // namespace

Result<HarvesterDevice> harvesterLaboratoryDevice(const json& cfg, const Project& project)
{
    using R = Result<HarvesterDevice>;
    HarvesterDevice d;
    if (cfg.contains("inline")) {
        auto parsed = HarvesterDevice::fromJson(cfg["inline"]);
        if (!parsed)
            return R::failure(parsed.message());
        d = parsed.take();
    } else if (cfg.contains("revision")) {
        auto w = harvesterWorkspaceOf(project);
        if (!w)
            return R::failure(w.message());
        const HarvesterRevision* r = w.value().revision(cfg.value("revision", std::string()));
        if (!r)
            return R::failure("the project has no energy-harvester revision '" + cfg.value("revision", std::string()) + "'");
        d = r->device;
    } else if (const std::string id = cfg.value("device", std::string()); id.empty()) {
        d = HarvesterDevice::reference();
    } else {
        auto w = harvesterWorkspaceOf(project);
        if (!w)
            return R::failure(w.message());
        const HarvesterDevice* found = w.value().find(id);
        if (!found)
            return R::failure("the project has no energy harvester '" + id + "'");
        d = *found;
    }
    // The measured setup: changes by parameter path (a load, the incident amplitude ...).
    if (cfg.contains("changes")) {
        if (!cfg["changes"].is_object())
            return R::failure("the changes are an object of parameter paths and values");
        for (const auto& [path, value] : cfg["changes"].items()) {
            if (!value.is_number())
                return R::failure("the change of '" + path + "' is not a number");
            auto changed = withHarvesterParameter(d, path, value.get<double>());
            if (!changed)
                return R::failure(changed.message());
            d = changed.take();
        }
    }
    return d;
}

Result<HarvesterDevice> withHarvesterLaboratoryParameters(const HarvesterDevice& device, const std::map<std::string, double>& parameters)
{
    using R = Result<HarvesterDevice>;
    HarvesterDevice d = device;
    for (const auto& [path, value] : parameters) {
        if (!known(path))
            return R::failure("'" + path + "' is not a parameter of the energy-harvester laboratory model (the setup's values are the configuration's changes)");
        auto changed = withHarvesterParameter(d, path, value);
        if (!changed)
            return R::failure(changed.message());
        d = changed.take();
    }
    return d;
}

LabModel harvesterLaboratoryModel()
{
    LabModel m;
    m.id = kHarvesterLabModel;
    m.title = "Energy harvester: output over frequency";
    m.domain = "acoustic";
    m.observable = "the load's voltage, current or power; the tip's displacement, velocity or acceleration; the cavity's or the incident pressure; the "
                   "terminals' electrical impedance (peak amplitudes; the power time-averaged)";
    m.axis = "frequency (Hz)";
    m.assumptions = "the device's coupled steady solution (reduced-order: the lumped collector and the cantilever's first mode, linear); the incident "
                    "wave a plane wave of the stated amplitude; the load stated";
    m.complex = false;
    m.scalar = false;
    m.parameters = parametersOf(HarvesterDevice::reference());
    m.configuration = {"device", "revision", "inline", "changes", "output", "resistancesAtFrequency"};
    return m;
}

Result<std::vector<LabModelParameter>> harvesterLaboratoryParameters(const json& cfg, const Project& project)
{
    using R = Result<std::vector<LabModelParameter>>;
    auto d = harvesterLaboratoryDevice(cfg, project);
    if (!d)
        return R::failure(d.message());
    return parametersOf(d.value());
}

Result<Prediction> predictHarvesterLaboratory(const json& cfg, const std::map<std::string, double>& parameters, const std::vector<double>& axis,
                                              const Project& project)
{
    using R = Result<Prediction>;
    auto base = harvesterLaboratoryDevice(cfg, project);
    if (!base)
        return R::failure(base.message());
    auto set = withHarvesterLaboratoryParameters(base.value(), parameters);
    if (!set)
        return R::failure(set.message());
    const HarvesterDevice& d = set.value();
    const std::string output = cfg.value("output", std::string("voltage"));
    Prediction out;
    out.axis = axis;
    out.model = kHarvesterLabModel;
    out.axisQuantity = "frequency";
    out.axisUnit = "Hz";
    out.statesQuantity = true;
    struct Out {
        const char* id;
        ex::Quantity quantity;
        const char* unit;
    };
    static const Out outputs[] = {{"voltage", ex::Quantity::Voltage, "V"},
                                  {"current", ex::Quantity::Current, "A"},
                                  {"power", ex::Quantity::Power, "W"},
                                  {"displacement", ex::Quantity::Displacement, "m"},
                                  {"velocity", ex::Quantity::Velocity, "m/s"},
                                  {"acceleration", ex::Quantity::Acceleration, "m/s^2"},
                                  {"cavity-pressure", ex::Quantity::Pressure, "Pa"},
                                  {"incident-pressure", ex::Quantity::Pressure, "Pa"},
                                  {"impedance", ex::Quantity::Impedance, "ohm"}};
    const Out* chosen = nullptr;
    for (const auto& o : outputs)
        if (output == o.id)
            chosen = &o;
    if (output == "temperature")
        return R::failure("the harvester's model has no thermal state: a temperature is recorded as the measurement's environmental condition, not "
                          "predicted");
    if (!chosen)
        return R::failure("unknown output '" + output +
                          "' (voltage, current, power, displacement, velocity, acceleration, cavity-pressure, incident-pressure, impedance)");
    if (output == "cavity-pressure" && d.collector.kind != "helmholtz")
        return R::failure("the cavity's pressure needs a Helmholtz collector");
    if (output != "incident-pressure" && output != "impedance" && !d.system.circuit.linear())
        return R::failure("a rectifier has no steady harmonic output: measure it in time");
    out.quantity.quantity = chosen->quantity;
    out.unit = chosen->unit;
    HarvesterSolveOptions o;
    o.resistancesAtFrequency = cfg.value("resistancesAtFrequency", true);
    out.solver = "coupling/EnergyHarvesterResponse (reduced-order, harmonic)";
    // The terminals' impedance: the open-circuit voltage over the short-circuit current of the same device.
    HarvesterDevice open = d, shorted = d;
    open.system.circuit.kind = "open";
    shorted.system.circuit.kind = "short";
    for (double f : axis) {
        if (!(f > 0.0))
            return R::failure("the harvester's laboratory model needs positive frequencies");
        if (output == "impedance") {
            auto v = solveHarvesterHarmonic(open, f, o);
            if (!v)
                return R::failure(v.message());
            auto i = solveHarvesterHarmonic(shorted, f, o);
            if (!i)
                return R::failure(i.message());
            const Complex I = i.value().resonators.front().current;
            if (std::abs(I) == 0.0)
                return R::failure("no short-circuit current at " + std::to_string(f) + " Hz: the impedance is not defined");
            out.values.push_back(std::abs(v.value().resonators.front().voltage / I));
            continue;
        }
        auto h = solveHarvesterHarmonic(d, f, o);
        if (!h)
            return R::failure(h.message());
        const auto& r = h.value();
        const auto& c = r.resonators.front();
        const double w = 2.0 * std::numbers::pi * f;
        const double v = output == "voltage"             ? std::abs(c.voltage)
                         : output == "current"           ? std::abs(c.current)
                         : output == "power"             ? r.loadPower
                         : output == "displacement"      ? std::abs(c.tipDisplacement)
                         : output == "velocity"          ? std::abs(c.tipVelocity)
                         : output == "acceleration"      ? w * w * std::abs(c.tipDisplacement)
                         : output == "cavity-pressure"   ? std::abs(r.cavityPressure)
                                                         : r.incidentPressure;
        out.values.push_back(v);
    }
    out.details = {{"device", d.id},
                   {"revision", d.revision},
                   {"output", output},
                   {"fidelity", "reduced-order"},
                   {"amplitudes", "peak amplitudes; the power is the time average"},
                   {"load", d.system.circuit.kind},
                   {"incidentAmplitude", d.system.source.amplitude}};
    return out;
}

json HarvesterValidationStatus::toJson() const
{
    return {{"status", status}, {"calibrations", calibrations}, {"validations", validations}};
}

HarvesterValidationStatus harvesterValidationStatus(const Project& project, const std::string& deviceId)
{
    HarvesterValidationStatus out;
    auto lab = laboratory::workspaceOf(project);
    auto experiments = ex::loadExperiments(project);
    auto synthetic = [&](const std::string& dataset) {
        if (!experiments)
            return false;
        const ex::MeasurementRecord* m = experiments.value().measurement(dataset);
        return m && m->simulatedDevice;
    };
    std::vector<std::string> calibrationIds;
    if (lab) {
        for (const json& c : lab.value().calibrations) {
            if (c.value("model", std::string()) != kHarvesterLabModel || deviceIdOf(c.value("configuration", json::object()), project) != deviceId)
                continue;
            bool allSynthetic = true;
            for (const json& ds : c.value("datasets", json::array()))
                allSynthetic = allSynthetic && ds.is_string() && synthetic(ds.get<std::string>());
            out.calibrations.push_back({{"id", c.value("id", std::string())}, {"status", c.value("status", std::string())},
                                        {"datasets", c.value("datasets", json::array())}, {"synthetic", allSynthetic}});
            calibrationIds.push_back(c.value("id", std::string()));
        }
        for (const json& v : lab.value().validations) {
            if (std::find(calibrationIds.begin(), calibrationIds.end(), v.value("calibration", std::string())) == calibrationIds.end())
                continue;
            bool allSynthetic = true;
            for (const json& ds : v.value("datasets", json::array()))
                allSynthetic = allSynthetic && ds.is_string() && synthetic(ds.get<std::string>());
            out.validations.push_back({{"id", v.value("id", std::string())}, {"calibration", v.value("calibration", std::string())},
                                       {"status", v.value("status", std::string())}, {"datasets", v.value("datasets", json::array())},
                                       {"synthetic", allSynthetic}});
        }
    }
    bool experimental = false, experimentalFailed = false, syntheticOnly = false;
    for (const json& v : out.validations) {
        const bool passed = v.value("status", std::string()) == "validated within uncertainty";
        if (!v.value("synthetic", true)) {
            experimental = experimental || passed;
            experimentalFailed = experimentalFailed || !passed;
        } else if (passed) {
            syntheticOnly = true;
        }
    }
    out.status = experimental            ? "validated against experiment"
                 : experimentalFailed    ? "not consistent with experiment"
                 : syntheticOnly         ? "validated against synthetic data only (not experimental): unvalidated against experiment"
                 : !out.calibrations.empty() ? "calibrated, not independently validated: unvalidated against experiment"
                                             : "unvalidated against experiment";
    return out;
}

}  // namespace resonant::coupling
