#pragma once

// Localization (RES-META-026, Prompt 31 section 5.6): how far a computed
// field or mode is concentrated, and where, measured - never inferred from
// a picture.
//
// Measures of a non-negative density w on a map of square cells (the energy
// density of a computed field, or |p|^2 of a mode):
//
//   peak, peak position     the largest w and its cell centre
//   participation ratio     PR = (sum w)^2 / (N sum w^2) over the N cells: 1 for
//                           a uniform map; for a concentration of area A in a map
//                           of area S, about A / S (a Gaussian spot of width
//                           sigma gives exactly 4 pi sigma^2 / S)
//   localization region     the cells, connected to the peak cell, where w is at
//                           least `fraction` (default one half) of the peak: its
//                           area, the radius of the disc of the same area, its
//                           share of sum w, and the centroid of w over it
//
// Defect states. A cell of a crystal with a complete gap whose inclusion is
// removed (a point defect) can hold a state inside the gap: the crystal
// around it has no state at that frequency, so the state decays into it. The
// model is the supercell: n x n cells, the centre cell's regions removed,
// repeated without end (the plane-wave Bloch model with n times the harmonics
// along each translation). Every supercell state inside the host's gap
// (narrowed by the crystal's own n x n supercell at the same truncation) is a
// defect state; at the supercell's centre wavevector its |p|^2 gives the
// measures above and the defect cell's share. The defects of neighbouring
// supercells couple through n - 1 cells of crystal: the state's spread over
// the supercell's wavevectors (G, X, M) is that coupling, reported; it falls
// as n grows.
//
// Fidelity: post-processing (measures); modal (defect states).
#include "acoustics/BlochAcoustics.h"
#include "acoustics/FocusMetrics.h"

namespace resonant::acoustics {

struct LocalizationMeasures {
    double peak = 0.0;
    Vec3 peakPosition = Vec3::Zero();
    double participation = 0.0;
    double fraction = 0.5;               // the level of the region, relative to the peak
    size_t regionCells = 0;
    double regionArea = 0.0;             // m^2
    double equivalentRadius = 0.0;       // m: sqrt(area / pi)
    double regionShare = 0.0;            // share of sum w inside the region
    Vec3 centroid = Vec3::Zero();        // of w over the region
    double mapArea = 0.0;                // m^2
    nlohmann::json toJson() const;
};

// Fails for an empty or inconsistent map, a map without a positive value, or a fraction outside (0, 1).
Result<LocalizationMeasures> localization(const ScalarMap& map, double fraction = 0.5);

// The host cell repeated n x n times (n odd, 3 to 9), the regions of the centre cell removed. The host's
// lattice must be square, its regions not slabs, without resonators.
Result<metastructure::UnitCell> pointDefectSupercell(const metastructure::UnitCell& host, int n);

struct DefectOptions {
    int cells = 5;              // n: the supercell is n x n host cells
    int harmonics = 3;          // per host cell; the supercell takes n times as many along each translation
    int gridPerCell = 12;       // samples of |p|^2 per host cell and direction, for the measures
    bool convergence = true;    // the defect frequencies again with one harmonic per cell fewer
};

struct DefectState {
    int band = 0;                        // the supercell band at its centre wavevector, 0-based
    double frequencyHz = 0.0;            // at the supercell's centre wavevector
    double spreadHz = 0.0;               // largest minus smallest over G, X and M of the supercell: the coupling of neighbouring defects
    double defectCellShare = 0.0;        // share of |p|^2 in the defect's cell
    double cellArea = 0.0;               // that cell's share of the supercell's area: 1 / n^2
    double edgeRatio = 0.0;              // mean |p|^2 in the supercell's outer ring of cells over its mean in the defect's cell
    LocalizationMeasures measures;       // of |p|^2 over the supercell
    nlohmann::json toJson() const;
};

struct DefectAnalysis {
    metastructure::BandGap hostGap;
    double gapLowerHz = 0.0, gapUpperHz = 0.0;  // the gap used (see the header comment)
    metastructure::UnitCell supercell;
    int cells = 0;
    std::vector<DefectState> states;
    double convergence = -1.0;           // largest relative change of a defect frequency against the coarser truncation; -1 not computed
    std::string method;
    std::vector<std::string> assumptions, notes;
    nlohmann::json toJson() const;
};

Result<DefectAnalysis> defectStates(const metastructure::UnitCell& host, const StructureMaterials& materials, const DefectOptions& options = {});

}  // namespace resonant::acoustics
