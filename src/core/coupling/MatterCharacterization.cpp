#include "coupling/MatterCharacterization.h"

#include "project/Project.h"

#include <exception>

namespace resonant::coupling {

using nlohmann::json;

const std::vector<CharacterizationKind>& characterizationKinds()
{
    static const std::vector<CharacterizationKind> list{
        {"stress-strain", "Stress-strain curve", "stress over strain", "matter.cell-property", "", "E1", "", "scalar", "partial",
         "the initial slope against the homogenized modulus of a cell (or laminate.Ex of a stack); a bulk material's curve against "
         "material-state.j2-uniaxial. A cell's plateau, densification and failure are not modeled"},
        {"force-displacement", "Force-displacement data", "force over displacement", "matter.stack-metric", "layered-solid", "compliance", "", "scalar", "partial",
         "the linear compliance (displacement per force) of the three-dimensional solid; no nonlinear curve"},
        {"dynamic-mechanical", "Dynamic mechanical response", "storage and loss stiffness, or the loss factor, over frequency", "matter.stack-metric",
         "interface-response", "lossFactor", "frequency", "response", "partial", "the interfaces' share of the damping; material damping is the lumped resonator model's"},
        {"frequency-response", "Frequency response", "amplitude over frequency", "matter.stack-metric", "harvester", "tipDisplacement", "frequency", "response", "supported",
         "the piezoelectric cantilever under base excitation; a general structure through resonator.lumped"},
        {"modal-frequencies", "Modal frequencies", "a natural frequency", "matter.stack-metric", "modes", "f1", "", "scalar", "supported", "beam and plate modes; layered-solid.f1 in three dimensions"},
        {"thermal-conductivity", "Thermal conductivity", "the through-thickness or a cell's conductivity", "matter.stack-metric", "thermal", "effectiveConductivity", "", "scalar",
         "supported", "a stack with its contact resistances; a cell through matter.cell-property (k11, k22, k33)"},
        {"temperature-dependent", "Temperature-dependent measurements", "a temperature over position or time", "thermal.layered-conduction", "", "", "", "transient", "partial",
         "temperatures through layers and their evolution (thermal.evolution-probe); a property measured over temperature is compared point by point, "
         "since the stack analyses read properties at one state"},
        {"acoustic-transmission", "Acoustic transmission", "the transmitted fraction", "matter.stack-metric", "interfaces", "minAcousticTransmission", "", "scalar", "partial",
         "normal incidence across each interface, from the impedances; no frequency dependence and no oblique incidence"},
        {"acoustic-absorption", "Acoustic absorption", "the absorbed fraction over frequency", "", "", "", "", "response", "not modeled",
         "no analysis of an architecture predicts acoustic absorption: the dataset is kept and compared with nothing"},
        {"electrical-response", "Electrical response", "resistance, capacitance or leakage", "matter.stack-metric", "electrical", "seriesResistance", "", "scalar", "supported", ""},
        {"piezoelectric-response", "Piezoelectric response", "voltage or power over frequency", "matter.stack-metric", "harvester", "voltage", "frequency", "response", "supported",
         "the layered piezoelectric cantilever; a piezoelectric coefficient by itself is the material's (material.property)"},
        {"microscopy-geometry", "Microscopy-derived geometry", "measured dimensions", "", "", "", "", "scalar", "partial",
         "measured dimensions are recorded as a study's deviations and become an as-built revision; images are not analyzed here"},
    };
    return list;
}

json specimenAssessment(const laboratory::Study& study, const Project& project)
{
    json out{{"study", study.id}, {"specimen", study.specimen}};
    json findings = json::array();
    auto finding = [&](const std::string& severity, const std::string& code, const std::string& message) {
        findings.push_back({{"severity", severity}, {"code", code}, {"message", message}});
    };
    if (!study.specimenRecord) {
        out["stated"] = false;
        out["notStated"] = laboratory::Specimen{}.notStated();
        finding("warning", "no-specimen-record",
                "the study records no specimen: which revision was made, by which process and with what instrument it was measured is not known");
        out["findings"] = findings;
        return out;
    }
    const laboratory::Specimen& s = *study.specimenRecord;
    out["stated"] = true;
    out["record"] = s.toJson();
    out["notStated"] = s.notStated();
    // The material the models describe.
    json models = json::array();
    auto workspace = matter::workspaceOf(project);
    for (const auto& link : study.models) {
        if (link.kind != "matter-architecture")
            continue;
        json row{{"architecture", link.id}};
        const matter::Architecture* a = workspace ? workspace.value().find(link.id) : nullptr;
        if (!a) {
            row["revision"] = "missing";
            finding("error", "missing-architecture", "the study links the architecture '" + link.id + "', which the project does not hold");
            models.push_back(row);
            continue;
        }
        const std::string now = matter::revision(*a);
        row["currentRevision"] = now;
        row["representation"] = a->representation;
        if (s.materialRevision.empty()) {
            row["revision"] = "not stated";
            finding("warning", "revision-not-stated", "the specimen does not say which revision of '" + link.id + "' it was made to: a comparison cannot be tied to a model");
        } else if (s.materialRevision == now) {
            row["revision"] = "current";
        } else {
            row["revision"] = "changed";
            finding("warning", "revision-changed",
                    "the specimen was made to revision " + s.materialRevision.substr(0, 12) + " of '" + link.id + "', and the model is now at " + now.substr(0, 12) +
                        ": the prediction is of a different material than the one measured");
        }
        if (!s.process.empty()) {
            const matter::Process* process = nullptr;
            for (const auto& p : a->processes)
                if (p.id == s.process)
                    process = &p;
            if (process) {
                row["process"] = {{"id", process->id}, {"kind", process->kind}};
            } else {
                row["process"] = {{"id", s.process}, {"kind", "not a process of the architecture"}};
                finding("warning", "process-not-in-architecture",
                        "the specimen's process '" + s.process + "' is not one the architecture '" + link.id + "' describes: its constraints and induced state were not assessed for it");
            }
        }
        if (a->representation != "as-built")
            finding("note", "nominal-model", "'" + link.id + "' is the " + a->representation + " geometry: differences from the specimen as made are in the study's deviations, if measured");
        models.push_back(row);
    }
    if (models.empty())
        finding("note", "no-architecture", "the study links no architecture");
    out["models"] = models;
    // What the record does not state, and what that costs.
    if (s.process.empty())
        finding("warning", "process-not-stated", "the manufacturing process is not stated: process-induced effects cannot be attributed");
    if (s.buildOrientation.empty())
        finding("warning", "orientation-not-stated", "the build orientation is not stated: anisotropy from the build direction cannot be told from that of the design");
    if (s.calibrationStatus != "calibrated")
        finding("warning", "calibration-" + s.calibrationStatus,
                "the instrument's calibration is " + s.calibrationStatus + ": an agreement with this data does not validate a model, and a disagreement does not refute one");
    if (s.uncertainty.empty())
        finding("warning", "uncertainty-not-stated", "no measurement uncertainty is stated: a comparison's verdict is 'not assessable', never 'consistent'");
    if (!s.temperature)
        finding("note", "temperature-not-stated", "the temperature is not stated: properties are compared at the model's own state");
    out["findings"] = findings;
    out["complete"] = s.notStated().empty();
    return out;
}

Result<json> asBuiltPlan(const matter::Architecture& a, const laboratory::Study& study)
{
    using R = Result<json>;
    matter::Architecture changed = a;
    json applied = json::array(), notApplied = json::array();
    auto sourceOf = [&](const laboratory::Deviation& d) {
        std::string source = "measured on the specimen '" + study.specimen + "' (study " + study.id + ")";
        if (!d.method.empty())
            source += ", " + d.method;
        if (!d.source.empty())
            source += ", " + d.source;
        return source;
    };
    for (const auto& d : study.deviations) {
        bool done = false;
        std::string why = "it names no dimension of the architecture (feature.<id>.<dimension>, layer.<stack>.<layer>.thickness)";
        if (d.parameter.rfind("feature.", 0) == 0) {
            const size_t dot = d.parameter.rfind('.');  // ids may hold dots; a dimension key does not
            const bool split = dot != std::string::npos && dot > 8;
            const std::string id = split ? d.parameter.substr(8, dot - 8) : std::string();
            const std::string key = split ? d.parameter.substr(dot + 1) : std::string();
            for (auto& f : changed.features) {
                if (f.id != id)
                    continue;
                auto it = f.dimensions.find(key);
                if (it == f.dimensions.end()) {
                    why = "the feature '" + id + "' has no dimension '" + key + "'";
                    continue;
                }
                if (!d.unit.empty() && d.unit != it->second.unit) {
                    why = "its unit '" + d.unit + "' is not the dimension's '" + it->second.unit + "': nothing is converted silently";
                    continue;
                }
                if (!(d.measured > 0.0)) {
                    why = "a measured dimension is positive";
                    continue;
                }
                applied.push_back({{"parameter", d.parameter}, {"nominal", it->second.value}, {"measured", d.measured}, {"uncertainty", d.uncertainty}});
                it->second.value = d.measured;
                it->second.provenance = "measured";
                it->second.source = sourceOf(d);
                if (d.uncertainty > 0.0)
                    it->second.uncertainty = d.uncertainty;
                else
                    it->second.uncertainty.reset();
                done = true;
            }
        } else if (d.parameter.rfind("layer.", 0) == 0) {
            // layer.<stack>.<layer>.thickness; the ids may hold dots, so the stack is matched by its id.
            const std::string suffix = ".thickness";
            const bool thickness = d.parameter.size() > 6 + suffix.size() && d.parameter.compare(d.parameter.size() - suffix.size(), suffix.size(), suffix) == 0;
            const std::string middle = thickness ? d.parameter.substr(6, d.parameter.size() - 6 - suffix.size()) : std::string();
            for (auto& stack : changed.stacks) {
                if (!thickness || middle.rfind(stack.id + ".", 0) != 0)
                    continue;
                const std::string layerId = middle.substr(stack.id.size() + 1);
                for (auto& layer : stack.layers) {
                    if (layer.id != layerId)
                        continue;
                    if (!d.unit.empty() && d.unit != "m") {
                        why = "a layer thickness is in m, not '" + d.unit + "': nothing is converted silently";
                        continue;
                    }
                    if (!(d.measured > 0.0)) {
                        why = "a measured thickness is positive";
                        continue;
                    }
                    applied.push_back({{"parameter", d.parameter}, {"nominal", layer.thickness}, {"measured", d.measured}, {"uncertainty", d.uncertainty}});
                    layer.thickness = d.measured;
                    if (d.uncertainty > 0.0)
                        layer.thicknessUncertainty = d.uncertainty;
                    done = true;
                }
            }
        }
        if (!done)
            notApplied.push_back({{"parameter", d.parameter}, {"reason", why}});
    }
    if (applied.empty())
        return R::failure("the study '" + study.id + "' holds no measured dimension of the architecture '" + a.id + "': there is no as-built geometry to record");
    changed.representation = "as-built";
    return json{{"architecture", changed.toJson()},
                {"request", {{"reason", "as-built"}, {"basis", "measured dimensions of the specimen '" + study.specimen + "' (study " + study.id + ")"}}},
                {"applied", applied},
                {"notApplied", notApplied},
                {"note", "Nothing was changed. Accept by deriving a revision (DeriveArchitectureRevision); the nominal architecture stays as it is. "
                         "Only the measured dimensions differ from it: everything not measured is still the nominal value."}};
}

Result<json> calibratedRevisionPlan(const matter::Architecture& source, const json& cal, const json& validations, const json& options)
{
    using R = Result<json>;
    const std::string model = cal.value("model", std::string()), calibrationId = cal.value("id", std::string());
    if (model != "matter.stack-metric" && model != "matter.cell-property")
        return R::failure("the calibration '" + calibrationId + "' is of the model " + model + ", which has no parameters in an architecture");
    const json cfg = cal.value("configuration", json::object());
    if (cfg.value("architecture", std::string()) != source.id)
        return R::failure("the calibration '" + calibrationId + "' is of the architecture '" + cfg.value("architecture", std::string()) + "', not '" + source.id + "'");
    const std::string status = cal.value("status", std::string());
    if (status == "not identifiable" || status == "not converged")
        return R::failure("the calibration is '" + status + "': a revision would claim values the data do not determine");
    const bool acceptPoor = options.value("acceptPoorlyIdentified", false);
    const std::string method = cal.value("method", std::string());
    const std::string sourceText = "laboratory calibration " + calibrationId + (method.empty() ? std::string() : " (" + method + ")") + " on " +
                                   cal.value("datasets", json::array()).dump();
    matter::Architecture changed = source;
    const matter::Stack* stackConst = changed.stack(cfg.value("stack", std::string()));
    matter::Stack* stack = stackConst ? changed.stack(stackConst->id) : nullptr;
    json applied = json::array(), notApplied = json::array(), warnings = json::array();
    const json parameters = cal.contains("result") ? cal["result"].value("parameters", json::array()) : json::array();
    for (const json& p : parameters) {
        const std::string key = p.value("id", std::string()), identifiability = p.value("identifiability", std::string("identified"));
        const double estimate = p.value("estimate", 0.0), standard = p.value("standardError", 0.0);
        if (identifiability == "not identifiable" || (identifiability == "poorly identified" && !acceptPoor)) {
            notApplied.push_back({{"parameter", key}, {"identifiability", identifiability}, {"estimate", estimate}, {"standardError", standard},
                                  {"reason", "the data do not determine this parameter: the source's value is kept, and the estimate stays in the calibration record"}});
            continue;
        }
        if (p.value("atBound", false))
            warnings.push_back("'" + key + "' was estimated at a bound of its range: the bound, not the data, may have set it");
        auto set = [&](matter::SourcedValue& v) {
            applied.push_back({{"parameter", key}, {"from", v.value}, {"to", estimate}, {"standardError", standard}, {"unit", v.unit}, {"identifiability", identifiability}});
            v.value = estimate;
            v.provenance = "calibrated";
            v.source = sourceText + (identifiability == "poorly identified" ? "; poorly identified" : "");
            if (standard > 0.0)
                v.uncertainty = standard;
            else
                v.uncertainty.reset();
        };
        bool done = false;
        if (key.rfind("layer.", 0) == 0 && stack) {
            const size_t dot = key.find('.', 6);
            size_t index = stack->layers.size();
            try {
                index = static_cast<size_t>(std::stoul(key.substr(6, dot - 6)));
            } catch (const std::exception&) {
            }
            if (dot != std::string::npos && key.substr(dot + 1) == "thickness" && index < stack->layers.size()) {
                matter::Layer& layer = stack->layers[index];
                applied.push_back({{"parameter", key}, {"from", layer.thickness}, {"to", estimate}, {"standardError", standard}, {"unit", "m"}, {"identifiability", identifiability}});
                layer.thickness = estimate;
                if (standard > 0.0)
                    layer.thicknessUncertainty = standard;
                done = true;
            }
        }
        for (auto& in : changed.interfaces)
            for (auto& m : in.models)
                for (auto& [pk, pv] : m.parameters)
                    if (!done && key == "interface." + in.id + "." + m.kind + "." + pk) {
                        set(pv);
                        done = true;
                    }
        for (auto& r : changed.regions)
            for (auto& [pk, pv] : r.properties)
                if (!done && key == "region." + r.id + "." + pk) {
                    set(pv);
                    done = true;
                }
        for (auto& f : changed.features)
            for (auto& [pk, pv] : f.dimensions)
                if (!done && key == "feature." + f.id + "." + pk) {
                    set(pv);
                    done = true;
                }
        if (!done)
            notApplied.push_back({{"parameter", key}, {"identifiability", identifiability}, {"estimate", estimate}, {"standardError", standard},
                                  {"reason", "the architecture holds no such parameter now"}});
    }
    if (applied.empty())
        return R::failure("the calibration '" + calibrationId + "' identifies no parameter of '" + source.id + "': there is nothing to revise");
    // The validation is evidence beside the calibration, never the same data.
    std::vector<std::string> evidence;
    for (const json& d : cal.value("datasets", json::array()))
        if (d.is_string())
            evidence.push_back("calibration data: " + d.get<std::string>());
    json validation{{"status", "none"}, {"records", json::array()}};
    bool validated = false;
    for (const json& v : validations) {
        if (v.value("calibration", std::string()) != calibrationId)
            continue;
        const std::string vstatus = v.value("status", std::string());
        validation["records"].push_back({{"id", v.value("id", std::string())}, {"status", vstatus}, {"datasets", v.value("datasets", json::array())}});
        validated = validated || vstatus == "validated within uncertainty";
        evidence.push_back("validation " + v.value("id", std::string()) + " (" + vstatus + ") on " + v.value("datasets", json::array()).dump());
    }
    if (validation["records"].empty()) {
        warnings.push_back("no independent validation of this calibration is kept: the revision is calibrated, not validated; its calibration data do not validate it");
    } else {
        validation["status"] = validated ? "validated within uncertainty" : "not validated";
        if (!validated)
            warnings.push_back("the kept validations do not confirm this calibration within uncertainty");
    }
    if (!notApplied.empty())
        warnings.push_back(std::to_string(notApplied.size()) + " parameter(s) were not applied: they keep the source's values");
    json request{{"reason", "calibrated"}, {"basis", sourceText}, {"evidence", evidence}};
    return json{{"architecture", changed.toJson()},
                {"request", request},
                {"applied", applied},
                {"notApplied", notApplied},
                {"validation", validation},
                {"warnings", warnings},
                {"note", "Nothing was changed. The revision is created only when the calibration is applied explicitly; the source architecture, its "
                         "values and the calibration and validation records are kept."}};
}

}  // namespace resonant::coupling
