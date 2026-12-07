#include "fabrication/Replication.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::fabrication {

namespace {

using json = nlohmann::json;
constexpr double kPi = 3.141592653589793238462643383280;

std::string micro(double metres)
{
    char b[48];
    std::snprintf(b, sizeof b, "%.3g µm", metres * 1e6);
    return b;
}

std::string percent(double fraction)
{
    char b[48];
    std::snprintf(b, sizeof b, "%.2f %%", fraction * 100.0);
    return b;
}

double depthShrink(const ReplicationStep& s)
{
    return s.depthShrinkage >= 0.0 ? s.depthShrinkage : s.shrinkage;
}

std::pair<double, double> range(const MicroRelief& r)
{
    const auto [lo, hi] = std::minmax_element(r.height.begin(), r.height.end());
    return {*lo, *hi};
}

void invert(MicroRelief& r)
{
    const auto [lo, hi] = range(r);
    for (double& h : r.height)
        h = hi + lo - h;
    for (double& l : r.levels)
        l = hi + lo - l;
    std::sort(r.levels.begin(), r.levels.end());
}

void scale(MicroRelief& r, double lateral, double depth)
{
    const double lo = range(r).first;
    r.dx *= lateral;
    r.dy *= lateral;
    for (double& h : r.height)
        h = lo + (h - lo) * depth;
    for (double& l : r.levels)
        l = lo + (l - lo) * depth;
}

// A run of samples of one height along a row (rows) or a column, bounded on both sides.
struct Run {
    std::size_t line = 0, start = 0, end = 0;
    double height = 0.0, before = 0.0, after = 0.0;
    bool raised() const { return height > before && height > after; }
    bool sunken() const { return height < before && height < after; }
};

template <class Fn>
void forEachRun(const MicroRelief& r, bool rows, double tolerance, Fn fn)
{
    const std::size_t lines = rows ? r.ny : r.nx, length = rows ? r.nx : r.ny;
    for (std::size_t line = 0; line < lines; ++line) {
        auto at = [&](std::size_t k) { return rows ? r.height[k + r.nx * line] : r.height[line + r.nx * k]; };
        std::size_t start = 0;
        while (start < length) {
            std::size_t end = start + 1;
            while (end < length && std::abs(at(end) - at(start)) <= tolerance)
                ++end;
            if (start > 0 && end < length)
                fn(Run{line, start, end, at(start), at(start - 1), at(end)});
            start = end;
        }
    }
}

// The centre of a run in the relief's coordinates.
std::pair<double, double> centre(const MicroRelief& r, bool rows, const Run& run)
{
    const double mid = 0.5 * static_cast<double>(run.start + run.end - 1);
    const double along = (mid - static_cast<double>((rows ? r.nx : r.ny) / 2)) * (rows ? r.dx : r.dy);
    const double across = rows ? r.y(run.line) : r.x(run.line);
    return rows ? std::make_pair(along, across) : std::make_pair(across, along);
}

// A binary copy of a continuous relief, split at its mid-depth, so that its features are runs.
MicroRelief runsOf(const MicroRelief& r)
{
    if (r.levels.size() >= 2)
        return r;
    MicroRelief b = r;
    const auto [lo, hi] = range(r);
    const double mid = 0.5 * (lo + hi);
    for (double& h : b.height)
        h = h >= mid ? hi : lo;
    b.levels = {lo, hi};
    return b;
}

// Runs narrower than `resolution` take their neighbours' height; returns how many, and the first.
std::size_t closeRuns(MicroRelief& r, double resolution, ReplicationWarning& w)
{
    std::size_t closed = 0;
    const double tolerance = 1e-12;
    for (bool rows : {true, false}) {
        std::vector<std::pair<Run, double>> fills;
        forEachRun(r, rows, tolerance, [&](const Run& run) {
            const double width = static_cast<double>(run.end - run.start) * (rows ? r.dx : r.dy);
            if (width < resolution * (1.0 - 1e-9) && (run.raised() || run.sunken()))
                fills.push_back({run, run.raised() ? std::max(run.before, run.after) : std::min(run.before, run.after)});
        });
        for (const auto& [run, fill] : fills) {
            if (!w.located) {
                const auto [x, y] = centre(r, rows, run);
                w.x = x;
                w.y = y;
                w.located = true;
            }
            for (std::size_t k = run.start; k < run.end; ++k)
                (rows ? r.height[k + r.nx * run.line] : r.height[run.line + r.nx * k]) = fill;
        }
        closed += fills.size();
    }
    return closed;
}

// A moving average over `n` samples along each axis.
void smooth(MicroRelief& r, int wx, int wy)
{
    auto pass = [&](bool rows, int w) {
        if (w < 2)
            return;
        std::vector<double> out(r.height.size());
        const std::size_t lines = rows ? r.ny : r.nx, length = rows ? r.nx : r.ny;
        for (std::size_t line = 0; line < lines; ++line)
            for (std::size_t k = 0; k < length; ++k) {
                double sum = 0.0;
                int count = 0;
                for (int d = -w / 2; d <= (w - 1) / 2; ++d) {
                    const long kk = static_cast<long>(k) + d;
                    if (kk < 0 || kk >= static_cast<long>(length))
                        continue;
                    const std::size_t u = static_cast<std::size_t>(kk);
                    sum += rows ? r.height[u + r.nx * line] : r.height[line + r.nx * u];
                    ++count;
                }
                (rows ? out[k + r.nx * line] : out[line + r.nx * k]) = sum / count;
            }
        r.height.swap(out);
    };
    pass(true, wx);
    pass(false, wy);
}

json warningJson(const ReplicationWarning& w)
{
    json j = {{"id", w.id}, {"message", w.message}, {"count", w.count}};
    if (w.located)
        j["location"] = {{"x", w.x}, {"y", w.y}};
    return j;
}

json reliefJson(const MicroRelief& r)
{
    return {{"nx", r.nx}, {"ny", r.ny}, {"dx", r.dx}, {"dy", r.dy}, {"levels", r.levels}, {"height", r.height}};
}

ReplicationStep step(const char* kind, const char* label, const char* material, double shrinkage, double rounding, double resolution,
                     bool rigid, double depthShrinkage = -1.0)
{
    ReplicationStep s;
    s.kind = kind;
    s.label = label;
    s.material = material;
    s.shrinkage = shrinkage;
    s.depthShrinkage = depthShrinkage;
    s.roundingRadius = rounding;
    s.resolution = resolution;
    s.rigid = rigid;
    s.basis = "nominal";
    s.source = "generic replication template: an order of magnitude, not a measurement of any material or batch";
    return s;
}

}  // namespace

json ReplicationChain::toJson() const
{
    json list = json::array();
    for (const ReplicationStep& s : steps)
        list.push_back({{"kind", s.kind},
                        {"label", s.label},
                        {"material", s.material},
                        {"shrinkage", s.shrinkage},
                        {"depthShrinkage", s.depthShrinkage},
                        {"roundingRadius", s.roundingRadius},
                        {"resolution", s.resolution},
                        {"rigid", s.rigid},
                        {"basis", s.basis},
                        {"source", s.source}});
    return {{"id", id},
            {"name", name},
            {"description", description},
            {"start", start},
            {"steps", list},
            {"maxAspectRatio", maxAspectRatio},
            {"minDraft", minDraft},
            {"limitations", limitations}};
}

Result<ReplicationChain> replicationChainFromJson(const json& j)
{
    using R = Result<ReplicationChain>;
    if (!j.is_object())
        return R::failure("a replication chain is a JSON object");
    ReplicationChain c;
    try {
        c.id = j.value("id", std::string());
        c.name = j.value("name", c.id);
        c.description = j.value("description", std::string());
        c.start = j.value("start", std::string("master"));
        c.maxAspectRatio = j.value("maxAspectRatio", 0.0);
        c.minDraft = j.value("minDraft", 0.0);
        c.limitations = j.value("limitations", std::vector<std::string>());
        if (!j.contains("steps") || !j["steps"].is_array())
            return R::failure("a replication chain lists its steps");
        for (const json& s : j["steps"]) {
            ReplicationStep st;
            st.kind = s.value("kind", std::string("mold"));
            st.label = s.value("label", st.kind);
            st.material = s.value("material", std::string());
            st.shrinkage = s.value("shrinkage", 0.0);
            st.depthShrinkage = s.value("depthShrinkage", -1.0);
            st.roundingRadius = s.value("roundingRadius", 0.0);
            st.resolution = s.value("resolution", 0.0);
            st.rigid = s.value("rigid", false);
            st.basis = s.value("basis", std::string("nominal"));
            st.source = s.value("source", std::string());
            c.steps.push_back(st);
        }
    } catch (const json::exception& e) {
        return R::failure(std::string("a replication chain field has the wrong type: ") + e.what());
    }
    if (Status v = validateReplicationChain(c); !v)
        return R::failure(v.message());
    return c;
}

Status validateReplicationChain(const ReplicationChain& c)
{
    if (c.id.empty())
        return Status::failure("a replication chain needs an id");
    if (c.start != "master" && c.start != "negative-mold")
        return Status::failure("a chain starts from a master or a negative-mold");
    if (c.steps.empty())
        return Status::failure("a replication chain has at least one step");
    if (!(c.maxAspectRatio >= 0.0) || !(c.minDraft >= 0.0) || c.minDraft >= 0.5 * kPi)
        return Status::failure("the aspect ratio is not negative and the draft lies in [0, 90°)");
    std::string expected = c.start == "master" ? "mold" : "cast";
    for (const ReplicationStep& s : c.steps) {
        if (s.kind != "mold" && s.kind != "cast")
            return Status::failure("a step is a mold or a cast");
        if (s.kind != expected)
            return Status::failure("the steps alternate: after a " + std::string(expected == "mold" ? "positive part" : "mold") + " comes a " +
                                   expected + ", not a " + s.kind);
        expected = expected == "mold" ? "cast" : "mold";
        if (!(s.shrinkage >= 0.0 && s.shrinkage < 0.5) || !(depthShrink(s) >= 0.0 && depthShrink(s) < 0.5))
            return Status::failure("a step's shrinkage lies in [0, 0.5)");
        if (!(s.roundingRadius >= 0.0) || !(s.resolution >= 0.0) || !std::isfinite(s.roundingRadius) || !std::isfinite(s.resolution))
            return Status::failure("a step's rounding and resolution are finite and not negative");
        if (s.basis != "nominal" && s.basis != "demonstrated")
            return Status::failure("a step's values are nominal or demonstrated");
    }
    if (c.steps.back().kind != "cast")
        return Status::failure("a chain ends with a cast: its copy has the optic's polarity");
    return Status::success();
}

const std::vector<ReplicationChain>& replicationChains()
{
    static const std::vector<ReplicationChain> list = [] {
        const std::string generic = "Generic template: nominal orders of magnitude of the materials, not a measurement; characterize the "
                                    "chain with test structures before relying on it.";
        const std::string limit = "A conventional silicone mold or casting resin does not reproduce every diffractive structure: "
                                  "sub-micrometre features and deep, narrow grooves need a process qualified for them.";
        std::vector<ReplicationChain> l;
        ReplicationChain c;
        c.id = "pdms-polyurethane";
        c.name = "Silicone (PDMS) mold, polyurethane cast";
        c.description = "A flexible silicone mold taken from the master; copies cast in a polyurethane resin.";
        c.steps = {step("mold", "Silicone mold", "PDMS silicone", 0.01, 0.1e-6, 0.5e-6, false),
                   step("cast", "Polyurethane cast", "polyurethane", 0.005, 0.2e-6, 1e-6, true)};
        c.maxAspectRatio = 2.0;
        c.minDraft = 0.0;
        c.limitations = {generic, limit};
        l.push_back(c);
        c = {};
        c.id = "pdms-uv-resin";
        c.name = "Silicone (PDMS) mold, UV-curing resin cast";
        c.description = "A silicone mold; copies cured in a UV resin on a glass or polymer substrate (thin replicated layers).";
        c.steps = {step("mold", "Silicone mold", "PDMS silicone", 0.01, 0.1e-6, 0.5e-6, false),
                   step("cast", "UV resin cast", "UV-curing resin", 0.02, 0.1e-6, 0.5e-6, true, 0.04)};
        c.maxAspectRatio = 2.0;
        c.limitations = {generic, limit, "UV resins shrink more in depth than across: the depth is reduced more than the period."};
        l.push_back(c);
        c = {};
        c.id = "epoxy-epoxy";
        c.name = "Epoxy mold, epoxy cast (rigid)";
        c.description = "A rigid epoxy mold and epoxy copies: dimensionally stable, but every wall needs draft to demold.";
        c.steps = {step("mold", "Epoxy mold", "epoxy", 0.005, 0.2e-6, 1e-6, true), step("cast", "Epoxy cast", "epoxy", 0.005, 0.2e-6, 1e-6, true)};
        c.maxAspectRatio = 1.0;
        c.minDraft = 3.0 * kPi / 180.0;
        c.limitations = {generic, limit, "Rigid: vertical walls bind in the mold; a release agent and draft are needed."};
        l.push_back(c);
        c = {};
        c.id = "negative-mold-silicone";
        c.name = "Negative mold made directly, silicone cast";
        c.description = "The made part is itself the mold (the optic's relief inverted); the copies are cast in silicone.";
        c.start = "negative-mold";
        c.steps = {step("cast", "Silicone cast", "PDMS silicone", 0.01, 0.1e-6, 0.5e-6, false)};
        c.maxAspectRatio = 3.0;
        c.limitations = {generic, limit, "The made part carries the optic's relief inverted: make the precompensated negative."};
        l.push_back(c);
        return l;
    }();
    return list;
}

const ReplicationChain* findReplicationChain(const std::vector<ReplicationChain>& chains, const std::string& id)
{
    for (const ReplicationChain& c : chains)
        if (c.id == id)
            return &c;
    return nullptr;
}

json ReplicationResult::toJson(bool withReliefs) const
{
    json st = json::array();
    for (const ReplicationStage& s : stages) {
        json j = {{"label", s.label}, {"inverted", s.inverted}, {"changes", s.changes}, {"inspection", inspectRelief(s.relief).toJson()}};
        if (withReliefs)
            j["relief"] = reliefJson(s.relief);
        st.push_back(j);
    }
    json w = json::array();
    for (const ReplicationWarning& x : warnings)
        w.push_back(warningJson(x));
    return {{"chain", chain},
            {"stages", st},
            {"lateralScale", lateralScale},
            {"depthScale", depthScale},
            {"inverted", inverted},
            {"warnings", w},
            {"statements", statements},
            {"classification", classification},
            {"summary", summary}};
}

Result<ReplicationResult> replicate(const MicroRelief& made, const ReplicationChain& chain, double period, double wavelength)
{
    using R = Result<ReplicationResult>;
    if (Status v = validateRelief(made); !v)
        return R::failure(v.message());
    if (Status v = validateReplicationChain(chain); !v)
        return R::failure(v.message());
    ReplicationResult out;
    out.chain = chain.id;
    out.stages.push_back({chain.start == "master" ? "Master (the part made)" : "Negative mold (the part made)", made, chain.start == "negative-mold", {}});

    // Demolding: the features whose depth over width exceeds what demolds, on the part made (a
    // narrow groove in it is a narrow ridge in its mold).
    if (chain.maxAspectRatio > 0.0) {
        const MicroRelief b = runsOf(made);
        ReplicationWarning w;
        w.id = "aspect-ratio";
        double worst = 0.0;
        for (bool rows : {true, false})
            forEachRun(b, rows, 1e-12, [&](const Run& run) {
                if (!(run.raised() || run.sunken()))
                    return;
                const double width = static_cast<double>(run.end - run.start) * (rows ? b.dx : b.dy);
                const double height = std::max(std::abs(run.height - run.before), std::abs(run.height - run.after));
                const double ratio = height / width;
                if (ratio > chain.maxAspectRatio * (1.0 + 1e-9)) {
                    ++w.count;
                    if (ratio > worst) {
                        worst = ratio;
                        const auto [x, y] = centre(b, rows, run);
                        w.x = x;
                        w.y = y;
                        w.located = true;
                    }
                }
            });
        if (w.count) {
            char m[240];
            std::snprintf(m, sizeof m,
                          "%zu features are deeper than %.2g times their width (the worst %.2g:1): they do not come out of the mold "
                          "intact",
                          w.count, chain.maxAspectRatio, worst);
            w.message = m;
            out.warnings.push_back(w);
        }
    }

    MicroRelief r = made;
    bool inverted = false;
    for (const ReplicationStep& s : chain.steps) {
        ReplicationStage stage;
        stage.label = s.label + (s.material.empty() ? std::string() : " (" + s.material + ")");
        // A rigid step demolds only walls with draft.
        if (s.rigid && chain.minDraft > 0.0) {
            const auto [lo, hi] = range(r);
            const double depth = hi - lo, limit = 0.5 * kPi - chain.minDraft;
            ReplicationWarning w;
            w.id = "draft";
            const bool stepped = r.levels.size() >= 2;
            for (bool rows : {true, false}) {
                const std::size_t lines = rows ? r.ny : r.nx, length = rows ? r.nx : r.ny;
                const double pitch = rows ? r.dx : r.dy;
                for (std::size_t line = 0; line < lines; ++line)
                    for (std::size_t k = 1; k < length; ++k) {
                        const double a = rows ? r.height[k - 1 + r.nx * line] : r.height[line + r.nx * (k - 1)];
                        const double b = rows ? r.height[k + r.nx * line] : r.height[line + r.nx * k];
                        const double rise = std::abs(b - a);
                        if (rise <= 0.01 * depth)
                            continue;
                        const double wall = stepped ? 0.5 * kPi : std::atan(rise / pitch);
                        if (wall > limit) {
                            if (!w.located) {
                                const double along = (static_cast<double>(k) - 0.5 - static_cast<double>(length / 2)) * pitch;
                                w.x = rows ? along : r.x(line);
                                w.y = rows ? r.y(line) : along;
                                w.located = true;
                            }
                            ++w.count;
                        }
                    }
            }
            if (w.count) {
                char m[260];
                std::snprintf(m, sizeof m,
                              "%s: %zu wall samples are steeper than the %.1f° of draft a rigid %s needs: demolding may damage them "
                              "(a release agent, or a flexible mold, helps)",
                              s.label.c_str(), w.count, chain.minDraft * 180.0 / kPi, s.kind.c_str());
                w.message = m;
                out.warnings.push_back(w);
            }
        }
        invert(r);
        inverted = !inverted;
        stage.changes.push_back(s.kind == "mold" ? "taken as a mold: the relief inverted" : "cast in the mold: the relief inverted back");
        if (s.resolution > 0.0) {
            ReplicationWarning w;
            w.id = "resolution";
            const std::size_t n = closeRuns(r, s.resolution, w);
            if (n) {
                w.count = n;
                w.message = s.label + ": " + std::to_string(n) + " features or gaps narrower than the " + micro(s.resolution) +
                            " it reproduces are lost";
                out.warnings.push_back(w);
                stage.changes.push_back(std::to_string(n) + " runs narrower than " + micro(s.resolution) + " filled");
            }
        }
        if (s.roundingRadius > 0.0) {
            const int wx = static_cast<int>(std::lround(2.0 * s.roundingRadius / r.dx));
            const int wy = static_cast<int>(std::lround(2.0 * s.roundingRadius / r.dy));
            if (wx >= 2 || wy >= 2) {
                smooth(r, wx, wy);
                r.levels.clear();
                stage.changes.push_back("corners rounded to " + micro(s.roundingRadius) + " (a moving average over twice the radius)");
            } else {
                ReplicationWarning w;
                w.id = "rounding-unresolved";
                w.message = s.label + ": its corner rounding (" + micro(s.roundingRadius) + ") is finer than the relief's sampling (" +
                            micro(std::max(r.dx, r.dy)) + "): not modelled on this grid";
                bool seen = false;
                for (const ReplicationWarning& x : out.warnings)
                    seen = seen || (x.id == w.id && x.message == w.message);
                if (!seen)
                    out.warnings.push_back(w);
            }
        }
        if (s.shrinkage > 0.0 || depthShrink(s) > 0.0) {
            scale(r, 1.0 - s.shrinkage, 1.0 - depthShrink(s));
            out.lateralScale *= 1.0 - s.shrinkage;
            out.depthScale *= 1.0 - depthShrink(s);
            stage.changes.push_back("shrinks " + percent(s.shrinkage) + " across and " + percent(depthShrink(s)) + " in depth");
        }
        stage.relief = r;
        stage.inverted = chain.start == "master" ? inverted : !inverted;
        out.stages.push_back(stage);
    }
    out.copy = r;
    out.copy.name = made.name + " (copy)";
    out.inverted = inverted;

    char b[320];
    std::snprintf(b, sizeof b, "The copy is %.3f%% of the part made across and %.3f%% in depth.", 100.0 * out.lateralScale,
                  100.0 * out.depthScale);
    out.statements.push_back(b);
    if (period > 0.0) {
        const double copied = period * out.lateralScale;
        std::snprintf(b, sizeof b, "A period of %s becomes %s.", micro(period).c_str(), micro(copied).c_str());
        out.statements.push_back(b);
        if (wavelength > 0.0) {
            const double s0 = wavelength / period, s1 = wavelength / copied;
            if (s0 < 1.0 && s1 < 1.0)
                std::snprintf(b, sizeof b,
                              "At %.0f nm the first order moves from %.3f° to %.3f° (sin θ' = sin θ / %.4f); the phase depth scales by "
                              "%.4f.",
                              wavelength * 1e9, std::asin(s0) * 180.0 / kPi, std::asin(s1) * 180.0 / kPi, out.lateralScale, out.depthScale);
            else
                std::snprintf(b, sizeof b, "At %.0f nm the first order is evanescent for the %s period.", wavelength * 1e9,
                              s0 >= 1.0 ? "design's" : "copy's");
            out.statements.push_back(b);
        }
    }
    out.statements.push_back("A height map has no undercuts; rounding and lost detail are not undone by any scaling.");

    bool demold = false, loss = false;
    for (const ReplicationWarning& w : out.warnings) {
        demold = demold || w.id == "aspect-ratio";
        loss = loss || w.id == "resolution" || w.id == "draft";
    }
    out.classification = demold ? "not-replicable" : loss ? "replicable-with-warnings" : "replicable";
    out.summary = (demold ? std::string("Not replicable with ") : loss ? std::string("Replicable with warnings by ") : std::string("Replicable by ")) +
                  chain.name + (out.warnings.empty() ? std::string(".") : ": " + out.warnings.front().message + ".");
    return out;
}

Result<Precompensated> precompensate(const MicroRelief& design, const ReplicationChain& chain)
{
    using R = Result<Precompensated>;
    if (Status v = validateRelief(design); !v)
        return R::failure(v.message());
    if (Status v = validateReplicationChain(chain); !v)
        return R::failure(v.message());
    double lateral = 1.0, depth = 1.0;
    for (const ReplicationStep& s : chain.steps) {
        lateral *= 1.0 - s.shrinkage;
        depth *= 1.0 - depthShrink(s);
    }
    Precompensated out;
    out.part = design;
    scale(out.part, 1.0 / lateral, 1.0 / depth);
    char b[200];
    std::snprintf(b, sizeof b, "Made %.3f%% larger across and %.3f%% deeper, so that the chain's shrinkage brings it back.",
                  100.0 * (1.0 / lateral - 1.0), 100.0 * (1.0 / depth - 1.0));
    out.statements.push_back(b);
    if (chain.start == "negative-mold") {
        invert(out.part);
        out.statements.push_back("Inverted: the part made is the negative mold.");
    }
    out.statements.push_back("Rounding and the detail a step cannot reproduce are not compensated.");
    out.part.name = design.name + (chain.start == "negative-mold" ? " (precompensated negative mold)" : " (precompensated master)");
    return out;
}

}  // namespace resonant::fabrication
