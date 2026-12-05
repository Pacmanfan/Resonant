#pragma once

// Acoustic assembly and the VMA-1 reference study (REQ-CHAT-20261130-015, Prompt 40 stage 5;
// RES-VMF-040..044; ADR-000293; docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 4.7;
// docs/physics/ACOUSTIC_ASSEMBLY.md). Level 2, on the particle dynamics of stage 4b.
//
// Targets: arrangements of positions with a tolerance - a line, a ring, a square lattice, a
// three-dimensional grid, or a user-defined object.
//
// The field program (how phased arrays assemble particles, as holographic acoustic tweezers do): each
// particle is trapped where it is (one trap per particle, the drive designed for the traps' positions at
// every update of the array - designDrive), each
// particle is assigned a target (the assignment of least total squared travel, Hungarian method), and
// the traps move along straight lines to the targets; then they hold, are reconfigured (moved to a
// second arrangement of the same count), hold again, and the field is ramped down and switched off.
// The particles are integrated through the whole program (coupling/ParticleDynamics): nothing is placed.
//
// The metrics are measured from the trajectories: the number of particles and their sizes, the
// target-position errors, the assembly time and order, collisions, trapping stability (the traps of
// the final field at the targets), particle loss, the field's pressure and energy density at the
// targets, the radiation force, the control energy (the sources' radiated acoustic power over time),
// the dissipation, the final geometric deviation (after the best rigid alignment), and the stability
// after the field is removed (when the arrangement leaves its tolerance). An arrangement held by the
// field is labelled temporary: with the field off the particles fall or sediment.
//
// Every run is written as the fabrication record of the frame of field-programmable matter engineering
// (fabricationRecord, coupling/FabricationRecord, REQ-CHAT-20261130-016): its feedstock, its program step by
// step, no consolidation (none is modelled) and the final structure, temporary when held by the field; the
// stability after the field is removed comes from coupling/FieldRemoval.
//
// VMA-1 assembles a small open lattice - the eight corners of a cube, two node planes of opposed arrays in
// air - and, when it cannot be assembled under the model, reduces the number of particles (a tetrahedron,
// a pair, one) and reports each attempt; a failed assembly is reported as failed.

#include "coupling/FabricationRecord.h"
#include "coupling/FieldRemoval.h"
#include "coupling/ParticleDynamics.h"
#include "coupling/TrappingField.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

struct AssemblyTarget {
    std::string name;
    std::string kind;              // "line", "ring", "square-lattice", "grid", "object"
    std::vector<Vec3> positions;   // m
    double tolerance = 0.0;        // m: a particle within it of its position is placed

    // Refuses no positions, a non-positive tolerance, non-finite positions, and (radius > 0) two
    // positions closer than a particle's diameter.
    Status validate(double particleRadius = 0.0) const;
    Vec3 centroid() const;
    nlohmann::json toJson() const;
    static Result<AssemblyTarget> fromJson(const nlohmann::json& j);
};

AssemblyTarget lineTarget(const Vec3& from, const Vec3& to, int count, double tolerance);
AssemblyTarget ringTarget(const Vec3& centre, double radius, const Vec3& normal, int count, double tolerance);
// columns x rows in the plane through `centre` normal to `normal`.
AssemblyTarget squareLatticeTarget(const Vec3& centre, double spacing, int columns, int rows, const Vec3& normal, double tolerance);
// nx x ny x nz along the world axes.
AssemblyTarget gridTarget(const Vec3& centre, const Vec3& spacing, int nx, int ny, int nz, double tolerance);
AssemblyTarget objectTarget(std::string name, std::vector<Vec3> positions, double tolerance);
// Rotated about `axis` through the centroid by `angle` (rad), scaled about the centroid, then shifted.
AssemblyTarget transformedTarget(const AssemblyTarget& target, const Vec3& axis, double angle, double scale = 1.0,
                                 const Vec3& shift = Vec3::Zero());

// The assignment of least total squared distance (Hungarian method): result[i] is the target of from[i].
std::vector<int> assignTargets(const std::vector<Vec3>& from, const std::vector<Vec3>& to);

// alignedDeviation (the deviation of a shape after the best rigid motion) is in coupling/FieldRemoval.

// The acoustic power radiated by omnidirectional point sources in free field, mutual radiation included:
// W = (2 pi / (rho c)) sum_i sum_j Re(A_i conj(A_j)) sin(k d_ij) / (k d_ij), A in Pa at 1 m (absorption
// neglected).
double radiatedPower(const std::vector<Vec3>& positions, const std::vector<Complex>& drive, double frequencyHz,
                     const acoustics::Medium& medium);

// Traps intended at points, and how near the traps of a field form to them.
struct TrapPlacement {
    std::vector<Vec3> targets;     // the intended trap positions
    std::vector<double> errors;    // each trap's distance from its target (-1: none found near it)
    std::optional<DriveDesign> design;  // the designed drive's summary (designed programs)
    double worst() const;          // the largest error (infinity when a trap was not found)
    nlohmann::json toJson() const;
};
// The traps of `field` nearest each target (findTraps with gravity, a twentieth of a wavelength refined by
// Newton's method, within a sixth of a wavelength of the target).
Result<TrapPlacement> findTrapsNear(const RadiationForceModel& model, const acoustics::FieldEvaluator& field, const std::vector<Vec3>& targets,
                                    const Vec3& gravity);

struct AssemblySettings {
    TrappingSetup setup;
    SmallParticle particle;
    ContactMaterial material;
    CarrierFluid fluid;
    Vec3 gravity = Vec3(0.0, 0.0, -9.81);
    AssemblyTarget target;                        // the arrangement to assemble
    std::optional<AssemblyTarget> reconfigured;   // the arrangement to reconfigure it into (same count)
    // The disordered start: given, or drawn (a stated seed) in the cloud, at least `startSeparation` apart
    // (0: two diameters). A drawn start is redrawn, up to `startDraws` times, until every capture trap
    // forms within `captureReach` of its particle (0: an eighth of the wavelength - inside the trap's basin,
    // which spans about a quarter): a disordered start the field can capture.
    std::vector<Vec3> initialPositions;
    int particleCount = 0;                         // drawn particles (0: one per target position)
    Vec3 cloudLower = Vec3::Zero(), cloudUpper = Vec3::Zero();
    unsigned seed = 1;
    double startSeparation = 0.0;
    int startDraws = 20;
    double captureReach = 0.0;
    // The drive at each update: designed for the traps' positions then (designDrive, warm-started from the
    // update before), or the balanced superposition of node traps there (`designDrives` false).
    bool designDrives = true;
    DriveDesignOptions design;
    TrapSignature signature = TrapSignature::Node;  // the superposed traps' signature (designDrives false)
    Vec3 nodeNormal = Vec3::UnitZ();
    // The program's phases, s.
    double captureTime = 0.02;      // traps at the particles' positions
    double moveTime = 0.3;          // to the targets
    double holdTime = 0.1;
    double reconfigureTime = 0.2;
    double rampDownTime = 0.02;     // the amplitude to zero
    double offTime = 0.05;          // the field off
    double updateRate = 1000.0;     // Hz
    Vec3 regionLower = Vec3::Constant(-0.02), regionUpper = Vec3::Constant(0.02);
    int framesPerSecond = 200;
    double relativeTolerance = 1e-7;  // the particle run's (Dormand-Prince, scaled states)

    Status validate() const;
};

struct AssemblyMetrics {
    int particles = 0;
    double radiusMean = 0.0, radiusSpread = 0.0, radiusMin = 0.0, radiusMax = 0.0;  // m (spread: standard deviation)
    std::vector<double> targetErrors;           // m, at the end of the first hold
    double meanError = 0.0, largestError = 0.0;  // m
    int placed = 0;                              // within the tolerance at the end of the hold
    double assemblyTime = -1.0;                  // s from the start of the move; -1: not assembled
    std::vector<double> arrivalTimes;            // per target: when its particle arrived to stay (-1: never)
    std::vector<int> assemblyOrder;              // the targets in order of arrival
    long collisions = 0, wallCollisions = 0;
    int lost = 0;
    // Trapping stability: the traps of the holding field at the targets.
    int trapsFound = 0;                          // targets with a stable trap within the tolerance
    double weakestStiffness = 0.0;               // N/m, the smallest eigenvalue over those traps
    double smallestHoldingRatio = 0.0;
    double smallestDepth = 0.0;                  // J
    // The field at the targets (holding field).
    double peakPressure = 0.0;                   // Pa, the largest |P| at the targets
    double energyDensity = 0.0;                  // J/m^3, the largest time-averaged acoustic energy density there
    double largestRadiationForce = 0.0;          // N, over every particle and frame
    double controlEnergy = 0.0;                  // J, the radiated power over the program
    double peakRadiatedPower = 0.0;              // W
    double dissipation = 0.0;                    // J, drag and contact
    double geometricDeviation = 0.0;             // m, RMS after the best rigid alignment (end of the hold)
    // Reconfiguration.
    bool reconfigured = false;
    int reconfiguredPlaced = 0;
    double reconfiguredLargestError = 0.0, reconfiguredDeviation = 0.0;
    // After the field is removed.
    double stabilityTime = -1.0;                 // s after the field is off when the first particle leaves its tolerance; -1: stays
    std::string stability;                       // the statement
    nlohmann::json toJson() const;
};

struct AssemblyRun {
    AssemblySettings settings;
    std::vector<Vec3> initial;
    std::vector<int> assignment;                 // particle -> target
    std::vector<int> reassignment;               // particle -> reconfigured target
    int startDraw = 0;                           // the draw of the start used (0: given)
    // The traps of the drives at the particles, at the targets and at the reconfigured targets.
    TrapPlacement capture, goal, reconfiguredPlacement;
    long designs = 0;                            // drives designed
    double largestOffset = 0.0;                  // m: the largest |F + W| / k_min of the designed drives
    std::vector<std::pair<std::string, double>> phases;  // name, start time (s)
    std::vector<double> phaseEnergy;             // J the sources radiate in each phase
    std::shared_ptr<const ParticleRun> run;
    std::shared_ptr<const FieldSchedule> schedule;  // the field at every update (the Studio draws it, REQ-CHAT-20261130-018)
    TrapSearch initialTraps;                     // traps near the particles at the start (step 3)
    AssemblyMetrics metrics;
    bool assembled = false;                      // every particle placed at the end of the hold, none lost
    std::string verdict;
    std::string label;                           // "temporary (held by the field)" unless stable after removal
    RemovalDecay removal;                        // after the field is off (coupling/FieldRemoval)
    std::vector<std::string> assumptions;
    nlohmann::json toJson() const;
};

Result<AssemblyRun> runAssembly(const AssemblySettings& settings, JobContext* context = nullptr);

// The run as a fabrication record: the feedstock (the particle and the carrier with their acoustic
// coupling properties, stated), the program's phases as steps (capture and hold: O2 positioning; moves: O1
// transport; ramp down and off: field removal) with their results, models and energy, consolidation none
// modelled, and the final structure at the end of the last hold - temporary when the arrangement leaves its
// tolerance without the field.
FabricationRecord fabricationRecord(const AssemblyRun& run);

// --- VMA-1 ---------------------------------------------------------------------------------------

struct Vma1Settings {
    int elementsPerSide = 16;   // two opposed square arrays of 40 kHz elements, 10.5 mm pitch, 60 mm apart
    double amplitudePa = 3.0;   // per element at 1 m
    double tolerance = 0.5e-3;  // m: a bead's radius
    unsigned seed = 1;
};
// The study: the eight corners of a cube of side one wavelength (two node planes a wavelength apart: a
// node trap's column has nodes every half wavelength), reconfigured by an eighth of a turn about the
// vertical; if they cannot be assembled, a regular tetrahedron of alternate corners (four), a pair, one.
// Each attempt is run and reported in full; the first that assembles ends the study.
Result<nlohmann::json> runVma1Study(const Vma1Settings& settings = {}, JobContext* context = nullptr);
// The settings of the study's first attempt, the cube (what runAssembly takes), so that another document of
// VMA-1 - the Matter Fabricator Studio's example (REQ-CHAT-20261130-018) - can be checked against it.
AssemblySettings vma1CubeSettings(const Vma1Settings& settings = {});

}  // namespace resonant::coupling
