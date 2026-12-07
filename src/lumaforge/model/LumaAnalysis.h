// How good a calculated design is (REQ-CHAT-20261206-016, RES-LUMA-013, RES-LUMA-014): the
// independent forward trace of the designed optic compared with the target, in several measures
// explained in plain words, and how the projection changes when the light turns or the
// projection surface moves.
//
// The measures (the engine's ImageMetrics and IrradianceQuality; each describes the distribution
// after scaling the result to the target's total, the efficiency measures how much light):
//   similarity (NCC), structural similarity (SSIM), PSNR, the irradiance error (RMS), contrast,
//   edge sharpness and transition width (binary targets), coverage, uniformity, placement (the
//   centroid's shift) and size (the spread's ratio), the dark, middle and bright parts' errors
//   (grey targets), the light inside the intended image, and the energy ledger's closure.
// No single measure decides: the verdict needs the similarity, the structure and the light to
// agree. Good: NCC >= 0.9, at least 40 % of the light in the image, and for a binary target SSIM
// >= 0.6, for a grey one every region's error <= 10 % of the peak. Poor: NCC below 0.75, or a
// binary target's SSIM below 0.3, or a grey region's error above 20 %. Otherwise fair.
//
// The sensitivity traces (preview fidelity) are the designed optic with the light turned by
// 0.5 degree, a point light moved sideways by 2 mm, and the projection surface 5 % nearer and
// 5 % further; each reports the similarity, the light in the image and how far the image moved.
// They describe the optic's tolerance; they are not a full tolerance analysis.
#pragma once
#include "LumaProject.h"
#include "OpticsEngine.h"
#include "TargetAssessment.h"
#include "optics/ImageMetrics.h"
#include "optics/IrradianceQuality.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <string>
#include <vector>

namespace lumaforge {

struct ScreenImage;
struct BuiltScene;

struct MetricLine {
    std::string id, label;
    double value = 0;
    std::string shown;    // the value as shown ("0.93", "82 %", "1.2 mm")
    std::string rating;   // good | fair | poor | "" (informative)
    std::string meaning;  // the plain-language explanation
};

struct SensitivityCase {
    std::string id, label;  // light-angle | light-position | distance-nearer | distance-further
    double ncc = 0, efficiency = 0;
    double shift = 0;       // m: how far the image's centre moved
    double spread = 1;      // the image's size over the target's
    std::string summary;
};

struct DesignAnalysis {
    std::string verdict;    // good | fair | poor
    std::string headline;
    bool binary = true;     // the target's mode
    resonant::optics::ImageComparison metrics;        // the validated projection
    resonant::optics::IrradianceQuality quality;
    resonant::optics::ImageComparison solverMetrics;  // the solver's own final trace
    resonant::optics::ImageComparison blankMetrics;   // the unshaped optic's (the solver's first trace)
    double efficiency = 0;       // power in the intended image / power reaching the optic
    double outside = 0;          // of the power on the screen, the part outside the image
    double ledgerClosure = 0;    // |incident - every destination| / incident
    double cellWidth = 0, cellHeight = 0;  // m: the target grid's cells
    // A target of separate spots (a custom "points" definition): each spot's share of the light
    // in the image, asked (the target's) and achieved (the validated trace's), in the spots' order.
    struct Share {
        double asked = 0, achieved = 0;
    };
    std::vector<Share> shares;  // among the spots (summing to 1)
    double inSpots = 0;         // of the image's light, the part on the spots
    std::vector<MetricLine> lines;
    std::vector<SensitivityCase> sensitivity;
    std::vector<std::string> limitations;
    std::vector<TargetAdjustment> suggestions;
    nlohmann::json toJson() const;
};

// A screen recording of a trace of a built scene.
ScreenImage screenImageOf(const BuiltScene& built, const resonant::optics::IrradianceMap& map);

// The intended image's part of a screen recording (the middle of the 1.5x region), resampled by
// area onto an nx x ny grid; W/m² per cell.
resonant::optics::Raster imageRegion(const ScreenImage& screen, int nx, int ny);

// Each spot's share of the light in `values` (y up, over a width x height rectangle): every cell
// within three radii of a spot (at least half a cell) counts for the nearest spot; the shares are
// of the image's total.
std::vector<double> spotShares(const resonant::optics::Raster& values, double width, double height, const nlohmann::json& points);

// The analysis of a validated design. `validation` is the screen image of the independent trace,
// `ledger` its energy ledger summary, `report` the solver's design report.
DesignAnalysis analyseDesign(const LumaProject& project, const resonant::optics::DesignResult& design, const ScreenImage& validation,
                             const resonant::optics::EnergyLedger& ledger);

// Traces the designed project with the light and the projection surface changed (see above).
// `target` is the design's target raster.
Result<std::vector<SensitivityCase>> sensitivityAnalysis(const LumaProject& designed, const resonant::optics::Raster& target,
                                                         const std::function<bool()>& cancelled = {},
                                                         const std::function<void(double)>& progress = {});

// Adds the sensitivity's lines and suggestions to an analysis.
void addSensitivity(DesignAnalysis& analysis, std::vector<SensitivityCase> cases);

}  // namespace lumaforge
