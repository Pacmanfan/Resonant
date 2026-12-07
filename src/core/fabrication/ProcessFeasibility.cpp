#include "fabrication/ProcessFeasibility.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace resonant::fabrication {

namespace {

using json = nlohmann::json;
constexpr double kPi = 3.141592653589793238462643383280;

json valueJson(const ProfileValue& v)
{
    json j = {{"basis", v.basis}};
    if (v.known())
        j["value"] = v.value;
    if (!v.source.empty())
        j["source"] = v.source;
    return j;
}

json limitJson(const ProcessLimit& l)
{
    return {{"nominal", valueJson(l.nominal)}, {"demonstrated", valueJson(l.demonstrated)}};
}

Result<ProfileValue> valueFromJson(const json& j)
{
    ProfileValue v;
    if (j.is_null())
        return v;
    if (!j.is_object())
        return Result<ProfileValue>::failure("a profile value is {value, basis, source}");
    v.basis = j.value("basis", std::string(j.contains("value") ? "nominal" : "unknown"));
    if (v.basis != "nominal" && v.basis != "demonstrated" && v.basis != "unknown")
        return Result<ProfileValue>::failure("a value's basis is nominal, demonstrated or unknown");
    if (v.known()) {
        if (!j.contains("value") || !j["value"].is_number())
            return Result<ProfileValue>::failure("a " + v.basis + " value needs its number");
        v.value = j["value"].get<double>();
        if (!std::isfinite(v.value) || v.value < 0.0)
            return Result<ProfileValue>::failure("a profile value must be finite and not negative");
    }
    v.source = j.value("source", std::string());
    return v;
}

Result<ProcessLimit> limitFromJson(const json& j)
{
    ProcessLimit l;
    if (j.is_null())
        return l;
    auto n = valueFromJson(j.value("nominal", json()));
    if (!n)
        return Result<ProcessLimit>::failure(n.message());
    auto d = valueFromJson(j.value("demonstrated", json()));
    if (!d)
        return Result<ProcessLimit>::failure(d.message());
    l.nominal = n.value();
    l.demonstrated = d.value();
    return l;
}

ProcessLimit nominal(double value)
{
    ProcessLimit l;
    l.nominal.value = value;
    l.nominal.basis = "nominal";
    l.nominal.source = "generic family template: an order of magnitude, not a specification of any machine";
    return l;
}

ProcessProfile family(const char* id, const char* name, const char* familyName, const char* description, double feature, double gap,
                      double depth, double step, double slopeDegrees, double area, int levels, bool continuous,
                      std::vector<std::string> materials, std::vector<std::string> limitations)
{
    ProcessProfile p;
    p.id = id;
    p.name = name;
    p.family = familyName;
    p.description = description;
    p.minFeature = nominal(feature);
    p.minGap = nominal(gap);
    p.maxDepth = nominal(depth);
    p.depthStep = nominal(step);
    p.maxSlope = nominal(slopeDegrees * kPi / 180.0);
    p.workingArea = nominal(area);
    p.maxLevels = levels;
    p.continuousRelief = continuous;
    p.materials = std::move(materials);
    p.limitations = std::move(limitations);
    p.limitations.push_back("Generic template: its values are nominal orders of magnitude for the family; nothing is demonstrated "
                            "until a machine is characterized.");
    return p;
}

// Judges `required` against a limit; `atMost` true when the requirement must not exceed the
// limit (depth, slope, area), false when it must not be below it (feature, gap).
FeasibilityCheck judge(const std::string& id, const std::string& label, double required, const ProcessLimit& limit, bool atMost,
                       const std::string& unit)
{
    FeasibilityCheck c;
    c.id = id;
    c.label = label;
    c.required = required;
    c.unit = unit;
    auto within = [&](double value) { return atMost ? required <= value * (1.0 + 1e-9) : required >= value * (1.0 - 1e-9); };
    if (limit.demonstrated.known() && within(limit.demonstrated.value)) {
        c.result = "pass";
        c.limit = limit.demonstrated.value;
        c.basis = "demonstrated";
    } else if (limit.nominal.known() && within(limit.nominal.value)) {
        c.limit = limit.nominal.value;
        c.basis = "nominal";
        c.result = limit.demonstrated.known() ? "beyond-demonstrated" : "pass";
    } else if (limit.nominal.known() || limit.demonstrated.known()) {
        c.result = "fail";
        c.limit = limit.nominal.known() ? limit.nominal.value : limit.demonstrated.value;
        c.basis = limit.nominal.known() ? "nominal" : "demonstrated";
    } else {
        c.result = "unknown";
        c.basis = "unknown";
    }
    auto fmt = [&](double v) {
        char b[64];
        if (unit == "m")
            std::snprintf(b, sizeof b, "%.3g µm", v * 1e6);
        else if (unit == "rad")
            std::snprintf(b, sizeof b, "%.1f°", v * 180.0 / kPi);
        else
            std::snprintf(b, sizeof b, "%.4g", v);
        return std::string(b);
    };
    if (c.result == "pass")
        c.explanation = label + ": needs " + fmt(required) + ", the process " + (atMost ? "reaches " : "resolves ") + fmt(c.limit) + " (" +
                        c.basis + ")";
    else if (c.result == "beyond-demonstrated")
        c.explanation = label + ": needs " + fmt(required) + "; the family's nominal " + fmt(c.limit) + " allows it, but this machine " +
                        "demonstrated only " + fmt(limit.demonstrated.value);
    else if (c.result == "fail")
        c.explanation = label + ": needs " + fmt(required) + ", beyond the process's " + fmt(c.limit) + " (" + c.basis + ")";
    else
        c.explanation = label + ": needs " + fmt(required) + "; the process's limit is unknown (characterize it)";
    return c;
}

double usable(const ProcessLimit& l)
{
    return l.demonstrated.known() ? l.demonstrated.value : l.nominal.known() ? l.nominal.value : 0.0;
}

}  // namespace

json ProcessProfile::toJson() const
{
    return {{"id", id},
            {"name", name},
            {"family", family},
            {"version", version},
            {"description", description},
            {"minFeature", limitJson(minFeature)},
            {"minGap", limitJson(minGap)},
            {"maxDepth", limitJson(maxDepth)},
            {"depthStep", limitJson(depthStep)},
            {"maxSlope", limitJson(maxSlope)},
            {"workingArea", limitJson(workingArea)},
            {"maxLevels", maxLevels},
            {"continuousRelief", continuousRelief},
            {"materials", materials},
            {"limitations", limitations}};
}

Result<ProcessProfile> processProfileFromJson(const json& j)
{
    using R = Result<ProcessProfile>;
    if (!j.is_object())
        return R::failure("a process profile is a JSON object");
    ProcessProfile p;
    try {
        p.id = j.value("id", std::string());
        p.name = j.value("name", p.id);
        p.family = j.value("family", std::string());
        p.version = j.value("version", std::string("1"));
        p.description = j.value("description", std::string());
        p.maxLevels = j.value("maxLevels", 0);
        p.continuousRelief = j.value("continuousRelief", false);
        p.materials = j.value("materials", std::vector<std::string>());
        p.limitations = j.value("limitations", std::vector<std::string>());
        struct Field {
            const char* key;
            ProcessLimit* limit;
        };
        for (const Field& f : {Field{"minFeature", &p.minFeature}, Field{"minGap", &p.minGap}, Field{"maxDepth", &p.maxDepth},
                               Field{"depthStep", &p.depthStep}, Field{"maxSlope", &p.maxSlope}, Field{"workingArea", &p.workingArea}}) {
            auto l = limitFromJson(j.value(f.key, json()));
            if (!l)
                return R::failure(std::string(f.key) + ": " + l.message());
            *f.limit = l.value();
        }
    } catch (const json::exception& e) {
        return R::failure(std::string("a process profile field has the wrong type: ") + e.what());
    }
    if (p.id.empty())
        return R::failure("a process profile needs an id");
    if (p.maxLevels < 0 || p.maxLevels > 65536)
        return R::failure("maxLevels is 0 (any) to 65536");
    return p;
}

const std::vector<ProcessProfile>& genericProcessProfiles()
{
    // Nominal orders of magnitude for each family (prompt section 11.1); none is demonstrated.
    static const std::vector<ProcessProfile> list = {
        family("fiber-laser", "Fiber laser marking and micromachining (generic)", "fiber laser",
               "Galvanometer-scanned near-infrared fiber laser: ablation and surface melting of metals and some polymers.",
               30e-6, 30e-6, 100e-6, 2e-6, 60.0, 0.1, 0, true, {"stainless steel", "aluminium", "brass", "anodized aluminium"},
               {"Heat-affected zone and recast at the edges; the depth per pass depends on the material and the parameters."}),
        family("uv-laser", "UV laser micromachining (generic)", "UV laser",
               "Ultraviolet nanosecond laser ablation of polymers and thin films.", 10e-6, 10e-6, 50e-6, 0.5e-6, 70.0, 0.1, 0, true,
               {"PMMA", "polycarbonate", "polyimide"}, {"Debris and edge taper; the depth per pulse depends on the fluence."}),
        family("co2-laser", "CO2 laser (generic)", "CO2 laser", "Far-infrared laser cutting and engraving: fixtures and enclosures.",
               200e-6, 200e-6, 5e-3, 20e-6, 45.0, 1.0, 0, true, {"PMMA", "wood", "paper"},
               {"Too coarse for diffractive structures; used for parts around the optic."}),
        family("ultrashort-laser", "Picosecond and femtosecond laser (generic)", "ultrashort-pulse laser",
               "Ultrashort pulses ablate with little heat: fine surface modification and transparent materials.", 2e-6, 2e-6, 50e-6,
               0.1e-6, 75.0, 0.05, 0, true, {"fused silica", "glass", "metals", "polymers"},
               {"Throughput is low; the smallest features need high-numerical-aperture focusing."}),
        family("photolithography", "Photolithography and etching (generic)", "photolithography",
               "Mask exposure and etching: binary reliefs, and 2^k levels with k aligned masks.", 1e-6, 1e-6, 5e-6, 0.01e-6, 89.0, 0.15,
               16, false, {"fused silica", "silicon", "photoresist"},
               {"Each additional pair of levels needs another mask and alignment step."}),
        family("greyscale-lithography", "Greyscale lithography (generic)", "greyscale lithography",
               "A variable exposure dose makes continuous or many-level reliefs in resist.", 2e-6, 2e-6, 20e-6, 0.02e-6, 60.0, 0.1, 0,
               true, {"photoresist"}, {"The resist's contrast curve must be calibrated for the depth."}),
        family("two-photon", "Two-photon polymerization (generic)", "high-resolution additive manufacturing",
               "Direct laser writing in a photopolymer: three-dimensional micro-optics and masters.", 0.5e-6, 0.5e-6, 300e-6, 0.1e-6,
               85.0, 0.005, 0, true, {"IP-Dip", "IP-S", "OrmoComp"}, {"Writing time grows with the volume; small parts only."}),
        family("diamond-turning", "Diamond turning and micromachining (generic)", "CNC micromachining and diamond turning",
               "A diamond tool cuts optical surfaces and coarse diffractive reliefs.", 10e-6, 10e-6, 2e-3, 0.01e-6, 80.0, 0.3, 0, true,
               {"aluminium", "copper", "nickel", "PMMA"}, {"The tool radius rounds every step; rotational symmetry suits turning."}),
    };
    return list;
}

const ProcessProfile* findProcessProfile(const std::vector<ProcessProfile>& library, const std::string& id)
{
    for (const ProcessProfile& p : library)
        if (p.id == id)
            return &p;
    return nullptr;
}

json ProcessAssessment::toJson() const
{
    json list = json::array();
    for (const FeasibilityCheck& c : checks)
        list.push_back({{"id", c.id},
                        {"label", c.label},
                        {"result", c.result},
                        {"required", c.required},
                        {"limit", c.limit},
                        {"basis", c.basis},
                        {"unit", c.unit},
                        {"explanation", c.explanation}});
    json out = {{"process", process},
                {"processName", processName},
                {"classification", classification},
                {"checks", list},
                {"reasons", reasons},
                {"alternatives", alternatives},
                {"resolutions",
                 {{"design", designResolution}, {"process", processResolution}, {"demonstrated", demonstratedResolution}}},
                {"summary", summary}};
    out["opticalLoss"] = opticalLoss >= 0.0 ? json(opticalLoss) : json(nullptr);
    return out;
}

ProcessAssessment assessRelief(const ReliefInspection& relief, const ProcessProfile& process, const std::vector<ProcessProfile>& library,
                               double opticalLoss)
{
    ProcessAssessment a;
    a.process = process.id;
    a.processName = process.name;
    a.opticalLoss = opticalLoss;
    a.processResolution = process.minFeature.nominal.known() ? process.minFeature.nominal.value : 0.0;
    a.demonstratedResolution = process.minFeature.demonstrated.known() ? process.minFeature.demonstrated.value : 0.0;
    const double feature = relief.smallestFeature, gap = relief.smallestGap;
    a.designResolution = feature > 0.0 && gap > 0.0 ? std::min(feature, gap) : std::max(feature, gap);
    if (feature > 0.0)
        a.checks.push_back(judge("feature", "Smallest feature", feature, process.minFeature, false, "m"));
    if (gap > 0.0)
        a.checks.push_back(judge("gap", "Smallest gap", gap, process.minGap, false, "m"));
    a.checks.push_back(judge("depth", "Relief depth", relief.depth, process.maxDepth, true, "m"));
    if (relief.levelCount == 0 && relief.depth > 0.0) {
        // A continuous relief needs a process that makes one, with a fine enough depth step.
        FeasibilityCheck c;
        c.id = "continuous";
        c.label = "Continuous relief";
        c.unit = "levels";
        c.result = process.continuousRelief ? "pass" : "fail";
        c.basis = "nominal";
        c.explanation = process.continuousRelief ? "Continuous relief: the process makes grey (continuous) reliefs"
                                                 : "Continuous relief: the process makes discrete levels only (quantize the design)";
        a.checks.push_back(c);
        // Eight steps across the depth keep sinc²(1/8) = 95 % of a continuous blaze; the as-made
        // relief carries the process's actual step.
        a.checks.push_back(judge("depth-step", "Depth resolution (eight steps across the depth)", relief.depth / 8.0, process.depthStep,
                                 false, "m"));
    } else if (relief.levelCount > 0) {
        FeasibilityCheck c;
        c.id = "levels";
        c.label = "Levels";
        c.unit = "levels";
        c.required = static_cast<double>(relief.levelCount);
        c.limit = static_cast<double>(process.maxLevels);
        c.basis = "nominal";
        const bool ok = process.maxLevels == 0 ? process.continuousRelief : relief.levelCount <= static_cast<std::size_t>(process.maxLevels);
        c.result = ok ? "pass" : "fail";
        c.explanation = ok ? "Levels: " + std::to_string(relief.levelCount) + " levels within the process's capability"
                           : "Levels: " + std::to_string(relief.levelCount) + " levels; the process makes at most " +
                                 std::to_string(process.maxLevels);
        a.checks.push_back(c);
        if (relief.levelCount > 1)
            a.checks.push_back(judge("depth-step", "Depth of one level", relief.depth / static_cast<double>(relief.levelCount - 1),
                                     process.depthStep, false, "m"));
    }
    a.checks.push_back(judge("slope", "Steepest wall", relief.maxSlope, process.maxSlope, true, "rad"));
    a.checks.push_back(judge("area", "Part size", std::max(relief.width, relief.height), process.workingArea, true, "m"));
    // A sloped wall is not judged for a stepped relief whose steps are vertical by design: the
    // process's wall angle then softens the steps (the as-made relief carries it).
    if (relief.stepped)
        for (FeasibilityCheck& c : a.checks)
            if (c.id == "slope" && c.result == "fail") {
                c.result = "pass";
                c.explanation = "Steepest wall: the steps are vertical by design; the process makes walls of at most " +
                                std::to_string(static_cast<int>(std::lround(c.limit * 180.0 / kPi))) +
                                "°, which softens them (simulated with the as-made relief)";
            }

    bool fail = false, unknown = false, beyond = false;
    for (const FeasibilityCheck& c : a.checks) {
        fail = fail || c.result == "fail";
        unknown = unknown || c.result == "unknown";
        beyond = beyond || c.result == "beyond-demonstrated";
        if (c.result != "pass")
            a.reasons.push_back(c.explanation);
    }
    if (fail)
        a.classification = "not-supported";
    else if (unknown)
        a.classification = "insufficient-data";
    else if (beyond)
        a.classification = "experimental";
    else if (opticalLoss > 0.05)
        a.classification = "feasible-reduced";
    else
        a.classification = "feasible";
    if (a.classification == "feasible-reduced") {
        char b[160];
        std::snprintf(b, sizeof b, "The relief as this process would make it loses %.1f %% of the ideal performance (simulated).",
                      100.0 * opticalLoss);
        a.reasons.push_back(b);
    }
    if (a.classification == "not-supported" || a.classification == "insufficient-data" || a.classification == "experimental")
        for (const ProcessProfile& other : library) {
            if (other.id == process.id)
                continue;
            const ProcessAssessment o = assessRelief(relief, other, {}, -1.0);
            if (o.classification == "feasible" || o.classification == "feasible-reduced")
                a.alternatives.push_back(other.id);
        }
    static const std::map<std::string, std::string> words = {{"feasible", "Feasible"},
                                                             {"feasible-reduced", "Feasible with reduced performance"},
                                                             {"experimental", "Experimental"},
                                                             {"not-supported", "Not supported by the selected process"},
                                                             {"insufficient-data", "Insufficient characterization data"}};
    a.summary = words.at(a.classification) + " (" + process.name + ")" +
                (a.reasons.empty() ? std::string(": every check passes.") : ": " + a.reasons.front());
    return a;
}

AsMade asMadeRelief(const MicroRelief& relief, const ProcessProfile& process)
{
    AsMade out;
    out.relief = relief;
    if (!validateRelief(relief))
        return out;
    MicroRelief& r = out.relief;
    const double feature = usable(process.minFeature), gap = usable(process.minGap);
    const bool levelled = r.levels.size() >= 2;
    auto close = [&](bool rows) {
        // Along each line: a run of one height narrower than the process resolves takes its
        // neighbours' height (a raised run the lower, a sunken run the higher).
        const std::size_t lines = rows ? r.ny : r.nx, length = rows ? r.nx : r.ny;
        const double pitch = rows ? r.dx : r.dy;
        std::size_t changed = 0;
        for (std::size_t line = 0; line < lines; ++line) {
            auto at = [&](std::size_t k) -> double& { return rows ? r.height[k + r.nx * line] : r.height[line + r.nx * k]; };
            std::size_t start = 0;
            while (start < length) {
                std::size_t end = start + 1;
                while (end < length && std::abs(at(end) - at(start)) < 1e-15)
                    ++end;
                if (start > 0 && end < length) {
                    const double before = at(start - 1), after = at(end), h = at(start);
                    const double width = static_cast<double>(end - start) * pitch;
                    const bool raised = h > before && h > after, sunken = h < before && h < after;
                    if ((raised && width < feature) || (sunken && width < gap)) {
                        const double fill = raised ? std::max(before, after) : std::min(before, after);
                        for (std::size_t k = start; k < end; ++k)
                            at(k) = fill;
                        ++changed;
                    }
                }
                start = end;
            }
        }
        return changed;
    };
    if (levelled && (feature > 0.0 || gap > 0.0)) {
        const std::size_t n = close(true) + close(false);
        if (n)
            out.changes.push_back(std::to_string(n) + " runs narrower than the process resolves were closed (features " +
                                  std::to_string(feature * 1e6).substr(0, 5) + " µm, gaps " + std::to_string(gap * 1e6).substr(0, 5) +
                                  " µm)");
    } else if (!levelled && feature > 0.0) {
        // A continuous relief: the process's spot averages it over its smallest feature.
        const int wx = std::max(1, static_cast<int>(std::lround(feature / r.dx))), wy = std::max(1, static_cast<int>(std::lround(feature / r.dy)));
        if (wx > 1 || wy > 1) {
            std::vector<double> tmp(r.height.size());
            for (std::size_t j = 0; j < r.ny; ++j)
                for (std::size_t i = 0; i < r.nx; ++i) {
                    double sum = 0.0;
                    int count = 0;
                    for (int k = -wx / 2; k <= wx / 2; ++k) {
                        const long ii = static_cast<long>(i) + k;
                        if (ii >= 0 && ii < static_cast<long>(r.nx)) {
                            sum += r.height[static_cast<std::size_t>(ii) + r.nx * j];
                            ++count;
                        }
                    }
                    tmp[i + r.nx * j] = sum / count;
                }
            for (std::size_t j = 0; j < r.ny; ++j)
                for (std::size_t i = 0; i < r.nx; ++i) {
                    double sum = 0.0;
                    int count = 0;
                    for (int k = -wy / 2; k <= wy / 2; ++k) {
                        const long jj = static_cast<long>(j) + k;
                        if (jj >= 0 && jj < static_cast<long>(r.ny)) {
                            sum += tmp[i + r.nx * static_cast<std::size_t>(jj)];
                            ++count;
                        }
                    }
                    r.height[i + r.nx * j] = sum / count;
                }
            out.changes.push_back("the continuous relief averaged over the process's smallest feature (" +
                                  std::to_string(feature * 1e6).substr(0, 5) + " µm)");
        }
    }
    // The walls: the process cuts no wall steeper than its maximum slope, so a raised feature keeps
    // a sloped flank at its foot (along each axis, a wedge of that slope under every sample).
    const double slope = usable(process.maxSlope);
    if (slope > 0.0 && slope < 0.4995 * kPi) {
        const double t = std::tan(slope);
        std::size_t raised = 0;
        auto flank = [&](bool rows) {
            const std::size_t lines = rows ? r.ny : r.nx, length = rows ? r.nx : r.ny;
            const double rise = t * (rows ? r.dx : r.dy);
            for (std::size_t line = 0; line < lines; ++line) {
                auto at = [&](std::size_t k) -> double& { return rows ? r.height[k + r.nx * line] : r.height[line + r.nx * k]; };
                for (std::size_t k = 1; k < length; ++k)
                    if (at(k - 1) - rise > at(k) + 1e-15) {
                        at(k) = at(k - 1) - rise;
                        ++raised;
                    }
                for (std::size_t k = length - 1; k-- > 0;)
                    if (at(k + 1) - rise > at(k) + 1e-15) {
                        at(k) = at(k + 1) - rise;
                        ++raised;
                    }
            }
        };
        flank(true);
        flank(false);
        if (raised) {
            out.changes.push_back("walls sloped to the process's steepest wall (" +
                                  std::to_string(static_cast<int>(std::lround(slope * 180.0 / kPi))) + "°): " + std::to_string(raised) +
                                  " samples at the feet of the steps raised");
            r.levels.clear();  // the flanks lie between the levels
        }
    }
    const double step = usable(process.depthStep);
    if (!levelled && step > 0.0) {
        const double lowest = *std::min_element(r.height.begin(), r.height.end());
        double worst = 0.0;
        for (double& h : r.height) {
            const double q = lowest + step * std::round((h - lowest) / step);
            worst = std::max(worst, std::abs(q - h));
            h = q;
        }
        if (worst > 0.0)
            out.changes.push_back("depths rounded to the process's depth step (" + std::to_string(step * 1e9).substr(0, 6) + " nm)");
    }
    const double deepest = usable(process.maxDepth);
    if (deepest > 0.0) {
        const double lowest = *std::min_element(r.height.begin(), r.height.end());
        std::size_t clipped = 0;
        for (double& h : r.height)
            if (h - lowest > deepest) {
                h = lowest + deepest;
                ++clipped;
            }
        if (clipped)
            out.changes.push_back(std::to_string(clipped) + " samples clipped to the process's maximum depth");
    }
    return out;
}

}  // namespace resonant::fabrication
