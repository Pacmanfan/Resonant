// Angular multiplexing (REQ-CHAT-20261206-004, RES-COPT-021, demonstration D): one optical element
// that shows a different picture under each of several illuminations.
//
// A smooth surface sends each point's light one way for a given incidence. Another incidence moves
// and distorts the whole picture rather than replacing it (OpticsDemonstrations.ATiltedSunMoves...).
// So the element's aperture is divided into bands, one per condition, and each band is designed for
// its condition's light and target. Under condition k, band k draws picture k in the window. The
// other bands, designed for light from elsewhere, throw their pictures aside by about
// L (tan theta_k - tan theta_j); what of their light still falls in the window is cross-talk.
// Nothing is swapped: every picture is the one element traced under that light.
//
// The optimization is joint. Every round traces the one assembled element under every condition,
// and each condition's error (its target against what the element shows there, cross-talk
// included) corrects its band's next design (CausticDesign's correction). The round with the best
// weighted score over all the conditions is kept. With "joint": false each band is instead
// corrected by tracing it alone, as separate designs would be, for comparison. A condition's weight
// is both its share of the score and its share of the aperture.
//
// Separation is limited by the source. The window must be narrower than the throw between
// conditions, S < L * delta tan(theta), while every point is blurred by the source's angular
// diameter, L * 2 * alpha. A window therefore holds at most about delta tan(theta) / (2 alpha)
// resolvable cells across: 29 for the sun (alpha 0.27 degrees) with 15 degrees between conditions.
// Each picture also gets only its band's share of the light.
//
// JSON form "resonant.multi-condition-design", version 1, as a caustic design (CausticDesign.h)
// with the source and distribution given per condition:
//   {"id", "name", "kind", "ambient", "media", "element", "target" (the window),
//    "conditions": [{"id", "name", "source", "distribution" | "target": name, "weight": 1}, ...],
//    "targets": {name: distribution, ...} (optional, named by the conditions),
//    "partition": {"axis": "auto" | "x" | "y"} (the element's local axis the bands are laid along;
//                 auto: the axis along which the conditions' light differs most. Bands designed for
//                 different directions differ by a tilt along that axis, so seams across it can be
//                 matched by a constant; bands along the other axis leave steps of millimetres),
//    "joint": true,
//    "sweep": {"steps": 25, "wide": 3} (the transitions: illuminations between consecutive
//             conditions; a wide view this many times the window's size, 0 for none),
//    "settings": DesignSettings ("corrections": the rounds after the first)}
#pragma once
#include "optics/CausticDesign.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::optics {

struct IlluminationCondition {
    std::string id, name;
    double weight = 1.0;
};

struct MultiConditionSpec {
    std::string id = "multi-condition", name;
    std::vector<IlluminationCondition> conditions;
    std::vector<DesignSpec> designs;  // condition k's caustic design of the whole element
    std::string axis = "auto";
    bool joint = true;
    int sweepSteps = 25;
    double sweepWide = 3.0;
    nlohmann::json definition;        // as given

    nlohmann::json toJson() const { return definition; }
    static Result<MultiConditionSpec> fromJson(const nlohmann::json& j, const std::string& baseDirectory = {});
};

struct ConditionOutcome {
    std::string id, name;
    double weight = 1, share = 0;     // its share of the aperture
    double bandFrom = 0, bandTo = 0;  // m along the partition axis, in the designed face's frame
    TargetDistribution target;
    OpticalScene scene;               // the whole element under this condition
    TraceResult trace;
    Raster raster;                    // power per window cell
    ImageComparison metrics;
    double efficiency = 0;            // power in the window / emitted
    double ownFraction = -1;          // the window's power that came through this condition's band (-1: not measured)
    std::vector<double> ncc;          // the picture against every condition's target
    double score = 0;
    double angle = 0;                 // rad: the light's direction from the element's normal, signed along the axis
};

struct TransitionFrame {
    double position = 0;              // k + f: between condition k (f = 0) and k + 1
    double angle = 0;                 // rad, as ConditionOutcome::angle
    std::vector<double> ncc;          // the window's picture against every target
    double efficiency = 0;
    int nearest = -1;                 // the target the picture matches best
    Raster window, wide;
};

struct MultiConditionResult {
    MultiConditionSpec spec;
    HeightField field;                 // the shared element's designed face
    std::string axis;                  // "x" or "y"
    std::vector<ConditionOutcome> conditions;
    std::vector<std::vector<double>> separation;        // [lit by][target]: NCC
    std::vector<std::vector<double>> targetSimilarity;  // [i][j]: NCC of the targets themselves
    double score = 0, firstScore = 0;  // the best round's weighted score; the first round's
    int best = 0;
    double sag = 0, maxSlope = 0, seamStep = 0;  // seamStep: the largest height step left at a seam (m)
    std::vector<TransitionFrame> sweep;
    nlohmann::json rounds = nlohmann::json::array();
    nlohmann::json report;
};

Result<MultiConditionResult> runMultiConditionDesign(const MultiConditionSpec& spec, const TraceControl& control = {});

// target-<id>.png, lit-<id>.png per condition, sweep-NN.png (the wide view), surface.png, report.json.
Status writeMultiConditionOutputs(const MultiConditionResult& result, const std::string& folder);

}  // namespace resonant::optics
