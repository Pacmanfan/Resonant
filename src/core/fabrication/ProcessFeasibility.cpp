#include "fabrication/ProcessFeasibility.h"

#include <algorithm>
#include <cctype>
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

// The limits a template states besides its features, depth, walls and area (prompt §11): its
// type, minimum depth, positioning accuracy, depth repeatability, roughness Ra, heat-affected
// zone and output formats. Nominal orders of magnitude, like the rest of the template.
ProcessProfile& extra(ProcessProfile& p, const char* type, double minDepth, double positioning, double repeatability, double roughness,
                      double heatAffected, std::vector<std::string> formats)
{
    p.type = type;
    p.minDepth = nominal(minDepth);
    p.positioning = nominal(positioning);
    p.depthRepeatability = nominal(repeatability);
    p.roughness = nominal(roughness);
    p.heatAffected = nominal(heatAffected);
    p.outputFormats = std::move(formats);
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

json profileValueJson(const ProfileValue& value)
{
    return valueJson(value);
}

Result<ProfileValue> profileValueFromJson(const json& j)
{
    return valueFromJson(j);
}

json processLimitJson(const ProcessLimit& limit)
{
    return limitJson(limit);
}

Result<ProcessLimit> processLimitFromJson(const json& j)
{
    return limitFromJson(j);
}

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
            {"minDepth", limitJson(minDepth)},
            {"positioning", limitJson(positioning)},
            {"depthRepeatability", limitJson(depthRepeatability)},
            {"roughness", limitJson(roughness)},
            {"heatAffected", limitJson(heatAffected)},
            {"maxLevels", maxLevels},
            {"continuousRelief", continuousRelief},
            {"type", type},
            {"materials", materials},
            {"limitations", limitations},
            {"outputFormats", outputFormats},
            {"calibrationStatus", calibrationStatus},
            {"calibration", calibration},
            {"device", device},
            {"material", material},
            {"measuredPerformance", measuredPerformance}};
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
        p.type = j.value("type", std::string());
        p.outputFormats = j.value("outputFormats", std::vector<std::string>());
        p.calibrationStatus = j.value("calibrationStatus", std::string("uncharacterized"));
        p.calibration = j.value("calibration", std::string());
        p.device = j.value("device", std::string());
        p.material = j.value("material", std::string());
        p.measuredPerformance = j.value("measuredPerformance", json::array());
        if (!p.measuredPerformance.is_array())
            return R::failure("measuredPerformance is a list of measured results");
        if (p.calibrationStatus != "uncharacterized" && p.calibrationStatus != "characterized")
            return R::failure("calibrationStatus is uncharacterized or characterized");
        struct Field {
            const char* key;
            ProcessLimit* limit;
        };
        for (const Field& f : {Field{"minFeature", &p.minFeature}, Field{"minGap", &p.minGap}, Field{"maxDepth", &p.maxDepth},
                               Field{"depthStep", &p.depthStep}, Field{"maxSlope", &p.maxSlope}, Field{"workingArea", &p.workingArea},
                               Field{"minDepth", &p.minDepth}, Field{"positioning", &p.positioning},
                               Field{"depthRepeatability", &p.depthRepeatability}, Field{"roughness", &p.roughness},
                               Field{"heatAffected", &p.heatAffected}}) {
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
    static const std::vector<ProcessProfile> list = [] {
        std::vector<ProcessProfile> l;
        const std::vector<std::string> laserFormats = {"lumaforge-job-json", "svg-hatch", "png-layers"};
        ProcessProfile p = family("fiber-laser", "Fiber laser marking and micromachining (generic)", "fiber laser",
                                  "Galvanometer-scanned near-infrared fiber laser: ablation and surface melting of metals and some polymers.",
                                  30e-6, 30e-6, 100e-6, 2e-6, 60.0, 0.1, 0, true, {"stainless steel", "aluminium", "brass", "anodized aluminium"},
                                  {"Heat-affected zone and recast at the edges; the depth per pass depends on the material and the parameters."});
        l.push_back(extra(p, "subtractive", 1e-6, 5e-6, 1e-6, 1e-6, 10e-6, laserFormats));
        p = family("uv-laser", "UV laser micromachining (generic)", "UV laser", "Ultraviolet nanosecond laser ablation of polymers and thin films.",
                   10e-6, 10e-6, 50e-6, 0.5e-6, 70.0, 0.1, 0, true, {"PMMA", "polycarbonate", "polyimide"},
                   {"Debris and edge taper; the depth per pulse depends on the fluence."});
        l.push_back(extra(p, "subtractive", 0.2e-6, 2e-6, 0.1e-6, 0.3e-6, 2e-6, laserFormats));
        p = family("co2-laser", "CO2 laser (generic)", "CO2 laser", "Far-infrared laser cutting and engraving: fixtures and enclosures.", 200e-6,
                   200e-6, 5e-3, 20e-6, 45.0, 1.0, 0, true, {"PMMA", "wood", "paper"},
                   {"Too coarse for diffractive structures; used for parts around the optic.",
                    "Not an optical-grade microstructuring process: its melt and heat-affected zone are tens of micrometres."});
        l.push_back(extra(p, "subtractive", 20e-6, 20e-6, 20e-6, 5e-6, 100e-6, laserFormats));
        p = family("ultrashort-laser", "Picosecond and femtosecond laser (generic)", "ultrashort-pulse laser",
                   "Ultrashort pulses ablate with little heat: fine surface modification and transparent materials.", 2e-6, 2e-6, 50e-6,
                   0.1e-6, 75.0, 0.05, 0, true, {"fused silica", "glass", "metals", "polymers"},
                   {"Throughput is low; the smallest features need high-numerical-aperture focusing."});
        l.push_back(extra(p, "subtractive", 0.05e-6, 0.3e-6, 0.1e-6, 0.1e-6, 0.5e-6, laserFormats));
        p = family("photolithography", "Photolithography and etching (generic)", "photolithography",
                   "Mask exposure and etching: binary reliefs, and 2^k levels with k aligned masks.", 1e-6, 1e-6, 5e-6, 0.01e-6, 89.0, 0.15,
                   16, false, {"fused silica", "silicon", "photoresist"}, {"Each additional pair of levels needs another mask and alignment step."});
        l.push_back(extra(p, "lithographic", 0.01e-6, 0.1e-6, 0.01e-6, 0.005e-6, 0.0, {"png-layers"}));
        p = family("greyscale-lithography", "Greyscale lithography (generic)", "greyscale lithography",
                   "A variable exposure dose makes continuous or many-level reliefs in resist.", 2e-6, 2e-6, 20e-6, 0.02e-6, 60.0, 0.1, 0,
                   true, {"photoresist"}, {"The resist's contrast curve must be calibrated for the depth."});
        l.push_back(extra(p, "lithographic", 0.02e-6, 0.2e-6, 0.05e-6, 0.01e-6, 0.0, {"png-height-map"}));
        p = family("two-photon", "Two-photon polymerization (generic)", "high-resolution additive manufacturing",
                   "Direct laser writing in a photopolymer: three-dimensional micro-optics and masters.", 0.5e-6, 0.5e-6, 300e-6, 0.1e-6,
                   85.0, 0.005, 0, true, {"IP-Dip", "IP-S", "OrmoComp"}, {"Writing time grows with the volume; small parts only."});
        l.push_back(extra(p, "additive", 0.1e-6, 0.1e-6, 0.05e-6, 0.01e-6, 0.0, {"stl", "png-height-map"}));
        p = family("resin-printing", "Conventional resin printing, MSLA or DLP (generic)", "conventional resin printing",
                   "A masked or projected LCD or DLP cures a photopolymer layer by layer: millimetre parts, masters of coarse reliefs.",
                   50e-6, 50e-6, 50e-3, 25e-6, 89.0, 0.15, 0, true, {"generic photopolymer resin"},
                   {"Not high-resolution microfabrication: its pixels and layers (tens of micrometres) are larger than most diffractive "
                    "features; distinct from two-photon writing.",
                    "A generic photopolymer resin is not an optical-grade material specification."});
        l.push_back(extra(p, "additive", 25e-6, 10e-6, 10e-6, 2e-6, 0.0, {"stl", "3mf"}));
        p = family("diamond-turning", "Diamond turning and micromachining (generic)", "CNC micromachining and diamond turning",
                   "A diamond tool cuts optical surfaces and coarse diffractive reliefs.", 10e-6, 10e-6, 2e-3, 0.01e-6, 80.0, 0.3, 0, true,
                   {"aluminium", "copper", "nickel", "PMMA"}, {"The tool radius rounds every step; rotational symmetry suits turning."});
        l.push_back(extra(p, "machining", 0.01e-6, 0.05e-6, 0.02e-6, 0.005e-6, 0.0, {"csv-height-grid"}));
        p = family("replication-casting", "Replication by casting from a master (generic)", "master and replication",
                   "A mold taken from a master (or made directly as a negative) is cast in a polymer: many copies of one relief.", 1e-6,
                   1e-6, 1e-3, 0.01e-6, 85.0, 0.1, 0, true, {"PDMS silicone", "polyurethane", "epoxy", "UV-curing resin"},
                   {"A copy is no better than its master and loses detail at every step: shrinkage, rounding and demolding (assess the "
                    "chain with the replication analysis).",
                    "A conventional silicone mold or casting resin does not reproduce every diffractive structure."});
        l.push_back(extra(p, "replication", 0.05e-6, 0.0, 0.05e-6, 0.01e-6, 0.0, {"stl", "3mf"}));
        return l;
    }();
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
                {"unstated", unstated},
                {"resolutions",
                 {{"design", designResolution}, {"process", processResolution}, {"demonstrated", demonstratedResolution}}},
                {"summary", summary}};
    out["opticalLoss"] = opticalLoss >= 0.0 ? json(opticalLoss) : json(nullptr);
    return out;
}

namespace {

std::string lower(std::string t)
{
    for (char& c : t)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return t;
}

bool sameMaterial(const std::string& a, const std::string& b)
{
    const std::string x = lower(a), y = lower(b);
    return !x.empty() && !y.empty() && (x == y || x.find(y) != std::string::npos || y.find(x) != std::string::npos);
}

}  // namespace

ProcessAssessment assessRelief(const ReliefInspection& relief, const ProcessProfile& given, const std::vector<ProcessProfile>& library,
                               double opticalLoss, const AssessmentNeeds& needs)
{
    ProcessAssessment a;
    // A characterization of one material lends nothing to another (RES-OFAB-003).
    ProcessProfile process = given;
    std::string setAside;
    if (!needs.material.empty() && !process.material.empty() && !sameMaterial(needs.material, process.material)) {
        for (ProcessLimit* l : {&process.minFeature, &process.minGap, &process.maxDepth, &process.depthStep, &process.maxSlope,
                                &process.workingArea, &process.minDepth, &process.positioning, &process.depthRepeatability,
                                &process.roughness, &process.heatAffected})
            l->demonstrated = ProfileValue{};
        setAside = "Its demonstrated values were measured on " + process.material + ", not on " + needs.material +
                   ": they are set aside and only the nominal values are judged.";
    }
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
    // The checks of REQ-CHAT-20261206-027: the shallowest step, the edges' placement, the depth's
    // scatter, the heat beside a cut, the roughness and the material.
    auto secondary = [&](const char* id, const std::string& label, double required, const ProcessLimit& limit) {
        if (limit.nominal.known() || limit.demonstrated.known())
            a.checks.push_back(judge(id, label, required, limit, false, "m"));
        else
            a.unstated.push_back(label + ": the profile does not state it (not judged)");
    };
    if (relief.depth > 0.0) {
        const double shallowest = relief.levelCount > 1 ? relief.depth / static_cast<double>(relief.levelCount - 1)
                                  : relief.levelCount == 0 ? relief.depth / 8.0
                                                           : relief.depth;
        secondary("min-depth", "Shallowest step", shallowest, process.minDepth);
        secondary("repeatability", "Depth repeatability (a tenth of the depth)", relief.depth / 10.0, process.depthRepeatability);
    }
    const double narrowest = a.designResolution;
    if (narrowest > 0.0)
        secondary("positioning", "Edge placement (a fifth of the smallest feature)", narrowest / 5.0, process.positioning);
    if (gap > 0.0)
        secondary("thermal", "Heat-affected zone (half the smallest gap)", gap / 2.0, process.heatAffected);
    if (needs.maxRoughness > 0.0)
        secondary("roughness", "Surface roughness Ra", needs.maxRoughness, process.roughness);
    if (!needs.material.empty()) {
        FeasibilityCheck c;
        c.id = "material";
        c.label = "Material";
        c.unit = "material";
        c.basis = "nominal";
        bool known = false;
        std::string listed;
        for (const std::string& m : process.materials) {
            known = known || sameMaterial(m, needs.material);
            listed += (listed.empty() ? "" : ", ") + m;
        }
        c.result = known ? "pass" : "unknown";
        c.explanation = known ? "Material: " + needs.material + " is among the materials the process is known for"
                              : "Material: " + needs.material + " is not among the materials the process is known for (" +
                                    (listed.empty() ? std::string("none listed") : listed) + "); characterize it on " + needs.material;
        a.checks.push_back(c);
    }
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
    if (!setAside.empty())
        a.reasons.push_back(setAside);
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
            const ProcessAssessment o = assessRelief(relief, other, {}, -1.0, needs);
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
