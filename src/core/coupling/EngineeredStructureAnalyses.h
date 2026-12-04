#pragma once

// Analyses of engineered wave structures as functional structures
// (RES-META-021 and later; ADR-000241). The structure's description - a unit
// cell or an assembly (metastructure/CellAssembly.h) - is stored in the
// analysis settings of the functional structure, so the project file,
// revisions, studies, optimization, services, Python and MCP apply unchanged.
//
// Settings shared by these analyses:
//   "structure"   an assembly, or
//   "cell"        a unit cell (one cell, repeated without end where the analysis is a Bloch analysis)
//   "parameters"  { "<structure parameter key>": <number or parameter id>, ... } applied to the structure
//                 before it is analysed: this is how a design parameter of the functional structure drives
//                 the geometry (e.g. "region/inclusion/radius": "r")
//   "materialFrequencyHz"  the frequency at which frequency-dependent material values are read (0: nominal)
//   "materialOverrides"    { "<material reference>": { "density" | "soundSpeed" | "attenuation": <number> } }: values used
//                          instead of the library's, for what-if and tolerance studies; said in the result
// acoustic.periodic-bands also takes "defect": {"kind": "point", "cells", "harmonics"} (the states of the crystal with its
// middle cell emptied) or {"kind": "line", "rows", "channel", "harmonics", "points"} (the guided bands of emptied rows),
// from acoustics/Localization.h and acoustics/Waveguides.h (REQ-CHAT-20261128-090).
// Registered with the other functional analyses (coupling/FunctionalAnalyses.cpp).
#include "acoustics/StructureMaterials.h"
#include "foundation/Types.h"
#include <cstdint>
#include "functional/Analysis.h"
#include "metastructure/CellAssembly.h"
#include "fdtd/FocusExperiment.h"
#include "functional/Parameters.h"

#include <array>
#include <memory>

namespace resonant::coupling {

inline constexpr const char* kPeriodicBandsAnalysis = "acoustic.periodic-bands";
inline constexpr const char* kStructureTransmissionAnalysis = "acoustic.structure-transmission";
inline constexpr const char* kFullWaveTransmissionModel = "acoustic.fdtd.plane-wave-experiment";
inline constexpr const char* kLayeredTransmissionModel = "acoustic.layered.transfer-matrix";
inline constexpr const char* kStructureFocusingAnalysis = "acoustic.structure-focusing";
inline constexpr const char* kFullWaveFocusingModel = "acoustic.fdtd.focusing-experiment";
inline constexpr const char* kEffectivePropertiesAnalysis = "acoustic.effective-properties";
inline constexpr const char* kLongWaveEffectiveModel = "acoustic.effective.long-wave";
inline constexpr const char* kRetrievalEffectiveModel = "acoustic.effective.retrieval";
inline constexpr const char* kPlaneWaveBlochModel = "acoustic.bloch.plane-wave";
inline constexpr const char* kLayeredBlochModel = "acoustic.bloch.layered-transfer-matrix";

// The structure a functional structure describes, with its "parameters" applied; validated.
Result<metastructure::Assembly> engineeredStructureOf(const functional::FunctionalStructure& structure, const functional::Values& parameters);
// Its materials from the project's library, in the acoustic view.
Result<acoustics::StructureMaterials> engineeredStructureMaterials(const functional::FunctionalStructure& structure, const Project& project,
                                                                   const metastructure::ResolvedAssembly& resolved,
                                                                   const functional::Values& parameters);

// Effective density and bulk modulus of a slab from its complex reflection and transmission referenced to
// its faces (RES-META-027), relative to the surrounding fluid: the impedance-and-index retrieval already
// used for electromagnetic slabs (electromagnetics/Retrieval.h; the scalar wave problem is the same with
// p for E and v for H), with its branch tracking and its flags. rho_eff / rho0 = n z, K_eff / K0 = z / n.
struct AcousticRetrievedPoint {
    double frequencyHz = 0.0;
    Complex index, impedance;      // relative to the surrounding fluid
    Complex density, bulkModulus;  // relative to the surrounding fluid
    bool passive = true, illConditioned = false, nonlocal = false, antiresonance = false;
    double cellOverWavelength = 0.0;
};
struct AcousticRetrieval {
    std::vector<AcousticRetrievedPoint> points;
    std::vector<std::string> warnings;
};
Result<AcousticRetrieval> retrieveAcousticSlab(const std::vector<double>& frequenciesHz, const std::vector<Complex>& reflection,
                                               const std::vector<Complex>& transmission, double thickness, double cellSize,
                                               double surroundingSoundSpeed);

// A tolerance on one input of an engineered structure's analysis (RES-META-029).
//   target "parameter:<id>"                 a free parameter of the functional structure
//          "structure:<key>"                a parameter of the structure's description (metastructure keys)
//          "material:<reference>/<property>" density, soundSpeed or attenuation of a material, as an override
//          "setting:<name>"                 a numeric analysis setting (e.g. frequencyHz, for frequency variation)
struct StructureTolerance {
    std::string target;
    double halfWidth = 0.0;              // uniform: the half-width of the band; normal: the standard deviation
    bool relative = false;               // as a fraction of the nominal value
    std::string distribution = "uniform";  // "uniform" or "normal" (clipped at 3 sigma)
    std::string source;                  // where the tolerance comes from (required: a number without a source is not a tolerance)
};

// A tolerance study of a functional structure's analysis: the nominal result; for each tolerance alone, each
// metric at the two ends of its band (the local sensitivity and a ranking); and, over Latin-hypercube samples
// of all tolerances together, each metric's smallest, largest and mean value and its standard deviation - a
// robust range instead of a single ideal number. Samples that give no valid design are counted, not hidden.
// `metrics` empty: every metric of the analysis. The same seed gives the same samples.
Result<nlohmann::json> engineeredToleranceStudy(const functional::FunctionalStructure& structure, const Project& project,
                                                const std::vector<StructureTolerance>& tolerances, int samples, std::uint64_t seed,
                                                const std::vector<std::string>& metrics = {}, const std::string& modelId = {},
                                                JobContext* context = nullptr);

// The focusing experiment of a functional structure analysed by acoustic.structure-focusing, run once with its whole result
// kept (RES-META-033): the same set-up as the analysis (the structure or the designed lens, its materials, the source, the
// regions), the steady fields with and without the structure, the material map. For the visualization engine
// (coupling/EngineeredStructureVisualization.h) and the energy distribution (fdtd::powerBox); the analysis's metrics are the
// analysis's. `overrides`: values of free parameters used instead of the stored ones.
struct StructureFocusingRun {
    std::shared_ptr<const fdtd::FocusResult> result;
    nlohmann::json design = nullptr;            // the lens design, when the structure is a designed lens
    acoustics::MeasureRegion target, reference;  // as run
    functional::Values values;                   // the parameter values it ran with
    std::array<Vec3, 2> structureBounds{Vec3::Zero(), Vec3::Zero()};  // the structure's lower and upper corners (x, y)
};
Result<StructureFocusingRun> runStructureFocusing(const functional::FunctionalStructure& structure, const Project& project,
                                                  const functional::Values& overrides = {}, JobContext* context = nullptr);

void registerEngineeredStructureAnalyses(functional::AnalysisRegistry& registry);

}  // namespace resonant::coupling
