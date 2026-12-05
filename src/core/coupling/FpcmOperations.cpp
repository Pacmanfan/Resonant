#include "coupling/FpcmOperations.h"

#include "coupling/DistributedMaterials.h"
#include "coupling/FpcmElectrostatics.h"
#include "coupling/FpcmLaboratory.h"
#include "coupling/FpcmLens.h"
#include "coupling/FpcmMechanisms.h"
#include "coupling/FpcmOptimization.h"
#include "coupling/FpcmSwitching.h"
#include "coupling/FpcmVisualization.h"
#include "fpcm/Mechanisms.h"
#include "laboratory/Sha256.h"
#include "matter/PropertyField.h"
#include "materialstate/StateModel.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"
#include "project/Project.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::coupling {

using nlohmann::json;

namespace {

using R = Result<json>;

json strings(const std::vector<std::string>& v) { return json(v); }

Status cancelled(JobContext* context)
{
    if (context && context->cancelRequested())
        return Status::failure("cancelled");
    return Status::success();
}

}  // namespace

// --- the catalogue ---------------------------------------------------------------------------------

json fpcmCatalog()
{
    json mechanisms = json::array();
    for (const auto& m : fpcm::mechanisms()) {
        json changes = json::array();
        for (const auto& c : m.changes)
            changes.push_back({{"property", c.property}, {"kind", c.kind}, {"relation", c.relation}});
        mechanisms.push_back({{"id", m.id}, {"family", m.family}, {"title", m.title}, {"status", m.status}, {"controls", m.controls},
                              {"stateVariables", m.stateVariables}, {"changes", changes}, {"solvers", m.solvers}, {"existing", m.existing},
                              {"missing", m.missing}, {"validity", m.validity}, {"request", m.request}});
    }
    return {{"format", "resonant.fpcm-catalog"},
            {"families", fpcm::families()},
            {"mechanisms", mechanisms},
            {"implemented", implementedMechanisms()},
            {"controlKinds", fpcm::controlKinds()},
            {"transitionKinds", fpcm::transitionKinds()},
            {"envelopeClasses", json::array({"validated", "documented-unvalidated", "outside-known", "unsupported"})},
            {"shunts", json::array({"open", "short", "capacitance", "resistance", "resistance-capacitance"})},
            {"edits", json::array({"setMaterial", "removeMaterial", "setChannel", "removeChannel", "setRegion", "removeRegion", "addElectrode",
                                   "removeElectrode", "segmentElectrodes", "saveState", "removeState"})},
            {"evaluations", json::array({"describe", "mechanism", "respond", "field", "properties", "wave", "compare", "sweep", "simulate",
                                         "inverseDesign", "sensitivity", "transition", "cycle", "uncertainty", "validation", "scene", "export", "lens",
                                         "lensStudy", "synthetic", "characterize"})},
            {"laboratoryModels", json::array({kFpcmStrainModel, kFpcmShuntModel, kFpcmSwitchingModel})},
            {"characterizations", json::array({"hysteresis", "cycling", "temperature", "switching"})},
            {"jobs", json::array({"simulate", "sweep", "inverseDesign", "sensitivity", "compare", "wave", "lensStudy"})},
            {"configurations", json::array({"snapshot", "uniform", "cells", "base + areas", "graded", "fromField", "lens"})},
            {"referenceApplications",
             json::array({json{{"id", "EPEWL-1"},
                               {"title", "Electrically Programmable Elastic-Wave Lens"},
                               {"evaluation", "lensStudy"},
                               {"mechanism", "piezoelectric.shunt-stiffness"},
                               {"design", epewl1Design().toJson()}}})},
            {"limitations",
             json::array({"two mechanisms are implemented (piezoelectric induced strain and prestress; shunt-dependent stiffness and loss); the other "
                          "families are interfaces that name what they miss",
                          "the wave model is a Kirchhoff plate carrying shunted patches: mechanisms acting through in-plane prestress are refused there "
                          "(the plate has no geometric stiffness)",
                          "the control field is the static coupled piezoelectric solid; the response follows the solved field one way",
                          "threshold and hysteresis switching laws are refused (no switching model)",
                          "laboratory: three models (induced strain, a shunted layer over frequency, switching) are compared, calibrated and "
                          "validated by the Experimental Laboratory; hysteresis, cycling and temperature are characterized against the models, "
                          "which have none of them; the repository holds no physical measurement, so nothing is experimentally validated",
                          "calibration status is set by the laboratory (a calibrated copy of the material), never edited here"})}};
}

// --- configurations ----------------------------------------------------------------------------------

Result<FpcmShunt> shuntFromJson(const json& j)
{
    using RS = Result<FpcmShunt>;
    if (j.is_string())
        return FpcmShunt{j.get<std::string>(), 0.0, 0.0};
    if (!j.is_object())
        return RS::failure("a shunt is a kind (open, short, capacitance, resistance, resistance-capacitance) or {\"kind\", \"capacitance\", \"resistance\"}");
    FpcmShunt s;
    s.kind = j.value("kind", std::string("open"));
    s.capacitance = j.value("capacitance", 0.0);
    s.resistance = j.value("resistance", 0.0);
    static const std::set<std::string> kinds{"open", "short", "capacitance", "resistance", "resistance-capacitance"};
    if (!kinds.count(s.kind))
        return RS::failure("'" + s.kind + "' is not a shunt");
    return s;
}

namespace {

Result<FpcmCellCommand> commandFromJson(const json& j)
{
    using RC = Result<FpcmCellCommand>;
    FpcmCellCommand c;
    if (j.is_null())
        return c;
    if (!j.is_object())
        return RC::failure("a cell's command is {\"controls\": {...}, \"shunt\": ...}");
    const json controls = j.value("controls", json::object());
    for (const auto& [k, v] : controls.items())
        c.controls[k] = v.get<double>();
    if (j.contains("shunt") && !j["shunt"].is_null()) {
        auto s = shuntFromJson(j["shunt"]);
        if (!s)
            return RC::failure(s.message());
        c.shunt = s.value();
    }
    return c;
}

}  // namespace

Result<FpcmConfiguration> configurationFromJson(const fpcm::Workspace& w, const json& j)
{
    using RC = Result<FpcmConfiguration>;
    if (!j.is_object())
        return RC::failure("a configuration is an object");
    const double frequency = j.value("frequency", 0.0);
    if (j.contains("snapshot")) {
        const std::string id = j["snapshot"].get<std::string>();
        for (const auto& s : w.history)
            if (s.id == id)
                return configurationFromSnapshot(w, s, frequency);
        return RC::failure("the workspace has no state '" + id + "'");
    }
    const std::string regionId = j.value("region", std::string());
    const fpcm::ProgrammableRegion* region = w.region(regionId);
    if (!region)
        return RC::failure("the workspace has no region '" + regionId + "'");
    if (j.contains("graded")) {
        const json& g = j["graded"];
        auto field = matter::PropertyField::fromJson(g.value("field", json::object()));
        if (!field)
            return RC::failure(field.message());
        auto base = commandFromJson(g.value("base", json()));
        if (!base)
            return RC::failure(base.message());
        auto c = gradedConfiguration(w, regionId, g.value("control", std::string()), field.value(), base.value());
        if (c)
            c.value().frequency = frequency;
        return c;
    }
    if (j.contains("lens")) {
        // The lens law (coupling/FpcmLens, RES-FPCM-033): each cell's shunt from a profile across the region.
        const json& l = j["lens"];
        if (!l.is_object())
            return RC::failure("a lens configuration is {\"lens\": {\"plate\", \"axisOffset\", \"halfAperture\", \"contrast\"}}");
        auto plate = plateFromJson(l.value("plate", json::object()));
        if (!plate)
            return RC::failure("the lens's plate: " + plate.message());
        FpcmLensProfile profile{l.value("id", j.value("id", std::string("lens"))), l.value("axisOffset", 0.0), l.value("halfAperture", 0.0),
                                l.value("contrast", 1.0)};
        auto program = programLens(w, regionId, plate.value(), frequency, profile);
        if (!program)
            return RC::failure(program.message());
        return program.value().configuration;
    }
    if (j.contains("fromField")) {
        std::map<std::string, double> voltages;
        const json v = j["fromField"].value("voltages", json::object());
        for (const auto& [k, x] : v.items())
            voltages[k] = x.get<double>();
        auto field = solveControlField(w, regionId, voltages);
        if (!field)
            return RC::failure(field.message());
        auto c = configurationFromField(w, field.value());
        if (c)
            c.value().frequency = frequency;
        return c;
    }
    FpcmConfiguration c;
    c.id = j.value("id", std::string());
    c.region = regionId;
    c.frequency = frequency;
    c.source = j.value("source", std::string("the user"));
    const int n = region->cellCount();
    if (j.contains("cells")) {
        const json cells = j["cells"];
        if (!cells.is_array() || static_cast<int>(cells.size()) != n)
            return RC::failure("a configuration commands every one of the region's " + std::to_string(n) + " cells");
        for (const auto& x : cells) {
            auto cmd = commandFromJson(x);
            if (!cmd)
                return RC::failure(cmd.message());
            c.cells.push_back(cmd.value());
        }
        return c;
    }
    auto base = commandFromJson(j.contains("uniform") ? j["uniform"] : j.value("base", json()));
    if (!base)
        return RC::failure(base.message());
    c.cells.assign(static_cast<size_t>(n), base.value());
    const json areas = j.value("areas", json::array());
    const double dx = region->length / region->cellsX, dy = region->width / region->cellsY;
    for (const auto& a : areas) {
        auto cmd = commandFromJson(a.value("command", json()));
        if (!cmd)
            return RC::failure(cmd.message());
        const double x0 = a.value("x0", 0.0), y0 = a.value("y0", 0.0), x1 = a.value("x1", region->length), y1 = a.value("y1", region->width);
        for (int iy = 0; iy < region->cellsY; ++iy)
            for (int ix = 0; ix < region->cellsX; ++ix) {
                const double x = (ix + 0.5) * dx, y = (iy + 0.5) * dy;
                if (x >= x0 && x <= x1 && y >= y0 && y <= y1)
                    c.cells[static_cast<size_t>(iy * region->cellsX + ix)] = cmd.value();
            }
    }
    if (!j.contains("uniform") && !j.contains("base") && !j.contains("areas"))
        return RC::failure("a configuration gives a snapshot, uniform, cells, base and areas, graded, fromField or lens");
    return c;
}

// --- edits ---------------------------------------------------------------------------------------------

namespace {

// Electrodes of different channels on one face that overlap or touch would short two terminals: the
// edit refuses them (a gap narrower than the field mesh's elements is still refused by the solve).
Status electrodesApart(const fpcm::ProgrammableRegion& r)
{
    for (size_t a = 0; a < r.electrodes.size(); ++a)
        for (size_t b = a + 1; b < r.electrodes.size(); ++b) {
            const auto &e = r.electrodes[a], &f = r.electrodes[b];
            if (e.face != f.face || e.channel == f.channel)
                continue;
            if (e.x0 <= f.x1 && f.x0 <= e.x1 && e.y0 <= f.y1 && f.y0 <= e.y1)
                return Status::failure("the electrode '" + f.id + "' touches '" + e.id + "' (wired to '" + e.channel +
                                       "') on the same face: two terminals would be shorted");
        }
    return Status::success();
}

}  // namespace

Result<fpcm::Workspace> editFpcm(const fpcm::Workspace& w, const json& edit)
{
    using RW = Result<fpcm::Workspace>;
    if (!edit.is_object())
        return RW::failure("an edit is an object with an \"operation\"");
    const std::string op = edit.value("operation", std::string());
    fpcm::Workspace out = w;
    const std::string id = edit.value("id", std::string());
    const json item = edit.value("item", json());
    auto replaceById = [](auto& list, auto value) {
        for (auto& x : list)
            if (x.id == value.id) {
                x = value;
                return;
            }
        list.push_back(value);
    };
    if (op == "setMaterial") {
        auto m = fpcm::FieldResponsiveMaterial::fromJson(item);
        if (!m)
            return RW::failure(m.message());
        // The calibration profile is the laboratory's record (RES-FPCM-028, -039): an edit keeps it as it is.
        const fpcm::FieldResponsiveMaterial* before = w.material(m.value().id);
        const json kept = before ? before->calibration.toJson() : fpcm::CalibrationProfile{}.toJson();
        if (m.value().calibration.toJson() != kept)
            return RW::failure("the calibration of '" + m.value().id +
                               "' is set by the laboratory (LaboratoryService.ApplyCalibration makes a calibrated copy), not edited here");
        replaceById(out.materials, m.value());
    } else if (op == "removeMaterial") {
        for (const auto& r : w.regions)
            if (r.material == id)
                return RW::failure("material '" + id + "' is used by region " + r.id + ": remove or change the region first");
        const auto before = out.materials.size();
        out.materials.erase(std::remove_if(out.materials.begin(), out.materials.end(), [&](const auto& m) { return m.id == id; }), out.materials.end());
        if (out.materials.size() == before)
            return RW::failure("the workspace has no material '" + id + "'");
    } else if (op == "setChannel") {
        auto c = fpcm::ControlChannel::fromJson(item);
        if (!c)
            return RW::failure(c.message());
        replaceById(out.channels, c.value());
    } else if (op == "removeChannel") {
        for (const auto& r : w.regions)
            for (const auto& e : r.electrodes)
                if (e.channel == id)
                    return RW::failure("channel '" + id + "' drives electrode " + e.id + " of region " + r.id + ": remove the electrode first");
        const auto before = out.channels.size();
        out.channels.erase(std::remove_if(out.channels.begin(), out.channels.end(), [&](const auto& c) { return c.id == id; }), out.channels.end());
        if (out.channels.size() == before)
            return RW::failure("the workspace has no channel '" + id + "'");
    } else if (op == "setRegion") {
        auto r = fpcm::ProgrammableRegion::fromJson(item);
        if (!r)
            return RW::failure(r.message());
        replaceById(out.regions, r.value());
    } else if (op == "removeRegion") {
        const auto before = out.regions.size();
        out.regions.erase(std::remove_if(out.regions.begin(), out.regions.end(), [&](const auto& r) { return r.id == id; }), out.regions.end());
        if (out.regions.size() == before)
            return RW::failure("the workspace has no region '" + id + "'");
        out.history.erase(std::remove_if(out.history.begin(), out.history.end(), [&](const auto& s) { return s.region == id; }), out.history.end());
    } else if (op == "addElectrode" || op == "removeElectrode") {
        const std::string regionId = edit.value("region", std::string());
        auto it = std::find_if(out.regions.begin(), out.regions.end(), [&](const auto& r) { return r.id == regionId; });
        if (it == out.regions.end())
            return RW::failure("the workspace has no region '" + regionId + "'");
        if (op == "addElectrode") {
            json e = item;
            e["region"] = regionId;
            auto el = fpcm::Electrode::fromJson(e);
            if (!el)
                return RW::failure(el.message());
            if (std::any_of(it->electrodes.begin(), it->electrodes.end(), [&](const auto& x) { return x.id == el.value().id; }))
                return RW::failure("region " + regionId + " already has an electrode '" + el.value().id + "'");
            it->electrodes.push_back(el.value());
        } else {
            const auto before = it->electrodes.size();
            it->electrodes.erase(std::remove_if(it->electrodes.begin(), it->electrodes.end(), [&](const auto& e) { return e.id == id; }), it->electrodes.end());
            if (it->electrodes.size() == before)
                return RW::failure("region " + regionId + " has no electrode '" + id + "'");
        }
    } else if (op == "segmentElectrodes") {
        // One top electrode and one channel per cell, a full ground electrode at the bottom.
        const std::string regionId = edit.value("region", std::string());
        auto it = std::find_if(out.regions.begin(), out.regions.end(), [&](const auto& r) { return r.id == regionId; });
        if (it == out.regions.end())
            return RW::failure("the workspace has no region '" + regionId + "'");
        const std::string input = edit.value("input", std::string());
        const std::string prefix = edit.value("prefix", regionId);
        it->electrodes.clear();
        it->electrodes.push_back({regionId + "-ground", regionId, "bottom", 0.0, 0.0, it->length, it->width, "ground"});
        const double dx = it->length / it->cellsX, dy = it->width / it->cellsY;
        // Neighbouring segments may not touch (two terminals would be shorted): 5 % of the smaller cell size between them by default.
        const double gap = edit.value("gap", 0.05 * std::min(dx, dy));
        for (int iy = 0; iy < it->cellsY; ++iy)
            for (int ix = 0; ix < it->cellsX; ++ix) {
                const std::string ch = prefix + "-" + std::to_string(ix) + "-" + std::to_string(iy);
                fpcm::ControlChannel c;
                c.id = ch;
                c.input = input;
                if (edit.contains("minimum"))
                    c.minimum = edit["minimum"].get<double>();
                if (edit.contains("maximum"))
                    c.maximum = edit["maximum"].get<double>();
                c.note = "segment (" + std::to_string(ix) + ", " + std::to_string(iy) + ") of " + regionId;
                replaceById(out.channels, c);
                it->electrodes.push_back({ch, regionId, "top", ix * dx + gap / 2, iy * dy + gap / 2, (ix + 1) * dx - gap / 2, (iy + 1) * dy - gap / 2, ch});
            }
    } else if (op == "saveState") {
        auto c = configurationFromJson(w, edit.value("configuration", json::object()));
        if (!c)
            return RW::failure(c.message());
        if (id.empty())
            return RW::failure("name the state (\"id\")");
        if (std::any_of(w.history.begin(), w.history.end(), [&](const auto& s) { return s.id == id; }))
            return RW::failure("the workspace already has a state '" + id + "'");
        const bool shunts = std::any_of(c.value().cells.begin(), c.value().cells.end(), [](const FpcmCellCommand& x) { return x.shunt.has_value(); });
        if (shunts) {
            auto s = snapshotFromConfiguration(w, c.value(), id, edit.value("modelConfiguration", std::string("the studio")));
            if (!s)
                return RW::failure(s.message());
            out.history.push_back(s.value());
        } else {
            // A commanded state of control values: the channels' values, per cell the controls.
            const fpcm::ProgrammableRegion* region = w.region(c.value().region);
            const fpcm::FieldResponsiveMaterial* material = region ? w.material(region->material) : nullptr;
            if (!material)
                return RW::failure("the region's material is not in the workspace");
            fpcm::StateSnapshot s;
            s.id = id;
            s.region = region->id;
            s.kind = "commanded";
            s.materialRevision = material->revision();
            s.modelConfiguration = edit.value("modelConfiguration", std::string("the studio"));
            s.source = "the studio";
            const json voltages = edit.value("voltages", json::object());
            for (const auto& [k, v] : voltages.items())
                s.controls[k] = v.get<double>();
            for (const auto& cell : c.value().cells) {
                materialstate::PointState p;
                for (const auto& sv : material->state)
                    p[sv.key] = {cell.controls.count(sv.key) ? cell.controls.at(sv.key) : 0.0};
                s.cells.push_back(p);
            }
            out.history.push_back(s);
        }
    } else if (op == "removeState") {
        const auto before = out.history.size();
        out.history.erase(std::remove_if(out.history.begin(), out.history.end(), [&](const auto& s) { return s.id == id; }), out.history.end());
        if (out.history.size() == before)
            return RW::failure("the workspace has no state '" + id + "'");
    } else {
        return RW::failure("'" + op + "' is not an edit of the field-programmable materials (see the catalog's edits)");
    }
    if (op == "addElectrode" || op == "segmentElectrodes" || op == "setRegion") {
        const std::string regionId = op == "setRegion" ? item.value("id", std::string()) : edit.value("region", std::string());
        if (const fpcm::ProgrammableRegion* r = out.region(regionId))
            if (Status apart = electrodesApart(*r); !apart)
                return RW::failure(apart.message());
    }
    if (Status v = out.validate(); !v)
        return RW::failure(v.message());
    return out;
}

// --- evaluations ---------------------------------------------------------------------------------------

Result<fpcm::Workspace> requestedWorkspace(const json& request, const Project* project)
{
    using RW = Result<fpcm::Workspace>;
    if (request.contains("workspace")) {
        auto w = fpcm::Workspace::fromJson(request["workspace"]);
        if (!w)
            return RW::failure(w.message());
        if (Status v = w.value().validate(); !v)
            return RW::failure(v.message());
        return w;
    }
    if (!project)
        return RW::failure("no project and no workspace given");
    return fpcm::workspaceOf(*project);
}

namespace {

struct WaveSetup {
    FpcmPlate plate;
    FpcmWaveSource source;
    std::vector<FpcmWaveTarget> targets;
    double frequency = 0.0;
};

Result<WaveSetup> waveSetup(const json& r)
{
    using RW = Result<WaveSetup>;
    WaveSetup s;
    auto p = plateFromJson(r.value("plate", json::object()));
    if (!p)
        return RW::failure(p.message());
    s.plate = p.value();
    auto src = sourceFromJson(r.value("source", json::object()));
    if (!src)
        return RW::failure(src.message());
    s.source = src.value();
    auto t = targetsFromJson(r.value("targets", json::array()));
    if (!t)
        return RW::failure(t.message());
    s.targets = t.value();
    s.frequency = r.value("frequency", 0.0);
    if (!(s.frequency > 0.0))
        return RW::failure("give the frequency (Hz)");
    return s;
}

std::map<std::string, double> voltagesOf(const json& j)
{
    std::map<std::string, double> v;
    if (j.is_object())
        for (const auto& [k, x] : j.items())
            v[k] = x.get<double>();
    return v;
}

Result<FpcmFieldSettings> fieldSettingsFromJson(const json& j)
{
    FpcmFieldSettings s;
    if (!j.is_object())
        return s;
    s.elementsPerCell = j.value("elementsPerCell", 2);
    s.elementsThrough = j.value("elementsThrough", 1);
    s.supports = j.value("supports", std::string("clamped-edges"));
    if (j.contains("substrate")) {
        const json& b = j["substrate"];
        FpcmFieldSettings::Substrate sub;
        sub.name = b.value("name", std::string("substrate"));
        sub.youngsModulus = b.value("youngsModulus", 0.0);
        sub.poissonRatio = b.value("poissonRatio", 0.0);
        sub.density = b.value("density", 0.0);
        sub.thickness = b.value("thickness", 0.0);
        sub.provenance = b.value("provenance", std::string());
        s.substrate = sub;
    }
    return s;
}

json mapsJson(const std::vector<FpcmPropertyMap>& maps)
{
    json a = json::array();
    for (const auto& m : maps)
        a.push_back(m.toJson());
    return a;
}

}  // namespace

Result<json> evaluateFpcm(const json& request, const Project* project, JobContext* context)
{
    if (!request.is_object())
        return R::failure("an evaluation is an object with an \"operation\"");
    const std::string op = request.value("operation", std::string());
    auto ws = requestedWorkspace(request, project);
    if (!ws)
        return R::failure(ws.message());
    const fpcm::Workspace& w = ws.value();
    json out{{"operation", op}};
    auto material = [&](const std::string& id) -> const fpcm::FieldResponsiveMaterial* { return w.material(id); };

    if (op == "describe") {
        json materials = json::array(), regions = json::array(), stale = json::array();
        for (const auto& m : w.materials) {
            const auto* mech = fpcm::findMechanism(m.mechanism);
            materials.push_back({{"id", m.id}, {"name", m.name}, {"mechanism", m.mechanism}, {"status", mech ? mech->status : "unknown"},
                                 {"revision", m.revision()}, {"calibration", m.calibration.status}, {"reference", m.material.reference}});
        }
        for (const auto& r : w.regions)
            regions.push_back({{"id", r.id}, {"material", r.material}, {"object", r.object}, {"cells", {r.cellsX, r.cellsY}},
                               {"extent", {r.length, r.width, r.thickness}}, {"electrodes", r.electrodes.size()}});
        for (const auto* s : w.staleSnapshots())
            stale.push_back(s->id);
        json states = json::array();
        for (const auto& s : w.history)
            states.push_back({{"id", s.id}, {"region", s.region}, {"kind", s.kind}, {"materialRevision", s.materialRevision}, {"source", s.source}});
        out["result"] = {{"valid", true}, {"materials", materials}, {"regions", regions}, {"channels", w.channels.size()}, {"states", states},
                         {"staleStates", stale}, {"workspace", w.toJson()}};
        return out;
    }
    if (op == "mechanism" || op == "validation") {
        const auto* m = material(request.value("material", std::string()));
        if (!m)
            return R::failure("the workspace has no material '" + request.value("material", std::string()) + "'");
        const auto* mech = fpcm::findMechanism(m->mechanism);
        json params = json::object();
        for (const auto& [k, v] : m->parameters)
            params[k] = v.toJson();
        json state = json::array();
        for (const auto& sv : m->state)
            state.push_back({{"id", sv.key}, {"name", sv.label}, {"unit", sv.unit}, {"class", std::string(materialstate::toString(sv.kind))},
                             {"description", sv.description}});
        json controls = json::array();
        for (const auto& c : m->controls)
            controls.push_back(c.toJson());
        if (op == "mechanism") {
            json changes = json::array();
            if (mech)
                for (const auto& c : mech->changes)
                    changes.push_back({{"property", c.property}, {"kind", c.kind}, {"relation", c.relation}});
            out["result"] = {{"material", m->id},
                             {"revision", m->revision()},
                             {"reference", {{"source", m->material.source}, {"reference", m->material.reference}, {"revision", m->material.revision}}},
                             {"mechanism", m->mechanism},
                             {"family", mech ? mech->family : std::string()},
                             {"status", mech ? mech->status : "unknown"},
                             {"implemented", std::find(implementedMechanisms().begin(), implementedMechanisms().end(), m->mechanism) != implementedMechanisms().end()},
                             {"constitutiveModel", changes},
                             {"stateVariables", state},
                             {"controls", controls},
                             {"parameters", params},
                             {"transition", m->transition.toJson()},
                             {"envelope", m->envelope.toJson()},
                             {"solvers", mech ? json(mech->solvers) : json::array()},
                             {"missing", mech ? json(mech->missing) : json::array()},
                             {"validity", mech ? mech->validity : std::string()}};
            return out;
        }
        // Validation and provenance (J).
        json uncertain = json::array(), unstated = json::array();
        for (const auto& [k, v] : m->parameters)
            (v.uncertainty ? uncertain : unstated).push_back(k);
        json stale = json::array();
        for (const auto* s : w.staleSnapshots())
            if (const auto* r = w.region(s->region); r && r->material == m->id)
                stale.push_back(s->id);
        out["result"] = {{"material", m->id},
                         {"revision", m->revision()},
                         {"provenance", m->provenance},
                         {"calibration", m->calibration.toJson()},
                         {"validationStatus", m->calibration.status},
                         {"parameters", params},
                         {"withUncertainty", uncertain},
                         {"withoutUncertainty", unstated},
                         {"envelope", m->envelope.toJson()},
                         {"staleStates", stale},
                         {"references", "the implemented mechanisms' closed-form references are registered in tests/core/test_reference_results.cpp (catalog fpcm)"},
                         {"note", "the calibration status is set by the laboratory (a calibration accepted and validated), never edited by hand"}};
        return out;
    }
    if (op == "respond") {
        const auto* m = material(request.value("material", std::string()));
        if (!m)
            return R::failure("the workspace has no material '" + request.value("material", std::string()) + "'");
        FpcmCellInput in;
        in.controls = voltagesOf(request.value("controls", json::object()));
        in.thickness = request.value("thickness", 0.0);
        in.area = request.value("area", 0.0);
        in.frequency = request.value("frequency", 0.0);
        if (request.contains("shunt")) {
            auto s = shuntFromJson(request["shunt"]);
            if (!s)
                return R::failure(s.message());
            in.shunt = s.value();
        }
        auto r = evaluateMechanism(*m, in);
        if (!r)
            return R::failure(r.message());
        out["result"] = r.value().toJson();
        return out;
    }
    if (op == "field") {
        auto settings = fieldSettingsFromJson(request.value("settings", json()));
        auto f = solveControlField(w, request.value("region", std::string()), voltagesOf(request.value("voltages", json::object())), settings.value());
        if (!f)
            return R::failure(f.message());
        out["result"] = f.value().toJson();
        out["result"]["datasets"] = "the potential, the field vectors and the layer's strain and stress are datasets of the scene evaluation";
        return out;
    }
    if (op == "properties") {
        auto c = configurationFromJson(w, request.value("configuration", json::object()));
        if (!c)
            return R::failure(c.message());
        auto maps = evaluateConfiguration(w, c.value());
        if (!maps)
            return R::failure(maps.message());
        out["result"] = {{"configuration", c.value().toJson()}, {"maps", mapsJson(maps.value())}};
        return out;
    }
    if (op == "cycle" || op == "transition") {
        if (op == "transition" && request.contains("fromState")) {
            // The change between two commanded states of a region, channel by channel.
            const std::string regionId = request.value("region", std::string());
            const fpcm::ProgrammableRegion* region = w.region(regionId);
            if (!region)
                return R::failure("the workspace has no region '" + regionId + "'");
            const fpcm::FieldResponsiveMaterial* m = w.material(region->material);
            const fpcm::StateSnapshot *a = nullptr, *b = nullptr;
            for (const auto& s : w.history) {
                if (s.id == request.value("fromState", std::string()))
                    a = &s;
                if (s.id == request.value("toState", std::string()))
                    b = &s;
            }
            if (!a || !b)
                return R::failure("both states must be in the workspace");
            if (a->kind != "commanded" || b->kind != "commanded")
                return R::failure("a transition is designed between commanded states");
            const double duration = request.value("duration", 0.0);
            json channels = json::array();
            double settling = 0.0, supplied = 0.0, dissipated = 0.0;
            if (!a->controls.empty() || !b->controls.empty()) {
                // Voltage-commanded: each channel's capacitance from the field solved with that channel alone at 1 V.
                std::set<std::string> ids;
                for (const auto& [k, v] : a->controls)
                    ids.insert(k);
                for (const auto& [k, v] : b->controls)
                    ids.insert(k);
                for (const auto& ch : ids) {
                    if (Status s = cancelled(context); !s)
                        return R::failure(s.message());
                    const double v1 = a->controls.count(ch) ? a->controls.at(ch) : 0.0, v2 = b->controls.count(ch) ? b->controls.at(ch) : 0.0;
                    if (v1 == v2)
                        continue;
                    auto f = solveControlField(w, regionId, {{ch, 1.0}});
                    if (!f)
                        return R::failure(f.message());
                    const auto q = f.value().channelCharge.find(ch);
                    FpcmDrive d;
                    d.capacitance = q == f.value().channelCharge.end() ? 0.0 : std::abs(q->second);
                    d.resistance = request.value("resistance", 0.0);
                    auto t = simulateTransition(*m, d, v1, v2, duration > 0.0 ? duration : 0.0, 200);
                    if (!t)
                        return R::failure("channel " + ch + ": " + t.message());
                    settling = std::max(settling, t.value().settlingTime);
                    supplied += t.value().supplied;
                    dissipated += t.value().dissipated;
                    json tj = t.value().toJson();
                    tj["channel"] = ch;
                    tj["capacitance"] = d.capacitance;
                    tj["from"] = v1;
                    tj["to"] = v2;
                    channels.push_back(tj);
                }
                out["result"] = {{"kind", "voltage"}, {"channels", channels}, {"settlingTime", settling}, {"supplied", supplied},
                                 {"dissipated", dissipated},
                                 {"note", "each channel's drive charges its capacitance (from the solved field, Q at 1 V); channels switch together"}};
                return out;
            }
            // Shunt-commanded: each cell's actual shunt follows the material's transition law.
            auto ca = configurationFromSnapshot(w, *a, request.value("frequency", 0.0));
            auto cb = configurationFromSnapshot(w, *b, request.value("frequency", 0.0));
            if (!ca || !cb)
                return R::failure(ca ? cb.message() : ca.message());
            int changed = 0;
            double tau = 0.0;
            if (m->transition.kind == "first-order" && m->transition.parameters.count("tau"))
                tau = m->transition.parameters.at("tau").value;
            for (size_t i = 0; i < ca.value().cells.size(); ++i) {
                const auto& s1 = ca.value().cells[i].shunt;
                const auto& s2 = cb.value().cells[i].shunt;
                if (s1 && s2 && (s1->kind != s2->kind || s1->resistance != s2->resistance || s1->capacitance != s2->capacitance))
                    ++changed;
            }
            if (m->transition.kind == "threshold" || m->transition.kind == "hysteresis")
                return R::failure("a " + m->transition.kind + " switching law has no model: the transition is refused");
            out["result"] = {{"kind", "shunt"}, {"changedCells", changed}, {"law", m->transition.kind},
                             {"settlingTime", m->transition.kind == "first-order" ? tau * std::log(100.0) : 0.0},
                             {"fidelity", m->transition.kind == "instantaneous" ? "quasi-static (instantaneous law)" : "first-order relaxation"},
                             {"note", "a passive shunt is switched by a circuit: its own switching energy is not modelled"}};
            return out;
        }
        const auto* m = material(request.value("material", std::string()));
        if (!m)
            return R::failure("the workspace has no material '" + request.value("material", std::string()) + "'");
        const json dj = request.value("drive", json::object());
        FpcmDrive d;
        d.capacitance = dj.value("capacitance", 0.0);
        d.resistance = dj.value("resistance", 0.0);
        if (op == "cycle") {
            auto c = cycleCost(*m, d, request.value("amplitude", 0.0), request.value("frequency", 0.0), request.value("cycles", 0.0),
                               request.value("thermalResistance", 0.0));
            if (!c)
                return R::failure(c.message());
            out["result"] = c.value().toJson();
            return out;
        }
        auto t = simulateTransition(*m, d, request.value("from", 0.0), request.value("to", 0.0), request.value("duration", 0.0), request.value("samples", 400));
        if (!t)
            return R::failure(t.message());
        out["result"] = t.value().toJson(request.value("withSamples", true));
        return out;
    }
    if (op == "uncertainty") {
        const auto* m = material(request.value("material", std::string()));
        if (!m)
            return R::failure("the workspace has no material '" + request.value("material", std::string()) + "'");
        const json in = request.value("input", json::object());
        FpcmCellInput ci;
        ci.controls = voltagesOf(in.value("controls", json::object()));
        ci.thickness = in.value("thickness", 0.0);
        ci.area = in.value("area", 0.0);
        ci.frequency = in.value("frequency", 0.0);
        if (in.contains("shunt")) {
            auto s = shuntFromJson(in["shunt"]);
            if (!s)
                return R::failure(s.message());
            ci.shunt = s.value();
        }
        auto s = propagateUncertainty(*m, ci, request.value("property", std::string()), request.value("component", 0), request.value("samples", 2000),
                                      request.value("seed", 1u));
        if (!s)
            return R::failure(s.message());
        out["result"] = s.value().toJson();
        return out;
    }
    if (op == "wave" || op == "compare" || op == "sweep" || op == "sensitivity") {
        auto setup = waveSetup(request);
        if (!setup)
            return R::failure(setup.message());
        const WaveSetup& s = setup.value();
        auto c = configurationFromJson(w, request.value("configuration", json::object()));
        if (!c)
            return R::failure(c.message());
        if (op == "wave") {
            auto f = solvePlateWave(w, c.value(), s.plate, s.source, s.targets, s.frequency);
            if (!f)
                return R::failure(f.message());
            out["result"] = f.value().toJson(request.value("withField", false));
            return out;
        }
        if (op == "compare") {
            auto b = configurationFromJson(w, request.value("baseline", json::object()));
            if (!b)
                return R::failure(b.message());
            auto fb = solvePlateWave(w, b.value(), s.plate, s.source, s.targets, s.frequency);
            if (!fb)
                return R::failure(fb.message());
            if (Status st = cancelled(context); !st)
                return R::failure(st.message());
            auto fc = solvePlateWave(w, c.value(), s.plate, s.source, s.targets, s.frequency);
            if (!fc)
                return R::failure(fc.message());
            auto search = targetsFromJson(json::array({request.value("search", json{{"id", "search"}, {"x0", 0.0}, {"y0", 0.0}, {"x1", s.plate.length}, {"y1", s.plate.width}})}));
            if (!search)
                return R::failure(search.message());
            auto cmp = compareWaveFields(fb.value(), fc.value(), search.value().front());
            if (!cmp)
                return R::failure(cmp.message());
            out["result"] = {{"comparison", cmp.value().toJson()}, {"baseline", fb.value().toJson()}, {"configured", fc.value().toJson()}};
            return out;
        }
        if (op == "sweep") {
            std::vector<double> fs;
            for (const auto& x : request.value("frequencies", json::array()))
                fs.push_back(x.get<double>());
            if (fs.empty())
                return R::failure("sweep: give the frequencies (Hz)");
            json energies = json::object(), input = json::array();
            for (size_t k = 0; k < fs.size(); ++k) {
                if (Status st = cancelled(context); !st)
                    return R::failure(st.message());
                if (context)
                    context->reportProgress(static_cast<double>(k) / fs.size(), "frequency " + std::to_string(k + 1));
                FpcmConfiguration ck = c.value();
                ck.frequency = fs[k];
                auto f = solvePlateWave(w, ck, s.plate, s.source, s.targets, fs[k]);
                if (!f)
                    return R::failure(f.message());
                for (const auto& [id, e] : f.value().targetEnergy)
                    energies[id].push_back(e);
                input.push_back(f.value().inputPower);
            }
            out["result"] = {{"frequencies", fs}, {"targetEnergy", energies}, {"inputPower", input}, {"unit", "J (time-averaged kinetic energy)"}};
            return out;
        }
        // sensitivity
        auto target = targetsFromJson(json::array({request.value("target", json::object())}));
        if (!target)
            return R::failure(target.message());
        std::vector<FpcmShunt> alternatives;
        for (const auto& a : request.value("alternatives", json::array({"short", "open"}))) {
            auto sh = shuntFromJson(a);
            if (!sh)
                return R::failure(sh.message());
            alternatives.push_back(sh.value());
        }
        auto sens = cellSensitivity(w, c.value(), s.plate, s.source, target.value().front(), s.frequency, alternatives);
        if (!sens)
            return R::failure(sens.message());
        json rows = json::array();
        for (const auto& r : sens.value())
            rows.push_back({{"cell", r.cell}, {"from", r.from}, {"to", r.to}, {"relativeChange", r.relativeChange}});
        out["result"] = {{"cells", rows}, {"note", "one cell changed at a time: no interaction terms; a prediction of the model, not a validated device"}};
        return out;
    }
    if (op == "simulate") {
        // The coupled chain: electrical -> mechanical (solved together) -> material state -> properties -> wave.
        json steps = json::array(), result = json::object();
        const std::string regionId = request.value("region", std::string());
        if (request.contains("voltages")) {
            if (context)
                context->reportProgress(0.1, "the control field");
            auto settings = fieldSettingsFromJson(request.value("settings", json()));
            auto f = solveControlField(w, regionId, voltagesOf(request["voltages"]), settings.value());
            if (!f)
                return R::failure(f.message());
            result["field"] = f.value().toJson();
            steps.push_back({{"step", "electrical and mechanical"}, {"coupling", "monolithic: the coupled static piezoelectric solid"}});
            auto fromField = configurationFromField(w, f.value());
            if (!fromField)
                return R::failure(fromField.message());
            auto maps = evaluateConfiguration(w, fromField.value());
            if (!maps)
                return R::failure(maps.message());
            result["fieldProperties"] = mapsJson(maps.value());
            steps.push_back({{"step", "material state and constitutive response"}, {"coupling", "one-way: each cell's response from its solved field"}});
        }
        if (Status st = cancelled(context); !st)
            return R::failure(st.message());
        if (request.contains("configuration")) {
            auto c = configurationFromJson(w, request["configuration"]);
            if (!c)
                return R::failure(c.message());
            auto maps = evaluateConfiguration(w, c.value());
            if (!maps)
                return R::failure(maps.message());
            result["properties"] = mapsJson(maps.value());
            if (request.contains("plate")) {
                if (context)
                    context->reportProgress(0.5, "the wave field");
                auto setup = waveSetup(request);
                if (!setup)
                    return R::failure(setup.message());
                auto wave = solvePlateWave(w, c.value(), setup.value().plate, setup.value().source, setup.value().targets, setup.value().frequency);
                if (!wave)
                    return R::failure(wave.message());
                result["wave"] = wave.value().toJson(false);
                steps.push_back({{"step", "wave"}, {"coupling", "one-way: the configuration's laminates in the plate's harmonic field"}});
            }
        }
        if (steps.empty())
            return R::failure("simulate: give the channel voltages, a configuration with a plate, or both");
        result["chain"] = steps;
        result["note"] = "the voltage-driven field and the shunted wave are separate chains: the plate model refuses mechanisms acting through prestress";
        out["result"] = result;
        return out;
    }
    if (op == "lens") {
        // One profile's cells (RES-FPCM-033): their shunts, targets and the laminates' wavenumbers.
        auto plate = plateFromJson(request.value("plate", json::object()));
        if (!plate)
            return R::failure(plate.message());
        const json p = request.value("profile", json::object());
        FpcmLensProfile profile{p.value("id", std::string("lens")), p.value("axisOffset", 0.0), p.value("halfAperture", 0.0), p.value("contrast", 1.0)};
        auto program = programLens(w, request.value("region", std::string()), plate.value(), request.value("frequency", 0.0), profile);
        if (!program)
            return R::failure(program.message());
        out["result"] = program.value().toJson();
        return out;
    }
    if (op == "lensStudy") {
        // EPEWL-1, the reference application (RES-FPCM-033..036): the reference design, or the request's changes to it.
        auto design = lensDesignFromJson(request.value("design", json()), epewl1Design());
        if (!design)
            return R::failure(design.message());
        auto study = runLensStudy(w, design.value(), context);
        if (!study)
            return R::failure(study.message());
        out["result"] = study.value().toJson();
        return out;
    }
    if (op == "synthetic") {
        // A labelled synthetic measurement file for the laboratory (RES-FPCM-038): nothing is measured.
        auto f = fpcmSyntheticMeasurement(w, request.value("spec", json::object()));
        if (!f)
            return R::failure(f.message());
        out["result"] = f.value();
        return out;
    }
    if (op == "characterize") {
        // What the mechanisms do not model, characterized against them (RES-FPCM-038): nothing changes.
        auto c = characterizeFpcm(w, request);
        if (!c)
            return R::failure(c.message());
        out["result"] = c.value();
        return out;
    }
    if (op == "inverseDesign") {
        // The optimization framework's adapter fpcm.programmable-wave (RES-FPCM-024): every free cell a
        // categorical choice among the mechanism's shunts, every candidate solved.
        json config = request;
        for (const char* k : {"operation", "workspace", "objective", "budget", "algorithm", "seed", "cells", "sense", "pointsPerVariable"})
            config.erase(k);
        // The adapter binds to a project snapshot: a project holding exactly this workspace.
        auto holder = Project::createNew("fpcm inverse design");
        fpcm::storeWorkspace(*holder, w);
        auto bound = bindFpcmAdapter(optimization::designSnapshot(*holder), config);
        if (!bound)
            return R::failure(bound.message());
        auto ev = bound.value();
        optimization::OptimizationProblem prob;
        prob.id = "fpcm-inverse-design";
        prob.name = "Inverse design of " + request.value("region", std::string());
        prob.adapterId = kFpcmAdapterId;
        prob.adapterConfig = config;
        prob.modelId = "fpcm.plate-wave";
        const json cells = request.value("cells", json::array());
        for (const auto& v : ev->capabilities().variables)
            if (cells.empty() || std::find(cells.begin(), cells.end(), v.id) != cells.end())
                prob.space.variables.push_back(v);
        optimization::Objective o;
        o.id = "objective";
        o.label = request.value("objective", std::string());
        o.quantity = request.value("objective", std::string());
        o.sense = request.value("sense", std::string("maximize")) == "minimize" ? optimization::Sense::Minimize : optimization::Sense::Maximize;
        o.scale = 1.0;
        prob.objectives = {o};
        prob.algorithm.algorithm = request.value("algorithm", std::string("random"));
        prob.algorithm.maxEvaluations = request.value("budget", 60);
        prob.algorithm.seed = request.value("seed", std::uint64_t{1});
        prob.algorithm.pointsPerVariable = request.value("pointsPerVariable", 3);
        if (Status v = prob.validateAgainst(ev->capabilities()); !v)
            return R::failure(v.message());
        auto run = optimization::runOptimization(prob, ev, optimization::RunOptions{}, context);
        if (!run)
            return R::failure(run.message());
        if (!run.value().best)
            return R::failure("no candidate was evaluated successfully");
        const auto& best = run.value().candidates[*run.value().best];
        json history = json::array();
        for (const auto& cand : run.value().candidates)
            if (cand.evaluation.ok() && cand.evaluation.quantities.count(o.quantity))
                history.push_back(cand.evaluation.quantities.at(o.quantity));
        json bindings = json::object();
        for (const auto& [k, v] : best.point.values)
            bindings[k] = v;
        json quantities = json::object();
        for (const auto& [k, v] : best.evaluation.quantities)
            quantities[k] = v;
        out["result"] = {{"objective", o.quantity},
                         {"best", quantities.value(o.quantity, json(nullptr))},
                         {"bindings", bindings},
                         {"quantities", quantities},
                         {"evaluations", run.value().candidates.size()},
                         {"history", history},
                         {"algorithm", prob.algorithm.algorithm},
                         {"note", "the best of the evaluated candidates; every candidate's field solved by the plate model; a prediction of the model, "
                                  "not a validated device. Promote it with the edit saveState (configuration from the bindings)"}};
        return out;
    }
    if (op == "scene") {
        auto scene = fpcmScene(w, request, context);
        if (!scene)
            return R::failure(scene.message());
        out["result"] = scene.value().toJson(request.value("values", false));
        return out;
    }
    if (op == "export") {
        json results = json::array();
        for (const auto& e : request.value("evaluations", json::array())) {
            if (e.value("operation", std::string()) == "export")
                continue;
            json r = e;
            if (!r.contains("workspace"))
                r["workspace"] = w.toJson();
            auto x = evaluateFpcm(r, project, context);
            results.push_back(x ? x.value() : json{{"operation", e.value("operation", std::string())}, {"refused", x.message()}});
        }
        const json doc = w.toJson();
        out["result"] = {{"format", kFpcmReportFormat},
                         {"version", 1},
                         {"workspace", doc},
                         {"key", laboratory::sha256Hex(doc.dump()).substr(0, 16)},
                         {"results", results},
                         {"provenance", "every value computed by the stated models from the workspace above; nothing measured unless a state says measured"}};
        return out;
    }
    return R::failure("'" + op + "' is not an evaluation of the field-programmable materials (see the catalog's evaluations)");
}

}  // namespace resonant::coupling
