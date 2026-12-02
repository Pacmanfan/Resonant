#include "coupling/MatterCharacterization.h"

#include "project/Project.h"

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

}  // namespace resonant::coupling
