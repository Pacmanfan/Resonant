#include "coupling/FpcmVisualization.h"

#include "coupling/FpcmElectrostatics.h"
#include "coupling/FpcmOperations.h"
#include "coupling/FpcmOptimization.h"
#include "coupling/FpcmPropertyFields.h"
#include "coupling/FpcmSwitching.h"
#include "coupling/FpcmWaves.h"
#include "simulation/Job.h"
#include "visualization/DatasetJson.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <sstream>
#include <tuple>

namespace resonant::coupling {

namespace vis = visualization;
using nlohmann::json;

namespace {

void common(vis::Metadata& m, const std::string& solver, const std::string& resolution)
{
    m.sourceSolver = solver;
    m.declareUnknown("source-result", "computed for the view; not stored as a project result");
    m.declareUnknown("uncertainty", "the model states no error estimate of each value (its limitations are in the assumptions)");
    m.resolution = resolution;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
}

std::shared_ptr<const vis::Geometry> cellGrid(const fpcm::ProgrammableRegion& r, double z)
{
    vis::StructuredGrid g;
    g.origin = Vec3(0.0, 0.0, z);
    // A grid's axes span its whole extent (RES-VIS): the corners of the cells, from 0 to the region's length and width.
    g.axisU = Vec3(r.length, 0.0, 0.0);
    g.axisV = Vec3(0.0, r.width, 0.0);
    g.axisW = Vec3::Zero();
    g.nu = r.cellsX + 1;
    g.nv = r.cellsY + 1;
    g.nw = 1;
    return std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
}

std::string regionFrame(const fpcm::ProgrammableRegion& r) { return "region " + r.id + " (x along its length, y its width, z up from its bottom face)"; }

}  // namespace

const FpcmSceneItem* FpcmScene::find(const std::string& id) const
{
    for (const auto& i : items)
        if (i.id == id)
            return &i;
    return nullptr;
}

json FpcmScene::toJson(bool values) const
{
    json list = json::array();
    for (const auto& i : items) {
        json j{{"domain", i.domain}, {"id", i.id}, {"title", i.title}, {"presentation", i.presentation}, {"quantity", i.dataset.metadata.quantity.name},
               {"unit", i.dataset.metadata.quantity.unit}, {"frame", i.dataset.metadata.frame}, {"frames", i.dataset.frameCount()},
               {"provenance", std::string(vis::toString(i.dataset.metadata.provenance))}, {"assumptions", i.dataset.metadata.assumptions}};
        if (!i.dataset.categories.empty())
            j["categories"] = i.dataset.categories;
        if (!i.dataset.metadata.uncertainty.empty())
            j["uncertainty"] = i.dataset.metadata.uncertainty.front().description;
        if (values)
            j["dataset"] = vis::toJson(i.dataset);
        list.push_back(std::move(j));
    }
    json out{{"items", list}, {"notes", notes}};
    if (!object.empty()) {
        json placement{{"object", object}, {"regionFrame", "origin at the object's lower corner (its least x, y and z)"}};
        if (plateOrigin)
            placement["plateOrigin"] = {plateOrigin->x(), plateOrigin->y(), plateOrigin->z()};
        out["placement"] = std::move(placement);
    }
    return out;
}

Result<FpcmScene> fpcmScene(const fpcm::Workspace& w, const json& request, JobContext* context)
{
    using R = Result<FpcmScene>;
    FpcmScene scene;
    auto add = [&](std::string domain, std::string presentation, vis::FieldDataset d) -> Status {
        if (Status s = d.validate(); !s)
            return Status::failure(d.id + ": " + s.message());
        scene.items.push_back({std::move(domain), d.id, d.name, std::move(presentation), std::move(d)});
        return Status::success();
    };
    const std::string regionId = request.value("region", std::string());
    const fpcm::ProgrammableRegion* region = w.region(regionId);
    if (!region && !regionId.empty())
        return R::failure("the workspace has no region '" + regionId + "'");
    if (region)
        scene.object = region->object;

    // --- control: electrodes, potential, field --------------------------------------------------
    if (region && !region->electrodes.empty()) {
        auto points = std::make_shared<std::vector<Vec3>>();
        vis::CellMesh mesh;
        std::vector<double> channel;
        vis::FieldDataset d;
        for (const auto& e : region->electrodes) {
            const double z = e.face == "bottom" ? 0.0 : region->thickness;
            const auto first = static_cast<std::uint32_t>(points->size());
            points->insert(points->end(), {Vec3(e.x0, e.y0, z), Vec3(e.x1, e.y0, z), Vec3(e.x1, e.y1, z), Vec3(e.x0, e.y1, z)});
            mesh.addCell(vis::CellType::Quad, {first, first + 1, first + 2, first + 3});
            auto it = std::find(d.categories.begin(), d.categories.end(), e.channel);
            if (it == d.categories.end()) {
                d.categories.push_back(e.channel);
                it = d.categories.end() - 1;
            }
            channel.push_back(static_cast<double>(it - d.categories.begin()));
        }
        mesh.points = points;
        d.id = "control/electrodes";
        d.name = "Electrodes by channel";
        d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(mesh));
        d.association = vis::Association::Cell;
        common(d.metadata, "the region's description", std::to_string(region->electrodes.size()) + " electrodes");
        d.metadata.quantity = {"control_channel", "control channel", "1"};
        d.metadata.frame = regionFrame(*region);
        d.metadata.interpolation = vis::Interpolation::CellConstant;
        d.metadata.time.meaning = "the electrode layout";
        d.frames.push_back({0.0, {vis::ValueView::own(std::move(channel))}});
        d.metadata.assumptions = {"equipotential rectangles on the layer's top and bottom faces; 'ground' is the reference"};
        if (Status s = add("control", "surface", std::move(d)); !s)
            return R::failure(s.message());
    }
    if (region && request.contains("voltages")) {
        std::map<std::string, double> voltages;
        for (const auto& [k, v] : request["voltages"].items())
            voltages[k] = v.get<double>();
        FpcmFieldSettings settings;
        const json sj = request.value("settings", json::object());
        settings.elementsPerCell = sj.value("elementsPerCell", 2);
        settings.elementsThrough = sj.value("elementsThrough", 1);
        auto f = solveControlField(w, regionId, voltages, settings);
        if (!f)
            return R::failure(f.message());
        const FpcmFieldResult& field = f.value();
        const std::string solver = "coupling.solveControlField (the coupled static piezoelectric solid)";
        {
            vis::FieldDataset d;
            d.id = "control/potential";
            d.name = "Electric potential";
            d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofPoints(std::make_shared<std::vector<Vec3>>(field.nodes)));
            common(d.metadata, solver, std::to_string(field.nodes.size()) + " mesh nodes");
            d.metadata.quantity = {"electric_potential", "electric potential", "V"};
            d.metadata.frame = regionFrame(*region);
            d.metadata.interpolation = vis::Interpolation::None;
            d.metadata.time.meaning = "the static field of the channel voltages";
            d.frames.push_back({0.0, {vis::ValueView::own(field.nodePotential)}});
            d.metadata.assumptions = field.assumptions;
            if (Status s = add("control", "points", std::move(d)); !s)
                return R::failure(s.message());
        }
        {
            std::vector<double> ex, ey, ez;
            for (const auto& e : field.elementField) {
                ex.push_back(e.x());
                ey.push_back(e.y());
                ez.push_back(e.z());
            }
            vis::FieldDataset d;
            d.id = "control/electric-field";
            d.name = "Electric field";
            d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofPoints(std::make_shared<std::vector<Vec3>>(field.elementCentres)));
            d.layout = vis::ComponentLayout::vector();
            common(d.metadata, solver, std::to_string(field.elementCentres.size()) + " element centres of the layer");
            d.metadata.quantity = {"electric_field", "electric field", "V/m"};
            d.metadata.frame = regionFrame(*region);
            d.metadata.interpolation = vis::Interpolation::None;
            d.metadata.time.meaning = "the static field of the channel voltages";
            d.frames.push_back({0.0, {vis::ValueView::own(std::move(ex)), vis::ValueView::own(std::move(ey)), vis::ValueView::own(std::move(ez))}});
            d.metadata.assumptions = {"E = -grad phi in each element of the piezoelectric layer, fringing at the electrode edges included"};
            if (Status s = add("control", "vectors", std::move(d)); !s)
                return R::failure(s.message());
        }
        {
            std::vector<double> mean, reduced;
            for (const auto& c : field.cells) {
                mean.push_back(c.meanField);
                reduced.push_back(c.reducedOrderField);
            }
            for (auto [id, name, values] : {std::tuple{"control/cell-field", "Mean solved field across each cell", mean},
                                             std::tuple{"control/reduced-order-field", "Reduced-order V / t of the electrodes over each cell", reduced}}) {
                vis::FieldDataset d;
                d.id = id;
                d.name = name;
                d.geometry = cellGrid(*region, region->thickness);
                d.association = vis::Association::Cell;
                common(d.metadata, solver, std::to_string(region->cellsX) + " x " + std::to_string(region->cellsY) + " cells");
                d.metadata.quantity = {"electric_field_normal", "E3 across the layer", "V/m"};
                d.metadata.frame = regionFrame(*region);
                d.metadata.interpolation = vis::Interpolation::CellConstant;
                d.metadata.time.meaning = "the static field of the channel voltages";
                d.frames.push_back({0.0, {vis::ValueView::own(std::vector<double>(values))}});
                if (Status s = add("control", "cells", std::move(d)); !s)
                    return R::failure(s.message());
            }
        }
        // The layer's strain and stress (mechanics), from the same coupled solve.
        if (!field.elementStrain.empty()) {
            for (int which = 0; which < 2; ++which) {
                std::vector<std::vector<double>> comps(6);
                const auto& src = which == 0 ? field.elementStrain : field.elementStress;
                for (const auto& t : src)
                    for (int k = 0; k < 6; ++k)
                        comps[static_cast<size_t>(k)].push_back(t[static_cast<size_t>(k)]);
                vis::FieldDataset d;
                d.id = which == 0 ? "mechanics/strain" : "mechanics/stress";
                d.name = which == 0 ? "Strain of the layer" : "Stress of the layer";
                d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofPoints(std::make_shared<std::vector<Vec3>>(field.elementCentres)));
                d.layout = vis::ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"}, which == 0);
                common(d.metadata, solver, std::to_string(field.elementCentres.size()) + " element centres of the layer");
                d.metadata.quantity = which == 0 ? vis::QuantityInfo{"strain", "strain", "1"} : vis::QuantityInfo{"stress", "stress", "Pa"};
                d.metadata.frame = regionFrame(*region);
                d.metadata.interpolation = vis::Interpolation::None;
                d.metadata.time.meaning = "the static response to the channel voltages";
                std::vector<vis::ValueView> views;
                for (auto& c : comps)
                    views.push_back(vis::ValueView::own(std::move(c)));
                d.frames.push_back({0.0, std::move(views)});
                d.metadata.assumptions = {"the coupled static solve: electrical and mechanical fields together (monolithic)"};
                if (Status s = add("mechanics", "tensors", std::move(d)); !s)
                    return R::failure(s.message());
            }
        }
        for (const auto& wmsg : field.warnings)
            scene.notes.push_back("field: " + wmsg);
    }
    if (context && context->cancelRequested())
        return R::failure("cancelled");

    // --- state: a stored snapshot ------------------------------------------------------------------
    if (request.contains("state")) {
        const std::string sid = request["state"].get<std::string>();
        const fpcm::StateSnapshot* snap = nullptr;
        for (const auto& s : w.history)
            if (s.id == sid)
                snap = &s;
        if (!snap)
            return R::failure("the workspace has no state '" + sid + "'");
        const fpcm::ProgrammableRegion* r = w.region(snap->region);
        std::set<std::string> keys;
        for (const auto& cell : snap->cells)
            for (const auto& [k, v] : cell)
                keys.insert(k);
        for (const auto& key : keys) {
            std::vector<double> values;
            for (const auto& cell : snap->cells) {
                const auto it = cell.find(key);
                values.push_back(it == cell.end() || it->second.empty() ? 0.0 : it->second.front());
            }
            vis::FieldDataset d;
            d.id = "state/" + key;
            d.name = "State " + key + " (" + snap->kind + ")";
            d.geometry = cellGrid(*r, r->thickness);
            d.association = vis::Association::Cell;
            common(d.metadata, "the stored state " + snap->id + " (" + snap->source + ")", std::to_string(r->cellCount()) + " cells");
            d.metadata.quantity = {key, key, "1"};
            if (const auto* m = w.material(r->material))
                for (const auto& sv : m->state)
                    if (sv.key == key && vis::unitIsValid(sv.unit))
                        d.metadata.quantity.unit = sv.unit;
                    else if (sv.key == key && !sv.unit.empty() && sv.unit != "-" && sv.unit != "1")
                        d.metadata.assumptions.push_back("the state's stated unit '" + sv.unit + "' is not one unit: the values are shown as numbers");
            d.metadata.frame = regionFrame(*r);
            d.metadata.interpolation = vis::Interpolation::CellConstant;
            d.metadata.time.meaning = snap->kind + " state, material revision " + snap->materialRevision;
            if (snap->kind == "measured")
                d.metadata.provenance = vis::Provenance::Measured;
            d.frames.push_back({0.0, {vis::ValueView::own(std::move(values))}});
            if (Status s = add("state", "cells", std::move(d)); !s)
                return R::failure(s.message());
        }
    }

    // --- properties: the maps of a configuration -------------------------------------------------
    std::optional<FpcmConfiguration> configured, baseline;
    if (request.contains("configuration")) {
        auto c = configurationFromJson(w, request["configuration"]);
        if (!c)
            return R::failure(c.message());
        configured = c.value();
    }
    if (request.contains("baseline")) {
        auto c = configurationFromJson(w, request["baseline"]);
        if (!c)
            return R::failure(c.message());
        baseline = c.value();
    }
    if (configured) {
        auto maps = evaluateConfiguration(w, *configured);
        if (!maps)
            return R::failure(maps.message());
        std::vector<FpcmPropertyMap> base;
        if (baseline) {
            auto b = evaluateConfiguration(w, *baseline);
            if (!b)
                return R::failure(b.message());
            base = b.value();
        }
        // A Monte Carlo spread of one property, attached to its maps as the parameters' uncertainty.
        std::optional<json> spread;
        if (request.contains("uncertainty")) {
            json u = request["uncertainty"];
            u["operation"] = "uncertainty";
            u["workspace"] = w.toJson();
            auto x = evaluateFpcm(u, nullptr, context);
            if (!x)
                return R::failure(x.message());
            spread = x.value()["result"];
        }
        const fpcm::ProgrammableRegion* r = w.region(configured->region);
        for (const auto& m : maps.value()) {
            const std::string id = "properties/" + m.property + (m.component ? ":" + std::to_string(m.component) : std::string());
            vis::FieldDataset d;
            d.id = id;
            d.name = m.property + " (" + m.kind + ")" + (m.component ? " component " + std::to_string(m.component) : std::string());
            d.geometry = cellGrid(*r, r->thickness);
            d.association = vis::Association::Cell;
            common(d.metadata, "coupling.evaluateConfiguration (" + m.mechanism + ")", m.resolution);
            d.metadata.quantity = {m.property, m.property, vis::unitIsValid(m.unit) ? m.unit : "1"};
            d.metadata.frame = regionFrame(*r);
            d.metadata.interpolation = vis::Interpolation::CellConstant;
            d.metadata.time.meaning = "the configuration " + (configured->id.empty() ? configured->source : configured->id);
            d.metadata.assumptions = m.assumptions;
            d.metadata.assumptions.push_back("the kind of change: " + m.kind + "; material revision " + m.materialRevision);
            if (!m.complexValues.empty()) {
                d.complex = true;
                d.frames.push_back({0.0, {vis::ValueView::own(m.complexValues)}});
            } else {
                d.frames.push_back({0.0, {vis::ValueView::own(m.values)}});
            }
            if (spread && spread->value("property", std::string()) == m.property && spread->value("component", 0) == m.component) {
                d.metadata.unknowns.erase(std::remove_if(d.metadata.unknowns.begin(), d.metadata.unknowns.end(),
                                                         [](const vis::Unknown& u) { return u.fact == "uncertainty"; }),
                                          d.metadata.unknowns.end());
                const double mean = spread->value("mean", 0.0), sd = spread->value("standardDeviation", 0.0);
                d.metadata.uncertainty.push_back({vis::UncertaintyCategory::Parameter,
                                                  "Monte Carlo over the material's stated parameter uncertainties (" + std::to_string(spread->value("samples", 0))
                                                      + " samples, the cells' commands as given): standard deviation over mean",
                                                  0.0, mean != 0.0 ? std::abs(sd / mean) : 0.0, std::nullopt});
            }
            if (Status s = add("properties", "cells", std::move(d)); !s)
                return R::failure(s.message());
            // The difference to the baseline configuration (configuration comparison).
            for (const auto& b : base)
                if (b.property == m.property && b.component == m.component && b.values.size() == m.values.size()) {
                    std::vector<double> diff;
                    for (size_t i = 0; i < m.values.size(); ++i)
                        diff.push_back(m.values[i] - b.values[i]);
                    vis::FieldDataset c;
                    c.id = id + "/change";
                    c.name = m.property + ": change from the baseline";
                    c.geometry = cellGrid(*r, r->thickness);
                    c.association = vis::Association::Cell;
                    common(c.metadata, "coupling.evaluateConfiguration (" + m.mechanism + "), two configurations", m.resolution);
                    c.metadata.quantity = {m.property + "_change", m.property + " change", vis::unitIsValid(m.unit) ? m.unit : "1"};
                    c.metadata.frame = regionFrame(*r);
                    c.metadata.interpolation = vis::Interpolation::CellConstant;
                    c.metadata.time.meaning = "configured minus baseline (real parts)";
                    c.frames.push_back({0.0, {vis::ValueView::own(std::move(diff))}});
                    if (Status s = add("properties", "cells", std::move(c)); !s)
                        return R::failure(s.message());
                }
        }
        // The anisotropy glyph: the induced strain's three normal components per cell (poling frame).
        const FpcmPropertyMap *s1 = nullptr, *s2 = nullptr, *s3 = nullptr;
        for (const auto& m : maps.value())
            if (m.property == "mechanical.strain")
                (m.component == 0 ? s1 : m.component == 1 ? s2 : s3) = &m;
        if (s1 && s2 && s3) {
            vis::StructuredGrid g;
            const double dx = r->length / r->cellsX, dy = r->width / r->cellsY;
            g.origin = Vec3(dx / 2, dy / 2, r->thickness);
            g.axisU = Vec3((r->cellsX - 1) * dx, 0.0, 0.0);  // from the first cell's centre to the last's
            g.axisV = Vec3(0.0, (r->cellsY - 1) * dy, 0.0);
            g.nu = r->cellsX;
            g.nv = r->cellsY;
            vis::FieldDataset d;
            d.id = "properties/strain-tensor";
            d.name = "Induced strain (principal axes: the poling frame)";
            d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
            d.layout = vis::ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"}, true);
            common(d.metadata, "coupling.evaluateConfiguration (piezoelectric.induced-strain)", std::to_string(r->cellCount()) + " cell centres");
            d.metadata.quantity = {"strain", "induced strain", "1"};
            d.metadata.frame = regionFrame(*r);
            d.metadata.interpolation = vis::Interpolation::Nearest;
            d.metadata.time.meaning = "the free strain of each cell's command";
            const size_t n = s1->values.size();
            std::vector<double> zero(n, 0.0);
            d.frames.push_back({0.0, {vis::ValueView::own(s1->values), vis::ValueView::own(s2->values), vis::ValueView::own(s3->values),
                                      vis::ValueView::own(zero), vis::ValueView::own(zero), vis::ValueView::own(zero)}});
            d.metadata.assumptions = {"S1 = S2 = d31 E3, S3 = d33 E3 in the poling frame: transversely isotropic, the axes fixed by the poling"};
            if (Status s = add("properties", "tensors", std::move(d)); !s)
                return R::failure(s.message());
        } else {
            scene.notes.push_back("no anisotropy glyph: the configuration's mechanism has no three-component normal response (a shunted 31-mode layer is "
                                  "uniaxial)");
        }
    }
    if (context && context->cancelRequested())
        return R::failure("cancelled");

    // --- wave: the plate's field, its energy, what the configuration scatters -----------------------
    if (configured && request.contains("plate")) {
        auto plate = plateFromJson(request["plate"]);
        auto source = sourceFromJson(request.value("source", json::object()));
        auto targets = targetsFromJson(request.value("targets", json::array()));
        if (!plate || !source || !targets)
            return R::failure(!plate ? plate.message() : !source ? source.message() : targets.message());
        const double f = request.value("frequency", configured->frequency);
        scene.plateOrigin = Vec3(-plate.value().regionX, -plate.value().regionY, 0.0);
        auto field = solvePlateWave(w, *configured, plate.value(), source.value(), targets.value(), f);
        if (!field)
            return R::failure(field.message());
        std::optional<FpcmWaveField> base;
        if (baseline) {
            auto b = solvePlateWave(w, *baseline, plate.value(), source.value(), targets.value(), f);
            if (!b)
                return R::failure(b.message());
            base = b.take();
        }
        const FpcmWaveField& wf = field.value();
        vis::StructuredGrid g;
        g.origin = Vec3::Zero();
        g.axisU = Vec3((wf.nodesX - 1) * wf.dx, 0.0, 0.0);  // the whole plate: its nodes from edge to edge
        g.axisV = Vec3(0.0, (wf.nodesY - 1) * wf.dy, 0.0);
        g.nu = wf.nodesX;
        g.nv = wf.nodesY;
        const auto grid = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
        const std::string res = std::to_string(wf.nodesX) + " x " + std::to_string(wf.nodesY) + " plate nodes";
        auto plateSet = [&](std::string id, std::string name, vis::QuantityInfo q, bool harmonic, vis::ValueView values, std::string assumption) -> Status {
            vis::FieldDataset d;
            d.id = std::move(id);
            d.name = std::move(name);
            d.geometry = grid;
            d.complex = harmonic;
            common(d.metadata, "coupling.solvePlateWave (Kirchhoff plate finite elements, " + wf.fidelity + ")", res);
            d.metadata.quantity = std::move(q);
            d.metadata.frame = "the plate (x along its length, y its width; the region at its regionX, regionY)";
            d.metadata.spacing = std::max(wf.dx, wf.dy);
            if (harmonic) {
                d.metadata.time.kind = vis::TimeKind::Harmonic;
                d.metadata.time.frequencyHz = f;
                d.metadata.time.phaseConvention = "e^{+j omega t}";
                d.metadata.time.amplitude = "peak";
            } else {
                d.metadata.time.meaning = "time-averaged over a period";
            }
            d.frames.push_back({0.0, {std::move(values)}});
            d.metadata.assumptions = wf.assumptions;
            d.metadata.assumptions.push_back(std::move(assumption));
            return add("wave", "plane", std::move(d));
        };
        if (Status s = plateSet("wave/displacement", "Flexural displacement", {"displacement", "flexural displacement w", "m"}, true,
                                vis::ValueView::own(wf.displacement), "the harmonic field of the configuration's laminates");
            !s)
            return R::failure(s.message());
        if (Status s = plateSet("wave/energy-density", "Kinetic energy density", {"energy_density", "kinetic energy density", "J/m^2"}, false,
                                vis::ValueView::own(wf.energyDensity), "1/4 m'' omega^2 |w|^2");
            !s)
            return R::failure(s.message());
        if (base && base->displacement.size() == wf.displacement.size()) {
            std::vector<std::complex<double>> diff;
            for (size_t i = 0; i < wf.displacement.size(); ++i)
                diff.push_back(wf.displacement[i] - base->displacement[i]);
            if (Status s = plateSet("wave/scattered", "Field the configuration scatters", {"scattered_displacement", "configured minus baseline w", "m"}, true,
                                    vis::ValueView::own(std::move(diff)), "the configured field minus the baseline's on the same plate and frequency");
                !s)
                return R::failure(s.message());
        }
        for (const auto& wmsg : wf.warnings)
            scene.notes.push_back("wave: " + wmsg);
        scene.notes.push_back("no structural intensity is shown: the plate solver gives displacement and energy density, not the power flow");
    }

    // --- transition: a channel's step through its drive ---------------------------------------------
    if (request.contains("transition")) {
        const json& t = request["transition"];
        const fpcm::FieldResponsiveMaterial* m = w.material(t.value("material", std::string()));
        if (!m)
            return R::failure("the transition names no material of the workspace");
        const json dj = t.value("drive", json::object());
        FpcmDrive drive;
        drive.capacitance = dj.value("capacitance", 0.0);
        drive.resistance = dj.value("resistance", 0.0);
        auto step = simulateTransition(*m, drive, t.value("from", 0.0), t.value("to", 0.0), t.value("duration", 0.0), t.value("samples", 200));
        if (!step)
            return R::failure(step.message());
        const FpcmTransition& tr = step.value();
        if (tr.samples.size() >= 2) {
            vis::SampledAxis axis;
            axis.quantity = {"time", "time since the command", "s"};
            std::vector<double> times;
            std::map<std::string, std::vector<double>> series;
            for (const auto& sample : tr.samples) {
                times.push_back(sample.time);
                series["commanded"].push_back(sample.commanded);
                series["actual"].push_back(sample.actual);
                series["supplied"].push_back(sample.supplied);
                series["dissipated"].push_back(sample.dissipated);
                series["stored"].push_back(sample.stored);
            }
            axis.count = times.size();
            axis.values = vis::ValueView::own(std::move(times));
            const auto g = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(axis));
            for (const auto& [k, values] : series) {
                const bool voltage = k == "commanded" || k == "actual";
                vis::FieldDataset d;
                d.id = "transition/" + k;
                d.name = voltage ? std::string(k == "commanded" ? "Commanded" : "Actual") + " voltage" : "Cumulative " + k + " energy";
                d.geometry = g;
                common(d.metadata, "coupling.simulateTransition (" + tr.law + ", " + tr.fidelity + ")", std::to_string(axis.count) + " samples");
                d.metadata.quantity = voltage ? vis::QuantityInfo{"voltage", d.name, "V"} : vis::QuantityInfo{"energy", d.name, "J"};
                d.metadata.time.meaning = "the step on its own time axis (every transition series shares it)";
                d.frames.push_back({0.0, {vis::ValueView::own(values)}});
                d.metadata.assumptions = tr.assumptions;
                if (Status st = add("transition", "plot", std::move(d)); !st)
                    return R::failure(st.message());
            }
        }
    }
    if (scene.items.empty())
        return R::failure("nothing to show: give a region, voltages, a state, a configuration (with a plate) or a transition");
    return scene;
}

}  // namespace resonant::coupling
