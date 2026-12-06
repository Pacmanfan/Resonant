#include "optics/MultiConditionDesign.h"

#include "optics/ImageFile.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace resonant::optics {

using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;

bool collimatedKind(SourceKind k)
{
    return k == SourceKind::Directional || k == SourceKind::Sun || k == SourceKind::Laser;
}

// The direction the light reaches the element's centre from.
Vec3 arrival(const OpticalSource& s, const Vec3& center)
{
    return collimatedKind(s.kind) ? Vec3(s.direction.normalized()) : Vec3((center - s.position).normalized());
}

// The light's angle from the element's normal, signed along the partition axis.
double signedAngle(const Vec3& d, const Vec3& w, const Vec3& axis)
{
    return std::atan2(d.dot(axis), std::abs(d.dot(w)));
}

double powerOn(const TraceResult& t, const std::string& target)
{
    return t.ledger.onTarget.count(target) ? t.ledger.onTarget.at(target) : 0.0;
}

Vec3 slerp(const Vec3& a, const Vec3& b, double f)
{
    const double c = std::clamp(a.normalized().dot(b.normalized()), -1.0, 1.0), angle = std::acos(c);
    if (angle < 1e-12)
        return a.normalized();
    return ((std::sin((1 - f) * angle) * a.normalized() + std::sin(f * angle) * b.normalized()) / std::sin(angle)).normalized();
}
}  // namespace

Result<MultiConditionSpec> MultiConditionSpec::fromJson(const json& j, const std::string& baseDirectory)
{
    using R = Result<MultiConditionSpec>;
    if (!j.is_object())
        return R::failure("a multi-condition design is an object");
    if (j.contains("format") && j["format"] != "resonant.multi-condition-design")
        return R::failure("not a resonant.multi-condition-design");
    if (j.value("version", 1) != 1)
        return R::failure("multi-condition design version " + std::to_string(j.value("version", 1)) + " is not supported");
    MultiConditionSpec s;
    s.definition = j;
    s.id = j.value("id", std::string("multi-condition"));
    s.name = j.value("name", s.id);
    const json conditions = j.value("conditions", json::array());
    if (!conditions.is_array() || conditions.size() < 2)
        return R::failure("a multi-condition design needs at least two conditions");
    if (conditions.size() > 8)
        return R::failure("a multi-condition design has at most eight conditions");
    const json targets = j.value("targets", json::object());
    for (std::size_t k = 0; k < conditions.size(); ++k) {
        const json& c = conditions[k];
        if (!c.is_object() || !c.contains("source"))
            return R::failure("condition " + std::to_string(k + 1) + " needs a source");
        IlluminationCondition ic;
        ic.id = c.value("id", "condition-" + std::to_string(k + 1));
        ic.name = c.value("name", ic.id);
        ic.weight = c.value("weight", 1.0);
        if (!(ic.weight > 0) || !std::isfinite(ic.weight))
            return R::failure("condition '" + ic.id + "': its weight must be positive");
        for (const IlluminationCondition& other : s.conditions)
            if (other.id == ic.id)
                return R::failure("two conditions are called '" + ic.id + "'");
        json d = j;
        d.erase("conditions");
        d.erase("targets");
        d.erase("partition");
        d.erase("sweep");
        d.erase("joint");
        d.erase("format");
        d["source"] = c["source"];
        if (c.contains("distribution")) {
            d["distribution"] = c["distribution"];
        } else if (c.contains("target") && c["target"].is_string()) {
            const std::string name = c["target"].get<std::string>();
            if (!targets.is_object() || !targets.contains(name))
                return R::failure("condition '" + ic.id + "' names the target '" + name + "', which is not in \"targets\"");
            d["distribution"] = targets[name];
        } else {
            return R::failure("condition '" + ic.id + "' needs a distribution or the name of one of the targets");
        }
        d["id"] = s.id + "." + ic.id;
        d["name"] = ic.name;
        auto spec = DesignSpec::fromJson(d, baseDirectory);
        if (!spec)
            return R::failure("condition '" + ic.id + "': " + spec.message());
        s.conditions.push_back(ic);
        s.designs.push_back(spec.take());
    }
    const json partition = j.value("partition", json::object());
    s.axis = partition.is_object() ? partition.value("axis", std::string("auto")) : std::string("auto");
    if (s.axis != "auto" && s.axis != "x" && s.axis != "y")
        return R::failure("the partition's axis is auto, x or y");
    s.joint = j.value("joint", true);
    const json sweep = j.value("sweep", json::object());
    if (sweep.is_object()) {
        s.sweepSteps = sweep.value("steps", 25);
        s.sweepWide = sweep.value("wide", 3.0);
    }
    if (s.sweepSteps != 0 && (s.sweepSteps < 2 || s.sweepSteps > 400))
        return R::failure("the sweep has 0 (none) or 2 to 400 steps");
    if (!(s.sweepWide == 0 || (s.sweepWide >= 1 && s.sweepWide <= 8)))
        return R::failure("the sweep's wide view is 0 (none) or 1 to 8 times the window");
    return s;
}

Result<MultiConditionResult> runMultiConditionDesign(const MultiConditionSpec& specIn, const TraceControl& control)
{
    using R = Result<MultiConditionResult>;
    const auto start = std::chrono::steady_clock::now();
    MultiConditionResult out;
    out.spec = specIn;
    const MultiConditionSpec& spec = out.spec;
    const std::size_t K = spec.conditions.size();
    if (K < 2 || spec.designs.size() != K)
        return R::failure("a multi-condition design needs at least two conditions");
    const DesignSettings& st = spec.designs[0].settings;
    auto cancelled = [&]() { return control.cancelled && control.cancelled(); };

    // The whole element under each condition: the source fitted to it, the traces' settings.
    std::vector<DesignProblem> whole;
    for (std::size_t k = 0; k < K; ++k) {
        auto p = prepareDesign(spec.designs[k]);
        if (!p)
            return R::failure("condition '" + spec.conditions[k].id + "': " + p.message());
        whole.push_back(p.take());
    }
    const OpticalSurface& base = whole[0].base;
    const Vec3 u = base.axes().col(0), v = base.axes().col(1), w = base.axes().col(2);

    // The partition: along the axis the conditions' light differs most along, bands in proportion
    // to the weights, in the order of the light's direction along that axis.
    double spreadU = 0, spreadV = 0;
    for (std::size_t a = 0; a < K; ++a)
        for (std::size_t b = 0; b < K; ++b) {
            const Vec3 da = arrival(whole[a].spec.source, base.center()), db = arrival(whole[b].spec.source, base.center());
            spreadU = std::max(spreadU, std::abs((da - db).dot(u)));
            spreadV = std::max(spreadV, std::abs((da - db).dot(v)));
        }
    // The axis the conditions' light differs along: angles and the order of the conditions are
    // measured along it. The bands are laid along it unless the partition says otherwise: a seam
    // across the tilt the bands differ by leaves the smallest step.
    const Vec3 axisVec = spreadV > spreadU ? v : u;
    out.axis = spec.axis == "auto" ? (spreadV > spreadU ? "y" : "x") : spec.axis;
    const bool alongX = out.axis == "x";
    const Vec3 bandVec = alongX ? u : v;
    const double length = alongX ? base.width() : base.height();
    std::vector<std::size_t> order(K);
    for (std::size_t k = 0; k < K; ++k)
        order[k] = k;
    // Neighbouring bands serve neighbouring illuminations, so that the seams join the most alike
    // designs.
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return arrival(whole[a].spec.source, base.center()).dot(axisVec) < arrival(whole[b].spec.source, base.center()).dot(axisVec);
    });
    double weights = 0;
    for (const IlluminationCondition& c : spec.conditions)
        weights += c.weight;
    out.conditions.resize(K);
    double from = -0.5 * length;
    for (std::size_t r = 0; r < K; ++r) {
        const std::size_t k = order[r];
        ConditionOutcome& c = out.conditions[k];
        c.id = spec.conditions[k].id;
        c.name = spec.conditions[k].name;
        c.weight = spec.conditions[k].weight;
        c.share = c.weight / weights;
        c.bandFrom = from;
        c.bandTo = r + 1 == K ? 0.5 * length : from + c.share * length;
        from = c.bandTo;
        c.target = whole[k].target;
        c.angle = signedAngle(arrival(whole[k].spec.source, base.center()), w, axisVec);
    }

    // Each band's own design problem: the element cut to the band, the condition's light.
    std::vector<DesignProblem> bands;
    std::vector<DesignSpec> bandSpecs;
    for (std::size_t k = 0; k < K; ++k) {
        DesignSpec b = spec.designs[k];
        const double mid = 0.5 * (out.conditions[k].bandFrom + out.conditions[k].bandTo), size = out.conditions[k].bandTo - out.conditions[k].bandFrom;
        Vec3 center = Vec3::Zero();
        const json& c = b.element["center"];
        if (c.is_array() && c.size() == 3)
            center = Vec3(c[0].get<double>(), c[1].get<double>(), c[2].get<double>());
        center += mid * bandVec;
        b.element["center"] = {center.x(), center.y(), center.z()};
        b.element[alongX ? "width" : "height"] = size;
        bandSpecs.push_back(b);
        auto p = prepareDesign(b);
        if (!p)
            return R::failure("condition '" + spec.conditions[k].id + "', its band: " + p.message());
        bands.push_back(p.take());
    }

    // The shared face's node grid, and how a band's heights are put into it.
    const int NX = whole[0].surface.nodesX, NY = whole[0].surface.nodesY;
    auto assemble = [&](const std::vector<HeightField>& parts, double& seamStep) {
        HeightField f = HeightField::flat(NX, NY, base.width(), base.height());
        std::vector<double> offset(K, 0.0);
        seamStep = 0;
        // Match the bands' heights across each seam (a height field is fixed only up to a constant).
        for (std::size_t r = 0; r + 1 < K; ++r) {
            const std::size_t a = order[r], b = order[r + 1];
            const double seam = out.conditions[a].bandTo;
            const double midA = 0.5 * (out.conditions[a].bandFrom + out.conditions[a].bandTo);
            const double midB = 0.5 * (out.conditions[b].bandFrom + out.conditions[b].bandTo);
            const int m = 64;
            std::vector<double> diff(m);
            double mean = 0;
            for (int i = 0; i < m; ++i) {
                const double t = -0.5 * (alongX ? base.height() : base.width()) + (i + 0.5) * (alongX ? base.height() : base.width()) / m;
                const double ha = alongX ? parts[a].at(seam - midA, t) : parts[a].at(t, seam - midA);
                const double hb = alongX ? parts[b].at(seam - midB, t) : parts[b].at(t, seam - midB);
                diff[std::size_t(i)] = ha - hb;
                mean += (ha - hb) / m;
            }
            offset[b] = offset[a] + mean;
            for (double d : diff)
                seamStep = std::max(seamStep, std::abs(d - mean));
        }
        double low = 1e300;
        for (int j = 0; j < NY; ++j)
            for (int i = 0; i < NX; ++i) {
                const double x = -0.5 * base.width() + base.width() * i / (NX - 1), y = -0.5 * base.height() + base.height() * j / (NY - 1);
                const double s = alongX ? x : y;
                std::size_t k = order.back();
                for (std::size_t r = 0; r < K; ++r)
                    if (s < out.conditions[order[r]].bandTo) {
                        k = order[r];
                        break;
                    }
                const double mid = 0.5 * (out.conditions[k].bandFrom + out.conditions[k].bandTo);
                const double h = (alongX ? parts[k].at(x - mid, y) : parts[k].at(x, y - mid)) + offset[k];
                f.z[std::size_t(j) * NX + i] = h;
                low = std::min(low, h);
            }
        for (double& z : f.z)
            z -= low;
        return f;
    };

    auto traceOne = [&](OpticalScene sc) -> Result<TraceResult> {
        sc.settings = whole[0].trace;
        auto c = compile(sc);
        if (!c)
            return Result<TraceResult>::failure(c.message());
        TraceControl tc;
        tc.cancelled = control.cancelled;
        TraceResult t = trace(c.value(), tc);
        if (t.cancelled)
            return Result<TraceResult>::failure("cancelled");
        return t;
    };

    // The rounds.
    const int rounds = st.corrections + 1;
    const double totalSteps = double(rounds) + 1.0 + (spec.sweepSteps > 0 ? 1.0 : 0.0);
    auto progress = [&](double f) {
        if (control.progress)
            control.progress(std::clamp(f / totalSteps, 0.0, 1.0));
    };
    std::vector<Raster> effective(K);
    for (std::size_t k = 0; k < K; ++k)
        effective[k] = out.conditions[k].target.raster();
    std::vector<HeightField> previous(K);
    double bestScore = -1e300;
    std::vector<DesignResult> separate(K);
    for (int round = 0; round < rounds; ++round) {
        if (cancelled())
            return R::failure("cancelled");
        const auto t1 = std::chrono::steady_clock::now();
        std::vector<HeightField> parts(K);
        json bandsJson = json::array();
        for (std::size_t k = 0; k < K; ++k) {
            if (spec.joint) {
                auto r = designRound(bands[k], effective[k], round > 0 ? &previous[k] : nullptr, control.cancelled);
                if (!r)
                    return R::failure("condition '" + spec.conditions[k].id + "': " + r.message());
                parts[k] = r.value().surface.field;
                bandsJson.push_back({{"transport", r.value().map.summary()}, {"surface", r.value().surface.summary()}});
            } else {
                // Separately: the band designed alone, its corrections from its own traces.
                DesignSpec b = bandSpecs[k];
                b.settings.corrections = round;
                auto r = runDesign(b, TraceControl{control.cancelled, {}});
                if (!r)
                    return R::failure("condition '" + spec.conditions[k].id + "': " + r.message());
                separate[k] = r.take();
                parts[k] = separate[k].surface.field;
                bandsJson.push_back({{"surface", separate[k].surface.summary()}, {"aloneMetrics", separate[k].finalMetrics.toJson()}});
            }
            previous[k] = parts[k];
        }
        double seamStep = 0;
        HeightField field = assemble(parts, seamStep);
        std::vector<TraceResult> traces(K);
        std::vector<Raster> rasters(K);
        std::vector<ImageComparison> metrics(K);
        std::vector<double> eff(K), scores(K);
        double combined = 0;
        json conds = json::array();
        for (std::size_t k = 0; k < K; ++k) {
            auto t = traceOne(whole[k].spec.scene(&field));
            if (!t)
                return R::failure(t.message());
            traces[k] = t.take();
            rasters[k] = irradianceRaster(traces[k], whole[k].spec.target.id);
            metrics[k] = compareImages(rasters[k], out.conditions[k].target.raster(), out.conditions[k].target.mask);
            eff[k] = traces[k].ledger.incident > 0 ? powerOn(traces[k], whole[k].spec.target.id) / traces[k].ledger.incident : 0.0;
            scores[k] = designScore(st, metrics[k], eff[k]);
            combined += out.conditions[k].weight * scores[k] / weights;
            conds.push_back({{"id", out.conditions[k].id}, {"metrics", metrics[k].toJson()}, {"efficiency", eff[k]}, {"score", scores[k]}});
        }
        out.rounds.push_back({{"round", round},
                              {"bands", bandsJson},
                              {"conditions", conds},
                              {"score", combined},
                              {"seamStep", seamStep},
                              {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count()}});
        if (round == 0)
            out.firstScore = combined;
        if (combined > bestScore) {
            bestScore = combined;
            out.best = round;
            out.score = combined;
            out.field = field;
            out.seamStep = seamStep;
            for (std::size_t k = 0; k < K; ++k) {
                ConditionOutcome& c = out.conditions[k];
                c.scene = whole[k].spec.scene(&out.field);
                c.scene.settings = whole[0].trace;
                c.trace = traces[k];
                c.raster = rasters[k];
                c.metrics = metrics[k];
                c.efficiency = eff[k];
                c.score = scores[k];
            }
        }
        progress(round + 1.0);
        if (spec.joint && round + 1 < rounds)
            for (std::size_t k = 0; k < K; ++k)
                correctDistribution(effective[k], out.conditions[k].target.raster(), rasters[k], st.correctionGamma);
    }

    // The separation: each picture against every target, and the targets against each other.
    out.separation.assign(K, std::vector<double>(K, 0.0));
    out.targetSimilarity.assign(K, std::vector<double>(K, 0.0));
    for (std::size_t a = 0; a < K; ++a)
        for (std::size_t b = 0; b < K; ++b) {
            out.separation[a][b] = compareImages(out.conditions[a].raster, out.conditions[b].target.raster()).ncc;
            out.targetSimilarity[a][b] = compareImages(out.conditions[a].target.raster(), out.conditions[b].target.raster()).ncc;
        }
    for (std::size_t k = 0; k < K; ++k)
        out.conditions[k].ncc = out.separation[k];
    // Cross-talk: the share of the window's power that came through the condition's own band, by
    // lighting only that band with the same irradiance (collimated light only).
    for (std::size_t k = 0; k < K; ++k) {
        const OpticalSource& full = whole[k].spec.source;
        const OpticalSource& band = bands[k].spec.source;
        if (!collimatedKind(full.kind) || full.kind == SourceKind::Laser)
            continue;
        OpticalScene sc = out.conditions[k].scene;
        sc.sources = {band};
        auto t = traceOne(sc);
        if (!t)
            return R::failure(t.message());
        const double fullArea = full.apertureWidth * full.apertureHeight, bandArea = band.apertureWidth * band.apertureHeight;
        const double inWindow = powerOn(out.conditions[k].trace, whole[k].spec.target.id);
        const double own = powerOn(t.value(), whole[k].spec.target.id) * (fullArea > 0 ? bandArea / fullArea : 0.0) * full.power / std::max(band.power, 1e-300);
        out.conditions[k].ownFraction = inWindow > 0 ? std::min(1.0, own / inWindow) : 0.0;
    }
    progress(rounds + 1.0);

    // The transitions: the light moved from each condition to the next.
    if (spec.sweepSteps > 0) {
        for (int s = 0; s < spec.sweepSteps; ++s) {
            if (cancelled())
                return R::failure("cancelled");
            const double position = double(K - 1) * s / (spec.sweepSteps - 1);
            // In the conditions' own order, as the positions are documented.
            const std::size_t a = std::min<std::size_t>(std::size_t(position), K - 2);
            const std::size_t b = a + 1;
            const double f = position - std::min<double>(std::floor(position), double(K - 2));
            DesignSpec d = spec.designs[a];
            const OpticalSource& sa = spec.designs[a].source;
            const OpticalSource& sb = spec.designs[b].source;
            if (collimatedKind(sa.kind) && collimatedKind(sb.kind))
                d.source.direction = slerp(sa.direction, sb.direction, f);
            else if (sa.kind == sb.kind)
                d.source.position = (1 - f) * sa.position + f * sb.position;
            else
                continue;
            auto p = prepareDesign(d);
            if (!p)
                return R::failure("the transition: " + p.message());
            OpticalScene sc = p.value().spec.scene(&out.field);
            const OpticalTarget window = sc.targets.front();
            if (spec.sweepWide >= 1) {
                OpticalTarget wide = window;
                wide.id = "wide";
                wide.absorbs = false;
                wide.surface = OpticalSurface::plane(window.surface.center() + 1e-6 * window.surface.normal(), window.surface.normal(),
                                                     window.surface.up(), spec.sweepWide * window.surface.width(),
                                                     spec.sweepWide * window.surface.height());
                wide.nx = std::min(384, int(std::lround(window.nx * spec.sweepWide)));
                wide.ny = std::min(384, int(std::lround(window.ny * spec.sweepWide)));
                sc.targets.insert(sc.targets.begin(), wide);
            }
            auto t = traceOne(sc);
            if (!t)
                return R::failure(t.message());
            TransitionFrame fr;
            fr.position = double(s) * (K - 1) / (spec.sweepSteps - 1);
            fr.angle = signedAngle(arrival(p.value().spec.source, base.center()), w, axisVec);
            fr.window = irradianceRaster(t.value(), window.id);
            if (spec.sweepWide >= 1)
                fr.wide = irradianceRaster(t.value(), "wide");
            fr.efficiency = t.value().ledger.incident > 0 ? powerOn(t.value(), window.id) / t.value().ledger.incident : 0.0;
            double bestNcc = -2;
            for (std::size_t k = 0; k < K; ++k) {
                fr.ncc.push_back(compareImages(fr.window, out.conditions[k].target.raster()).ncc);
                if (fr.ncc.back() > bestNcc) {
                    bestNcc = fr.ncc.back();
                    fr.nearest = int(k);
                }
            }
            out.sweep.push_back(std::move(fr));
            progress(rounds + 1.0 + double(s + 1) / spec.sweepSteps);
        }
    }

    // The shared surface.
    out.sag = out.field.maxZ() - out.field.minZ();
    {
        const double dx = base.width() / (NX - 1), dy = base.height() / (NY - 1);
        for (int j = 0; j < NY; ++j)
            for (int i = 0; i < NX; ++i) {
                double gx, gy;
                out.field.gradient(-0.5 * base.width() + i * dx, -0.5 * base.height() + j * dy, gx, gy);
                out.maxSlope = std::max(out.maxSlope, std::hypot(gx, gy));
            }
    }

    // The report.
    json conditionsJson = json::array();
    for (std::size_t k = 0; k < K; ++k) {
        const ConditionOutcome& c = out.conditions[k];
        conditionsJson.push_back({{"id", c.id},
                                  {"name", c.name},
                                  {"weight", c.weight},
                                  {"share", c.share},
                                  {"band", {c.bandFrom, c.bandTo}},
                                  {"source", whole[k].spec.source.toJson()},
                                  {"sourceModel", whole[k].spec.source.model()},
                                  {"angle", c.angle},
                                  {"target", c.target.description},
                                  {"metrics", c.metrics.toJson()},
                                  {"efficiency", c.efficiency},
                                  {"ownFraction", c.ownFraction < 0 ? json(nullptr) : json(c.ownFraction)},
                                  {"ncc", c.ncc},
                                  {"score", c.score},
                                  {"ledger", c.trace.ledger.toJson()}});
    }
    // How many cells across the window the source allows (collimated sources with an angular size).
    json resolution = json::array();
    for (std::size_t r = 0; r + 1 < K; ++r) {
        const OpticalSource& a = whole[order[r]].spec.source;
        const OpticalSource& b = whole[order[r + 1]].spec.source;
        const double dt = std::abs(std::tan(out.conditions[order[r + 1]].angle) - std::tan(out.conditions[order[r]].angle));
        const double alpha = a.kind == SourceKind::Sun ? std::max(a.angularRadius, b.angularRadius) : 0.0;
        resolution.push_back({{"between", {out.conditions[order[r]].id, out.conditions[order[r + 1]].id}},
                              {"deltaTan", dt},
                              {"sourceAngularDiameter", 2 * alpha},
                              {"resolvableCells", alpha > 0 ? json(dt / (2 * alpha)) : json(nullptr)}});
    }
    json sweepJson = json::array();
    for (const TransitionFrame& f : out.sweep)
        sweepJson.push_back({{"position", f.position}, {"angle", f.angle}, {"ncc", f.ncc}, {"nearest", f.nearest}, {"efficiency", f.efficiency}});
    double diagonal = 0, offDiagonal = -2;
    for (std::size_t a = 0; a < K; ++a) {
        diagonal += out.separation[a][a] / K;
        for (std::size_t b = 0; b < K; ++b)
            if (a != b)
                offDiagonal = std::max(offDiagonal, out.separation[a][b]);
    }
    out.report = {{"format", "resonant.multi-condition-report"},
                  {"version", 1},
                  {"design", spec.id},
                  {"name", spec.name},
                  {"kind", spec.designs[0].reflective ? "reflective" : "refractive"},
                  {"joint", spec.joint},
                  {"method",
                   {{"partition", "the aperture in bands along the element's " + out.axis + " axis, one per condition, in proportion to the weights"},
                    {"conditionAxis", axisVec.isApprox(u) ? "x" : "y"},
                    {"design", "each band by optimal transport and surface construction for its condition (CausticDesign)"},
                    {"optimization", spec.joint ? "joint: every round traces the one assembled element under every condition; each condition's "
                                                  "error, cross-talk included, corrects its band"
                                                : "separate: each band corrected by tracing it alone"},
                    {"seams", "the bands' heights matched across each seam by a constant; the step left is reported"},
                    {"score", "the weights' mean of each condition's score (the settings' weighting)"}}},
                  {"conditions", conditionsJson},
                  {"separation",
                   {{"matrix", out.separation},
                    {"targets", out.targetSimilarity},
                    {"meanDiagonal", diagonal},
                    {"largestOffDiagonal", offDiagonal},
                    {"statement", "row: the light of one condition; column: a target. The diagonal is each picture against its own target."}}},
                  {"resolution", resolution},
                  {"element", {{"nodes", {NX, NY}}, {"sag", out.sag}, {"maxSlope", out.maxSlope}, {"seamStep", out.seamStep}}},
                  {"rounds", out.rounds},
                  {"best", out.best},
                  {"score", out.score},
                  {"firstScore", out.firstScore},
                  {"sweep", sweepJson},
                  {"settings", st.toJson()},
                  {"limitations",
                   json::array({geometricOpticsStatement(),
                                "Every picture is the one element traced under that light: nothing is swapped or drawn.",
                                "A window holds at most about delta tan(theta) / (source angular diameter) resolvable cells across; "
                                "nearer conditions or a larger source blur the pictures or let them overlap.",
                                "Each picture gets only its band's share of the light, and the light of the other bands that falls in the "
                                "window (cross-talk) lowers its contrast.",
                                "The seams between bands are steps in the surface; light crossing them is scattered.",
                                "Manufacturing (tolerances, tooling, polishing) is out of scope (RES-COPT-009)."})},
                  {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()}};
    if (control.progress)
        control.progress(1.0);
    return out;
}

Status writeMultiConditionOutputs(const MultiConditionResult& r, const std::string& folder)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec)
        return Status::failure("cannot create '" + folder + "'");
    auto path = [&](const std::string& name) { return (fs::path(folder) / name).string(); };
    for (const ConditionOutcome& c : r.conditions) {
        const Raster T = c.target.raster();
        double sumT = 0, sumR = 0, white = 0;
        for (std::size_t k = 0; k < T.v.size(); ++k) {
            sumT += T.v[k];
            sumR += c.raster.v[k];
            white = std::max(white, T.v[k]);
        }
        Raster shown = c.raster;
        for (double& x : shown.v)
            x *= sumR > 0 ? sumT / sumR : 0.0;
        if (auto s = writeGrayPng(path("target-" + c.id + ".png"), T, white); !s)
            return s;
        if (auto s = writeGrayPng(path("lit-" + c.id + ".png"), shown, white); !s)
            return s;
    }
    for (std::size_t i = 0; i < r.sweep.size(); ++i) {
        const Raster& pic = r.sweep[i].wide.nx > 0 ? r.sweep[i].wide : r.sweep[i].window;
        double peak = 0;
        for (double x : pic.v)
            peak = std::max(peak, x);
        char name[32];
        std::snprintf(name, sizeof name, "sweep-%02zu.png", i);
        if (auto s = writeGrayPng(path(name), pic, peak > 0 ? 0.6 * peak : 1.0); !s)
            return s;
    }
    Raster heights(r.field.nx, r.field.ny);
    heights.v = r.field.z;
    if (auto s = writeGrayPng(path("surface.png"), heights, r.field.maxZ() > 0 ? r.field.maxZ() : 1.0); !s)
        return s;
    std::ofstream f(path("report.json"));
    if (!f)
        return Status::failure("cannot write the report in '" + folder + "'");
    f << r.report.dump(1) << "\n";
    return Status::success();
}

}  // namespace resonant::optics
