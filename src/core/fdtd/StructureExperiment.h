#pragma once

// Waves through a finite engineered structure (RES-META-023): a plane-wave
// pulse sent onto the structure in the full-wave solver, and what comes back
// and what passes, as spectra.
//
// The set-up is a duct along x whose rigid side walls stand at the edges of
// the structure across y. A rigid wall is a mirror: when the structure's
// cell is mirror-symmetric about those planes, the duct is equivalent to a
// structure that repeats without end across y under a normally incident
// plane wave; otherwise it is that structure in a rigid-walled duct, and the
// result says which. The ends of the duct absorb (perfectly matched layers).
//
// Two runs are made on the same grid, with and without the structure:
//   incident     the pulse of the empty duct at the two measuring planes
//   reflected    (with) - (empty) at the plane in front of the structure
//   transmitted  (with) at the plane behind it
// Each plane's pressure is averaged across the duct: the amplitude of the
// plane-wave order. R = |reflected / incident|^2 and T = |transmitted /
// incident|^2 at each frequency are the power fractions carried by that
// order. Above the cut-off of the duct's first cross mode, c / (2 H), the
// structure can scatter into higher orders that the averages do not contain:
// there 1 - R - T is "not in the plane-wave order" (other orders plus
// absorption), not absorption alone. Below it, 1 - R - T is what the
// structure's materials and resonators absorbed, plus the energy still in
// the structure when the run ended (reported).
//
// Fidelity: transient spatial model; two dimensions.
#include "fdtd/FdtdRun.h"
#include "fdtd/StructureGrid.h"

namespace resonant::fdtd {

struct PlaneWaveOptions {
    std::vector<double> frequenciesHz;   // where the spectra are evaluated; all within (0, maxFrequencyHz]
    double maxFrequencyHz = 0.0;         // 0: the largest of frequenciesHz
    double pointsPerWavelength = 16.0;   // at maxFrequencyHz in the slowest fluid; never lowered
    double cellSize = 0.0;               // m; 0: from pointsPerWavelength
    double duration = 0.0;               // s; 0: automatic (see PlaneWaveSpectrum::durationBasis)
    double timeStepFraction = 0.9;       // the time step as a fraction of the scheme's stability limit, in (0, 1]: lowered for a
                                         // time-step refinement study (at a fixed cell size the result converges to the
                                         // semi-discrete solution; the cell size then sets what is left of the error)
    acoustics::StructureMaterial background;  // the fluid of the duct outside the structure
    int absorbingCells = 20;
    bool coupleResonators = true;        // attach the cells' lumped resonators (structureResonators)
    bool energyBalance = true;           // audit the energy between the measuring planes (CPU backend)
    int snapshots = 0;                   // pressure snapshots of the run with the structure
    compute::ComputeOptions compute;
    Status validate() const;
};

// The energy of the whole pulse, from the solver's audit of the box between the two measuring planes
// (FdtdGrid.h EnergyAudit): joules per metre of depth. The audit of the box closes to rounding; the split of
// what crossed the front plane into incident and reflected energy takes the incident energy from the run of
// the empty duct (the same pulse), which is the one assumption of the table.
//
//     incident = reflected + transmitted + absorbed + into resonators + stored at the end (+ residual)
//
// "transmitted" is everything that left through the rear plane, in every scattering order; "absorbed" is the
// attenuation of the fluids; "into resonators" is what the lumped resonators hold and have dissipated.
struct PlaneWaveEnergy {
    bool available = false;           // false on a backend without the audit (stated in the warnings)
    double incident = 0.0;
    double reflected = 0.0, transmitted = 0.0, absorbed = 0.0;
    double intoResonators = 0.0, resonatorStored = 0.0, resonatorDissipated = 0.0;
    double stored = 0.0;              // field energy between the planes when the run ended
    double sideWalls = 0.0;           // through the duct's side faces (zero for rigid walls)
    double residual = 0.0;            // what the audit of the box leaves unexplained
    double largestResidual = 0.0;     // its largest magnitude during the run
    double emptyDuctLoss = 0.0;       // incident - transmitted of the empty duct: the attenuation of the background, if any
    double fraction(double part) const { return incident > 0.0 ? part / incident : 0.0; }
    nlohmann::json toJson() const;
};

struct PlaneWaveSpectrum {
    std::vector<double> frequenciesHz;
    std::vector<Complex> reflection, transmission;  // pressure amplitude ratios of the plane-wave order
    std::vector<double> reflectedPower, transmittedPower;
    std::vector<double> remainder;                  // 1 - R - T
    std::vector<double> incidentPower;              // |incident|^2 at each frequency, relative to the largest: the pulse's spectrum
    PlaneWaveEnergy energy;                         // the whole pulse, from the solver's audit
    double crossModeCutoffHz = 0.0;                 // c / (2 H); 0 for a one-dimensional structure (no cross modes carried)
    bool mirrorWalls = false;                       // the duct stands for a structure repeated across y
    double residualEnergyFraction = 0.0;            // energy left in the grid at the end over its largest value
    // Frequency resolution of the record: the largest change of R or T when the spectra are taken from the first three
    // quarters of the record instead of all of it, and where. A structure that rings longer than the record has
    // narrow features the spectra smooth; this change bounds that error from above (the shorter record is the worse),
    // and a change above 0.01 is a warning, not a silent approximation.
    double recordLengthChange = 0.0;
    double recordLengthChangeHz = 0.0;
    // The grid and the run.
    int nx = 0, ny = 0;
    double dx = 0.0, dt = 0.0, duration = 0.0;
    double timeStepFraction = 0.0;  // dt over the scheme's stability limit
    int absorbingCells = 0;         // thickness of each absorbing end
    long steps = 0;
    int structureFirstCell = 0, structureLastCell = 0;  // along x
    int upstreamPlane = 0, downstreamPlane = 0, sourcePlane = 0;
    std::string durationBasis;
    StructureGridReport grid;
    size_t resonators = 0;
    std::vector<std::string> assumptions, warnings;
    // The run with the structure, when asked for: snapshots (nx * ny, Pa) with their times, and the material map.
    std::vector<double> snapshotTimes;
    std::vector<std::vector<float>> snapshots;
    std::vector<std::uint8_t> materialMap;
    std::vector<std::string> materialNames;
    nlohmann::json toJson() const;
};

// Runs the experiment. `structure` is placed by the function (its origin is ignored along x and y).
Result<PlaneWaveSpectrum> planeWaveResponse(const metastructure::Assembly& structure, const acoustics::StructureMaterials& materials,
                                            const PlaneWaveOptions& options, JobContext* context = nullptr);

}  // namespace resonant::fdtd
