#pragma once

// Stability after the field is removed (REQ-CHAT-20261130-016, Prompt 40 stage 6; RES-VMF-043, RES-VMF-007;
// docs/physics/FABRICATION_RECORD.md). Calculated, never asserted: with the field off the particles move
// under their buoyant weight, the added mass, the drag and the contacts of the particle dynamics
// (coupling/ParticleDynamics) - a fall in air, sedimentation in a liquid, a rise when lighter than the
// carrier - and the time at which the arrangement leaves its tolerance is reported, particle by particle,
// with the one-dimensional reference (the same forces along gravity) and the shape's deviation then (a
// uniform fall keeps the shape while losing the place). An arrangement that leaves is temporary: it was
// held by the field. One that stays for the computed time (resting on a support, neutrally buoyant) is
// stable for that time only, and not bonded: no consolidation is modelled.
//
// Not modelled: hydrodynamic interaction between particles (a cluster sediments faster than one particle,
// hindered settling slower), Brownian motion, convection and streaming in the carrier.

#include "coupling/FabricationRecord.h"
#include "coupling/ParticleDynamics.h"
#include "foundation/Result.h"

#include <vector>

namespace resonant::coupling {

// The root-mean-square deviation of `points` from `reference` (same order) after the best rigid motion
// (rotation and translation, Kabsch), and that motion's rotation angle (rad): the deviation of a shape.
double alignedDeviation(const std::vector<Vec3>& points, const std::vector<Vec3>& reference, double* rotationAngle = nullptr);

// Stokes's settling speed 2 (rho_p - rho_f) |g| a^2 / (9 mu), m/s along gravity (negative: the particle rises).
double stokesSettlingSpeed(const SmallParticle& particle, const CarrierFluid& fluid, double gravity);
// The terminal speed along gravity with the drag law of the dynamics (Schiller and Naumann), signed likewise.
double terminalSettlingSpeed(const SmallParticle& particle, const CarrierFluid& fluid, double gravity);
// The one-dimensional reference: the time to travel `distance` along the direction the particle settles
// (down, or up when it is lighter than the carrier) from the speed `v0` in that direction, under the
// buoyant weight, the added mass (inertial) and the drag law; overdamped, the particle moves at the
// speed at which drag balances the weight. -1 when it does not get there within `limit` seconds.
double oneDimensionalFallTime(const SmallParticle& particle, const CarrierFluid& fluid, double gravity, double distance, double v0 = 0.0,
                              bool inertial = true, double limit = 100.0);

// The decay of an arrangement from trajectories in which the field goes off at `offTime`: when each
// particle leaves its tolerance about its target (or is lost), the reference, the shape's deviation and
// the label.
RemovalDecay arrangementDecay(const ParticleRun& run, double offTime, const std::vector<Vec3>& targets, double tolerance,
                              const std::vector<SmallParticle>& particles, const CarrierFluid& fluid, const Vec3& gravity);

struct RemovalDecaySettings {
    std::vector<DynamicParticle> particles;  // where the field leaves them, with their velocities
    std::vector<Vec3> targets;               // the arrangement; empty: the particles' positions
    double tolerance = 0.0;                  // m
    CarrierFluid fluid = airCarrier();
    Vec3 gravity = Vec3(0.0, 0.0, -9.81);
    std::vector<ContactWall> walls;
    Vec3 regionLower = Vec3::Constant(-1.0), regionUpper = Vec3::Constant(1.0);
    double duration = 0.0;  // s; 0: twice the slowest reference (one second when nothing settles)
    int frames = 401;
    double relativeTolerance = 1e-8;
    Status validate() const;
};

// The particles with the field off from where it leaves them.
Result<RemovalDecay> fieldRemovalDecay(const RemovalDecaySettings& settings, JobContext* context = nullptr);

}  // namespace resonant::coupling
