#pragma once
// Microstructure geometry (REQ-CHAT-20261206-023, RES-OFAB-006, ADR-000338 decision 5): a relief as
// a height grid, its inspection and its export, independent of any physics. LumaForge's model
// makes one from a diffractive structure's phase (optics/DiffractiveStructure, the phase-to-depth
// conversion) and judges it against a process (ProcessFeasibility.h).
//
//   MicroRelief        heights h ≥ 0 [m] on nx × ny samples of pitch dx × dy, centred on the
//                      origin (sample (i, j) at ((i − nx/2) dx, (j − ny/2) dy), x fastest, row 0
//                      the lowest y), with its levels (empty: a continuous relief).
//   inspectRelief      the depth, the smallest feature and gap (run lengths of each level along
//                      the rows and columns; a continuous relief is split at its mid-depth), the
//                      steepest slope, the largest step between neighbours, and the export
//                      resolution against the smallest feature.
// Its exports are in ReliefExport.h.
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::fabrication {

struct MicroRelief {
    std::size_t nx = 0, ny = 0;
    double dx = 0.0, dy = 0.0;          // [m]
    std::vector<double> height;         // [m], x fastest
    std::vector<double> levels;         // the relief's discrete heights [m], ascending; empty: continuous
    std::string name = "relief";

    double x(std::size_t i) const { return (static_cast<double>(i) - static_cast<double>(nx / 2)) * dx; }
    double y(std::size_t j) const { return (static_cast<double>(j) - static_cast<double>(ny / 2)) * dy; }
    double at(std::size_t i, std::size_t j) const { return height[i + nx * j]; }
};

// Well formed: a size, positive pitches, as many finite heights as samples, levels ascending.
Status validateRelief(const MicroRelief& relief);
// The heights snapped to their nearest level (the levels kept); the largest change is returned
// through `largestChange` when given.
MicroRelief snapToLevels(const MicroRelief& relief, const std::vector<double>& levels, double* largestChange = nullptr);

struct ReliefInspection {
    double minHeight = 0.0, maxHeight = 0.0;
    double depth = 0.0;                 // max − min [m]
    std::size_t levelCount = 0;         // 0: continuous
    double smallestFeature = 0.0;       // the narrowest raised run (a feature) [m]; 0: none
    double smallestGap = 0.0;           // the narrowest lowered run (a gap) [m]; 0: none
    double maxSlope = 0.0;              // the steepest slope between neighbours [rad]
    double largestStep = 0.0;           // the largest height change between neighbours [m]
    bool stepped = false;               // levelled, or a jump of more than half the depth between neighbours
    double pitch = 0.0;                 // the export resolution: max(dx, dy) [m]
    double samplesPerFeature = 0.0;     // min(feature, gap) / pitch
    double width = 0.0, height = 0.0;   // the extent [m]
    std::string summary;
    nlohmann::json toJson() const;
};
ReliefInspection inspectRelief(const MicroRelief& relief);

}  // namespace resonant::fabrication
