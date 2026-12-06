// The achievable-target assessment (REQ-CHAT-20261206-015, RES-LUMA-009): what a passive optic
// can and cannot reproduce of a processed target, with the light, the distance and the optic the
// project has, and the adjustments that would help.
//
// It states plain geometric-optics limits, never a substitute for a design:
// - Energy: a passive optic only redirects light. At most the power through its aperture reaches
//   the target, so the image's mean irradiance is at most the irradiance on the optic times the
//   aperture's area over the target's; a grey target's brightest part gets (peak / mean) times
//   that mean. An entirely dark target is impossible (the light has to go somewhere); a uniform
//   one only spreads the light.
// - Blur: every point of the optic sends light over the source's angular size (the sun's disc,
//   a lamp's emitter seen from the optic, a laser's divergence), so the image is blurred by about
//   distance x angular size. Lit or dark details narrower than that cannot be reproduced.
// - Grey levels: neighbouring levels closer than the blur are mixed.
// The light's angular size comes from the optical engine's source for the project's light.
#pragma once

#include "LumaProject.h"
#include "TargetProcessing.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct TargetAdjustment {
    std::string id, label, why;
    nlohmann::json change;  // a workflow.update for a stage: {"stage": n, "settings": {...}}
};

struct TargetAssessment {
    std::string verdict;  // "achievable" | "limited" | "unrealistic"
    double litFraction = 0.0;      // of the target's area at or above half its peak
    double meanToPeak = 0.0;       // mean / peak
    double pixelSize = 0.0;        // m on the target
    double finestFeature = 0.0;    // m: the narrowest lit or dark detail (10th percentile of the runs)
    double blur = 0.0;             // m: distance x the light's angular size
    double angularSize = 0.0;      // rad: the light's full angular size seen from the optic
    double concentration = 0.0;    // the brightest part's irradiance over the irradiance on the optic (upper bound)
    double lostDetail = 0.0;       // fraction of the details narrower than the blur
    std::vector<std::string> findings;
    std::vector<TargetAdjustment> adjustments;

    nlohmann::json toJson() const;
};

// The light's full angular size seen from the optic (rad), from the engine source of the
// project's light; with the reason when it cannot be stated.
Result<double> lightAngularSize(const LumaProject& project);

TargetAssessment assessTarget(const GrayRaster& processed, const LumaProject& project);

}  // namespace lumaforge
