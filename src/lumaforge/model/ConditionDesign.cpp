#include "ConditionDesign.h"

#include "HologramPictures.h"
#include "compute/ThreadPool.h"
#include "fabrication/MicroRelief.h"
#include "fabrication/ProcessFeasibility.h"
#include "optics/GratingOptics.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
using resonant::Status;
namespace optics = resonant::optics;
namespace fab = resonant::fabrication;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kDegree = kPi / 180.0;

std::string format(const char* pattern, double a = 0.0, double b = 0.0, double c = 0.0, double d = 0.0)
{
    char text[600];
    std::snprintf(text, sizeof text, pattern, a, b, c, d);
    return text;
}

optics::GratingMode modeOf(const DiffractiveDesign& d)
{
    return d.mode == "reflection" ? optics::GratingMode::Reflection : optics::GratingMode::Transmission;
}

// The second condition's design: its picture, and its wavelength or plane.
DiffractiveDesign secondDesign(const DiffractiveDesign& d)
{
    DiffractiveDesign b = d;
    b.hologram.picture = d.twoImages.picture;
    if (d.twoImages.condition == "wavelength")
        b.wavelength = d.twoImages.wavelength;
    if (d.twoImages.condition == "distance")
        b.hologram.distance = d.twoImages.distance;
    return b;
}

// Condition k's tilt in the surrounding medium [rad]: ∓angle/2 in air, refracted into the medium.
double tiltOf(const DiffractiveDesign& d, int k)
{
    if (d.twoImages.condition != "angle")
        return 0.0;
    const double air = (k == 0 ? -0.5 : 0.5) * d.twoImages.angle;
    return std::asin(std::sin(air) / d.environmentIndex);
}

DemoView plot(const std::string& id, const std::string& title, const std::string& method, double x0, double dx,
              const std::vector<double>& values, const std::string& xLabel, const std::string& yLabel)
{
    DemoView v;
    v.id = id;
    v.title = title;
    v.kind = "plot";
    v.method = method;
    v.quantity = "error";
    v.unit = "log10";
    v.nx = values.size();
    v.ny = 1;
    v.x0 = x0;
    v.dx = dx;
    v.xLabel = xLabel;
    v.yLabel = yLabel;
    v.values = values;
    finishView(v);
    return v;
}

// The relief's heights per cell from the design phase (never wrapped: a deep relief keeps its depth).
std::vector<double> cellHeights(const DiffractiveDesign& d, const std::vector<double>& phase)
{
    const double n = diffractiveMaterialIndex(d, d.wavelength);
    const double perMetre = optics::reliefPhase(1e-6, d.wavelength, modeOf(d), n, d.environmentIndex, 0.0) / 1e-6;
    std::vector<double> h(phase.size());
    for (std::size_t k = 0; k < h.size(); ++k)
        h[k] = phase[k] / perMetre;
    return h;
}

// The relief made of cells × cells flat cells of u × u samples.
fab::MicroRelief cellRelief(const DiffractiveDesign& d, const std::vector<double>& heights, std::size_t cells, std::size_t u)
{
    fab::MicroRelief r;
    r.name = "two-images-relief";
    r.nx = r.ny = cells * u;
    r.dx = r.dy = d.aperture / static_cast<double>(r.nx);
    r.height.resize(r.nx * r.ny);
    for (std::size_t j = 0; j < r.ny; ++j)
        for (std::size_t i = 0; i < r.nx; ++i)
            r.height[j * r.nx + i] = heights[(j / u) * cells + i / u];
    if (d.levels >= 2) {
        std::set<long long> distinct;
        for (double h : heights) {
            distinct.insert(std::llround(h * 1e11));
            if (distinct.size() > 64)
                break;
        }
        if (distinct.size() <= 64)
            for (long long q : distinct)
                r.levels.push_back(static_cast<double>(q) * 1e-11);
    }
    return r;
}

// A relief (on cells × u samples a side) under condition k, propagated by the engine to the
// condition's plane and measured against its picture.
Result<optics::WaveDesignValidation> reliefUnder(const DiffractiveDesign& d, const optics::WaveCondition& c, int k,
                                                 const fab::MicroRelief& relief, resonant::compute::ThreadPool* pool)
{
    const double lambda = c.problem.input.wavelength;
    optics::WaveGrid g;
    g.nx = relief.nx;
    g.ny = relief.ny;
    g.dx = relief.dx;
    g.dy = relief.dy;
    g.wavelength = lambda;
    g.index = d.environmentIndex;
    auto light = optics::planeWave(g, 1.0, std::sin(c.incidence), 0.0);
    if (!light)
        return Result<optics::WaveDesignValidation>::failure(light.message());
    optics::WaveField field = light.take();
    const double n = diffractiveMaterialIndex(d, lambda);
    for (std::size_t q = 0; q < field.u.size(); ++q)
        field.u[q] *= std::polar(1.0, optics::reliefPhase(relief.height[q], lambda, modeOf(d), n, d.environmentIndex, 0.0));
    (void)k;
    return optics::validateTransmitted(c.problem, field, 3, pool, true);
}

json metricsJson(const optics::WaveDesignMetrics& m)
{
    return {{"efficiency", m.efficiency}, {"windowShare", m.windowShare}, {"rmsError", m.rmsError}, {"correlation", m.correlation},
            {"uniformity", m.uniformity}, {"speckleContrast", m.speckleContrast}, {"outsideShare", m.outsideShare}};
}

}  // namespace

bool isTwoImagesGoal(const std::string& goal) { return goal == "two-images"; }

DiffractiveDesign defaultTwoImagesDesign()
{
    DiffractiveDesign d;
    d.goal = "two-images";
    d.wavelength = 633e-9;
    d.aperture = 1e-3;
    d.focalLength = 0.2;
    d.material = "fused-silica";
    d.levels = 8;
    d.samples = 64;
    d.algorithm = "auto";
    d.hologram.picture = {{"kind", "builtin"}, {"name", "heart"}};
    d.hologram.width = d.hologram.height = 0.3;
    d.hologram.plane = "lens";
    d.twoImages = DiffractiveTwoImages{};
    return d;
}

std::vector<std::string> twoImagesConditionNames(const DiffractiveDesign& d)
{
    const DiffractiveTwoImages& t = d.twoImages;
    if (t.condition == "angle")
        return {format("lit at %+.2f°", -0.5 * t.angle / kDegree), format("lit at %+.2f°", 0.5 * t.angle / kDegree)};
    if (t.condition == "wavelength")
        return {format("at %.0f nm", d.wavelength * 1e9), format("at %.0f nm", t.wavelength * 1e9)};
    return {format("at %.3g m", d.hologram.distance), format("at %.3g m", t.distance)};
}

AngleRange twoImagesAngleRange(const DiffractiveDesign& d)
{
    AngleRange r;
    if (d.samples < 2 || !(d.aperture > 0.0) || !(d.wavelength > 0.0))
        return r;
    const double dx = d.aperture / d.samples;
    const DiffractiveHologram& h = d.hologram;
    const double reach = std::abs(h.centreX) + 0.5 * h.width;
    // Each condition's picture moves by dx sin(θ/2)/λ of the window (θ/2 in air; the medium's index
    // cancels): apart when the two shifts exceed the picture's width, inside the cells' band while
    // the moved picture stays within the window.
    const double low = 0.5 * h.width * d.wavelength / dx, high = (0.5 - reach) * d.wavelength / dx;
    if (!(low < 1.0) || !(high > 0.0))
        return r;
    r.minimum = 2.0 * std::asin(low);
    r.maximum = 2.0 * std::asin(std::min(1.0, high));
    r.possible = r.minimum <= r.maximum;
    return r;
}

Status validateTwoImages(const DiffractiveDesign& d)
{
    const DiffractiveHologram& h = d.hologram;
    const DiffractiveTwoImages& t = d.twoImages;
    if (d.samples < 32 || d.samples > 256 || d.samples % 2)
        return Status::failure("the element's cells number 32 to 256 a side, an even number");
    if (d.beam != "plane")
        return Status::failure("two pictures are designed for a plane wave in this version");
    if (std::abs(d.incidence) > 1e-12)
        return Status::failure("the two conditions' angles are set by the angle between them, not by the light's angle of incidence");
    if (h.encoding != "phase")
        return Status::failure("one surface showing two pictures is a phase relief (its encoding is phase)");
    if (h.initial != "quadratic" && h.initial != "random")
        return Status::failure("the starting phase is quadratic or random");
    if (h.seed < 1)
        return Status::failure("the random seed is a whole number from 1");
    for (const json* picture : {&h.picture, &t.picture})
        if (!picture->is_object() || !picture->contains("kind"))
            return Status::failure("each condition needs a picture (its kind and what it needs)");
    if (!(h.width > 0.0 && h.width <= 1.0 && h.height > 0.0 && h.height <= 1.0))
        return Status::failure("the pictures' width and height are shares of the window, above 0 and at most 1");
    if (std::abs(h.centreX) + 0.5 * h.width > 0.5 + 1e-9 || std::abs(h.centreY) + 0.5 * h.height > 0.5 + 1e-9)
        return Status::failure("the pictures must lie inside the reconstruction window");
    if (h.plane != "lens" && h.plane != "fresnel")
        return Status::failure("the pictures are formed in a lens's focal plane (lens) or at a distance (fresnel)");
    if (h.plane == "lens" && !(d.focalLength >= 1e-3 && d.focalLength <= 10.0))
        return Status::failure("the lens's focal length must be between 1 mm and 10 m");
    if (!(t.depth == 0.0 || (t.depth >= 0.5 && t.depth <= 16.0)))
        return Status::failure("the relief's depth is 0 (automatic) or 0.5 to 16 waves");
    if (t.condition == "angle") {
        const AngleRange range = twoImagesAngleRange(d);
        if (!range.possible)
            return Status::failure(format("a picture %.0f %% of the window wide cannot appear twice side by side within the angles "
                                          "%.3g µm cells address: make it narrower than a third of the window, or the cells smaller",
                                          100.0 * h.width, d.aperture / d.samples * 1e6));
        if (!(std::abs(t.angle) >= range.minimum - 1e-12))
            return Status::failure(format("at %.2f° between the two lights the pictures overlap in the element's far field (each "
                                          "condition would show part of the other): choose %.2f° to %.2f°",
                                          std::abs(t.angle) / kDegree, range.minimum / kDegree, range.maximum / kDegree));
        if (!(std::abs(t.angle) <= range.maximum + 1e-12))
            return Status::failure(format("at %.2f° between the two lights a picture would need light beyond the angles the %.3g µm "
                                          "cells address: choose %.2f° to %.2f°",
                                          std::abs(t.angle) / kDegree, d.aperture / d.samples * 1e6, range.minimum / kDegree,
                                          range.maximum / kDegree));
        if (h.plane != "lens")
            return Status::failure("two angles are designed in a lens's focal plane in this version (the picture turns with the light)");
    } else if (t.condition == "wavelength") {
        if (!(t.wavelength >= 200e-9 && t.wavelength <= 20e-6))
            return Status::failure("the second wavelength must be between 200 nm and 20 µm");
        if (std::abs(t.wavelength / d.wavelength - 1.0) < 0.02)
            return Status::failure("the two wavelengths must differ by at least 2 %: closer, one relief cannot tell them apart");
    } else if (t.condition == "distance") {
        if (h.plane != "fresnel")
            return Status::failure("two distances are two Fresnel planes: form the pictures at a distance (fresnel), without a lens");
        if (!(h.distance > 0.0 && h.distance <= 100.0) || !(t.distance > 0.0 && t.distance <= 100.0))
            return Status::failure("the distances must be above 0 and at most 100 m");
        if (std::abs(t.distance / h.distance - 1.0) < 0.05)
            return Status::failure("the two planes must be at least 5 % apart");
        const double nearest = std::max(hologramNearestDistance(d), hologramNearestDistance(secondDesign(d)));
        if (!std::isfinite(nearest))
            return Status::failure("the pictures must stay clear of the window's edge");
        if (std::min(h.distance, t.distance) < nearest)
            return Status::failure(format("%.0f cells of %.3g µm form these pictures no nearer than %.3g m: choose longer distances",
                                          static_cast<double>(d.samples), d.aperture / d.samples * 1e6, nearest));
    } else {
        return Status::failure("the two conditions differ by the light's angle, its wavelength or the distance (angle, wavelength, "
                               "distance)");
    }
    return Status::success();
}

Result<optics::WaveConditionsProblem> twoImagesProblem(const DiffractiveDesign& d, std::size_t cells)
{
    using R = Result<optics::WaveConditionsProblem>;
    const DiffractiveDesign b = secondDesign(d);
    auto first = hologramProblem(d, cells);
    if (!first)
        return R::failure("the first picture: " + first.message());
    auto second = hologramProblem(b, cells);
    if (!second)
        return R::failure("the second picture: " + second.message());
    const std::vector<std::string> names = twoImagesConditionNames(d);
    optics::WaveConditionsProblem q;
    optics::WaveCondition a;
    a.name = names[0];
    a.problem = first.take();
    a.incidence = tiltOf(d, 0);
    optics::WaveCondition c;
    c.name = names[1];
    c.problem = second.take();
    c.incidence = tiltOf(d, 1);
    c.phaseScale = d.twoImages.condition == "wavelength" ? hologramPhaseScale(d, d.twoImages.wavelength) : 1.0;
    q.conditions = {a, c};
    q.depth = d.twoImages.depth > 0.0 ? d.twoImages.depth * 2.0 * kPi : 0.0;
    q.levels = d.levels;
    return q;
}

std::string twoImagesKey(const DiffractiveDesign& d)
{
    const json all = d.toJson();
    const json problem = {{"goal", d.goal},
                          {"wavelength", d.wavelength},
                          {"aperture", d.aperture},
                          {"environmentIndex", d.environmentIndex},
                          {"mode", d.mode},
                          {"material", d.material},
                          {"focalLength", d.hologram.plane == "lens" ? d.focalLength : 0.0},
                          {"hologram", all["target"]["hologram"]},
                          {"twoImages", all["target"]["twoImages"]},
                          {"levels", d.levels},
                          {"samples", d.samples}};
    json keyed = problem;
    if (d.iterations > 0)
        keyed["iterations"] = d.iterations;
    std::uint64_t h = 1469598103934665603ULL;  // FNV-1a, as hologramKey
    for (unsigned char ch : keyed.dump()) {
        h ^= ch;
        h *= 1099511628211ULL;
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    return text;
}

bool twoImagesDesigned(const DiffractiveDesign& d)
{
    return isTwoImagesGoal(d.goal) && !d.designKey.empty() && d.structure.primitive == "phase-map" && d.structure.mapNx > 0 &&
           d.designKey == twoImagesKey(d);
}

Result<TwoImagesDesign> designTwoImages(const DiffractiveDesign& d, bool preview, resonant::compute::ThreadPool* pool,
                                        const optics::WaveDesignProgress* progress)
{
    using R = Result<TwoImagesDesign>;
    if (!isTwoImagesGoal(d.goal))
        return R::failure("only a two-images design is designed for two conditions");
    if (Status v = validateDiffractiveDesign(d); !v)
        return R::failure(v.message());
    // A preview keeps the cells (their pitch sets the angles and the nearest plane) but for two
    // wavelengths, and iterates less.
    const std::size_t cells = preview && d.twoImages.condition == "wavelength" ? std::min<std::size_t>(64, static_cast<std::size_t>(d.samples))
                                                                               : static_cast<std::size_t>(d.samples);
    auto problem = twoImagesProblem(d, cells);
    if (!problem)
        return R::failure(problem.message());
    optics::WaveConditionsSettings s;
    s.initial = d.hologram.initial;
    s.seed = static_cast<unsigned>(std::max(1, d.hologram.seed));
    s.iterations = d.iterations > 0 ? static_cast<std::size_t>(preview ? std::min(d.iterations, 40) : d.iterations)
                                    : (preview ? 40 : (cells > 96 ? 120 : 160));
    s.jointIterations = preview ? 15 : 40;
    s.levelIterations = preview ? 1 : 4;
    s.compareAlone = !preview;
    auto result = optics::designWaveConditions(problem.value(), s, pool, progress);
    if (!result)
        return R::failure(result.message());
    TwoImagesDesign out;
    out.problem = problem.take();
    out.result = result.take();
    out.design = d;
    optics::DiffractiveStructure& st = out.design.structure;
    st = optics::DiffractiveStructure{};
    st.primitive = "phase-map";
    st.modulation = "phase";
    st.designWavelength = d.wavelength;
    st.mapNx = st.mapNy = cells;
    st.mapDx = st.mapDy = d.aperture / static_cast<double>(cells);
    st.centreX = st.centreY = -0.5 * st.mapDx;  // each cell centred on the design's sample (as a hologram's)
    st.phaseMap = out.result.phase;
    out.design.customStructure = false;
    out.design.designKey = preview ? std::string() : twoImagesKey(out.design);
    return out;
}

Result<fab::MicroRelief> twoImagesRelief(const DiffractiveDesign& input)
{
    using R = Result<fab::MicroRelief>;
    DiffractiveDesign d = input;
    if (!twoImagesDesigned(d)) {
        auto designed = designTwoImages(d, false);
        if (!designed)
            return R::failure(designed.message());
        d = designed.value().design;
    }
    const std::size_t cells = d.structure.mapNx;
    return cellRelief(d, cellHeights(d, d.structure.phaseMap), cells, 5);
}

Result<DiffractiveSimulation> simulateTwoImages(const DiffractiveDesign& input, bool preview, resonant::compute::ThreadPool* pool,
                                                const optics::WaveDesignProgress* progress)
{
    using R = Result<DiffractiveSimulation>;
    const auto start = std::chrono::steady_clock::now();
    auto designed = designTwoImages(input, preview, pool, progress);
    if (!designed)
        return R::failure(designed.message());
    const TwoImagesDesign& td = designed.value();
    const optics::WaveConditionsResult& r = td.result;
    const DiffractiveDesign& d = td.design;
    const std::size_t n = td.problem.conditions.front().problem.input.nx;
    DiffractiveSimulation sim;
    sim.goal = d.goal;
    sim.layout = "inverse-design";
    sim.preview = preview;
    sim.nx = sim.ny = n;
    sim.pitch = d.aperture / static_cast<double>(n);
    sim.transmittance = 1.0;
    double weakest = 1.0;
    for (const optics::WaveConditionOutcome& o : r.outcomes)
        weakest = std::min(weakest, o.validation.metrics.efficiency);
    sim.figure = weakest;
    sim.figureName = "the weaker picture's share of the incident light (each condition independently propagated)";
    sim.figureReference = -1.0;
    sim.focalLength = d.hologram.plane == "lens" ? d.focalLength : 0.0;
    const char* letters[] = {"a", "b"};
    const char* names[] = {"A", "B"};
    json conditions = json::array();
    bool reliable = true;
    for (std::size_t k = 0; k < r.outcomes.size(); ++k) {
        const optics::WaveConditionOutcome& o = r.outcomes[k];
        const optics::WaveCondition& c = td.problem.conditions[k];
        reliable = reliable && o.validation.reliable;
        json j = {{"name", o.name},
                  {"wavelength", c.problem.input.wavelength},
                  {"incidence", c.incidence},
                  {"distance", c.problem.distance},
                  {"phaseScale", c.phaseScale},
                  {"metrics", metricsJson(o.validation.metrics)},
                  {"reliable", o.validation.reliable},
                  {"method", o.validation.method},
                  {"window", o.validation.grid.dx * static_cast<double>(o.validation.grid.nx)},
                  {"pictureCorrelation", o.pictureCorrelation},
                  {"upsample", o.validation.upsample},
                  {"padding", o.validation.padding}};
        j["alone"] = o.aloneValidated ? json(metricsJson(o.alone.metrics)) : json(nullptr);
        conditions.push_back(j);
    }
    sim.metrics = {{"condition", d.twoImages.condition},
                   {"conditions", conditions},
                   {"depth", r.depth},
                   {"depthWaves", r.depth / (2.0 * kPi)},
                   {"levels", r.levels},
                   {"cells", n},
                   {"iterations", r.history.size()},
                   {"designSeconds", r.seconds},
                   {"analysis", r.analysis},
                   {"compromises", r.compromises},
                   {"reliable", reliable},
                   {"pictures", {pictureDescription(d.hologram.picture), pictureDescription(d.twoImages.picture)}}};
    if (d.twoImages.condition == "angle")
        sim.metrics["shiftCells"] = optics::conditionShiftCells(td.problem.conditions[0], td.problem.conditions[1]);
    // The views: each condition's picture and its reconstruction by an independent propagation of
    // the one element, the element's phase and relief, the errors, the compromise and the
    // convergence.
    for (std::size_t k = 0; k < r.outcomes.size() && k < 2; ++k) {
        const optics::WaveDesignValidation& v = r.outcomes[k].validation;
        double top = 0.0;
        for (double t : v.target)
            top = std::max(top, t);
        const std::string scaleText = "relative to the peak of the picture (the picture scaled to the computed light)";
        sim.views.push_back(outputPlaneView(std::string("target-") + letters[k],
                                            std::string("Picture ") + names[k] + ", asked for " + r.outcomes[k].name, "intensity",
                                            "the target, scaled to the light", v.target, v.grid.nx, v.grid.dx, top, scaleText));
    }
    {
        optics::WaveField phase = td.problem.conditions.front().problem.input;
        for (std::size_t q = 0; q < phase.u.size(); ++q)
            phase.u[q] = std::polar(1.0, d.structure.phaseMap[q]);
        DemoView ph = phaseView("phase", r.depth > 2.0 * kPi + 1e-9 ? "The element's phase (wrapped for display; the relief keeps its depth)"
                                                                     : "The element's phase: one surface for both conditions",
                                phase, 0);
        ph.method = "multi-condition inverse design (joint iterative transform and L-BFGS)";
        sim.views.push_back(ph);
    }
    sim.views.push_back(reliefView(cellRelief(d, cellHeights(d, d.structure.phaseMap), n, preview ? 2 : 5), "relief",
                                   "The microstructure: one relief for both pictures"));
    for (std::size_t k = 0; k < r.outcomes.size() && k < 2; ++k) {
        const optics::WaveDesignValidation& v = r.outcomes[k].validation;
        double top = 0.0;
        for (double t : v.target)
            top = std::max(top, t);
        const std::string scaleText = "relative to the peak of the picture (the picture scaled to the computed light)";
        sim.views.push_back(outputPlaneView(std::string("output-") + letters[k],
                                            "The same element " + r.outcomes[k].name + " (independent propagation)", "intensity",
                                            v.method, v.intensity, v.grid.nx, v.grid.dx, top, scaleText));
        sim.views.push_back(outputPlaneView(std::string("error-") + letters[k],
                                            std::string("Reconstruction minus picture ") + names[k], "difference", v.method, v.error,
                                            v.grid.nx, v.grid.dx, top, scaleText));
    }
    {
        DemoView bars;
        bars.id = "compromise";
        bars.title = "Light in each picture: the shared element against one designed for that condition alone";
        bars.kind = "bars";
        bars.method = "independent propagations of the shared element and of each lone design";
        bars.quantity = "share of the incident light in the picture";
        for (std::size_t k = 0; k < r.outcomes.size() && k < 2; ++k) {
            const optics::WaveConditionOutcome& o = r.outcomes[k];
            bars.labels.push_back(std::string(names[k]) + " shared");
            bars.values.push_back(o.validation.metrics.efficiency);
            if (o.aloneValidated) {
                bars.labels.push_back(std::string(names[k]) + " alone");
                bars.values.push_back(o.alone.metrics.efficiency);
            }
        }
        finishView(bars);
        sim.views.push_back(bars);
    }
    if (!r.history.empty()) {
        std::vector<double> values;
        const double first = std::max(r.history.front().error, 1e-300);
        for (const optics::WaveDesignIterate& it : r.history)
            values.push_back(std::log10(std::max(it.error, 1e-300) / first));
        sim.views.push_back(plot("convergence", "Convergence: the joint error over both conditions",
                                 "the design's fast model (not the validation)", 0.0, 1.0, values, "iteration (all stages in turn)",
                                 "log₁₀ of the joint error, relative to the start"));
    }
    sim.statements = r.analysis;
    sim.statements.insert(sim.statements.end(), r.statements.begin(), r.statements.end());
    for (const optics::WaveConditionOutcome& o : r.outcomes)
        for (const std::string& c : o.validation.checks)
            sim.statements.push_back("Check (" + o.name + ") " + c);
    sim.limitations.push_back("Scalar thin-element model: the element multiplies the light by its transmission in one plane; each cell is "
                              "a flat pixel, polarization and the walls between cells are not included.");
    if (d.hologram.plane == "lens")
        sim.limitations.push_back("The lens is an ideal thin lens (paraxial Fourier transform); a real lens's aberrations are not "
                                  "included.");
    else
        sim.limitations.push_back("The planes are reached by the Fresnel (paraxial) transform.");
    if (d.twoImages.condition == "wavelength")
        sim.limitations.push_back(format("The relief is %.1f waves deep at %.0f nm: deep reliefs are harder to make, and its depth "
                                         "and the material's dispersion set what each wavelength sees.",
                                         r.depth / (2.0 * kPi), d.wavelength * 1e9));
    sim.limitations.push_back("Polarization is not a condition a scalar thin element can tell apart: a polarization-dependent surface needs "
                              "birefringent or sub-wavelength structures, which this engine does not model.");
    if (preview)
        sim.limitations.push_back("A preview: fewer iterations, no lone designs for comparison; the full design follows and is the one "
                                  "kept.");
    if (!reliable)
        sim.limitations.push_back("An independent propagation flagged a check (see the model): its numbers are approximate.");
    for (std::size_t k = 0; k < r.outcomes.size(); ++k) {
        const optics::WaveConditionOutcome& o = r.outcomes[k];
        const optics::WaveDesignMetrics& m = o.validation.metrics;
        std::string line = format("%.1f %% of the light in picture ", 100.0 * m.efficiency) + names[k] + " " + o.name +
                           format(" (correlation %.3f with it", m.correlation);
        if (o.pictureCorrelation.size() == 2)
            line += format(", %.3f with the other picture)", o.pictureCorrelation[1 - k]);
        else
            line += ")";
        if (o.aloneValidated)
            line += format("; designed for it alone: %.1f %%, correlation %.3f.", 100.0 * o.alone.metrics.efficiency,
                           o.alone.metrics.correlation);
        else
            line += ".";
        sim.results.push_back(line);
    }
    sim.results.insert(sim.results.end(), r.compromises.begin(), r.compromises.end());
    sim.results.push_back(format("One phase element of %.0f × %.0f cells, %.2f waves deep, ", static_cast<double>(n), static_cast<double>(n),
                                 r.depth / (2.0 * kPi)) +
                          (r.levels >= 2 ? format("%.0f levels", r.levels) : std::string("continuous")) +
                          format("; designed in %.2f s.", r.seconds));
    const optics::WaveDesignMetrics& ma = r.outcomes[0].validation.metrics;
    const optics::WaveDesignMetrics& mb = r.outcomes[1].validation.metrics;
    sim.summary = format("One surface, two pictures: correlation %.3f and %.3f with their pictures, %.1f %% and %.1f %% of the light in "
                         "them (independent propagations of the same element under each condition).",
                         ma.correlation, mb.correlation, 100.0 * ma.efficiency, 100.0 * mb.efficiency);
    if (!preview)
        sim.designed = d;
    sim.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return sim;
}

Result<std::vector<FabricationAssessment>> assessTwoImages(const DiffractiveDesign& input,
                                                           const std::vector<fab::ProcessProfile>& processes,
                                                           const std::vector<fab::ProcessProfile>& library,
                                                           resonant::compute::ThreadPool* pool, const FabricationRoute& route)
{
    using R = Result<std::vector<FabricationAssessment>>;
    DiffractiveDesign d = input;
    if (!twoImagesDesigned(d)) {
        auto designed = designTwoImages(d, false, pool);
        if (!designed)
            return R::failure(designed.message());
        d = designed.value().design;
    }
    const std::size_t cells = d.structure.mapNx;
    auto problem = twoImagesProblem(d, cells);
    if (!problem)
        return R::failure(problem.message());
    const fab::MicroRelief ideal = cellRelief(d, cellHeights(d, d.structure.phaseMap), cells, 5);
    // The figure of a relief: each condition propagated by the engine; the weaker picture's share of
    // the light.
    struct Figure {
        double weakest = 0.0;
        std::vector<double> correlations;
        bool reliable = true;
    };
    auto figureOf = [&](const fab::MicroRelief& relief) -> Result<Figure> {
        Figure f;
        f.weakest = 1.0;
        for (std::size_t k = 0; k < problem.value().conditions.size(); ++k) {
            auto v = reliefUnder(d, problem.value().conditions[k], static_cast<int>(k), relief, pool);
            if (!v)
                return Result<Figure>::failure(v.message());
            f.weakest = std::min(f.weakest, v.value().metrics.efficiency);
            f.correlations.push_back(v.value().metrics.correlation);
            f.reliable = f.reliable && v.value().reliable;
        }
        return f;
    };
    auto idealFigure = figureOf(ideal);
    if (!idealFigure)
        return R::failure(idealFigure.message());
    const fab::ReliefInspection inspection = fab::inspectRelief(ideal);
    const DemoView idealView = reliefView(ideal, "ideal-relief", "The relief as designed");
    std::vector<std::pair<std::vector<double>, Figure>> simulated = {{ideal.height, idealFigure.value()}};
    std::vector<FabricationAssessment> out;
    for (const fab::ProcessProfile& process : processes) {
        FabricationAssessment a;
        a.inspection = inspection;
        a.tile = "The inspected relief is the whole element; the ideal and the as-made relief are propagated under both conditions on "
                 "the same grid (each cell 5 × 5 samples) by the same model.";
        const fab::AsMade made = route.make ? route.make(ideal, process) : fab::asMadeRelief(ideal, process);
        a.changes = made.changes;
        a.figureName = "the weaker picture's share of the incident light (both conditions independently propagated)";
        a.ideal = idealFigure.value().weakest;
        const Figure* known = nullptr;
        for (const auto& [h, f] : simulated)
            if (h == made.relief.height)
                known = &f;
        Figure madeFigure;
        if (known) {
            madeFigure = *known;
        } else {
            auto f = figureOf(made.relief);
            if (!f)
                return R::failure(f.message());
            madeFigure = f.value();
            simulated.emplace_back(made.relief.height, madeFigure);
        }
        a.made = madeFigure.weakest;
        if (madeFigure.correlations.size() == 2 && idealFigure.value().correlations.size() == 2)
            a.changes.push_back(format("As made, the pictures' correlations are %.3f and %.3f (as designed %.3f and %.3f).",
                                       madeFigure.correlations[0], madeFigure.correlations[1], idealFigure.value().correlations[0],
                                       idealFigure.value().correlations[1]));
        if (!madeFigure.reliable)
            a.changes.push_back("A propagation of the as-made relief flagged a check: its figure is approximate.");
        const double loss = a.ideal > 0.0 ? std::max(0.0, 1.0 - a.made / a.ideal) : -1.0;
        a.assessment = fab::assessRelief(a.inspection, process, library, loss, route.needs);
        a.idealRelief = idealView;
        a.madeRelief = reliefView(made.relief, "made-relief",
                                  route.madeTitle.empty() ? "The relief as " + process.name + " would make it" : route.madeTitle);
        a.madeChange = reliefChangeView(ideal, made.relief);
        out.push_back(std::move(a));
    }
    return out;
}

}  // namespace lumaforge
