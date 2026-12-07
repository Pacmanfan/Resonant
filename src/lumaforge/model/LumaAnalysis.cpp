#include "LumaAnalysis.h"

#include "LumaScene.h"
#include "SimulationRecord.h"

#include <Eigen/Geometry>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

namespace {

std::string fixed(double v, int digits)
{
    char buf[48];
    std::snprintf(buf, sizeof buf, "%.*f", digits, v);
    return buf;
}

std::string percent(double fraction)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.0f %%", 100.0 * fraction);
    return buf;
}

std::string millimetres(double metres)
{
    char buf[48];
    const double mm = metres * 1000.0;
    std::snprintf(buf, sizeof buf, std::abs(mm) >= 10 ? "%.0f mm" : "%.1f mm", mm);
    return buf;
}

std::string rate(double v, double good, double fair)
{
    return v >= good ? "good" : (v >= fair ? "fair" : "poor");
}

std::string rateBelow(double v, double good, double fair)
{
    return v <= good ? "good" : (v <= fair ? "fair" : "poor");
}

json lineJson(const MetricLine& l)
{
    return {{"id", l.id}, {"label", l.label}, {"value", l.value}, {"shown", l.shown}, {"rating", l.rating}, {"meaning", l.meaning}};
}

// Power of a screen image's cells inside [x0, x1] x [y0, y1] (cell coordinates), W/m² times cells.
double regionSum(const ScreenImage& s, double x0, double y0, double x1, double y1)
{
    double acc = 0;
    for (int b = std::max(0, int(std::floor(y0))); b < std::min(s.ny, int(std::ceil(y1))); ++b) {
        const double wy = std::min(y1, b + 1.0) - std::max(y0, double(b));
        for (int a = std::max(0, int(std::floor(x0))); a < std::min(s.nx, int(std::ceil(x1))); ++a) {
            const double wx = std::min(x1, a + 1.0) - std::max(x0, double(a));
            acc += wx * wy * s.irradiance[std::size_t(b) * std::size_t(s.nx) + std::size_t(a)];
        }
    }
    return acc;
}

struct ImageBounds {
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

ImageBounds boundsOf(const ScreenImage& s)
{
    ImageBounds b;
    const double fx = s.width > 0 ? std::clamp(s.imageWidth / s.width, 0.0, 1.0) : 1.0;
    const double fy = s.height > 0 ? std::clamp(s.imageHeight / s.height, 0.0, 1.0) : 1.0;
    b.x0 = 0.5 * s.nx * (1.0 - fx);
    b.x1 = s.nx - b.x0;
    b.y0 = 0.5 * s.ny * (1.0 - fy);
    b.y1 = s.ny - b.y0;
    return b;
}

// Power in the image and on the whole screen (W).
std::pair<double, double> imagePower(const ScreenImage& s)
{
    const ImageBounds b = boundsOf(s);
    const double cellArea = (s.width / s.nx) * (s.height / s.ny);
    double all = 0;
    for (double e : s.irradiance)
        all += e;
    return {regionSum(s, b.x0, b.y0, b.x1, b.y1) * cellArea, all * cellArea};
}

}  // namespace

ScreenImage screenImageOf(const BuiltScene& built, const optics::IrradianceMap& map)
{
    ScreenImage s;
    s.nx = map.nx;
    s.ny = map.ny;
    s.width = map.width;
    s.height = map.height;
    s.imageWidth = built.screen.imageWidth;
    s.imageHeight = built.screen.imageHeight;
    s.irradiance = map.irradiance();
    return s;
}

optics::Raster imageRegion(const ScreenImage& s, int nx, int ny)
{
    optics::Raster out(nx, ny, 0.0);
    if (s.nx <= 0 || s.ny <= 0 || nx <= 0 || ny <= 0 || s.irradiance.size() != std::size_t(s.nx) * std::size_t(s.ny))
        return out;
    const ImageBounds b = boundsOf(s);
    const double sx = (b.x1 - b.x0) / nx, sy = (b.y1 - b.y0) / ny;
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const double x0 = b.x0 + i * sx, y0 = b.y0 + j * sy;
            out.at(i, j) = regionSum(s, x0, y0, x0 + sx, y0 + sy) / (sx * sy);
        }
    return out;
}

json DesignAnalysis::toJson() const
{
    json l = json::array();
    for (const MetricLine& m : lines)
        l.push_back(lineJson(m));
    json s = json::array();
    for (const SensitivityCase& c : sensitivity)
        s.push_back({{"id", c.id}, {"label", c.label}, {"ncc", c.ncc}, {"efficiency", c.efficiency}, {"shift", c.shift}, {"spread", c.spread}, {"summary", c.summary}});
    json sug = json::array();
    for (const TargetAdjustment& a : suggestions)
        sug.push_back({{"id", a.id}, {"label", a.label}, {"why", a.why}, {"change", a.change}});
    return {{"verdict", verdict},
            {"headline", headline},
            {"binary", binary},
            {"metrics", metrics.toJson()},
            {"quality", quality.toJson()},
            {"solverMetrics", solverMetrics.toJson()},
            {"blankMetrics", blankMetrics.toJson()},
            {"inSpots", inSpots},
            {"shares", [this] {
                 json list = json::array();
                 for (const Share& x : shares)
                     list.push_back({{"asked", x.asked}, {"achieved", x.achieved}});
                 return list;
             }()},
            {"efficiency", efficiency},
            {"outside", outside},
            {"ledgerClosure", ledgerClosure},
            {"cell", {cellWidth, cellHeight}},
            {"lines", l},
            {"sensitivity", s},
            {"limitations", limitations},
            {"suggestions", sug}};
}

std::vector<double> spotShares(const optics::Raster& values, double width, double height, const json& points)
{
    std::vector<double> share(points.is_array() ? points.size() : 0, 0.0);
    if (share.empty() || values.nx <= 0 || values.ny <= 0)
        return share;
    double total = 0;
    for (int j = 0; j < values.ny; ++j)
        for (int i = 0; i < values.nx; ++i) {
            const double v = values.at(i, j);
            total += v;
            const double x = -0.5 * width + (i + 0.5) * width / values.nx, y = -0.5 * height + (j + 0.5) * height / values.ny;
            int nearest = -1;
            double best = 1e300;
            for (std::size_t k = 0; k < points.size(); ++k) {
                const json pos = points[k].value("position", json::array({0.0, 0.0}));
                const double r = points[k].value("radius", 0.0);
                const double d = std::hypot(x - pos.at(0).get<double>(), y - pos.at(1).get<double>());
                if (d <= 3.0 * std::max(r, 0.5 * width / values.nx) && d < best) {
                    best = d;
                    nearest = int(k);
                }
            }
            if (nearest >= 0)
                share[std::size_t(nearest)] += v;
        }
    for (double& x : share)
        x = total > 0 ? x / total : 0.0;
    return share;  // of the whole image
}

DesignAnalysis analyseDesign(const LumaProject& project, const optics::DesignResult& design, const ScreenImage& validation,
                             const optics::EnergyLedger& ledger)
{
    DesignAnalysis a;
    a.binary = project.target.mode != "grayscale";
    const optics::Raster T = design.targetRaster();
    const optics::Raster V = imageRegion(validation, T.nx, T.ny);
    a.metrics = optics::compareImages(V, T, design.target.mask);
    a.quality = optics::assessIrradiance(V, T, design.target.mask);
    a.solverMetrics = design.finalMetrics;
    a.blankMetrics = design.initialMetrics;
    const auto [inImage, onScreen] = imagePower(validation);
    a.efficiency = ledger.incident > 0 ? inImage / ledger.incident : 0.0;
    a.outside = onScreen > 0 ? std::max(0.0, 1.0 - inImage / onScreen) : 0.0;
    a.ledgerClosure = ledger.incident > 0 ? std::abs(ledger.closure()) / ledger.incident : 0.0;
    a.cellWidth = T.nx > 0 ? validation.imageWidth / T.nx : 0.0;
    a.cellHeight = T.ny > 0 ? validation.imageHeight / T.ny : 0.0;
    const double cell = std::sqrt(a.cellWidth * a.cellHeight);

    auto add = [&](std::string id, std::string label, double v, std::string shown, std::string rating, std::string meaning) {
        a.lines.push_back({std::move(id), std::move(label), v, std::move(shown), std::move(rating), std::move(meaning)});
    };
    const optics::ImageComparison& m = a.metrics;
    add("ncc", "Similarity", m.ncc, fixed(m.ncc, 2), rate(m.ncc, 0.9, 0.75),
        "How closely the pattern of light matches your target, whatever its overall brightness (1 is the same pattern, 0 none of "
        "it). The unshaped optic scored " + fixed(a.blankMetrics.ncc, 2) + ".");
    add("ssim", "Structural similarity", m.ssim, fixed(m.ssim, 2), rate(m.ssim, 0.6, 0.3),
        "Whether the local shapes, edges and textures match (SSIM; 1 is perfect). It notices blur and noise that the similarity "
        "above forgives.");
    add("psnr", "Signal to error", m.psnr, fixed(m.psnr, 1) + " dB", rate(m.psnr, 20.0, 14.0),
        "The brightest level of your target over the typical remaining error (PSNR). Higher is better; above 20 dB the errors are "
        "small.");
    add("rmse", "Irradiance error", m.rmse, percent(m.rmse), rateBelow(m.rmse, 0.12, 0.25),
        "The typical difference between the light that arrives and the light your target asks for, as a share of its brightest "
        "level (RMS error).");
    add("efficiency", "Light in the image", a.efficiency, percent(a.efficiency), rate(a.efficiency, 0.6, 0.4),
        "Of the light that reaches the optic, how much lands inside your image. The rest is reflected at the optic's faces, "
        "absorbed, or lands outside the image (" + percent(a.outside) + " of the light on the surface is outside it).");
    if (a.binary) {
        const double c = m.contrast;
        add("contrast", "Contrast", c, c >= 100 ? std::string("over 100 : 1") : fixed(c, 1) + " : 1", rate(c, 5.0, 2.5),
            "How much brighter your lit areas are than the areas that should stay dark.");
        add("edgeSharpness", "Edge sharpness", a.quality.edgeSharpness, fixed(a.quality.edgeSharpness, 2), rate(a.quality.edgeSharpness, 0.5, 0.25),
            "How steeply the light changes across your edges compared with your target's (1 as sharp as the target). The light "
            "changes from dark to lit over about " + millimetres(a.quality.edgeWidth * cell) + " (" + fixed(a.quality.edgeWidth, 1) +
                " target cells).");
    }
    add("coverage", "Coverage", a.quality.coverage, percent(a.quality.coverage), rate(a.quality.coverage, 0.9, 0.7),
        "Of the area that should be lit, how much gets at least half the light it should.");
    add("uniformity", "Evenness", a.quality.uniformity, fixed(a.quality.uniformity, 2), rate(a.quality.uniformity, 0.7, 0.5),
        "Whether every part of the lit area gets its share of the light (1: each part exactly its share).");
    const double shift = std::hypot(a.quality.shiftX * a.cellWidth, a.quality.shiftY * a.cellHeight);
    add("placement", "Placement", shift, millimetres(shift), rateBelow(shift / std::max(cell, 1e-12), 1.0, 3.0),
        "How far the centre of the light is from the centre of your target.");
    const double sizeError = std::max(std::abs(a.quality.spreadX - 1.0), std::abs(a.quality.spreadY - 1.0));
    add("size", "Size and shape", sizeError, percent(a.quality.spreadX) + " x " + percent(a.quality.spreadY), rateBelow(sizeError, 0.05, 0.15),
        "The spread of the light across and up, against your target's (100 % x 100 %: the same size; different values: a stretched "
        "or distorted image).");
    if (!a.binary)
        for (const optics::RegionError& r : a.quality.regions)
            add("region-" + r.name, "Error in the " + r.name + " parts", r.meanAbsoluteError, percent(r.meanAbsoluteError),
                rateBelow(r.meanAbsoluteError, 0.08, 0.16),
                "The " + r.name + " parts of your target (" + std::to_string(r.cells) + " cells) get on average " + percent(r.meanResult) +
                    " of the brightest level where they ask for " + percent(r.meanTarget) + ".");
    // Separate spots: how the light is shared between them.
    if (project.target.kind == "custom" && project.target.definition.value("kind", std::string()) == "points") {
        const json points = project.target.definition.value("points", json::array());
        std::vector<double> asked = spotShares(T, validation.imageWidth, validation.imageHeight, points);
        std::vector<double> achieved = spotShares(V, validation.imageWidth, validation.imageHeight, points);
        // The shares among the spots (what the user sets with the powers), and how much of the
        // image's light the spots hold at all.
        double inAsked = 0, inAchieved = 0;
        for (std::size_t k = 0; k < asked.size(); ++k) {
            inAsked += asked[k];
            inAchieved += achieved[k];
        }
        double worst = 0;
        std::string shownAsked, shownAchieved;
        for (std::size_t k = 0; k < asked.size(); ++k) {
            asked[k] = inAsked > 0 ? asked[k] / inAsked : 0.0;
            achieved[k] = inAchieved > 0 ? achieved[k] / inAchieved : 0.0;
            a.shares.push_back({asked[k], achieved[k]});
            worst = std::max(worst, std::abs(asked[k] - achieved[k]));
            shownAsked += (k ? " / " : "") + fixed(100.0 * asked[k], 0);
            shownAchieved += (k ? " / " : "") + fixed(100.0 * achieved[k], 0);
        }
        a.inSpots = inAchieved;
        if (!asked.empty()) {
            add("shares", "Light shared between the spots", worst, shownAchieved + " %", rateBelow(worst, 0.03, 0.08),
                "How the light that reaches the spots is shared between them, in the order you defined them: " + shownAchieved +
                    " % where you asked for " + shownAsked + " % (the light within three radii of each spot). The largest difference "
                    "is " + percent(worst) + ".");
            add("inSpots", "Light in the spots", inAchieved, percent(inAchieved), rate(inAchieved, 0.8, 0.6),
                "Of the light in the image, how much lands on the spots (within three radii of each); your target asks for " +
                    percent(inAsked) + ". The rest is a faint glow between them.");
        }
    }
    add("energy", "Energy accounting", a.ledgerClosure, a.ledgerClosure < 1e-9 ? std::string("closed") : percent(a.ledgerClosure), "",
        "The optical engine accounts for every ray: what reaches the optic equals what lands, is reflected, absorbed or passes by. "
        "The remainder is " + (a.ledgerClosure < 1e-9 ? std::string("zero to rounding") : percent(a.ledgerClosure)) + ".");

    // The verdict needs the measures to agree: the similarity, the light, and the structure (a
    // binary target's SSIM) or the levels (a grey target's worst regional error; SSIM is dominated
    // by noise on smooth gradients).
    double worstRegion = 0;
    for (const optics::RegionError& r : a.quality.regions)
        worstRegion = std::max(worstRegion, r.meanAbsoluteError);
    const bool structureGood = a.binary ? m.ssim >= 0.6 : worstRegion <= 0.1;
    const bool structurePoor = a.binary ? m.ssim < 0.3 : worstRegion > 0.2;
    if (m.ncc >= 0.9 && structureGood && a.efficiency >= 0.4)
        a.verdict = "good";
    else if (m.ncc < 0.75 || structurePoor)
        a.verdict = "poor";
    else
        a.verdict = "fair";
    a.headline = a.verdict == "good"   ? "The designed optic reproduces your target well."
                 : a.verdict == "fair" ? "The designed optic reproduces your target recognisably, with visible differences."
                                       : "The designed optic does not reproduce your target well.";

    // Suggestions from what fell short.
    if (m.ncc < 0.9 || m.ssim < 0.6)
        a.suggestions.push_back({"refine", "Refine the design",
                                 "More rounds of correction, each checked by a forward simulation, usually improve the match.",
                                 {{"action", "refine"}}});
    if (project.design.quality != "validation" && (m.ncc < 0.9 || m.ssim < 0.6))
        a.suggestions.push_back({"quality", "Calculate at a higher quality",
                                 "A finer target grid, a finer surface and more rays resolve finer detail.",
                                 {{"stage", 5}, {"settings", {{"quality", project.design.quality == "preview" ? "design" : "validation"}}}}});
    if (a.binary && a.quality.edgeSharpness < 0.5 && project.light.preset == "sunlight")
        a.suggestions.push_back({"distance", "Bring the projection surface closer",
                                 "Sunlight comes from a disc half a degree wide, which blurs every edge by about the distance times 9 mrad.",
                                 {{"stage", 3}, {"settings", {{"distance", std::max(0.05, 0.6 * project.projection.distance)}}}}});
    if (m.ssim < 0.6 && project.target.kind != "pattern")
        a.suggestions.push_back({"simplify", "Simplify the image",
                                 "Fewer, larger features are easier to form: thicker letters, fewer details, or a lower target resolution.",
                                 {{"stage", 1}}});
    if (a.efficiency < 0.4)
        a.suggestions.push_back({"brightness", "Favour brightness",
                                 "The 'Best brightness' goal weighs the light that reaches the image more heavily.",
                                 {{"stage", 4}, {"settings", {{"goal", "best-brightness"}}}}});

    a.limitations = {
        "Geometric optics only: diffraction and interference are not modelled, so details close to the wavelength's scale are not "
        "predicted.",
        "The surface is designed at the light's mean wavelength; the material's dispersion is traced but not designed for, so "
        "coloured fringes can appear at edges.",
        "The prediction assumes the optic is made exactly as designed and placed exactly as configured; the sensitivity below shows "
        "some of what happens when it is not.",
    };
    if (design.report.contains("limitations"))
        for (const json& l : design.report["limitations"])
            if (l.is_string())
                a.limitations.push_back(l.get<std::string>());
    return a;
}

Result<std::vector<SensitivityCase>> sensitivityAnalysis(const LumaProject& designed, const optics::Raster& target,
                                                         const std::function<bool()>& cancelled, const std::function<void(double)>& progress)
{
    using R = Result<std::vector<SensitivityCase>>;
    SceneOptions options;
    options.quality = "preview";
    options.resolution = std::min(1024, int(std::ceil(1.5 * std::max(target.nx, target.ny))));
    auto built = buildScene(designed, options);
    if (!built)
        return R::failure(built.message());
    const BuiltScene& b = built.value();
    if (b.scene.sources.empty() || b.scene.targets.empty())
        return R::failure("the scene has no light or no projection surface");
    const optics::OpticalSource& light = b.scene.sources.front();
    const bool collimated = light.kind == optics::SourceKind::Sun || light.kind == optics::SourceKind::Directional ||
                            light.kind == optics::SourceKind::Laser;

    struct Case {
        std::string id, label;
        std::function<void(optics::OpticalScene&)> change;
    };
    std::vector<Case> cases;
    const double angle = 0.5 * M_PI / 180.0;
    if (collimated)
        cases.push_back({"light-angle", "The light turned by 0.5°", [angle](optics::OpticalScene& s) {
                             const Eigen::AngleAxisd turn(angle, Vec3::UnitY());
                             s.sources.front().direction = (turn * s.sources.front().direction).normalized();
                             s.sources.front().up = (turn * s.sources.front().up).normalized();
                         }});
    else
        cases.push_back({"light-position", "The light moved 2 mm sideways",
                         [](optics::OpticalScene& s) { s.sources.front().position += Vec3(0.002, 0, 0); }});
    for (const auto& [id, label, factor] : {std::tuple{"distance-nearer", "The projection surface 5 % nearer", 0.95},
                                            std::tuple{"distance-further", "The projection surface 5 % further", 1.05}}) {
        const ScreenFrame sf = b.screen;
        cases.push_back({id, label, [sf, factor = factor](optics::OpticalScene& s) {
                             s.targets.front().surface = optics::OpticalSurface::plane(sf.center * factor, sf.normal, sf.up, sf.width, sf.height);
                         }});
    }

    std::vector<SensitivityCase> out;
    for (std::size_t k = 0; k < cases.size(); ++k) {
        if (cancelled && cancelled())
            return R::failure("cancelled");
        optics::OpticalScene s = b.scene;
        cases[k].change(s);
        auto compiled = optics::compile(s);
        if (!compiled)
            return R::failure(cases[k].label + ": " + compiled.message());
        optics::TraceControl tc;
        tc.cancelled = cancelled;
        if (progress)
            tc.progress = [&, k](double f) { progress((double(k) + std::clamp(f, 0.0, 1.0)) / double(cases.size())); };
        const optics::TraceResult r = optics::trace(compiled.value(), tc);
        if (r.cancelled)
            return R::failure("cancelled");
        const optics::IrradianceMap* map = r.map("screen");
        if (!map)
            return R::failure(cases[k].label + ": no irradiance on the projection surface");
        const ScreenImage screen = screenImageOf(b, *map);
        const optics::Raster V = imageRegion(screen, target.nx, target.ny);
        const optics::ImageComparison m = optics::compareImages(V, target);
        const optics::IrradianceQuality q = optics::assessIrradiance(V, target);
        SensitivityCase c;
        c.id = cases[k].id;
        c.label = cases[k].label;
        c.ncc = m.ncc;
        c.efficiency = r.ledger.incident > 0 ? imagePower(screen).first / r.ledger.incident : 0.0;
        c.shift = std::hypot(q.shiftX * screen.imageWidth / target.nx, q.shiftY * screen.imageHeight / target.ny);
        c.spread = 0.5 * (q.spreadX + q.spreadY);
        out.push_back(c);
    }
    if (progress)
        progress(1.0);
    return out;
}

void addSensitivity(DesignAnalysis& a, std::vector<SensitivityCase> cases)
{
    double worst = 1.0;
    for (SensitivityCase& c : cases) {
        c.summary = c.label + ": similarity " + fixed(c.ncc, 2) + " (designed: " + fixed(a.metrics.ncc, 2) + "), the image moves " +
                    millimetres(c.shift) + ", its size " + percent(c.spread) + ", " + percent(c.efficiency) + " of the light in the image.";
        worst = std::min(worst, c.ncc);
    }
    a.sensitivity = std::move(cases);
    if (a.sensitivity.empty())
        return;
    const double drop = a.metrics.ncc - worst;
    a.lines.push_back({"robustness", "Tolerance", drop, "-" + fixed(std::max(0.0, drop), 2), rateBelow(drop, 0.05, 0.15),
                       "How much the similarity drops in the worst of the changes traced below (the light turned or moved, the "
                       "surface nearer or further). A small drop means the optic forgives small errors in its placement."});
    if (drop > 0.15) {
        a.suggestions.push_back({"tolerance", "Mount the optic, the light and the surface precisely",
                                 "Small changes of the light's direction or of the distance change the image noticeably (see Tolerance): "
                                 "hold the optic and the projection surface firmly and align the light carefully.",
                                 json::object()});
    }
}

}  // namespace lumaforge
