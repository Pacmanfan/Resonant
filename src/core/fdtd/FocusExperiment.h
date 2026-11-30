#pragma once

// Focusing by an engineered structure, computed (RES-META-024): a source, a
// structure, a target region; the steady field at the operating frequency
// from the full-wave solver, with and without the structure, and the
// focusing measures of both (acoustics/FocusMetrics.h).
//
// The engineer states the source (a plane-wave line of sources, or a point
// source at a position), the operating frequency, the target region (its
// position sets the working distance; its size the desired focus) and a
// reference region. Nothing is assumed about where the energy goes: the
// structure is written into the grid, the field is stepped in time until it
// is steady, and its complex amplitude at the operating frequency is taken
// from the last periods. The same run without the structure is the reference
// structure of the comparison: the gain is the ratio of the two target means.
//
// Fidelity: transient spatial model, two dimensions, open on all sides
// (perfectly matched layers). A "plane" source is a line of equal sources
// across the region: near the region's edges its field is not plane, and the
// reference run shows what it is.
#include "acoustics/FocusMetrics.h"
#include "acoustics/WaveDirections.h"
#include "fdtd/FdtdRun.h"
#include "fdtd/StructureGrid.h"

namespace resonant::fdtd {

struct FocusOptions {
    double frequencyHz = 0.0;
    double pointsPerWavelength = 16.0;  // in the slowest fluid; never lowered
    double cellSize = 0.0;              // m; 0: from pointsPerWavelength
    Vec3 regionMin = Vec3::Zero();      // the computed region (world x-y), m
    Vec3 regionMax = Vec3::Zero();
    std::string source = "plane";       // "plane": a line of sources at x = sourcePosition.x; "point": one source at sourcePosition
    Vec3 sourcePosition = Vec3::Zero();
    double incidenceAngle = 0.0;        // rad from +x toward +y, |angle| < 80 degrees: the "plane" line's sources are delayed by
                                        // (y - y0) sin(angle) / c, so that it sends a plane wave at this angle (oblique incidence)
    acoustics::StructureMaterial background;
    acoustics::MeasureRegion target, reference;
    double settleTime = 0.0;            // s before the analysis window; 0: three passes of the region's diagonal at the slowest speed
    double analysisPeriods = 8.0;
    int absorbingCells = 20;
    bool coupleResonators = true;
    bool referenceRun = true;           // also run without the structure
    int snapshots = 0;
    compute::ComputeOptions compute;
    Status validate() const;
};

struct FocusResult {
    int nx = 0, ny = 0;
    double dx = 0.0, dt = 0.0;
    Vec3 origin = Vec3::Zero();         // world position of the corner of cell (0, 0)
    long steps = 0;
    double frequencyHz = 0.0;
    std::vector<std::complex<double>> field, referenceField;  // steady complex pressure, nx * ny
    acoustics::CellFluids fluids, referenceFluids;
    acoustics::ScalarMap energy, referenceEnergy;             // time-averaged energy density
    acoustics::FocusMetrics metrics, referenceMetrics;
    bool hasReference = false;
    double gain = 0.0;                  // target mean with the structure / target mean without it
    double peakGain = 0.0;              // peak inside the target with the structure / the same without it
    double steadiness = 0.0;            // relative drift of the grid's mean energy between the last two tenths of the run
    StructureGridReport grid;
    size_t resonators = 0;
    std::vector<std::uint8_t> materialMap;
    std::vector<std::string> materialNames;
    std::vector<double> snapshotTimes;
    std::vector<std::vector<float>> snapshots;
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson(bool withFields = false) const;
};

// `structure` is used where its origin places it.
Result<FocusResult> focusingResponse(const metastructure::Assembly& structure, const acoustics::StructureMaterials& materials,
                                     const FocusOptions& options, JobContext* context = nullptr);

// The same experiment at several frequencies: the gain and the concentration ratio of each, and the range
// around the best frequency in which the gain stays above half its largest value.
struct FocusSweep {
    std::vector<double> frequenciesHz, gain, concentrationRatio, targetMean;
    std::vector<Vec3> peakPosition;
    acoustics::OperatingRange range;
    bool rangeAvailable = false;
    nlohmann::json toJson() const;
};
// Where the waves of a focusing experiment go (Prompt 31 section 5.4). On the line x = upstreamX (between
// yMin and yMax, in the background fluid, between the source and the structure) the reference run holds the
// incident wave alone and the run with the structure minus the reference run holds what the structure sent
// back; on the line x = downstreamX (behind the structure) the run with the structure holds what passed.
// Each has its angular spectrum (acoustics/WaveDirections.h) and its dominant direction. The shares are the
// power through a line's span over the incident power through the upstream span: a beam that leaves the
// span is not counted, so they are not the structure's reflectance and transmittance.
struct Redirection {
    acoustics::AngularSpectrum incident, reflected, transmitted;
    bool hasReflected = false, hasTransmitted = false;
    double incidentDirection = 0.0, reflectedDirection = 0.0, transmittedDirection = 0.0;  // rad from +x, dominant
    double reflectedShare = 0.0, transmittedShare = 0.0;
    double upstreamX = 0.0, downstreamX = 0.0, yMin = 0.0, yMax = 0.0;
    std::vector<std::string> notes;
    nlohmann::json toJson(bool withSpectra = false) const;
};
Result<Redirection> redirection(const FocusResult& result, double upstreamX, double downstreamX, double yMin, double yMax);

Result<FocusSweep> focusingSweep(const metastructure::Assembly& structure, const acoustics::StructureMaterials& materials, FocusOptions options,
                                 const std::vector<double>& frequenciesHz, JobContext* context = nullptr);

}  // namespace resonant::fdtd
