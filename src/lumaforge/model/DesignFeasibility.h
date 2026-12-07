// Whether a design can be calculated, and how well it can turn out, before the expensive
// calculation (REQ-CHAT-20261206-016, RES-LUMA-012, RES-LUMA-014).
//
// Blockers stop the calculation, each with its reason and the change that removes it:
//   - no target, or an entirely dark one (TargetPipeline);
//   - an architecture this version cannot design (it designs one freeform surface: a
//     single-surface refractive plate or a mirror);
//   - a curved or custom projection surface (the design aims at a flat one);
//   - light from every direction (ambient: no surface can form an image from it), or a
//     refractive design with diverging light (the engine's refractive design needs parallel
//     light: sunlight, a laser or a collimated beam; a mirror works with a lamp);
//   - a material that does not fit the optic (a metal for a lens, a clear material for a mirror);
//   - a bend the optic cannot give: a refractive exit face bends light by at most
//     90° - asin(1 / n) (beyond it the light is reflected inside the plate).
// Warnings do not stop it:
//   - the target assessment's limits (energy, blur, detail; TargetAssessment);
//   - a steep surface: the slope the largest bend needs (refractive, the exit face's normal from
//     n i - o: slope = sin b / (n - cos b) for a bend b; reflective, tan(b / 2)) above 0.6;
//   - a bend near the limit.
// The largest bend is that from the optic's edge to the image's opposite edge:
// atan(hypot((W + w) / 2, (H + h) / 2) / d) for an image W x H, an optic w x h and a distance d
// (a mirror's bend is measured from its 90° fold). The typical bend, edge to the same edge, is
// atan(hypot(|W - w| / 2, |H - h| / 2) / d).
#pragma once
#include "LumaProject.h"
#include "TargetAssessment.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct FeasibilityIssue {
    std::string severity;  // blocker | warning
    std::string id, message, why;
    std::vector<TargetAdjustment> fixes;
};

struct DesignFeasibility {
    std::string verdict;          // ready | limited | impossible
    std::string summary;
    std::string architecture;     // the effective architecture
    std::string method;           // the design method that would run
    double refractiveIndex = 0;   // of the material at the light's mean wavelength (refractive)
    double typicalBend = 0;       // rad
    double largestBend = 0;       // rad
    double bendLimit = 0;         // rad
    double steepestSlope = 0;     // the surface slope the largest bend needs
    bool hasAssessment = false;
    TargetAssessment target;
    std::vector<FeasibilityIssue> issues;
    bool canCalculate() const { return verdict != "impossible"; }
    nlohmann::json toJson() const;
};

DesignFeasibility assessFeasibility(const LumaProject& project);

}  // namespace lumaforge
