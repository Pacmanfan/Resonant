#include "coupling/EngineeredStructureAnalyses.h"

#include "acoustics/BlochAcoustics.h"
#include "acoustics/BlochModes.h"
#include "acoustics/LayeredAcoustics.h"
#include "accounting/Conservation.h"
#include "electromagnetics/Conventions.h"
#include "electromagnetics/Retrieval.h"
#include "functional/FunctionalStudy.h"
#include "functional/Parameters.h"
#include "optimization/Random.h"
#include "functional/EffectiveMaterial.h"
#include "coupling/AccountingAdapters.h"
#include "dynamics/Integrators.h"
#include "fdtd/StructureExperiment.h"
#include "acoustics/GradedIndexDesign.h"
#include "acoustics/Localization.h"
#include "acoustics/Waveguides.h"
#include "fdtd/FocusExperiment.h"
#include "metastructure/Fidelity.h"
#include "project/Project.h"

#include <algorithm>
#include <functional>
#include <cmath>
#include <numbers>
#include <numeric>

namespace resonant::coupling {

using namespace functional;
using json = nlohmann::json;
using R = Result<AnalysisOutcome>;

namespace {

constexpr double kPi = std::numbers::pi;

double number(const json& where, const char* key, const Values& parameters, double fallback)
{
    const auto it = where.find(key);
    if (it == where.end() || it->is_null())
        return fallback;
    if (it->is_number())
        return it->get<double>();
    if (it->is_string()) {
        const auto p = parameters.find(it->get<std::string>());
        if (p != parameters.end())
            return p->second;
        throw std::runtime_error(std::string("the setting '") + key + "' names the parameter '" + it->get<std::string>() + "', which does not exist");
    }
    throw std::runtime_error(std::string("the setting '") + key + "' must be a number or a parameter id");
}

int whole(const json& where, const char* key, const Values& parameters, int fallback, int lo, int hi)
{
    return std::clamp(static_cast<int>(std::lround(number(where, key, parameters, fallback))), lo, hi);
}

Curve curve(std::string id, std::string title, std::string xl, std::string xu, std::string yl, std::string yu)
{
    Curve c;
    c.id = std::move(id);
    c.title = std::move(title);
    c.xLabel = std::move(xl);
    c.xUnit = std::move(xu);
    c.yLabel = std::move(yl);
    c.yUnit = std::move(yu);
    return c;
}

// The layers of a one-dimensional cell made of the background and slab regions, in order along the cell.
Result<std::vector<acoustics::AcousticLayer>> layersOf(const metastructure::UnitCell& cell, const acoustics::StructureMaterials& materials)
{
    using LR = Result<std::vector<acoustics::AcousticLayer>>;
    using namespace metastructure;
    if (cell.lattice.dimensions != 1)
        return LR::failure("the layered model needs a one-dimensional cell (a chain)");
    if (!cell.resonators.empty())
        return LR::failure("the layered model holds fluid layers only: the cell's embedded resonators are not represented");
    for (const CellRegion& r : cell.regions)
        if (r.shape.kind != ShapeKind::Slab || r.treatment != "material")
            return LR::failure("the layered model needs layer (slab) regions with materials; region '" + r.id + "' is not one");
    // Break points of the cell, then the material at the middle of each piece.
    std::vector<double> cuts{0.0, 1.0};
    for (const CellRegion& r : cell.regions) {
        cuts.push_back(r.shape.from);
        cuts.push_back(r.shape.to);
    }
    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
    const double a = cell.lattice.vectors[0].norm();
    std::vector<acoustics::AcousticLayer> layers;
    for (size_t n = 0; n + 1 < cuts.size(); ++n) {
        const double mid = 0.5 * (cuts[n] + cuts[n + 1]);
        const CellRegion* r = cell.regionAt(cell.lattice.position(Vec3(mid, 0, 0)));
        const acoustics::StructureMaterial* m = materials.find(r ? r->materialId : cell.matrixMaterialId);
        if (!m)
            return LR::failure("a layer's material was not resolved");
        const acoustics::AcousticLayer layer{(cuts[n + 1] - cuts[n]) * a, m->density, m->soundSpeed, 0.0};
        if (!layers.empty() && layers.back().density == layer.density && layers.back().soundSpeed == layer.soundSpeed)
            layers.back().thickness += layer.thickness;
        else
            layers.push_back(layer);
    }
    return layers;
}

// The bands of a layered cell from its closed-form dispersion relation cos(q a) = rhs(f): for each
// wavenumber of the path the roots in f, by scanning and bisection.
Result<metastructure::BandStructure> layeredBands(const metastructure::UnitCell& cell, const acoustics::StructureMaterials& materials,
                                                  const metastructure::ReciprocalPath& path, int bands)
{
    using BR = Result<metastructure::BandStructure>;
    auto layers = layersOf(cell, materials);
    if (!layers)
        return BR::failure(layers.message());
    double transit = 0.0;
    for (const acoustics::AcousticLayer& l : layers.value())
        transit += l.thickness / l.soundSpeed;
    // Band n ends near n / (2 transit time); scan somewhat beyond the last band asked for.
    const double fmax = (bands + 1.5) / (2.0 * transit);
    const int samples = 4000 * (bands + 2);
    metastructure::BandStructure out;
    out.lattice = cell.lattice;
    out.path = path;
    const std::vector<Vec3> k = path.wavevectors(cell.lattice);
    out.frequencies.assign(static_cast<size_t>(bands), std::vector<double>(k.size(), 0.0));
    std::vector<double> rhs(static_cast<size_t>(samples) + 1);
    for (int n = 0; n <= samples; ++n)
        rhs[static_cast<size_t>(n)] = n == 0 ? 1.0 : acoustics::layeredBlochRhs(layers.value(), fmax * n / samples).real();
    for (size_t p = 0; p < k.size(); ++p) {
        const double target = std::cos(k[p].dot(cell.lattice.vectors[0]));
        int found = 0;
        if (std::abs(target - 1.0) < 1e-14)
            out.frequencies[static_cast<size_t>(found++)][p] = 0.0;  // the acoustic branch starts at zero
        for (int n = 1; n < samples && found < bands; ++n) {
            const double g0 = rhs[static_cast<size_t>(n)] - target, g1 = rhs[static_cast<size_t>(n) + 1] - target;
            if (g0 == 0.0 || (g0 < 0.0) != (g1 < 0.0)) {
                double lo = fmax * n / samples, hi = fmax * (n + 1) / samples;
                for (int it = 0; it < 60; ++it) {
                    const double mid = 0.5 * (lo + hi);
                    const double gm = acoustics::layeredBlochRhs(layers.value(), mid).real() - target;
                    ((gm < 0.0) == (g0 < 0.0) ? lo : hi) = mid;
                }
                out.frequencies[static_cast<size_t>(found++)][p] = 0.5 * (lo + hi);
            }
        }
        if (found < bands)
            return BR::failure("the layered relation gave fewer than " + std::to_string(bands) + " bands below " + std::to_string(fmax) + " Hz");
    }
    out.method = std::string(kLayeredBlochModel) + ": roots of cos(q a) = (M11 + M22) / 2 of the cell's transfer matrix";
    out.fidelity = std::string(metastructure::toString(metastructure::Fidelity::AnalyticalUnitCell));
    out.convergence = 0.0;
    out.convergenceBasis = "closed form: the roots are refined by bisection to rounding";
    out.assumptions = {"the cell repeated without end (Bloch-Floquet)", "plane waves along the layers' normal",
                       "ideal fluids without loss; a solid layer is a fluid with its longitudinal speed (exact at normal incidence)"};
    return out;
}

json gapsJson(const std::vector<metastructure::BandGap>& gaps)
{
    json a = json::array();
    for (const metastructure::BandGap& g : gaps)
        a.push_back(g.toJson());
    return a;
}

R evaluatePeriodicBands(const FunctionalStructure& s, const Project& p, const Values& v, const ModelInfo& mi, JobContext*)
{
    using namespace metastructure;
    const json& st = s.analysis.settings;
    auto assembly = engineeredStructureOf(s, v);
    if (!assembly)
        return R::failure(assembly.message());
    auto resolved = assembly.value().resolve();
    if (!resolved)
        return R::failure(resolved.message());
    // A Bloch analysis is of the cell, repeated without end. Gradings and defects belong to the finite
    // structure and are not part of it; the analysis says which cell it used.
    const UnitCell& cell = assembly.value().cell;
    auto materials = engineeredStructureMaterials(s, p, resolved.value(), v);
    if (!materials)
        return R::failure(materials.message());
    AnalysisOutcome out;
    out.solver = mi.id;
    out.assumptions = mi.assumptions;
    const int d = cell.lattice.dimensions;
    acoustics::BlochOptions options;
    options.harmonics = whole(st, "harmonics", v, d == 1 ? 20 : d == 2 ? 7 : 3, 1, 400);
    options.bands = whole(st, "bands", v, 6, 1, 40);
    ReciprocalPath path;
    if (st.contains("path")) {
        auto custom = ReciprocalPath::fromJson(st["path"]);
        if (!custom)
            return R::failure(custom.message());
        path = custom.value();
    } else {
        path = highSymmetryPath(cell.lattice, whole(st, "pointsPerSegment", v, 16, 2, 200));
    }
    if (Status status = path.validate(cell.lattice); !status.ok())
        return R::failure(status.message());

    Result<BandStructure> bands = mi.id == kLayeredBlochModel ? layeredBands(cell, materials.value(), path, options.bands)
                                                             : acoustics::acousticBandStructure(cell, materials.value(), path, options);
    if (!bands)
        return R::failure(bands.message());
    const BandStructure& b = bands.value();
    for (const std::string& a : b.assumptions)
        if (std::find(out.assumptions.begin(), out.assumptions.end(), a) == out.assumptions.end())
            out.assumptions.push_back(a);
    out.warnings = b.warnings;
    if (!assembly.value().gradings.empty() || !assembly.value().defects.empty() || !assembly.value().placed.empty())
        out.warnings.push_back("the band structure is that of the assembly's base cell repeated without end; its gradings, defects and placed "
                               "cells belong to the finite structure and are not in it");
    if (assembly.value().cellCount() > 1)
        out.assumptions.push_back("an infinite periodic approximation of the " + std::to_string(assembly.value().cellCount()) +
                                  "-cell structure: its ends are not in the band structure");

    const std::vector<BandGap> complete = findBandGaps(b);
    const std::vector<BandGap> partial = partialGaps(b);
    const bool bounds = pathBoundsIrreducibleZone(cell.lattice, b.path);
    Values& x = out.metrics;
    x["cell.fillFraction"] = 1.0 - cell.fillFraction("");
    x["cell.latticeConstant"] = cell.lattice.vectors[0].norm();
    x["bands.count"] = static_cast<double>(b.bandCount());
    x["bands.convergence"] = b.convergence;
    x["bands.firstBandMaximum"] = *std::max_element(b.frequencies[0].begin(), b.frequencies[0].end());
    const BandGap* widest = nullptr;
    for (const BandGap& g : complete)
        if (!widest || g.relativeWidth() > widest->relativeWidth())
            widest = &g;
    x["gap.count"] = static_cast<double>(complete.size());
    x["gap.lower"] = widest ? widest->lowerEdge : 0.0;
    x["gap.upper"] = widest ? widest->upperEdge : 0.0;
    x["gap.width"] = widest ? widest->width() : 0.0;
    x["gap.centre"] = widest ? widest->centre() : 0.0;
    x["gap.relativeWidth"] = widest ? widest->relativeWidth() : 0.0;
    const std::vector<BandGap> first = findDirectionalGaps(b, 0);
    const BandGap* directional = nullptr;
    for (const BandGap& g : first)
        if (!directional || g.relativeWidth() > directional->relativeWidth())
            directional = &g;
    x["gap.directional.lower"] = directional ? directional->lowerEdge : 0.0;
    x["gap.directional.upper"] = directional ? directional->upperEdge : 0.0;
    x["gap.directional.relativeWidth"] = directional ? directional->relativeWidth() : 0.0;
    x["gap.directional.centre"] = directional ? directional->centre() : 0.0;
    // Long waves along the first translation, from the lowest band at a small wavenumber.
    {
        const Vec3 direction = cell.lattice.vectors[0].normalized();
        if (mi.id == kLayeredBlochModel) {
            auto layers = layersOf(cell, materials.value());
            const double f = 1e-3 * b.frequencies[std::min<size_t>(1, b.bandCount() - 1)].back() + 1e-9;
            x["longWave.speed"] = 2.0 * kPi * f / acoustics::layeredBlochWavenumber(layers.value(), f).real();
        } else {
            auto speed = acoustics::longWaveSpeed(cell, materials.value(), direction, options);
            if (!speed)
                return R::failure(speed.message());
            x["longWave.speed"] = speed.value();
        }
    }

    const std::vector<double> distance = b.path.distances(cell.lattice);
    for (size_t n = 0; n < b.bandCount(); ++n) {
        Curve c = curve("band" + std::to_string(n + 1), "Band " + std::to_string(n + 1), "Path through reciprocal space", "1/m", "Frequency", "Hz");
        c.x = distance;
        c.y = b.frequencies[n];
        out.curves.push_back(std::move(c));
    }

    // The modes at one point of the path, and one of them inspected.
    const json modeSetting = st.value("mode", json::object());
    size_t point = b.path.nodeIndices().size() > 1 ? b.path.nodeIndices()[1] : 0;
    if (modeSetting.contains("point")) {
        if (modeSetting["point"].is_string()) {
            bool matched = false;
            const std::vector<size_t> nodes = b.path.nodeIndices();
            for (size_t n = 0; n < nodes.size() && !matched; ++n)
                if (b.path.nodes[n].label == modeSetting["point"].get<std::string>()) {
                    point = nodes[n];
                    matched = true;
                }
            if (!matched)
                return R::failure("mode.point: the path has no node '" + modeSetting["point"].get<std::string>() + "'");
        } else if (modeSetting["point"].is_number_integer() && modeSetting["point"].get<long>() >= 0 &&
                   static_cast<size_t>(modeSetting["point"].get<long>()) < b.pointCount()) {
            point = static_cast<size_t>(modeSetting["point"].get<long>());
        } else {
            return R::failure("mode.point: a node label or the index of a point of the path");
        }
    }
    const std::vector<Vec3> k = b.path.wavevectors(cell.lattice);
    const std::string where = point % static_cast<size_t>(b.path.pointsPerSegment) == 0
                                  ? b.path.nodes[point / static_cast<size_t>(b.path.pointsPerSegment)].label
                                  : "path point " + std::to_string(point);
    for (size_t n = 0; n < b.bandCount(); ++n)
        out.modes.emplace_back("band " + std::to_string(n + 1) + " at " + where, b.frequencies[n][point], std::numeric_limits<double>::infinity(),
                               json{{"band", n + 1}, {"point", point}, {"wavevector", {k[point].x(), k[point].y(), k[point].z()}}});
    json modeDetails = nullptr;
    if (mi.id != kLayeredBlochModel && d <= 2) {
        const int band = whole(modeSetting, "band", v, 1, 1, options.bands) - 1;
        auto report = acoustics::inspectBlochMode(cell, materials.value(), k[point], band, options, whole(modeSetting, "gridSize", v, 40, 8, 256),
                                                  cell.lattice.vectors[0].normalized());
        if (!report)
            return R::failure(report.message());
        modeDetails = report.value().toJson(true);
        modeDetails["at"] = where;
        out.modes[static_cast<size_t>(band)].details["classification"] = report.value().classification;
        out.modes[static_cast<size_t>(band)].details["evidence"] = report.value().evidence;
        x["mode.frequency"] = report.value().frequencyHz;
        x["mode.participation"] = report.value().participation;
        x["mode.groupVelocity"] = report.value().groupVelocity;
    }

    // A point or a line defect of the crystal (RES-META-026, RES-META-024; REQ-CHAT-20261128-090): the states of its supercell
    // inside the host's complete gap, from the same plane-wave model (acoustics/Localization.h, acoustics/Waveguides.h).
    //   "defect": {"kind": "point", "cells": n, "harmonics": per host cell}
    //   "defect": {"kind": "line", "rows": n, "channel": [emptied rows], "harmonics": along the channel, "points": wavevectors}
    json defectDetails = nullptr;
    if (st.contains("defect")) {
        const json& def = st["defect"];
        if (!def.is_object())
            return R::failure("defect: an object {\"kind\": \"point\" or \"line\", ...}");
        if (mi.id != kPlaneWaveBlochModel || d != 2)
            return R::failure("defect: the states of a point or line defect need the plane-wave model of a two-dimensional cell");
        const std::string kind = def.value("kind", std::string());
        if (kind == "point") {
            acoustics::DefectOptions o;
            o.cells = whole(def, "cells", v, 5, 3, 9);
            o.harmonics = whole(def, "harmonics", v, 2, 1, 6);
            o.convergence = def.value("convergence", true);
            auto r = acoustics::defectStates(cell, materials.value(), o);
            if (!r)
                return R::failure("defect: " + r.message());
            const acoustics::DefectAnalysis& a = r.value();
            x["defect.count"] = static_cast<double>(a.states.size());
            x["defect.gapLower"] = a.gapLowerHz;
            x["defect.gapUpper"] = a.gapUpperHz;
            x["defect.convergence"] = a.convergence;
            if (!a.states.empty()) {
                const acoustics::DefectState& first = a.states.front();
                x["defect.frequency"] = first.frequencyHz;
                x["defect.cellShare"] = first.defectCellShare;
                x["defect.edgeRatio"] = first.edgeRatio;
                x["defect.spread"] = first.spreadHz;
            }
            for (size_t n = 0; n < a.states.size(); ++n)
                out.modes.emplace_back("defect state " + std::to_string(n + 1), a.states[n].frequencyHz, std::numeric_limits<double>::infinity(),
                                       a.states[n].toJson());
            defectDetails = a.toJson();
            for (const std::string& note : a.notes)
                out.warnings.push_back(note);
            for (const std::string& assumption : a.assumptions)
                out.assumptions.push_back(assumption);
        } else if (kind == "line") {
            acoustics::GuideOptions o;
            o.rows = whole(def, "rows", v, 5, 3, 11);
            if (def.contains("channel")) {
                if (!def["channel"].is_array())
                    return R::failure("defect.channel: the emptied rows, a list of row indices");
                for (const json& row : def["channel"])
                    o.channel.push_back(row.get<int>());
            }
            o.points = whole(def, "points", v, 11, 2, 101);
            o.harmonics = whole(def, "harmonics", v, 5, 1, 12);
            o.convergence = def.value("convergence", true);
            auto r = acoustics::guidedModes(cell, materials.value(), o);
            if (!r)
                return R::failure("defect: " + r.message());
            const acoustics::GuideAnalysis& a = r.value();
            x["guide.count"] = static_cast<double>(a.modes.size());
            x["guide.gapLower"] = a.gapLowerHz;
            x["guide.gapUpper"] = a.gapUpperHz;
            x["guide.convergence"] = a.convergence;
            if (!a.modes.empty()) {
                const acoustics::GuidedMode& first = a.modes.front();
                x["guide.lowest"] = first.lowestHz;
                x["guide.highest"] = first.highestHz;
                x["guide.channelShare"] = first.channelShare;
                x["guide.channelArea"] = first.channelArea;
                x["guide.claddingDecay"] = first.claddingDecay;
                x["guide.parity"] = first.parity;
            }
            for (size_t n = 0; n < a.modes.size(); ++n) {
                const acoustics::GuidedMode& g = a.modes[n];
                Curve c = curve("guide" + std::to_string(n + 1), "Guided band " + std::to_string(n + 1), "Wavenumber along the channel", "1/m",
                                "Frequency", "Hz");
                c.x = g.wavevector;
                c.y = g.frequency;
                out.curves.push_back(std::move(c));
                out.modes.emplace_back("guided band " + std::to_string(n + 1), g.frequency.empty() ? 0.0 : g.frequency.front(),
                                       std::numeric_limits<double>::infinity(), g.toJson());
            }
            defectDetails = a.toJson();
            for (const std::string& note : a.notes)
                out.warnings.push_back(note);
            for (const std::string& assumption : a.assumptions)
                out.assumptions.push_back(assumption);
        } else {
            return R::failure("defect.kind: \"point\" (one cell emptied) or \"line\" (rows emptied)");
        }
        defectDetails["kind"] = kind;
    }

    out.behaviour = complete.empty() && partial.empty() ? "broadband" : "mixed";
    out.modelId = mi.id;
    out.modelName = mi.name;
    out.modelVersion = mi.version;
    json fidelity = b.fidelity;
    out.details = {{"fidelity", fidelity},
                   {"bandStructure", b.toJson()},
                   {"gaps", gapsJson(complete)},
                   {"directionalGaps", gapsJson(partial)},
                   {"pathBoundsIrreducibleZone", bounds},
                   {"gapStatement",
                    complete.empty() ? "no gap on the whole path"
                                     : bounds ? "gaps hold on the whole boundary of the irreducible zone of this lattice kind; band extrema of a cell "
                                                "with the lattice's symmetry lie there"
                                              : "gaps hold on the sampled path, which is not known to bound the irreducible zone: check with a zone scan"},
                   {"mode", modeDetails},
                   {"materials", materials.value().toJson()},
                   {"representations",
                    {{"constituents", materials.value().toJson()["materials"]},
                     {"unitCell", cell.toJson()},
                     {"periodic", {{"periodicity", "infinite-approximation"}, {"symmetries", cell.symmetries()}}},
                     {"effective", {{"longWaveSpeed", x["longWave.speed"]}}},
                     {"equivalent", nullptr}}}};
    out.discretization = {{"model", b.method}, {"harmonics", options.harmonics}, {"bands", options.bands}, {"pathPoints", b.pointCount()},
                          {"convergence", b.convergence}, {"convergenceBasis", b.convergenceBasis}};
    if (!defectDetails.is_null())
        out.details["defect"] = defectDetails;
    return out;
}

std::vector<double> frequenciesOf(const FunctionalStructure& s, const json& st, const Values& v)
{
    if (st.contains("frequenciesHz") && st["frequenciesHz"].is_array()) {
        std::vector<double> f;
        for (const json& x : st["frequenciesHz"])
            f.push_back(x.get<double>());
        return f;
    }
    const double lo = number(st, "frequencyLowHz", v, s.frequencyLow), hi = number(st, "frequencyHighHz", v, s.frequencyHigh);
    const int n = whole(st, "frequencyPoints", v, 40, 2, 2000);
    if (!(lo > 0.0) || !(hi > lo))
        throw std::runtime_error("the analysis needs frequenciesHz, or a frequency range (frequencyLowHz < frequencyHighHz, or the structure's own range)");
    std::vector<double> f;
    for (int i = 0; i < n; ++i)
        f.push_back(lo + (hi - lo) * i / (n - 1));
    return f;
}

acoustics::StructureMaterial backgroundOf(const FunctionalStructure& s, const Project& p, const metastructure::Assembly& assembly,
                                          const acoustics::StructureMaterials& materials, const Values& v)
{
    const json& st = s.analysis.settings;
    const std::string id = st.value("background", assembly.cell.matrixMaterialId);
    if (const acoustics::StructureMaterial* m = materials.find(id))
        return *m;
    const Material* library = acoustics::findStructureMaterial(p.materials, id);
    if (!library)
        throw std::runtime_error("the background material '" + id + "' is not in the project's library");
    auto view = acoustics::acousticStructureMaterial(*library, number(st, "materialFrequencyHz", v, 0.0));
    if (!view)
        throw std::runtime_error(view.message());
    return view.value();
}

R evaluateStructureTransmission(const FunctionalStructure& s, const Project& p, const Values& v, const ModelInfo& mi, JobContext* context)
{
    using namespace metastructure;
    const json& st = s.analysis.settings;
    auto assembly = engineeredStructureOf(s, v);
    if (!assembly)
        return R::failure(assembly.message());
    auto resolved = assembly.value().resolve();
    if (!resolved)
        return R::failure(resolved.message());
    auto materials = engineeredStructureMaterials(s, p, resolved.value(), v);
    if (!materials)
        return R::failure(materials.message());
    const acoustics::StructureMaterial background = backgroundOf(s, p, assembly.value(), materials.value(), v);
    const std::vector<double> f = frequenciesOf(s, st, v);
    AnalysisOutcome out;
    out.solver = mi.id;
    out.assumptions = mi.assumptions;
    out.modelId = mi.id;
    out.modelName = mi.name;
    out.modelVersion = mi.version;
    std::vector<double> reflected, transmitted, remainder;
    json energy = nullptr, ledger = nullptr, balance = nullptr, experiment = nullptr, convergence = nullptr;
    Values& x = out.metrics;
    std::string fidelity;
    if (mi.id == kLayeredTransmissionModel) {
        // Every cell of the finite stack, with its gradings and defects, as layers.
        std::vector<acoustics::AcousticLayer> layers;
        for (int i = 0; i < assembly.value().counts[0]; ++i) {
            auto cell = layersOf(resolved.value().cell(i), materials.value());
            if (!cell)
                return R::failure(cell.message());
            for (acoustics::AcousticLayer l : cell.value()) {
                const CellRegion* region = nullptr;
                (void)region;
                layers.push_back(l);
            }
        }
        // layersOf drops attenuation (a Bloch relation is lossless); a finite stack keeps it.
        size_t at = 0;
        for (int i = 0; i < assembly.value().counts[0]; ++i) {
            const UnitCell& cell = resolved.value().cell(i);
            const double a = cell.lattice.vectors[0].norm();
            double position = 0.0;
            auto cellLayers = layersOf(cell, materials.value());
            for (const acoustics::AcousticLayer& l : cellLayers.value()) {
                const CellRegion* r = cell.regionAt(cell.lattice.position(Vec3((position + 0.5 * l.thickness) / a, 0, 0)));
                layers[at++].attenuation = materials.value().find(r ? r->materialId : cell.matrixMaterialId)->attenuation;
                position += l.thickness;
            }
        }
        const acoustics::AcousticHalfSpace outside{background.density, background.soundSpeed};
        for (double frequency : f) {
            const acoustics::LayeredResponse r = acoustics::layeredResponse(layers, outside, outside, frequency);
            reflected.push_back(r.reflectedPower);
            transmitted.push_back(r.transmittedPower);
            remainder.push_back(r.absorbedPower);
        }
        fidelity = std::string(toString(Fidelity::AnalyticalUnitCell));
        out.discretization = {{"model", "transfer matrices of the finite stack"}, {"layers", layers.size()}};
        out.assumptions.push_back("the remainder 1 - R - T is the power the layers' attenuation absorbs (plane waves: no other channel exists)");
    } else {
        fdtd::PlaneWaveOptions options;
        options.frequenciesHz = f;
        options.maxFrequencyHz = number(st, "maxFrequencyHz", v, 0.0);
        options.pointsPerWavelength = number(st, "pointsPerWavelength", v, 16.0);
        options.cellSize = number(st, "cellSize", v, 0.0);
        options.duration = number(st, "duration", v, 0.0);
        options.timeStepFraction = number(st, "timeStepFraction", v, 0.9);
        options.absorbingCells = static_cast<int>(std::lround(number(st, "absorbingCells", v, 20.0)));
        options.coupleResonators = st.value("coupleResonators", true);
        options.background = background;
        // A convergence study, when asked for: {"refine": "cellSize" | "timeStep", "levels": 2..4, "tolerance"}.
        const auto study = st.find("convergence");
        const bool converge = study != st.end() && !study->is_null();
        std::string refine;
        int levels = 3;
        double tolerance = 0.01;
        if (converge) {
            if (!study->is_object())
                return R::failure("the setting 'convergence' must be an object: {\"refine\": \"cellSize\" or \"timeStep\", \"levels\", \"tolerance\"}");
            refine = study->value("refine", std::string("cellSize"));
            levels = study->value("levels", 3);
            tolerance = study->value("tolerance", 0.01);
            if (refine != "cellSize" && refine != "timeStep")
                return R::failure("a convergence study refines the 'cellSize' or the 'timeStep', not '" + refine + "'");
            if (levels < 2 || levels > 4 || !(tolerance > 0.0) || tolerance >= 1.0)
                return R::failure("a convergence study needs two to four levels and a tolerance between 0 and 1 (power fractions)");
        }
        auto measured = fdtd::planeWaveResponse(assembly.value(), materials.value(), options, context);
        if (!measured)
            return R::failure(measured.message());
        const fdtd::PlaneWaveSpectrum& m = measured.value();
        reflected = m.reflectedPower;
        transmitted = m.transmittedPower;
        remainder = m.remainder;
        out.warnings = m.warnings;
        if (converge) {
            // The run above is the first level; each further level halves the cell size (the cells per wavelength
            // double) or the time step. The reported spectra stay those of the settings; the study says how far they
            // are from converged: the change of each R and T between the two finest levels (absolute, power
            // fractions), the observed order log2 of the ratio of the last two changes, and whether every change is
            // within the tolerance. Section 11.2 / 11.7: a study that does not converge is reported, never hidden.
            std::vector<std::string> names;
            for (double frequency : f)
                names.push_back("T at " + std::to_string(frequency) + " Hz");
            for (double frequency : f)
                names.push_back("R at " + std::to_string(frequency) + " Hz");
            const double start = refine == "cellSize" ? m.dx : m.timeStepFraction;
            const auto level = [&](double step) -> Result<std::vector<double>> {
                std::vector<double> q;
                const auto take = [&q](const fdtd::PlaneWaveSpectrum& spectrum) {
                    q = spectrum.transmittedPower;
                    q.insert(q.end(), spectrum.reflectedPower.begin(), spectrum.reflectedPower.end());
                };
                if (step == start) {
                    take(m);
                    return q;
                }
                fdtd::PlaneWaveOptions finer = options;
                (refine == "cellSize" ? finer.cellSize : finer.timeStepFraction) = step;
                finer.energyBalance = false;
                finer.snapshots = 0;
                auto again = fdtd::planeWaveResponse(assembly.value(), materials.value(), finer, context);
                if (!again)
                    return Result<std::vector<double>>::failure(again.message());
                take(again.value());
                return q;
            };
            auto steps = dynamics::stepConvergence(level, names, start, levels, 1.0);
            convergence = {{"refine", refine}, {"tolerance", tolerance}, {"measure", "absolute change of R and T (power fractions) between the two finest levels"},
                           {"reportedLevel", "the first (the analysis settings)"}};
            if (!steps) {
                convergence["error"] = steps.message();
                x["convergence.converged"] = 0.0;
                out.warnings.push_back("the convergence study did not complete: " + steps.message());
            } else {
                const dynamics::ConvergenceStudy& c = steps.value();
                json quantities = json::array();
                double largest = 0.0, order = 0.0;
                std::string where;
                for (const dynamics::ConvergenceQuantity& qty : c.quantities) {
                    const bool known = std::isfinite(qty.observedOrder);
                    quantities.push_back({{"name", qty.name}, {"values", qty.values}, {"change", qty.estimatedError},
                                          {"observedOrder", known ? json(qty.observedOrder) : json(nullptr)}});
                    if (qty.estimatedError >= largest) {
                        largest = qty.estimatedError;
                        order = known ? qty.observedOrder : 0.0;
                        where = qty.name;
                    }
                }
                const bool converged = largest <= tolerance;
                convergence["steps"] = c.steps;
                convergence["stepUnit"] = refine == "cellSize" ? "m" : "fraction of the stability limit";
                convergence["quantities"] = quantities;
                convergence["largestChange"] = largest;
                convergence["largestChangeOf"] = where;
                convergence["converged"] = converged;
                x["convergence.converged"] = converged ? 1.0 : 0.0;
                x["convergence.largestChange"] = largest;
                x["convergence.observedOrder"] = order;
                if (!converged)
                    out.warnings.push_back("the spectra are not converged: " + where + " changed by " + std::to_string(largest) +
                                           " between the two finest levels of the " + (refine == "cellSize" ? "cell-size" : "time-step") +
                                           " refinement, more than the tolerance " + std::to_string(tolerance) + "; refine the discretization");
            }
        }
        for (const std::string& a : m.assumptions)
            out.assumptions.push_back(a);
        experiment = m.toJson();
        fidelity = std::string(toString(Fidelity::TransientSpatial));
        out.discretization = {{"model", "staggered-grid FDTD, two runs"}, {"nx", m.nx}, {"ny", m.ny}, {"dx", m.dx}, {"dt", m.dt}, {"steps", m.steps},
                              {"mirrorWalls", m.mirrorWalls}, {"crossModeCutoffHz", m.crossModeCutoffHz}};
        x["experiment.residualEnergy"] = m.residualEnergyFraction;
        x["experiment.crossModeCutoff"] = m.crossModeCutoffHz;
        if (m.energy.available) {
            const fdtd::PlaneWaveEnergy& e = m.energy;
            energy = e.toJson();
            x["energy.incident"] = e.incident;
            x["energy.reflectedFraction"] = e.fraction(e.reflected);
            x["energy.transmittedFraction"] = e.fraction(e.transmitted);
            x["energy.absorbedFraction"] = e.fraction(e.absorbed);
            x["energy.resonatorFraction"] = e.fraction(e.intoResonators);
            x["energy.storedFraction"] = e.fraction(e.stored);
            x["energy.residualFraction"] = e.fraction(e.residual);
            auto l = fullWaveLedger(m, s.name);
            if (l) {
                ledger = l.value().toJson();
                // The balance of the field and the resonators together, by the accounting framework.
                accounting::AccountingSystem system;
                system.id = "structure";
                system.name = "Field and resonators between the measuring planes";
                system.kind = accounting::SystemKind::ControlVolume;
                system.members = {"field"};
                if (m.resonators > 0)
                    system.members.push_back("resonators");
                const accounting::Check check = accounting::balance(l.value(), system, accounting::Family::Energy, accounting::Tolerances{});
                balance = check.toJson();
                x["energy.balanceVerified"] = check.status == accounting::CheckStatus::Verified ? 1.0 : 0.0;
            }
        }
    }
    // Scalars for objectives: the mean and the extremes of the transmission over the frequencies asked for.
    double mean = 0.0, least = 1e300, most = 0.0, leastAt = 0.0;
    for (size_t n = 0; n < f.size(); ++n) {
        mean += transmitted[n];
        most = std::max(most, transmitted[n]);
        if (transmitted[n] < least) {
            least = transmitted[n];
            leastAt = f[n];
        }
    }
    mean /= static_cast<double>(f.size());
    x["transmission.mean"] = mean;
    x["transmission.minimum"] = least;
    x["transmission.minimumFrequency"] = leastAt;
    x["transmission.maximum"] = most;
    x["transmission.meanLoss"] = -10.0 * std::log10(std::max(mean, 1e-300));
    x["reflection.mean"] = std::accumulate(reflected.begin(), reflected.end(), 0.0) / static_cast<double>(f.size());
    x["remainder.mean"] = std::accumulate(remainder.begin(), remainder.end(), 0.0) / static_cast<double>(f.size());
    x["structure.cells"] = static_cast<double>(assembly.value().cellCount());
    const auto add = [&](const char* id, const char* title, const std::vector<double>& y) {
        Curve c = curve(id, title, "Frequency", "Hz", "Power fraction", "");
        c.x = f;
        c.y = y;
        out.curves.push_back(std::move(c));
    };
    add("transmitted", "Transmitted power fraction", transmitted);
    add("reflected", "Reflected power fraction", reflected);
    add("remainder", "Remainder 1 - R - T", remainder);
    out.behaviour = least < 0.1 * most ? "mixed" : "broadband";
    out.details = {{"fidelity", fidelity}, {"experiment", experiment}, {"energy", energy}, {"ledger", ledger}, {"balance", balance},
                   {"convergence", convergence}, {"materials", materials.value().toJson()},
                   {"representations",
                    {{"constituents", materials.value().toJson()["materials"]},
                     {"unitCell", assembly.value().cell.toJson()},
                     {"periodic", {{"periodicity", "finite"}, {"counts", assembly.value().counts}}},
                     {"effective", nullptr},
                     {"equivalent", nullptr}}}};
    return out;
}

Vec3 pointOf(const json& st, const char* key, const Vec3& fallback)
{
    const auto it = st.find(key);
    if (it == st.end())
        return fallback;
    if (!it->is_array() || it->size() < 2 || it->size() > 3)
        throw std::runtime_error(std::string("the setting '") + key + "' is a point: two or three numbers (m)");
    return Vec3((*it)[0].get<double>(), (*it)[1].get<double>(), it->size() > 2 ? (*it)[2].get<double>() : 0.0);
}

// The set-up of a focusing experiment from a functional structure's settings: the structure (an assembly as given, or a rod
// lens designed here from the stated relations), its materials and the experiment's options. Shared by the analysis and by
// runStructureFocusing, so the two always run the same experiment.
struct FocusingSetup {
    metastructure::Assembly assembly;
    acoustics::StructureMaterials materials;
    fdtd::FocusOptions options;
    json design = nullptr;
};

Result<FocusingSetup> focusingSetup(const FunctionalStructure& s, const Project& p, const Values& v)
{
    using namespace metastructure;
    using SR = Result<FocusingSetup>;
    const json& st = s.analysis.settings;
    json design = nullptr;
    FunctionalStructure described = s;
    if (st.contains("lens")) {
        const json& lens = st["lens"];
        const double a = number(lens, "latticeConstant", v, 0.0), rmax = number(lens, "maxRadius", v, 0.0), rmin = number(lens, "minRadius", v, 0.0);
        const int rows = whole(lens, "rows", v, 21, 3, 2000), columns = whole(lens, "columns", v, 8, 1, 2000);
        const std::string backgroundId = lens.value("background", std::string());
        const Material* bg = acoustics::findStructureMaterial(p.materials, backgroundId);
        if (!bg)
            return SR::failure("lens.background: the material '" + backgroundId + "' is not in the project's library");
        auto bgView = acoustics::acousticStructureMaterial(*bg, 0.0);
        if (!bgView)
            return SR::failure(bgView.message());
        const std::string kind = lens.value("kind", std::string("graded-index"));
        Result<acoustics::RodLensDesign> d = kind == "phase-gradient"
                                                 ? acoustics::designFlatRodLens(a, rows, columns, rmax, rmin, number(lens, "focalDistance", v, 0.0), bgView.value().soundSpeed)
                                                 : acoustics::designSechRodLens(a, rows, columns, rmax, rmin, bgView.value().soundSpeed);
        if (!d)
            return SR::failure("lens: " + d.message());
        const std::string rod = lens.value("rodMaterial", std::string());
        Assembly built = d.value().assembly(backgroundId, rod, rod.empty());
        built.origin = pointOf(lens, "origin", Vec3::Zero());
        described.analysis.settings["structure"] = built.toJson();
        design = d.value().toJson();
    }
    auto assembly = engineeredStructureOf(described, v);
    if (!assembly)
        return SR::failure(assembly.message());
    auto resolved = assembly.value().resolve();
    if (!resolved)
        return SR::failure(resolved.message());
    auto materials = engineeredStructureMaterials(described, p, resolved.value(), v);
    if (!materials)
        return SR::failure(materials.message());
    fdtd::FocusOptions options;
    options.frequencyHz = number(st, "frequencyHz", v, 0.0);
    options.pointsPerWavelength = number(st, "pointsPerWavelength", v, 16.0);
    options.cellSize = number(st, "cellSize", v, 0.0);
    options.regionMin = pointOf(st, "regionMin", Vec3::Zero());
    options.regionMax = pointOf(st, "regionMax", Vec3::Zero());
    options.source = st.value("source", std::string("plane"));
    options.sourcePosition = pointOf(st, "sourcePosition", Vec3::Zero());
    options.settleTime = number(st, "settleTime", v, 0.0);
    options.analysisPeriods = number(st, "analysisPeriods", v, 8.0);
    options.coupleResonators = st.value("coupleResonators", true);
    options.background = backgroundOf(described, p, assembly.value(), materials.value(), v);
    for (auto [key, region] : {std::pair<const char*, acoustics::MeasureRegion*>{"target", &options.target}, {"reference", &options.reference}}) {
        if (!st.contains(key))
            return SR::failure(std::string("the analysis needs a '") + key + "' region (shape, centre, radius or halfSize)");
        auto parsed = acoustics::MeasureRegion::fromJson(st[key]);
        if (!parsed)
            return SR::failure(std::string(key) + ": " + parsed.message());
        *region = parsed.value();
        if (region->label.empty())
            region->label = key;
    }
    return SR(FocusingSetup{assembly.take(), materials.take(), options, design});
}

R evaluateStructureFocusing(const FunctionalStructure& s, const Project& p, const Values& v, const ModelInfo& mi, JobContext* context)
{
    using namespace metastructure;
    const json& st = s.analysis.settings;
    auto setup = focusingSetup(s, p, v);
    if (!setup)
        return R::failure(setup.message());
    const Assembly& assemblyValue = setup.value().assembly;
    const acoustics::StructureMaterials& materialsValue = setup.value().materials;
    const fdtd::FocusOptions& options = setup.value().options;
    const json& design = setup.value().design;
    AnalysisOutcome out;
    out.solver = mi.id;
    out.assumptions = mi.assumptions;
    out.modelId = mi.id;
    out.modelName = mi.name;
    out.modelVersion = mi.version;
    auto result = fdtd::focusingResponse(assemblyValue, materialsValue, options, context);
    if (!result)
        return R::failure(result.message());
    const fdtd::FocusResult& r = result.value();
    out.warnings = r.warnings;
    for (const std::string& a : r.assumptions)
        out.assumptions.push_back(a);
    const acoustics::FocusMetrics& m = r.metrics;
    Values& x = out.metrics;
    x["focus.gain"] = r.gain;
    x["focus.peakGain"] = r.peakGain;
    x["focus.concentrationRatio"] = m.concentrationRatio;
    x["focus.peakRatio"] = m.peakRatio;
    x["focus.peak"] = m.peak;
    x["focus.targetMean"] = m.targetMean;
    x["focus.targetIntegral"] = m.targetIntegral;
    x["focus.referenceMean"] = m.referenceMean;
    x["focus.positionX"] = m.peakPosition.x();
    x["focus.positionY"] = m.peakPosition.y();
    x["focus.offset"] = m.focalOffset.norm();
    x["focus.spotWidthX"] = m.spotWidthX;
    x["focus.spotWidthY"] = m.spotWidthY;
    x["focus.steadiness"] = r.steadiness;
    x["structure.cells"] = static_cast<double>(assemblyValue.cellCount());
    x["structure.rigidCells"] = static_cast<double>(r.grid.rigidCells);
    x["reference.concentrationRatio"] = r.hasReference ? r.referenceMetrics.concentrationRatio : 0.0;
    // How concentrated the field is (section 5.6): the localization measures of its energy-density map.
    json localizationJson = nullptr;
    x["focus.participation"] = 0.0;
    x["focus.localizationRadius"] = 0.0;
    x["focus.localizationShare"] = 0.0;
    if (auto concentration = acoustics::localization(r.energy)) {
        x["focus.participation"] = concentration.value().participation;
        x["focus.localizationRadius"] = concentration.value().equivalentRadius;
        x["focus.localizationShare"] = concentration.value().regionShare;
        localizationJson = concentration.value().toJson();
    }
    // Frequency sensitivity, when asked for: the gain at each frequency and the range above half its largest value.
    json sweepJson = nullptr;
    x["sweep.bestFrequency"] = 0.0;
    x["sweep.relativeBandwidth"] = 0.0;
    if (st.contains("sweepFrequenciesHz")) {
        std::vector<double> f;
        for (const json& value : st["sweepFrequenciesHz"])
            f.push_back(value.get<double>());
        fdtd::FocusOptions sweepOptions = options;
        sweepOptions.cellSize = r.dx;  // the grid of the main run, if it resolves the sweep's highest frequency
        const double slowest = r.dx * options.pointsPerWavelength * options.frequencyHz;  // not below the main run's resolution at its own frequency
        (void)slowest;
        if (!f.empty() && f.back() > options.frequencyHz)
            sweepOptions.cellSize = 0.0;
        auto sweep = fdtd::focusingSweep(assemblyValue, materialsValue, sweepOptions, f, context);
        if (!sweep)
            return R::failure("frequency sweep: " + sweep.message());
        sweepJson = sweep.value().toJson();
        Curve c = curve("gain", "Gain over the run without the structure", "Frequency", "Hz", "Gain", "");
        c.x = sweep.value().frequenciesHz;
        c.y = sweep.value().gain;
        out.curves.push_back(std::move(c));
        if (sweep.value().rangeAvailable) {
            x["sweep.bestFrequency"] = sweep.value().range.bestFrequencyHz;
            x["sweep.relativeBandwidth"] = sweep.value().range.relativeBandwidth();
        }
    }
    // The energy density along the axis through the focus and across it, for the plots.
    {
        const int pj = std::clamp(static_cast<int>((m.peakCellCentre.y() - r.origin.y()) / r.dx), 0, r.ny - 1);
        const int pi = std::clamp(static_cast<int>((m.peakCellCentre.x() - r.origin.x()) / r.dx), 0, r.nx - 1);
        Curve along = curve("alongAxis", "Energy density along x through the focus", "x", "m", "Energy density", "J/m^3");
        Curve reference = curve("alongAxisReference", "Energy density along x, without the structure", "x", "m", "Energy density", "J/m^3");
        for (int i = 0; i < r.nx; ++i) {
            along.x.push_back(r.energy.centre(i, pj).x());
            along.y.push_back(r.energy.at(i, pj));
            if (r.hasReference) {
                reference.x.push_back(along.x.back());
                reference.y.push_back(r.referenceEnergy.at(i, pj));
            }
        }
        Curve across = curve("acrossFocus", "Energy density along y through the focus", "y", "m", "Energy density", "J/m^3");
        for (int j = 0; j < r.ny; ++j) {
            across.x.push_back(r.energy.centre(pi, j).y());
            across.y.push_back(r.energy.at(pi, j));
        }
        out.curves.push_back(std::move(along));
        if (r.hasReference)
            out.curves.push_back(std::move(reference));
        out.curves.push_back(std::move(across));
    }
    // A designed lens: its design index row by row (the material architecture the rods' radii realize).
    if (design.is_object() && design.contains("rowHeights") && design.contains("indices")) {
        Curve index = curve("designIndex", "Design index across the lens (long-wave, from the rods' filling)", "y", "m", "Index", "");
        index.x = design["rowHeights"].get<std::vector<double>>();
        index.y = design["indices"].get<std::vector<double>>();
        out.curves.push_back(std::move(index));
    }
    out.behaviour = "non-resonant";
    const bool maps = st.value("includeMaps", false);
    out.details = {{"fidelity", std::string(toString(Fidelity::TransientSpatial))},
                   {"focus", r.toJson(maps)},
                   {"regions", {{"target", options.target.toJson()}, {"reference", options.reference.toJson()}}},
                   {"definitions", acoustics::focusMetricDefinitions()},
                   {"localization", localizationJson},
                   {"design", design},
                   {"sweep", sweepJson},
                   {"materials", materialsValue.toJson()},
                   {"representations",
                    {{"constituents", materialsValue.toJson()["materials"]},
                     {"unitCell", assemblyValue.cell.toJson()},
                     {"periodic", {{"periodicity", "finite"}, {"counts", assemblyValue.counts}, {"gradings", assemblyValue.gradings.size()}}},
                     {"effective", design},
                     {"equivalent", nullptr}}}};
    out.discretization = {{"model", "staggered-grid FDTD, steady field at the operating frequency, with a reference run"}, {"nx", r.nx}, {"ny", r.ny},
                          {"dx", r.dx}, {"dt", r.dt}, {"steps", r.steps}};
    return out;
}

functional::EffectiveProperty effectiveProperty(std::string domain, std::string key, std::string component, double value, std::string note)
{
    functional::EffectiveProperty p;
    p.domain = std::move(domain);
    p.key = std::move(key);
    p.component = std::move(component);
    p.value = value;
    p.note = std::move(note);
    return p;
}

// One cell of a chain as a transfer matrix in (p, v): its layers, with its lumped resonators as shunts
// (v jumps by p Y / S across a resonator of acoustic admittance Y on a duct of cross-section S).
Result<acoustics::TransferMatrix> chainCellMatrix(const metastructure::UnitCell& cell, const acoustics::StructureMaterials& materials, double frequency,
                                                  double ductArea, bool lossless, double start = 0.0, std::vector<double>* breaks = nullptr)
{
    using MR = Result<acoustics::TransferMatrix>;
    using namespace metastructure;
    if (cell.lattice.dimensions != 1)
        return MR::failure("the retrieval model needs a one-dimensional cell (a chain of layers, with or without lumped resonators)");
    for (const CellRegion& r : cell.regions)
        if (r.shape.kind != ShapeKind::Slab || r.treatment != "material")
            return MR::failure("the retrieval model needs layer (slab) regions with materials; region '" + r.id + "' is not one");
    const double a = cell.lattice.vectors[0].norm();
    std::vector<double> cuts{0.0, 1.0};
    for (const CellRegion& r : cell.regions) {
        cuts.push_back(r.shape.from);
        cuts.push_back(r.shape.to);
    }
    struct Shunt {
        double at;
        Complex admittance;
    };
    std::vector<Shunt> shunts;
    const double w = 2.0 * kPi * frequency;
    for (const EmbeddedResonator& e : cell.resonators) {
        if (!(ductArea > 0.0))
            return MR::failure("a cell with lumped resonators needs the duct's cross-section (settings.ductArea, m^2)");
        const auto value = [&](const char* key) {
            const auto it = e.parameters.find(key);
            return it == e.parameters.end() ? 0.0 : it->second;
        };
        const CellRegion* region = cell.regionAt(e.position);
        const acoustics::StructureMaterial* host = materials.find(region ? region->materialId : cell.matrixMaterialId);
        if (!host)
            return MR::failure("the fluid at resonator '" + e.id + "' was not resolved");
        double mass = 0.0, compliance = 0.0, resistance = 0.0;
        if (e.kind == "helmholtz") {
            mass = host->density * value("neckLength") / value("neckArea");
            compliance = value("cavityVolume") / host->bulkModulus();
            resistance = value("resistance");
        } else if (e.kind == "mass-spring" || e.kind == "membrane") {
            const double area = value("area");
            if (!(area > 0.0))
                return MR::failure("resonator '" + e.id + "' needs the 'area' on which the pressure acts");
            mass = value("mass") / (area * area);
            compliance = area * area / value("stiffness");
            resistance = value("damping") / (area * area);
        } else {
            return MR::failure("resonator '" + e.id + "' of kind '" + e.kind + "' is not a lumped element of this model");
        }
        if (!(mass > 0.0) || !(compliance > 0.0))
            return MR::failure("resonator '" + e.id + "' has no positive acoustic mass and compliance");
        resistance += value("lossFactor") * std::sqrt(mass / compliance);
        if (lossless)
            resistance = 0.0;
        const double at = cell.lattice.wrap(cell.lattice.fractional(e.position)).x();
        cuts.push_back(at);
        shunts.push_back({at, 1.0 / Complex(resistance, w * mass - 1.0 / (w * compliance))});
    }
    std::sort(cuts.begin(), cuts.end());
    cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
    if (breaks)
        *breaks = cuts;
    // The same cell, walked from `start` once around: [start, 1) then [0, start).
    start -= std::floor(start);
    std::vector<double> walk;
    for (double c : cuts)
        if (c > start && c < 1.0)
            walk.push_back(c);
    for (double c : cuts)
        if (c <= start)
            walk.push_back(c + 1.0);
    walk.insert(walk.begin(), start);
    walk.push_back(start + 1.0);
    walk.erase(std::unique(walk.begin(), walk.end(), [](double x, double y) { return std::abs(x - y) < 1e-14; }), walk.end());
    cuts = walk;
    acoustics::TransferMatrix m{Complex(1.0), Complex(0.0), Complex(0.0), Complex(1.0)};
    for (size_t n = 0; n + 1 < cuts.size(); ++n) {
        for (const Shunt& sh : shunts)
            if (std::abs(sh.at - (cuts[n] - std::floor(cuts[n] + 1e-14))) < 1e-12 && n > 0)
                m = acoustics::multiply(m, {Complex(1.0), Complex(0.0), sh.admittance / ductArea, Complex(1.0)});
        const double mid = 0.5 * (cuts[n] + cuts[n + 1]);
        const CellRegion* r = cell.regionAt(cell.lattice.position(Vec3(mid, 0, 0)));
        const acoustics::StructureMaterial* fluid = materials.find(r ? r->materialId : cell.matrixMaterialId);
        if (!fluid)
            return MR::failure("a layer's material was not resolved");
        m = acoustics::multiply(m, acoustics::layerTransferMatrix({(cuts[n + 1] - cuts[n]) * a, fluid->density, fluid->soundSpeed,
                                                                   lossless ? 0.0 : fluid->attenuation}, frequency));
    }
    return m;
}

R evaluateEffectiveProperties(const FunctionalStructure& s, const Project& p, const Values& v, const ModelInfo& mi, JobContext*)
{
    using namespace metastructure;
    const json& st = s.analysis.settings;
    auto assembly = engineeredStructureOf(s, v);
    if (!assembly)
        return R::failure(assembly.message());
    auto resolved = assembly.value().resolve();
    if (!resolved)
        return R::failure(resolved.message());
    auto materials = engineeredStructureMaterials(s, p, resolved.value(), v);
    if (!materials)
        return R::failure(materials.message());
    const UnitCell& cell = assembly.value().cell;
    const acoustics::StructureMaterial background = backgroundOf(s, p, assembly.value(), materials.value(), v);
    const double a = cell.lattice.vectors[0].norm();
    const double maxRatio = number(st, "maxScaleRatio", v, 0.1);
    if (!(maxRatio > 0.0) || maxRatio > 0.5)
        return R::failure("maxScaleRatio must lie in (0, 0.5]");
    AnalysisOutcome out;
    out.solver = mi.id;
    out.assumptions = mi.assumptions;
    out.modelId = mi.id;
    out.modelName = mi.name;
    out.modelVersion = mi.version;
    Values& x = out.metrics;
    EffectiveMaterial e;
    e.name = s.name + " (effective)";
    json statement = json::object();
    if (mi.id == kLongWaveEffectiveModel) {
        acoustics::BlochOptions options;
        const int d = cell.lattice.dimensions;
        options.harmonics = whole(st, "harmonics", v, d == 1 ? 20 : 7, 1, 400);
        options.bands = 2;
        auto bloch = acoustics::BlochCell::create(cell, materials.value(), options);
        if (!bloch)
            return R::failure(bloch.message());
        // Long waves: the compressibility of the cell is the mean of its parts (they share the pressure);
        // the density follows from the speed of the lowest Bloch band along each translation.
        const double modulus = 1.0 / bloch.value().meanCompressibility();
        std::vector<double> speeds, densities;
        for (int axis = 0; axis < std::min(d, 2); ++axis) {
            auto speed = acoustics::longWaveSpeed(cell, materials.value(), cell.lattice.vectors[static_cast<size_t>(axis)].normalized(), options);
            if (!speed)
                return R::failure(speed.message());
            speeds.push_back(speed.value());
            densities.push_back(modulus / (speed.value() * speed.value()));
        }
        const double slowest = *std::min_element(speeds.begin(), speeds.end());
        const double validTo = maxRatio * slowest / a;
        // Evidence for the validity: how far the phase speed at the top of the range is from the long-wave speed.
        const double q = 2.0 * kPi * maxRatio / a;
        const double atLimit = 2.0 * kPi * bloch.value().frequencies(q * cell.lattice.vectors[0].normalized(), 1)[0] / q;
        x["effective.bulkModulus"] = modulus;
        x["effective.density"] = densities[0];
        x["effective.densityAcross"] = densities.size() > 1 ? densities[1] : densities[0];
        x["effective.soundSpeed"] = speeds[0];
        x["effective.impedance"] = std::sqrt(densities[0] * modulus);
        x["effective.index"] = background.soundSpeed / speeds[0];
        x["effective.anisotropy"] = densities.size() > 1 ? densities[1] / densities[0] : 1.0;
        x["effective.validTo"] = validTo;
        x["effective.dispersionAtLimit"] = std::abs(atLimit - speeds[0]) / speeds[0];
        x["effective.meanDensity"] = 1.0 / bloch.value().meanInverseDensity();
        e.kind = "homogenized";
        e.method = std::string(kLongWaveEffectiveModel) + " (Bloch long-wave limit)";
        e.validFromHz = 0.0;
        e.validToHz = validTo;
        e.scaleRatio = maxRatio;
        e.validity = "waves much longer than the cell (a / lambda_eff up to " + std::to_string(maxRatio) + "); below any resonance of the cell";
        functional::EffectiveProperty density = effectiveProperty("acoustic", "density", "along the first translation", densities[0], "K_eff / c^2 of the lowest Bloch band at a small wavenumber");
        functional::EffectiveProperty speed = effectiveProperty("acoustic", "soundSpeed", "along the first translation", speeds[0], "w / |k| of the lowest Bloch band at a small wavenumber");
        e.properties = {density, speed};
        if (densities.size() > 1) {
            e.properties.push_back(effectiveProperty("acoustic", "density", "along the second translation", densities[1], "K_eff / c^2 along the second translation"));
            e.properties.push_back(effectiveProperty("acoustic", "soundSpeed", "along the second translation", speeds[1], "w / |k| along the second translation"));
        }
        e.limitations = {"a local effective fluid for long waves only: near and above the first band edge the structure is not a material",
                         "the density is direction dependent in general (a tensor); the bulk modulus is a scalar",
                         "constituents as fluids: no shear waves; lossless",
                         "the library holds one isotropic value: a saved material carries one principal component"};
        statement = {{"negativeRetrievedDensity", json::array()}, {"negativeRetrievedBulkModulus", json::array()},
                     {"note", "a long-wave limit has positive properties by construction; negative effective values can only come from a "
                              "frequency-dependent retrieval near a resonance"}};
        out.discretization = {{"model", "plane-wave Bloch expansion at a small wavenumber"}, {"harmonics", options.harmonics}};
        for (const std::string& note : bloch.value().notes())
            out.warnings.push_back(note);
    } else {
        // Retrieval from the complex reflection and transmission of N cells, by transfer matrices.
        const int cells = whole(st, "cells", v, 4, 1, 400);
        const double ductArea = number(st, "ductArea", v, 0.0);
        const std::vector<double> f = frequenciesOf(s, st, v);
        const bool lossless = st.value("lossless", false);
        const acoustics::AcousticHalfSpace outside{background.density, background.soundSpeed};
        // The retrieval describes a slab that looks the same from both sides. The cell is therefore started at a
        // mirror plane: the middle of one of its pieces (for two layers A and B this is the cell A/2, B, A/2).
        std::vector<double> breaks;
        if (auto probe = chainCellMatrix(cell, materials.value(), f[f.size() / 2], ductArea, true, 0.0, &breaks); !probe)
            return R::failure(probe.message());
        double start = -1.0;
        std::vector<double> candidates{0.0};
        for (size_t n = 0; n + 1 < breaks.size(); ++n)
            candidates.push_back(0.5 * (breaks[n] + breaks[n + 1]));
        for (double candidate : candidates) {
            auto probe = chainCellMatrix(cell, materials.value(), f[f.size() / 2], ductArea, true, candidate);
            if (probe && std::abs(probe.value()[0] - probe.value()[3]) < 1e-9 * (std::abs(probe.value()[0]) + std::abs(probe.value()[3]))) {
                start = candidate;
                break;
            }
        }
        if (start < 0.0)
            return R::failure("the cell has no mirror plane across the chain: a slab of it reflects differently from its two sides, and one "
                              "density and bulk modulus cannot describe it (the retrieval is for mirror-symmetric cells)");
        out.assumptions.push_back("the slab is built from the cell started at its mirror plane (fractional position " + std::to_string(start) + ")");
        const auto response = [&](int n, std::vector<Complex>& r, std::vector<Complex>& t) -> Status {
            for (double frequency : f) {
                auto one = chainCellMatrix(cell, materials.value(), frequency, ductArea, lossless, start);
                if (!one)
                    return Status::failure(one.message());
                acoustics::TransferMatrix m{Complex(1.0), Complex(0.0), Complex(0.0), Complex(1.0)};
                for (int i = 0; i < n; ++i)
                    m = acoustics::multiply(m, one.value());
                const double z0 = outside.impedance();
                const Complex zin = (m[0] * z0 + m[1]) / (m[2] * z0 + m[3]);
                const Complex reflection = (zin - z0) / (zin + z0);
                r.push_back(reflection);
                t.push_back((1.0 + reflection) / (m[0] + m[1] / z0));
            }
            return Status::success();
        };
        std::vector<Complex> r1, t1, r2, t2;
        if (Status status = response(cells, r1, t1); !status.ok())
            return R::failure(status.message());
        if (Status status = response(2 * cells, r2, t2); !status.ok())
            return R::failure(status.message());
        auto first = retrieveAcousticSlab(f, r1, t1, cells * a, a, background.soundSpeed);
        if (!first)
            return R::failure(first.message());
        auto second = retrieveAcousticSlab(f, r2, t2, 2 * cells * a, a, background.soundSpeed);
        if (!second)
            return R::failure(second.message());
        out.warnings = first.value().warnings;
        Curve dr = curve("densityReal", "Re rho_eff / rho0", "Frequency", "Hz", "Re rho_eff / rho0", "");
        Curve di = curve("densityImaginary", "Im rho_eff / rho0", "Frequency", "Hz", "Im rho_eff / rho0", "");
        Curve kr = curve("bulkModulusReal", "Re K_eff / K0", "Frequency", "Hz", "Re K_eff / K0", "");
        Curve ki = curve("bulkModulusImaginary", "Im K_eff / K0", "Frequency", "Hz", "Im K_eff / K0", "");
        Curve nr = curve("indexReal", "Re n", "Frequency", "Hz", "Re n", "");
        Curve zm = curve("impedanceMagnitude", "|Z_eff / Z0|", "Frequency", "Hz", "|Z_eff / Z0|", "");
        Curve zp = curve("impedancePhase", "arg Z_eff", "Frequency", "Hz", "arg Z_eff", "rad");
        Curve un = curve("thicknessDifference", "Difference between the retrievals from N and 2N cells", "Frequency", "Hz", "|delta rho| + |delta K| (relative)", "");
        json negativeDensity = json::array(), negativeModulus = json::array(), points = json::array();
        double validTo = 0.0, worstInside = 0.0;
        bool valid = true;
        const auto intervals = [&](const std::function<bool(const coupling::AcousticRetrievedPoint&)>& negative, json& list) {
            bool in = false;
            double from = 0.0;
            for (size_t n = 0; n < f.size(); ++n) {
                const bool neg = negative(first.value().points[n]);
                if (neg && !in)
                    from = f[n];
                if (!neg && in)
                    list.push_back({from, f[n - 1]});
                in = neg;
            }
            if (in)
                list.push_back({from, f.back()});
        };
        for (size_t n = 0; n < f.size(); ++n) {
            const AcousticRetrievedPoint& a1 = first.value().points[n];
            const AcousticRetrievedPoint& a2 = second.value().points[n];
            const double difference = std::abs(a1.density - a2.density) / std::max(1e-12, std::abs(a1.density)) +
                                      std::abs(a1.bulkModulus - a2.bulkModulus) / std::max(1e-12, std::abs(a1.bulkModulus));
            for (Curve* c : {&dr, &di, &kr, &ki, &nr, &zm, &zp, &un})
                c->x.push_back(f[n]);
            dr.y.push_back(a1.density.real());
            di.y.push_back(a1.density.imag());
            kr.y.push_back(std::clamp(a1.bulkModulus.real(), -50.0, 50.0));
            ki.y.push_back(std::clamp(a1.bulkModulus.imag(), -50.0, 50.0));
            nr.y.push_back(a1.index.real());
            zm.y.push_back(std::abs(a1.impedance));
            zp.y.push_back(std::arg(a1.impedance));
            un.y.push_back(difference);
            // The local range: from the lowest frequency up to the first point that is not local or not well conditioned.
            if (valid && !a1.nonlocal && !a1.illConditioned && a1.passive && difference < 0.05) {
                validTo = f[n];
                worstInside = std::max(worstInside, difference);
            } else {
                valid = false;
            }
            points.push_back({{"frequencyHz", f[n]}, {"density", {a1.density.real(), a1.density.imag()}},
                              {"bulkModulus", {a1.bulkModulus.real(), a1.bulkModulus.imag()}}, {"index", {a1.index.real(), a1.index.imag()}},
                              {"impedance", {a1.impedance.real(), a1.impedance.imag()}}, {"passive", a1.passive},
                              {"illConditioned", a1.illConditioned}, {"nonlocal", a1.nonlocal}, {"antiresonance", a1.antiresonance},
                              {"cellOverWavelength", a1.cellOverWavelength}, {"thicknessDifference", difference}});
        }
        intervals([](const AcousticRetrievedPoint& q) { return q.density.real() < 0.0; }, negativeDensity);
        intervals([](const AcousticRetrievedPoint& q) { return q.bulkModulus.real() < 0.0; }, negativeModulus);
        out.curves = {dr, di, kr, ki, nr, zm, zp, un};
        const AcousticRetrievedPoint& low = first.value().points.front();
        x["effective.density"] = low.density.real() * background.density;
        x["effective.densityAcross"] = x["effective.density"];
        x["effective.bulkModulus"] = low.bulkModulus.real() * background.bulkModulus();
        x["effective.soundSpeed"] = std::sqrt(x["effective.bulkModulus"] / x["effective.density"]);
        x["effective.impedance"] = std::sqrt(x["effective.bulkModulus"] * x["effective.density"]);
        x["effective.index"] = low.index.real();
        x["effective.anisotropy"] = 1.0;
        x["effective.validTo"] = validTo;
        x["effective.dispersionAtLimit"] = worstInside;
        x["effective.meanDensity"] = 0.0;
        x["retrieval.negativeDensityIntervals"] = static_cast<double>(negativeDensity.size());
        x["retrieval.negativeBulkModulusIntervals"] = static_cast<double>(negativeModulus.size());
        e.kind = "retrieved";
        e.method = std::string(kRetrievalEffectiveModel) + " (impedance and index from the reflection and transmission of " + std::to_string(cells) + " cells)";
        e.validFromHz = f.front();
        e.validToHz = validTo;
        e.scaleRatio = first.value().points.front().cellOverWavelength * (validTo > 0.0 ? validTo / f.front() : 1.0);
        e.validity = "plane waves along the chain; frequencies up to the first point where the retrieval is not local, not well conditioned, "
                     "not passive, or differs by more than 5 % between " + std::to_string(cells) + " and " + std::to_string(2 * cells) + " cells";
        functional::EffectiveProperty density = effectiveProperty("acoustic", "density", "along the chain", x["effective.density"], "rho0 n z at the lowest frequency");
        functional::EffectiveProperty speed = effectiveProperty("acoustic", "soundSpeed", "along the chain", x["effective.soundSpeed"], "sqrt(K_eff / rho_eff) at the lowest frequency");
        for (size_t n = 0; n < f.size() && f[n] <= validTo; ++n) {
            const AcousticRetrievedPoint& q = first.value().points[n];
            if (q.density.real() > 0.0 && q.bulkModulus.real() > 0.0) {
                density.frequencyTable.emplace_back(f[n], q.density.real() * background.density);
                speed.frequencyTable.emplace_back(f[n], std::sqrt(q.bulkModulus.real() * background.bulkModulus() / (q.density.real() * background.density)));
            }
        }
        e.properties = {density, speed};
        e.limitations = {"retrieved parameters describe the slab's reflection and transmission; they are effective, not local constitutive, values",
                         "one-dimensional: plane waves along the chain", "negative retrieved values are reported with their intervals and are not stored in a material",
                         "near a band edge or a Fabry-Perot zero the retrieval is ill-conditioned (flagged)"};
        statement = {{"negativeRetrievedDensity", negativeDensity}, {"negativeRetrievedBulkModulus", negativeModulus},
                     {"note", "these are negative RETRIEVED effective parameters of the slab: not negative local constitutive properties of any "
                              "constituent, and not inferred from the slope of a dispersion curve; they occur where a resonance makes the "
                              "cell respond out of phase"},
                     {"uncertainty", {{"method", "difference between the retrievals from N and 2N cells"}, {"largestInsideValidity", worstInside}}}};
        out.details["retrieval"] = points;
        out.discretization = {{"model", "transfer matrices of N and 2N cells; impedance-and-index retrieval"}, {"cells", cells}, {"frequencies", f.size()}};
    }
    e.derivation = {{"structure", s.id}, {"analysis", kEffectivePropertiesAnalysis}, {"cell", cell.toJson()}, {"surroundingFluid", background.toJson()}};
    const bool usable = e.validToHz > e.validFromHz || (e.validFromHz == 0.0 && e.validToHz > 0.0);
    out.behaviour = "non-resonant";
    out.details["fidelity"] = std::string(toString(mi.id == kLongWaveEffectiveModel ? Fidelity::Modal : Fidelity::AnalyticalUnitCell));
    out.details["effectiveMaterial"] = usable ? e.toJson() : json(nullptr);
    out.details["validity"] = {{"method", e.method}, {"validFromHz", e.validFromHz}, {"validToHz", e.validToHz}, {"assumptions", e.validity},
                               {"geometry", "the unit cell of the structure, repeated"}, {"limitations", e.limitations},
                               {"uncertainty", statement.value("uncertainty", json{{"method", "convergence of the Bloch bands"}, {"dispersionAtLimit", x["effective.dispersionAtLimit"]}})}};
    out.details["negativeProperties"] = statement;
    out.details["materials"] = materials.value().toJson();
    out.details["representations"] = {{"constituents", materials.value().toJson()["materials"]}, {"unitCell", cell.toJson()},
                                      {"periodic", {{"periodicity", "infinite-approximation"}}}, {"effective", usable ? e.toJson() : json(nullptr)},
                                      {"equivalent", nullptr}};
    if (!usable)
        out.warnings.push_back("no frequency range was found in which the effective description is valid: no effective material is offered");
    return out;
}

}  // namespace

Result<AcousticRetrieval> retrieveAcousticSlab(const std::vector<double>& frequenciesHz, const std::vector<Complex>& reflection,
                                               const std::vector<Complex>& transmission, double thickness, double cellSize, double soundSpeed)
{
    using RR = Result<AcousticRetrieval>;
    if (!(soundSpeed > 0.0))
        return RR::failure("the retrieval needs the sound speed of the surrounding fluid");
    // The electromagnetic retrieval takes k0 = 2 pi f / c_light: the frequencies are scaled so that its k0 is the acoustic one.
    std::vector<double> scaled;
    for (double f : frequenciesHz)
        scaled.push_back(f * em::kSpeedOfLight / soundSpeed);
    auto retrieved = em::retrieveSlab(scaled, reflection, transmission, thickness, cellSize);
    if (!retrieved)
        return RR::failure(retrieved.message());
    AcousticRetrieval out;
    out.warnings = retrieved.value().warnings;
    for (size_t n = 0; n < frequenciesHz.size(); ++n) {
        const em::RetrievedPoint& q = retrieved.value().points[n];
        AcousticRetrievedPoint a;
        a.frequencyHz = frequenciesHz[n];
        a.index = q.index;
        a.impedance = q.impedance;
        a.density = q.index * q.impedance;      // mu-like
        a.bulkModulus = q.impedance / q.index;  // 1 / eps-like
        a.passive = q.passive;
        a.illConditioned = q.illConditioned;
        a.nonlocal = q.nonlocal;
        a.antiresonance = q.antiresonance;
        a.cellOverWavelength = q.cellOverWavelength;
        out.points.push_back(a);
    }
    return out;
}

Result<StructureFocusingRun> runStructureFocusing(const FunctionalStructure& structure, const Project& project, const Values& overrides,
                                                  JobContext* context)
{
    using RR = Result<StructureFocusingRun>;
    if (structure.analysis.kind != kStructureFocusingAnalysis)
        return RR::failure("the functional structure '" + structure.id + "' is not analysed by " + kStructureFocusingAnalysis);
    try {
        auto resolvedParameters = resolveParameters(structure, project);
        if (!resolvedParameters)
            return RR::failure(resolvedParameters.message());
        Values values = valuesOf(resolvedParameters.value());
        for (const auto& [id, value] : overrides) {
            const Parameter* q = structure.parameter(id);
            if (!q || q->kind != ParameterKind::Free)
                return RR::failure("'" + id + "' is not a free parameter of the functional structure '" + structure.id + "'");
            values[id] = value;
        }
        auto setup = focusingSetup(structure, project, values);
        if (!setup)
            return RR::failure(setup.message());
        auto result = fdtd::focusingResponse(setup.value().assembly, setup.value().materials, setup.value().options, context);
        if (!result)
            return RR::failure(result.message());
        StructureFocusingRun run;
        run.result = std::make_shared<const fdtd::FocusResult>(result.take());
        run.design = setup.value().design;
        run.target = setup.value().options.target;
        run.reference = setup.value().options.reference;
        run.values = values;
        if (auto resolved = setup.value().assembly.resolve())
            run.structureBounds = {resolved.value().boundsMin(), resolved.value().boundsMax()};
        return run;
    } catch (const std::exception& error) {
        return RR::failure(std::string("the focusing experiment's settings: ") + error.what());
    }
}

Result<metastructure::Assembly> engineeredStructureOf(const FunctionalStructure& structure, const Values& parameters)
{
    using AR = Result<metastructure::Assembly>;
    using namespace metastructure;
    const json& st = structure.analysis.settings;
    Assembly assembly;
    if (st.contains("structure")) {
        auto a = Assembly::fromJson(st["structure"]);
        if (!a)
            return AR::failure("structure: " + a.message());
        assembly = a.value();
    } else if (st.contains("cell")) {
        auto c = UnitCell::fromJson(st["cell"]);
        if (!c)
            return AR::failure("cell: " + c.message());
        assembly.cell = c.value();
        assembly.periodicity = Periodicity::InfiniteApproximation;
    } else {
        return AR::failure("the analysis settings need a 'structure' (an assembly) or a 'cell' (a unit cell)");
    }
    const json mapping = st.value("parameters", json::object());
    if (!mapping.is_object())
        return AR::failure("'parameters' maps structure parameter keys to numbers or parameter ids");
    for (auto it = mapping.begin(); it != mapping.end(); ++it) {
        double value = 0.0;
        if (it.value().is_number()) {
            value = it.value().get<double>();
        } else if (it.value().is_string()) {
            const auto p = parameters.find(it.value().get<std::string>());
            if (p == parameters.end())
                return AR::failure("'parameters': '" + it.key() + "' names the parameter '" + it.value().get<std::string>() + "', which does not exist");
            value = p->second;
        } else {
            return AR::failure("'parameters': '" + it.key() + "' must be a number or a parameter id");
        }
        if (Status s = assembly.setParameter(it.key(), value); !s.ok())
            return AR::failure("'parameters': " + s.message());
    }
    for (const CellIssue& issue : assembly.validate())
        if (issue.severity == "error")
            return AR::failure("the structure is not valid: " + issue.message);
    return assembly;
}

Result<acoustics::StructureMaterials> engineeredStructureMaterials(const FunctionalStructure& structure, const Project& project,
                                                                   const metastructure::ResolvedAssembly& resolved, const Values& parameters)
{
    double f = number(structure.analysis.settings, "materialFrequencyHz", parameters, 0.0);
    if (f == 0.0 && structure.frequencyLow > 0.0 && structure.frequencyHigh > 0.0)
        f = 0.5 * (structure.frequencyLow + structure.frequencyHigh);
    auto materials = acoustics::resolveStructureMaterials(project.materials, resolved, f);
    if (!materials)
        return materials;
    const json overrides = structure.analysis.settings.value("materialOverrides", json::object());
    if (!overrides.is_object())
        return Result<acoustics::StructureMaterials>::failure("'materialOverrides' maps material references to property values");
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        const auto found = materials.value().byId.find(it.key());
        if (found == materials.value().byId.end())
            return Result<acoustics::StructureMaterials>::failure("'materialOverrides': the structure does not use a material '" + it.key() + "'");
        acoustics::StructureMaterial& m = found->second;
        for (auto v = it.value().begin(); v != it.value().end(); ++v) {
            if (!v.value().is_number())
                return Result<acoustics::StructureMaterials>::failure("'materialOverrides': '" + v.key() + "' of '" + it.key() + "' must be a number");
            const double value = v.value().get<double>();
            if (v.key() == "density" && value > 0.0)
                m.density = value;
            else if (v.key() == "soundSpeed" && value > 0.0)
                m.soundSpeed = value;
            else if (v.key() == "attenuation" && value >= 0.0)
                m.attenuation = value;
            else
                return Result<acoustics::StructureMaterials>::failure("'materialOverrides': '" + v.key() + "' of '" + it.key() +
                                                                      "' is not a usable density, soundSpeed or attenuation");
            m.notes.push_back(v.key() + " overridden by the analysis settings (" + std::to_string(value) + "): not the library's value");
        }
        materials.value().notes.push_back("the properties of '" + it.key() + "' are overridden by the analysis settings: a what-if, not library data");
    }
    return materials;
}

Result<nlohmann::json> engineeredToleranceStudy(const FunctionalStructure& structure, const Project& project,
                                                const std::vector<StructureTolerance>& tolerances, int samples, std::uint64_t seed,
                                                const std::vector<std::string>& wanted, const std::string& modelId, JobContext* context)
{
    using JR = Result<json>;
    if (tolerances.empty())
        return JR::failure("a tolerance study needs at least one tolerance");
    if (samples < 2 || samples > 2000)
        return JR::failure("samples: 2 to 2000");
    const AnalysisRegistry& registry = AnalysisRegistry::instance();
    auto nominal = evaluateStructure(structure, project, registry, modelId, context);
    if (!nominal)
        return JR::failure("the nominal design does not evaluate: " + nominal.message());
    // The nominal value of each tolerated input, and how to set it.
    struct Input {
        StructureTolerance tolerance;
        double nominal = 0.0, width = 0.0;
        std::function<void(FunctionalStructure&, double)> set;
    };
    std::vector<Input> inputs;
    Values parameterValues;
    for (const Parameter& q : structure.parameters)
        if (q.kind == ParameterKind::Free)
            parameterValues[q.id] = q.value;
    for (const StructureTolerance& t : tolerances) {
        Input in;
        in.tolerance = t;
        if (t.source.empty())
            return JR::failure("the tolerance on '" + t.target + "' names no source (a data sheet, a process tolerance, a measurement)");
        if (!(t.halfWidth > 0.0) || (t.distribution != "uniform" && t.distribution != "normal"))
            return JR::failure("the tolerance on '" + t.target + "' needs a positive width and a uniform or normal distribution");
        const size_t colon = t.target.find(':');
        const std::string kind = t.target.substr(0, colon), name = colon == std::string::npos ? std::string() : t.target.substr(colon + 1);
        if (kind == "parameter") {
            const Parameter* q = structure.parameter(name);
            if (!q || q->kind != ParameterKind::Free)
                return JR::failure("tolerance: the structure has no free parameter '" + name + "'");
            in.nominal = q->value;
            in.set = [name](FunctionalStructure& s, double v) { s.parameter(name)->value = v; };
        } else if (kind == "structure") {
            auto assembly = engineeredStructureOf(structure, parameterValues);
            if (!assembly)
                return JR::failure(assembly.message());
            auto value = assembly.value().parameter(name);
            if (!value)
                return JR::failure("tolerance: " + value.message());
            in.nominal = value.value();
            in.set = [name](FunctionalStructure& s, double v) { s.analysis.settings["parameters"][name] = v; };
        } else if (kind == "material") {
            const size_t slash = name.rfind('/');
            if (slash == std::string::npos)
                return JR::failure("tolerance: a material target is material:<reference>/<property>");
            const std::string reference = name.substr(0, slash), property = name.substr(slash + 1);
            auto assembly = engineeredStructureOf(structure, parameterValues);
            if (!assembly)
                return JR::failure(assembly.message());
            auto resolved = assembly.value().resolve();
            if (!resolved)
                return JR::failure(resolved.message());
            auto materials = engineeredStructureMaterials(structure, project, resolved.value(), parameterValues);
            if (!materials)
                return JR::failure(materials.message());
            const acoustics::StructureMaterial* m = materials.value().find(reference);
            if (!m)
                return JR::failure("tolerance: the structure does not use a material '" + reference + "'");
            if (property == "density")
                in.nominal = m->density;
            else if (property == "soundSpeed")
                in.nominal = m->soundSpeed;
            else if (property == "attenuation")
                in.nominal = m->attenuation;
            else
                return JR::failure("tolerance: a material property is density, soundSpeed or attenuation");
            in.set = [reference, property](FunctionalStructure& s, double v) { s.analysis.settings["materialOverrides"][reference][property] = v; };
        } else if (kind == "setting") {
            const auto it = structure.analysis.settings.find(name);
            if (it == structure.analysis.settings.end() || !it->is_number())
                return JR::failure("tolerance: the analysis has no numeric setting '" + name + "'");
            in.nominal = it->get<double>();
            in.set = [name](FunctionalStructure& s, double v) { s.analysis.settings[name] = v; };
        } else {
            return JR::failure("tolerance: the target '" + t.target + "' is not parameter:, structure:, material: or setting:");
        }
        in.width = t.relative ? t.halfWidth * std::abs(in.nominal) : t.halfWidth;
        inputs.push_back(std::move(in));
    }
    std::vector<std::string> keys = wanted;
    if (keys.empty())
        for (const auto& [key, value] : nominal.value().metrics)
            keys.push_back(key);
    for (const std::string& key : keys)
        if (!nominal.value().metrics.count(key))
            return JR::failure("the analysis has no metric '" + key + "'");
    const auto evaluate = [&](const std::vector<double>& values) {
        FunctionalStructure copy = structure;
        if (!copy.analysis.settings.contains("parameters"))
            copy.analysis.settings["parameters"] = json::object();
        for (size_t n = 0; n < inputs.size(); ++n)
            inputs[n].set(copy, values[n]);
        return evaluateStructure(copy, project, registry, modelId, context);
    };
    std::vector<double> centre;
    for (const Input& in : inputs)
        centre.push_back(in.nominal);
    // One tolerance at a time: the two ends of its band.
    json sensitivities = json::array();
    for (size_t n = 0; n < inputs.size(); ++n) {
        std::vector<double> low = centre, high = centre;
        low[n] -= inputs[n].width;
        high[n] += inputs[n].width;
        auto a = evaluate(low), b = evaluate(high);
        json entry{{"target", inputs[n].tolerance.target}, {"nominal", inputs[n].nominal}, {"width", inputs[n].width},
                   {"distribution", inputs[n].tolerance.distribution}, {"source", inputs[n].tolerance.source},
                   {"valid", static_cast<bool>(a) && static_cast<bool>(b)}};
        json changes = json::object();
        if (a && b)
            for (const std::string& key : keys) {
                const double base = nominal.value().metrics.at(key);
                const double lo = a.value().metrics.at(key), hi = b.value().metrics.at(key);
                changes[key] = {{"atLow", lo}, {"atHigh", hi}, {"change", 0.5 * (hi - lo)},
                                {"relativeChange", base != 0.0 ? 0.5 * (hi - lo) / std::abs(base) : 0.0}};
            }
        else
            entry["message"] = !a ? a.message() : b.message();
        entry["metrics"] = changes;
        sensitivities.push_back(entry);
    }
    // All tolerances together: Latin-hypercube samples.
    optimization::Random random(seed);
    const std::vector<std::vector<double>> unit = optimization::latinHypercube(samples, static_cast<int>(inputs.size()), random);
    std::map<std::string, std::vector<double>> values;
    int invalid = 0;
    std::string firstFailure;
    for (const std::vector<double>& u : unit) {
        std::vector<double> x = centre;
        for (size_t n = 0; n < inputs.size(); ++n) {
            double offset = 2.0 * u[n] - 1.0;  // uniform in [-1, 1)
            if (inputs[n].tolerance.distribution == "normal") {
                // The inverse normal distribution of the stratified uniform sample, clipped at 3 sigma.
                const double pr = std::clamp(u[n], 1e-9, 1.0 - 1e-9);
                const double t = std::sqrt(-2.0 * std::log(pr < 0.5 ? pr : 1.0 - pr));
                const double z = t - (2.515517 + 0.802853 * t + 0.010328 * t * t) / (1.0 + 1.432788 * t + 0.189269 * t * t + 0.001308 * t * t * t);
                offset = std::clamp(pr < 0.5 ? -z : z, -3.0, 3.0);
            }
            x[n] += offset * inputs[n].width;
        }
        auto result = evaluate(x);
        if (!result) {
            ++invalid;
            if (firstFailure.empty())
                firstFailure = result.message();
            continue;
        }
        for (const std::string& key : keys)
            values[key].push_back(result.value().metrics.at(key));
    }
    json ranges = json::object();
    for (const std::string& key : keys) {
        const std::vector<double>& v = values[key];
        json r{{"nominal", nominal.value().metrics.at(key)}, {"samples", v.size()}};
        if (!v.empty()) {
            double mean = 0.0, variance = 0.0;
            for (double y : v)
                mean += y;
            mean /= static_cast<double>(v.size());
            for (double y : v)
                variance += (y - mean) * (y - mean);
            r["minimum"] = *std::min_element(v.begin(), v.end());
            r["maximum"] = *std::max_element(v.begin(), v.end());
            r["mean"] = mean;
            r["standardDeviation"] = v.size() > 1 ? std::sqrt(variance / static_cast<double>(v.size() - 1)) : 0.0;
        }
        ranges[key] = r;
    }
    json notes = json::array({"each tolerance alone at the two ends of its band (local sensitivity), then all together in Latin-hypercube samples",
                              "tolerances are treated as independent", "a normal distribution is clipped at three standard deviations"});
    if (invalid > 0)
        notes.push_back(std::to_string(invalid) + " of " + std::to_string(samples) + " samples gave no valid design (first: " + firstFailure +
                        "): the ranges are those of the valid samples only");
    return json{{"structure", structure.id}, {"analysis", structure.analysis.kind}, {"model", nominal.value().modelId}, {"samples", samples},
                {"seed", seed}, {"invalidSamples", invalid}, {"tolerances", sensitivities}, {"ranges", ranges}, {"notes", notes}};
}

void registerEngineeredStructureAnalyses(AnalysisRegistry& registry)
{
    {
        AnalysisKind k;
        k.id = kPeriodicBandsAnalysis;
        k.title = "Band structure of a periodic acoustic structure";
        k.description = "Bloch-Floquet dispersion of a unit cell repeated without end: bands along a path through reciprocal space, band gaps "
                        "(complete on the path or directional) with their edges and widths, long-wave speed, the inspection of one mode, and "
                        "the states a point or line defect of the crystal holds inside its complete gap";
        k.domains = {"acoustic"};
        k.category = Category::Propagation;
        k.mechanism = "waves scattered by the cells of a periodic structure add up in phase when half a wavelength fits the period (Bragg "
                      "scattering): around those frequencies no wave propagates along that direction, and where the stopped intervals of all "
                      "directions overlap there is a complete band gap";
        k.models = {ModelInfo{kPlaneWaveBlochModel, "Plane-wave expansion of the heterogeneous acoustic equation", "1", "modal",
                              {"fluids without loss or flow; properties independent of frequency",
                               "solids as fluids with their density and longitudinal speed: no shear waves",
                               "plane-wave (Galerkin) truncation: frequencies are upper bounds in two and three dimensions"},
                              "any lattice in one or two dimensions; rigid bodies, lumped resonators and non-continuous interfaces are refused", 1.0},
                    ModelInfo{kLayeredBlochModel, "Layered cell: closed-form dispersion relation", "1", "analytical",
                              {"plane waves along the layers' normal", "ideal fluid layers without loss"},
                              "one-dimensional cells made of layers", 0.05}};
        k.metrics = {{"cell.fillFraction", "Fill fraction of the regions", "", "1 - share of the background in the cell"},
                     {"cell.latticeConstant", "Lattice constant", "m", "length of the first translation"},
                     {"bands.count", "Bands computed", "", ""},
                     {"bands.convergence", "Convergence of the bands", "", "largest relative change against a coarser truncation, at the path's nodes"},
                     {"bands.firstBandMaximum", "Top of the first band", "Hz", "largest frequency of band 1 on the path"},
                     {"gap.count", "Gaps on the whole path", "", ""},
                     {"gap.lower", "Gap lower edge", "Hz", "highest frequency of the band below the widest gap of the whole path; 0 when none"},
                     {"gap.upper", "Gap upper edge", "Hz", "lowest frequency of the band above it"},
                     {"gap.width", "Gap width", "Hz", "upper - lower"},
                     {"gap.centre", "Gap centre", "Hz", "(upper + lower) / 2"},
                     {"gap.relativeWidth", "Relative gap width", "", "width / centre"},
                     {"gap.directional.lower", "Directional gap lower edge", "Hz", "widest gap along the first segment of the path; 0 when none"},
                     {"gap.directional.upper", "Directional gap upper edge", "Hz", ""},
                     {"gap.directional.relativeWidth", "Relative directional gap width", "", "width / centre along the first segment"},
                     {"gap.directional.centre", "Directional gap centre", "Hz", "(upper + lower) / 2 along the first segment; 0 when none"},
                     {"longWave.speed", "Long-wave speed", "m/s", "w / |k| of band 1 at a small wavenumber along the first translation"},
                     {"mode.frequency", "Inspected mode", "Hz", "frequency of the mode chosen by settings.mode"},
                     {"mode.participation", "Participation ratio of the mode", "", "(mean |p|^2)^2 / mean |p|^4 over the cell"},
                     {"mode.groupVelocity", "Group velocity of the mode", "m/s", "d w / d k along the wavevector"},
                     {"defect.count", "Defect states in the gap", "", "states of the point-defect supercell inside the host's complete gap (settings.defect)"},
                     {"defect.frequency", "Defect state", "Hz", "the first defect state, at the supercell's centre wavevector"},
                     {"defect.cellShare", "Share of the defect's cell", "", "share of |p|^2 in the emptied cell (its share of the area is 1 / n^2)"},
                     {"defect.edgeRatio", "Decay into the crystal", "", "mean |p|^2 in the supercell's outer ring over its mean in the defect's cell"},
                     {"defect.spread", "Coupling of neighbouring defects", "Hz", "spread of the state over the supercell's G, X and M"},
                     {"defect.gapLower", "Gap used, lower edge", "Hz", "the host's complete gap, narrowed by the crystal's own supercell"},
                     {"defect.gapUpper", "Gap used, upper edge", "Hz", ""},
                     {"defect.convergence", "Convergence of the defect states", "", "relative change against a coarser truncation; -1 when not computed"},
                     {"guide.count", "Guided bands in the gap", "", "bands of the line-defect supercell inside the host's complete gap (settings.defect)"},
                     {"guide.lowest", "Guided band from", "Hz", "lowest frequency of the first guided band inside the gap"},
                     {"guide.highest", "Guided band to", "Hz", "highest frequency of the first guided band inside the gap"},
                     {"guide.channelShare", "Share of the channel", "", "share of |p|^2 in the emptied rows, at the wavevector nearest the gap's middle"},
                     {"guide.channelArea", "Area of the channel", "", "the emptied rows' share of the supercell's area"},
                     {"guide.claddingDecay", "Decay into the cladding", "", "mean |p|^2 in the farthest row over its mean in the channel"},
                     {"guide.parity", "Parity of the guided mode", "", "+1 even, -1 odd about the channel's centre"},
                     {"guide.gapLower", "Gap used, lower edge", "Hz", "the host's complete gap, narrowed to where the crystal's supercell has no state"},
                     {"guide.gapUpper", "Gap used, upper edge", "Hz", ""},
                     {"guide.convergence", "Convergence of the guided bands", "", "relative change against a coarser truncation; -1 when not computed"}};
        k.evaluate = evaluatePeriodicBands;
        registry.add(std::move(k));
    }
    {
        AnalysisKind k;
        k.id = kStructureTransmissionAnalysis;
        k.title = "Transmission through a finite acoustic structure";
        k.description = "A plane wave through a finite structure: reflected and transmitted power fractions and their remainder as spectra, "
                        "and where the energy of the pulse went (reflected, transmitted, absorbed, taken by resonators, stored), with the "
                        "residual of the solver's energy audit";
        k.domains = {"acoustic"};
        k.category = Category::Propagation;
        k.mechanism = "a finite structure reflects, transmits, absorbs and stores the energy of a wave; a periodic one reflects strongly "
                      "where its cell has no propagating Bloch wave, and the more so the more cells it has";
        k.models = {ModelInfo{kFullWaveTransmissionModel, "Full-wave plane-wave experiment with an energy audit", "1", "full-wave",
                              {"two-dimensional; normal incidence; rigid duct walls at the structure's edges",
                               "solids as fluids with their density and longitudinal speed: no shear waves"},
                              "lattices whose translations lie along the axes; the cells per wavelength asked for are never lowered", 20.0},
                    ModelInfo{kLayeredTransmissionModel, "Layered stack: transfer matrices", "1", "analytical",
                              {"plane waves along the layers' normal", "fluid layers with their attenuation"},
                              "one-dimensional structures made of layers, without lumped resonators", 0.01}};
        k.metrics = {{"transmission.mean", "Mean transmitted power fraction", "", "mean of T over the frequencies asked for"},
                     {"transmission.minimum", "Smallest transmitted power fraction", "", ""},
                     {"transmission.minimumFrequency", "Frequency of the smallest transmission", "Hz", ""},
                     {"transmission.maximum", "Largest transmitted power fraction", "", ""},
                     {"transmission.meanLoss", "Mean transmission loss", "dB", "-10 log10 of the mean transmitted power fraction"},
                     {"reflection.mean", "Mean reflected power fraction", "", ""},
                     {"remainder.mean", "Mean remainder", "", "mean of 1 - R - T: absorption, stored energy and other orders"},
                     {"structure.cells", "Cells of the structure", "", ""},
                     {"experiment.residualEnergy", "Energy left in the grid", "", "energy at the end of the run over its largest value"},
                     {"experiment.crossModeCutoff", "Cut-off of the first cross mode", "Hz", "c / (2 H) of the duct"},
                     {"energy.incident", "Incident energy of the pulse", "J/m", "from the solver's audit of the empty duct"},
                     {"energy.reflectedFraction", "Reflected energy", "", "fraction of the incident energy"},
                     {"energy.transmittedFraction", "Transmitted energy", "", "fraction of the incident energy, every order"},
                     {"energy.absorbedFraction", "Absorbed energy", "", "fraction of the incident energy lost to the fluids' attenuation"},
                     {"energy.resonatorFraction", "Energy taken by resonators", "", "stored and dissipated, fraction of the incident energy"},
                     {"energy.storedFraction", "Energy still in the structure", "", "field energy between the planes at the end"},
                     {"energy.residualFraction", "Residual of the energy audit", "", "what the audit leaves unexplained, fraction of the incident energy"},
                     {"energy.balanceVerified", "Energy balance verified", "", "1 when the accounting framework's balance of the ledger is verified"},
                     {"convergence.converged", "Spectra converged", "", "1 when every R and T changed by at most the tolerance between the two finest "
                                                                         "levels of the convergence study (settings.convergence)"},
                     {"convergence.largestChange", "Largest change under refinement", "", "largest absolute change of R or T between the two finest levels"},
                     {"convergence.observedOrder", "Observed order of convergence", "", "log2 of the ratio of the last two changes of that R or T; 0 when undetermined"}};
        k.evaluate = evaluateStructureTransmission;
        registry.add(std::move(k));
    }
    {
        AnalysisKind k;
        k.id = kStructureFocusingAnalysis;
        k.title = "Focusing by an engineered acoustic structure";
        k.description = "The steady field of a source through a structure at the operating frequency, with and without the structure: where "
                        "the energy density peaks, how large the focus is, how much more energy the target region holds, each measure "
                        "with its definition";
        k.domains = {"acoustic"};
        k.category = Category::Focusing;
        k.mechanism = "a structure whose effective index falls from its axis to its edges delays the wave more on the axis: the wavefronts "
                      "curve and converge behind it; how well depends on the aperture in wavelengths, so the field is computed";
        k.models = {ModelInfo{kFullWaveFocusingModel, "Full-wave focusing experiment with a reference run", "1", "full-wave",
                              {"two-dimensional; open on all sides", "solids as fluids or rigid where treated so: no shear waves",
                               "design relations (settings.lens) give the starting geometry only; every measure comes from the computed field"},
                              "the cells per wavelength asked for are never lowered; the field must be steady (reported)", 30.0}};
        k.metrics = {{"focus.gain", "Gain over the run without the structure", "", "target mean with the structure / target mean without it"},
                     {"focus.peakGain", "Peak gain", "", "peak in the target with the structure / the same without it"},
                     {"focus.concentrationRatio", "Concentration ratio", "", "target mean / reference mean"},
                     {"focus.peakRatio", "Peak ratio", "", "peak / reference mean"},
                     {"focus.peak", "Peak energy density", "J/m^3", "largest time-averaged energy density in the target"},
                     {"focus.targetMean", "Mean energy density in the target", "J/m^3", "target integral / target area"},
                     {"focus.targetIntegral", "Energy in the target", "J/m", "integral of the energy density over the target (per metre of depth)"},
                     {"focus.referenceMean", "Mean energy density in the reference region", "J/m^3", ""},
                     {"focus.positionX", "Focal position, x", "m", "the refined position of the peak"},
                     {"focus.positionY", "Focal position, y", "m", ""},
                     {"focus.offset", "Offset of the focus from the target's centre", "m", ""},
                     {"focus.spotWidthX", "Spot width along x", "m", "full width at half maximum through the peak"},
                     {"focus.spotWidthY", "Spot width along y", "m", "full width at half maximum through the peak"},
                     {"focus.steadiness", "Steadiness of the field", "", "spread of the grid's energy over the last tenth of the run"},
                     {"reference.concentrationRatio", "Concentration ratio without the structure", "", ""},
                     {"focus.participation", "Participation ratio of the energy density", "",
                      "(sum w)^2 / (N sum w^2) over the computed region: 1 uniform, small when concentrated"},
                     {"focus.localizationRadius", "Radius of the half-peak region", "m",
                      "sqrt(area / pi) of the cells connected to the peak where w is at least half of it"},
                     {"focus.localizationShare", "Share of the energy in the half-peak region", "", "sum of w there / sum of w over the region"},
                     {"structure.cells", "Cells of the structure", "", ""},
                     {"structure.rigidCells", "Rigid grid cells", "", ""},
                     {"sweep.bestFrequency", "Best frequency of the sweep", "Hz", "0 when no sweep was asked for"},
                     {"sweep.relativeBandwidth", "Relative bandwidth of the gain", "", "range above half the largest gain / best frequency"}};
        k.evaluate = evaluateStructureFocusing;
        registry.add(std::move(k));
    }
    {
        AnalysisKind k;
        k.id = kEffectivePropertiesAnalysis;
        k.title = "Effective properties of an acoustic structure";
        k.description = "Effective density, bulk modulus, impedance and sound speed of a periodic structure, where a homogenized description "
                        "is valid: from the long-wave limit of its Bloch waves, or retrieved from the reflection and transmission of a slab "
                        "as functions of frequency, with the method, the validity range, the limitations and the uncertainty";
        k.domains = {"acoustic"};
        k.category = Category::EffectiveMedium;
        k.mechanism = "waves much longer than the cells cannot resolve them: the structure answers like a fluid whose compressibility is the "
                      "mean of its parts and whose density follows from how the fluid must flow around the inclusions; near a resonance of "
                      "the cell the answer turns frequency dependent and can be out of phase, which a retrieval shows as negative values";
        k.models = {ModelInfo{kLongWaveEffectiveModel, "Long-wave limit of the Bloch waves", "1", "modal",
                              {"scale separation: the wavelength much longer than the cell", "fluids without loss; no resonance of the cell in the range",
                               "density from the speed of the lowest band, direction by direction; bulk modulus from the mean compressibility"},
                              "a / lambda_eff up to maxScaleRatio (0.1 by default); one- and two-dimensional cells", 0.5},
                    ModelInfo{kRetrievalEffectiveModel, "Retrieval from the reflection and transmission of a slab", "1", "analytical",
                              {"plane waves along a chain of layers, with lumped resonators as shunts on a duct of stated cross-section",
                               "impedance-and-index retrieval with the branch fixed by phase continuity from the lowest frequency"},
                              "one-dimensional cells; the lowest frequency must satisfy |Re n| k0 d < pi", 0.05}};
        k.metrics = {{"effective.density", "Effective density", "kg/m^3", "along the first translation (long-wave), or at the lowest frequency (retrieval)"},
                     {"effective.densityAcross", "Effective density along the second translation", "kg/m^3", ""},
                     {"effective.bulkModulus", "Effective bulk modulus", "Pa", ""},
                     {"effective.soundSpeed", "Effective sound speed", "m/s", "sqrt(K_eff / rho_eff)"},
                     {"effective.impedance", "Effective impedance", "Pa s/m", "sqrt(rho_eff K_eff)"},
                     {"effective.index", "Effective index", "", "sound speed of the surrounding fluid / effective sound speed"},
                     {"effective.anisotropy", "Density anisotropy", "", "density along the second translation / along the first"},
                     {"effective.validTo", "Valid up to", "Hz", "top of the range in which the effective description holds"},
                     {"effective.dispersionAtLimit", "Deviation at the limit", "", "relative change of the phase speed at the top of the range (long-wave), or the largest difference between the retrievals from N and 2N cells inside it"},
                     {"effective.meanDensity", "Density of long waves along layers", "kg/m^3", "1 / mean(1 / rho): the Reuss bound, for comparison"},
                     {"retrieval.negativeDensityIntervals", "Intervals of negative retrieved density", "", ""},
                     {"retrieval.negativeBulkModulusIntervals", "Intervals of negative retrieved bulk modulus", "", ""}};
        k.evaluate = evaluateEffectiveProperties;
        registry.add(std::move(k));
    }
}

}  // namespace resonant::coupling
