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
// Registered with the other functional analyses (coupling/FunctionalAnalyses.cpp).
#include "acoustics/StructureMaterials.h"
#include "functional/Analysis.h"
#include "metastructure/CellAssembly.h"

namespace resonant::coupling {

inline constexpr const char* kPeriodicBandsAnalysis = "acoustic.periodic-bands";
inline constexpr const char* kStructureTransmissionAnalysis = "acoustic.structure-transmission";
inline constexpr const char* kFullWaveTransmissionModel = "acoustic.fdtd.plane-wave-experiment";
inline constexpr const char* kLayeredTransmissionModel = "acoustic.layered.transfer-matrix";
inline constexpr const char* kStructureFocusingAnalysis = "acoustic.structure-focusing";
inline constexpr const char* kFullWaveFocusingModel = "acoustic.fdtd.focusing-experiment";
inline constexpr const char* kPlaneWaveBlochModel = "acoustic.bloch.plane-wave";
inline constexpr const char* kLayeredBlochModel = "acoustic.bloch.layered-transfer-matrix";

// The structure a functional structure describes, with its "parameters" applied; validated.
Result<metastructure::Assembly> engineeredStructureOf(const functional::FunctionalStructure& structure, const functional::Values& parameters);
// Its materials from the project's library, in the acoustic view.
Result<acoustics::StructureMaterials> engineeredStructureMaterials(const functional::FunctionalStructure& structure, const Project& project,
                                                                   const metastructure::ResolvedAssembly& resolved,
                                                                   const functional::Values& parameters);

void registerEngineeredStructureAnalyses(functional::AnalysisRegistry& registry);

}  // namespace resonant::coupling
