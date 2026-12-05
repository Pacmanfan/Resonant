#pragma once

// Inverse design of trapping fields (REQ-CHAT-20261130-017, Prompt 40 stage 7; RES-VMF-047..050; ADR-000293;
// docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 5; docs/physics/TRAPPING_INVERSE_DESIGN.md).
//
// The optimization framework's adapter for programmable trapping fields: which drive of the arrays traps
// particles at the targets and assembles them there. The optimizer changes what the rig can set - each
// array's element amplitude and, where the configuration allows it, the frequency. The element phases are
// designed for the targets inside every evaluation (designDrive: the Gor'kov force balance with the
// buoyant weight and the stiffness's eigenvalues, analytic gradient, limited-memory BFGS), so a candidate
// is a drive the arrays could be programmed with. The optimizer never assigns particle positions: no
// binding is a position; the traps are found in the computed field, and the assembly model integrates the
// particles from their start through the program (coupling/AcousticAssembly).
//
// Infeasible targets are reported with their binding limit before any search (trappingFeasibility):
// traps closer than the field can resolve, a target outside the space the arrays can trap in, a particle
// outside the radiation model's validity, a weight above the largest holding force the elements can make.
// Every candidate of infeasible targets is infeasible (a required constraint).
//
// Configuration:
//   {"arrays": {"frequency": Hz, "separation": m, "elementsPerSide": n, "pitch": m,
//               "amplitude": Pa at 1 m (the nominal drive), "maxAmplitude": Pa at 1 m (the elements' rated
//               drive; default the nominal)},          two equal opposed arrays (coupling::opposedArrays)
//    "medium": "air" | "water",
//    "particle": {"material": "expanded polystyrene" | "polystyrene" | "silica", "radius": m},
//    "targets": [[x, y, z], ...], "tolerance": m,
//    "frequencyRange": [Hz, Hz]                (the frequency is a variable only when given),
//    "start": [[x, y, z], ...]                 (the assembly model's particles; default the targets moved a
//                                               quarter wavelength along x),
//    "program": {"captureTime": s, "moveTime": s, "holdTime": s, "updateRate": Hz} (the assembly model's)}
// Bindings: array/<i>/amplitude (Pa at 1 m, every element of array i), frequency (Hz).
// Models: trapping.gorkov (the drive designed and its traps from Gor'kov's potential), trapping.assembly
// (that, and the particles integrated through the program with the drive designed at every update).
// Quantities (both models):
//   targets.feasible     1 when no binding limit is violated by the targets
//   trap.held            1 when every target has a trap within the tolerance that holds its particle
//   trap.positionError   m   the largest distance from a target to the nearest trap (1 m when there is none)
//   trap.offset          m   the design's largest equilibrium offset |F + W| / k_min
//   trap.stiffness       N/m the weakest stiffness eigenvalue of the traps at the targets
//   trap.holdingRatio    1   the smallest holding force over the buoyant weight
//   trap.depth           J   the smallest trap depth
//   trap.sideTraps       1   traps within a quarter wavelength of the targets' box that are at no target
//   field.peakPressure   Pa  the largest pressure amplitude at the targets
//   power.radiated       W   the sources' radiated acoustic power (mutual radiation included)
// trapping.assembly adds: assembly.positionError (m, at the end of the hold), assembly.meanError (m),
//   assembly.time (s: the last arrival; the capture, move and hold time when a particle never arrives),
//   assembly.placed, assembly.lost, assembly.collisions, assembly.energy (J radiated over the program),
//   assembly.stiffness (N/m, the holding field's weakest trap at the targets).

#include "coupling/AcousticRadiationForce.h"
#include "coupling/ParticleDynamics.h"
#include "coupling/TrappingField.h"
#include "foundation/Result.h"
#include "optimization/Evaluator.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kTrappingAdapterId = "acoustic.trapping";
inline constexpr const char* kTrappingGorkovModel = "trapping.gorkov";
inline constexpr const char* kTrappingAssemblyModel = "trapping.assembly";

// What the configuration states.
struct TrappingDesignProblem {
    TrappingSetup setup;                                // at the nominal drive and frequency
    double maxAmplitude = 0.0;                          // Pa at 1 m
    std::optional<std::pair<double, double>> frequencyRange;
    SmallParticle particle;
    ContactMaterial material;
    CarrierFluid fluid;
    Vec3 gravity = Vec3(0.0, 0.0, -9.81);
    std::vector<Vec3> targets;
    double tolerance = 0.0;                             // m
    std::vector<Vec3> start;                            // the assembly model's particles
    double captureTime = 0.02, moveTime = 0.2, holdTime = 0.1, updateRate = 1000.0;

    static Result<TrappingDesignProblem> fromConfiguration(const nlohmann::json& configuration);
};

// A limit that the targets violate, with the values that bind.
struct BindingLimit {
    std::string limit;         // "resolution", "region", "validity" or "trap force"
    std::vector<int> targets;  // the targets concerned (0-based)
    double value = 0.0, bound = 0.0;
    std::string unit;
    std::string statement;
    nlohmann::json toJson() const;
};

struct TrappingFeasibility {
    bool feasible = true;
    std::vector<BindingLimit> limits;
    nlohmann::json toJson() const;
};

// The targets' limits, checked before any search:
// - resolution: two targets closer than half the shortest wavelength the frequency can take (the spacing of
//   a standing wave's nodes): one field cannot hold both;
// - region: a target less than half a wavelength from an array's plane, or beside its aperture;
// - validity: the particle outside the radiation model's validity at a frequency the problem can take;
// - trap force: each target alone, its drive designed at the elements' rated amplitude, holds the particle
//   with less than its buoyant weight - with the amplitude it would need (the force grows as its square).
//   Necessary, not sufficient: several traps share the drive, and the evaluation finds their traps.
TrappingFeasibility trappingFeasibility(const TrappingDesignProblem& problem);

Result<std::shared_ptr<const optimization::DesignEvaluator>> bindTrappingAdapter(const nlohmann::json& projectSnapshot,
                                                                                const nlohmann::json& configuration);
void registerTrappingOptimization(optimization::AdapterRegistry& registry);

// The template's configuration: the reference levitator (two opposed 6 x 6 arrays at 40 kHz, 1.5 Pa nominal,
// 3 Pa rated) and two expanded polystyrene beads of 1 mm.
nlohmann::json trappingTemplateConfiguration();

}  // namespace resonant::coupling
