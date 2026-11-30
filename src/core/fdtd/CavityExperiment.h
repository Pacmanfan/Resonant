#pragma once

// The ring-down of a cavity in a finite structure (RES-META-026, Prompt 31
// section 5.6): a local resonance computed in the full-wave solver.
//
// A short pulse whose band covers [minHz, maxHz] is sent from a point inside
// the structure, which stands in an open region (perfectly matched layers on
// all sides). Once the pulse has passed, what keeps ringing at the probe is
// the field the structure holds: its resonances, identified from the probe's
// record by the matrix pencil (dsp/Resonance.h) with frequency, decay rate,
// quality factor and their spread over sub-windows. For a defect in a finite
// crystal the decay is the energy leaking through the crystal's outer cells
// (and absorbed by its materials, when they absorb): the quality factor
// grows as the cladding thickens, which the plane-wave supercell (an
// infinite crystal) cannot show.
//
// Fidelity: transient spatial model, two dimensions.
#include "dsp/Resonance.h"
#include "fdtd/FdtdRun.h"
#include "fdtd/StructureGrid.h"

namespace resonant::fdtd {

struct RingdownOptions {
    double minHz = 0.0, maxHz = 0.0;      // the band of interest: the pulse's and the identification's
    Vec3 regionMin = Vec3::Zero();        // the computed region (world x-y), m
    Vec3 regionMax = Vec3::Zero();
    Vec3 sourcePosition = Vec3::Zero();
    Vec3 probePosition = Vec3::Zero();
    double pointsPerWavelength = 16.0;    // at maxHz in the slowest fluid; never lowered
    double cellSize = 0.0;                // m; 0: from pointsPerWavelength
    double duration = 0.0;                // s after the pulse; 0: 300 periods at minHz
    acoustics::StructureMaterial background;
    int absorbingCells = 20;
    bool coupleResonators = true;
    compute::ComputeOptions compute;
    Status validate() const;
};

struct RingdownResult {
    std::vector<dsp::IdentifiedResonance> resonances;  // inside [minHz, maxHz], ascending frequency
    double relativeResidual = 0.0;                      // of the pencil's reconstruction
    int nx = 0, ny = 0;
    double dx = 0.0, dt = 0.0;
    long steps = 0;
    double pulseLength = 0.0;                           // s: the record starts after it
    StructureGridReport grid;
    size_t resonators = 0;
    std::vector<double> probe;                          // Pa, the whole record, sample n at (n + 1) dt
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson(bool withRecord = false) const;
};

Result<RingdownResult> cavityRingdown(const metastructure::Assembly& structure, const acoustics::StructureMaterials& materials,
                                      const RingdownOptions& options, JobContext* context = nullptr);

}  // namespace resonant::fdtd
