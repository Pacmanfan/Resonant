#include "DesignFeasibility.h"

#include "ChoiceCatalog.h"
#include "LumaDesign.h"
#include "LumaScene.h"
#include "SourcePresets.h"
#include "TargetPipeline.h"

#include "optics/OpticalMedium.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

namespace {

std::string degrees(double radians)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.0f°", radians * 180.0 / M_PI);
    return buf;
}

// A sentence continued after a colon: its first letter in lower case (not an acronym's).
std::string sentenceTail(std::string s)
{
    if (s.size() > 1 && std::isupper(static_cast<unsigned char>(s[0])) && std::islower(static_cast<unsigned char>(s[1])))
        s[0] = char(std::tolower(static_cast<unsigned char>(s[0])));
    return s;
}

TargetAdjustment change(std::string id, std::string label, std::string why, int stage, json settings)
{
    return {std::move(id), std::move(label), std::move(why), {{"stage", stage}, {"settings", std::move(settings)}}};
}

}  // namespace

json DesignFeasibility::toJson() const
{
    json list = json::array();
    for (const FeasibilityIssue& i : issues) {
        json fixes = json::array();
        for (const TargetAdjustment& f : i.fixes)
            fixes.push_back({{"id", f.id}, {"label", f.label}, {"why", f.why}, {"change", f.change}});
        list.push_back({{"severity", i.severity}, {"id", i.id}, {"message", i.message}, {"why", i.why}, {"fixes", fixes}});
    }
    json j = {{"verdict", verdict},
              {"summary", summary},
              {"canCalculate", canCalculate()},
              {"architecture", architecture},
              {"method", method},
              {"refractiveIndex", refractiveIndex},
              {"typicalBend", typicalBend},
              {"largestBend", largestBend},
              {"bendLimit", bendLimit},
              {"steepestSlope", steepestSlope},
              {"issues", list}};
    if (hasAssessment)
        j["target"] = target.toJson();
    return j;
}

DesignFeasibility assessFeasibility(const LumaProject& p)
{
    DesignFeasibility f;
    auto blocker = [&](std::string id, std::string message, std::string why, std::vector<TargetAdjustment> fixes = {}) {
        f.issues.push_back({"blocker", std::move(id), std::move(message), std::move(why), std::move(fixes)});
    };
    auto warning = [&](std::string id, std::string message, std::string why, std::vector<TargetAdjustment> fixes = {}) {
        f.issues.push_back({"warning", std::move(id), std::move(message), std::move(why), std::move(fixes)});
    };

    // The target.
    if (!p.target.hasContent()) {
        blocker("target", "There is no target yet.", "The design shapes the optic to form your target: choose one in step 1.",
                {change("target", "Choose a target", "Step 1 sets what the light should form.", 1, json::object())});
    } else if (auto t = processTarget(p, 128); !t) {
        blocker("target", "The target cannot be prepared: " + t.message() + ".", "The design needs the target as a distribution of light.",
                {change("target", "Change the target", "Step 1 sets what the light should form.", 1, json::object())});
    } else if (!t.value().hasDistribution) {
        blocker("target", "The target is dark everywhere: " + t.value().problem + ".",
                "A passive optic only redirects light; the light has to land somewhere, so an entirely dark target cannot be formed.",
                {change("target", "Change the target", "Step 1 sets what the light should form.", 1, json::object())});
    } else {
        f.target = assessTarget(t.value().fitted, p);
        f.hasAssessment = true;
        if (f.target.verdict != "achievable")
            for (const std::string& finding : f.target.findings)
                warning("target-limit", finding, "From the target assessment of step 1: a limit of the light and the distance, not of the design.",
                        f.target.adjustments);
    }

    // The architecture.
    f.architecture = effectiveDesignArchitecture(p);
    if (!designableArchitecture(f.architecture))
        blocker("architecture", "This version designs one shaped surface: a single-surface refractive optic or a mirror.",
                "Two-sided, compound and multi-component assemblies are planned; their surfaces need a solver for several surfaces at once.",
                {change("single-freeform", "Use a single-surface refractive optic", "One clear plate with one shaped face.", 4,
                        {{"architecture", "single-freeform"}}),
                 change("reflective", "Use a mirror", "One shaped reflecting surface.", 4, {{"architecture", "reflective"}})});
    const bool reflective = isReflective(p) || f.architecture == "reflective";

    // The projection surface.
    if (p.projection.preset == "curved-surface" || p.projection.preset == "custom-surface")
        blocker("surface", "This version designs for a flat projection surface.",
                "The design's target is a plane; a curved surface needs the target mapped onto it, which is planned.",
                {change("flat", "Project onto a flat surface", "A wall or a screen.", 3, {{"preset", "flat-screen"}})});

    // The light.
    std::string sourceKind;
    if (auto blank = blankAssembly(p); !blank) {
        blocker("material", blank.message() + ".", "The optic's material decides whether it refracts or reflects the light.",
                {change("material", reflective ? "Use aluminium" : "Use PMMA (acrylic)", reflective ? "A reflective metal coating." : "A clear, easily cast plastic.", 4,
                        {{"material", reflective ? "aluminium" : "pmma"}})});
    } else {
        ApertureFrame aperture;
        aperture.width = blank.value().components.front().width;
        aperture.height = blank.value().components.front().height;
        auto source = buildSource(p.light, aperture);
        if (!source) {
            blocker("light", "The light cannot be modelled: " + source.message() + ".", "The design needs the light's model.",
                    {change("light", "Check the light", "Step 2 sets the light.", 2, json::object())});
        } else {
            const optics::SourceKind k = source.value().kind;
            const bool collimated = k == optics::SourceKind::Sun || k == optics::SourceKind::Directional || k == optics::SourceKind::Laser;
            if (k == optics::SourceKind::Extended)
                blocker("light", "Light from every direction cannot form an image.",
                        "Ambient light reaches each point of the optic from many directions at once, so each point sends it to many places: "
                        "no surface can concentrate it into a pattern (the light's étendue is conserved).",
                        {change("sunlight", "Use sunlight", "Parallel light from one direction.", 2, {{"preset", "sunlight"}}),
                         change("laser", "Use a laser", "A narrow, nearly parallel beam.", 2, {{"preset", "laser"}})});
            else if (!collimated && !reflective)
                blocker("light", "This version designs refractive optics for parallel light (sunlight, a laser or a collimated beam).",
                        "With a lamp the light reaches the optic from a point at a finite distance; the engine's refractive design assumes "
                        "parallel light inside the plate. Its mirror design works with a lamp.",
                        {change("reflective", "Use a mirror", "The mirror design accepts light from a point.", 4, {{"architecture", "reflective"}}),
                         change("sunlight", "Use sunlight", "Parallel light from one direction.", 2, {{"preset", "sunlight"}})});
            const double lambda = source.value().spectrum.meanWavelength();
            if (!reflective)
                if (auto medium = optics::OpticalMedium::fromReference(p.design.material))
                    f.refractiveIndex = medium.value().index(lambda > 0 ? lambda : 550e-9).real();
        }
    }

    // The bend the optic must give.
    const OpticGeometry g = opticGeometry(p);
    const double W = p.projection.size, H = p.projection.size * (p.target.width > 0 ? p.target.height / p.target.width : 1.0);
    const double d = p.projection.distance;
    if (d > 0 && W > 0) {
        f.largestBend = std::atan(std::hypot(0.5 * (W + g.width), 0.5 * (H + g.height)) / d);
        f.typicalBend = std::atan(std::hypot(0.5 * std::abs(W - g.width), 0.5 * std::abs(H - g.height)) / d);
        if (reflective) {
            f.bendLimit = M_PI / 4.0;  // a mirror at 45°: beyond it the light would graze the mirror
            f.steepestSlope = std::tan(0.5 * f.largestBend);
        } else if (f.refractiveIndex > 1.0) {
            const double n = f.refractiveIndex;
            f.bendLimit = 0.5 * M_PI - std::asin(1.0 / n);
            const double b = std::min(f.largestBend, f.bendLimit);
            f.steepestSlope = std::sin(b) / (n - std::cos(b));
        }
        const std::vector<TargetAdjustment> geometryFixes = {
            change("distance", "Move the projection surface further away", "A larger distance needs smaller bends.", 3, {{"distance", 2.0 * d}}),
            change("size", "Make the image smaller", "A smaller image needs smaller bends.", 3, {{"size", 0.5 * W}})};
        if (f.bendLimit > 0 && f.typicalBend > f.bendLimit)
            blocker("bend", "The image is too large or too close: the optic would have to bend the light by " + degrees(f.typicalBend) +
                                ", more than the " + degrees(f.bendLimit) + " it can.",
                    reflective ? "A mirror folded at 45° cannot send light further than about 45° from its fold without the light grazing it."
                               : "Light leaving a clear material is bent at most by 90° minus the critical angle; beyond it the light is reflected "
                                 "back inside the plate.",
                    geometryFixes);
        else if (f.bendLimit > 0 && f.largestBend > 0.8 * f.bendLimit)
            warning("bend", "Parts of the image need bends of up to " + degrees(f.largestBend) + ", close to the " + degrees(f.bendLimit) +
                                " the optic can give: light near the image's edges may be lost.",
                    "Steep bends lose more light to reflection at the surface.", geometryFixes);
        if (f.steepestSlope > 0.6)
            warning("slope", "The surface would be steep (slopes up to about " + degrees(std::atan(f.steepestSlope)) + "), which is harder to make "
                             "and to polish.",
                    "The slope follows from the bend the light needs at the optic's edges.", geometryFixes);
    }

    // The method.
    if (auto problem = designTask(p); problem) {
        for (const DesignMethod* m : designMethods())
            if (m->unsupported(problem.value()).empty()) {
                f.method = m->id();
                break;
            }
    }

    // What prevents the calculation first, then what limits it.
    std::stable_partition(f.issues.begin(), f.issues.end(), [](const FeasibilityIssue& i) { return i.severity == "blocker"; });
    int blockers = 0, warnings = 0;
    for (const FeasibilityIssue& i : f.issues)
        ++(i.severity == "blocker" ? blockers : warnings);
    if (blockers > 0) {
        f.verdict = "impossible";
        f.summary = "The design cannot be calculated yet: " + std::to_string(blockers) + " things need to change first.";
        for (const FeasibilityIssue& i : f.issues)
            if (i.severity == "blocker" && blockers == 1)
                f.summary = "The design cannot be calculated: " + sentenceTail(i.message);
    } else if (warnings > 0) {
        f.verdict = "limited";
        f.summary = "The design can be calculated; " + std::to_string(warnings) + (warnings == 1 ? " limit applies" : " limits apply") +
                    " (see below).";
    } else {
        f.verdict = "ready";
        f.summary = "The design can be calculated: nothing in this configuration limits it beyond the physics of the light.";
    }
    return f;
}

}  // namespace lumaforge
