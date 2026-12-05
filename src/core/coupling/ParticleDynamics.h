#pragma once

// Particle dynamics in acoustic fields (REQ-CHAT-20261130-014, Prompt 40 stage 4b; RES-VMF-036..039;
// ADR-000293; docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 4.5;
// docs/physics/PARTICLE_DYNAMICS.md). Level 2, reduced-order.
//
// Each particle is a small sphere (coupling/AcousticRadiationForce) moving under
//
//   (m + m_a) dv/dt = F_rad + F_drag + (m - m_f) g + F_contact,
//
// m_a = rho_f V / 2 the added mass of a sphere, F_rad = -grad U from Gor'kov's potential of the field
// acting at the time, F_drag = -6 pi mu a v (1 + 0.15 Re^0.687) the Stokes drag with Schiller and
// Naumann's finite-Reynolds correction (Re = 2 rho_f |v| a / mu; refused above 800), the carrier at rest
// (streaming neglected), the buoyant weight, and contact: Hertz's law F = (4/3) E* sqrt(R*) delta^(3/2)
// between particles and with rigid planes, with Tsuji's dashpot alpha sqrt(m* k) delta^(1/4) d(delta)/dt
// whose alpha is computed so that a collision restores the stated coefficient of restitution at every
// impact speed; the contact never pulls (no adhesion) and has no friction.
//
// The overdamped limit, v = (F_rad + (m - m_f) g + F_contact) / (6 pi mu a f(Re)), is used only when the
// particle's response time (m + m_a) / (6 pi mu a) is small against the time over which the force on it
// changes (the drag over the field's stiffness, and the field's update interval); the choice and its
// numbers are stated. In that limit the contacts are elastic and resolved implicitly at short intervals
// (the drag dissipates), because an explicit Hertz contact in a viscous liquid would need steps of
// nanoseconds.
//
// Energy: the radiation force is conservative while the field is constant; at each update of the field the
// particles' potential changes by the field's work on them. The ledger: the change of the kinetic, radiation,
// gravitational and contact elastic energies equals the field's work less the drag and contact dissipation,
// to the integration error, which is reported.

#include "coupling/AcousticRadiationForce.h"
#include "coupling/TrappingField.h"
#include "dynamics/Integrators.h"
#include "foundation/Result.h"
#include "visualization/ParticleDataset.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

// --- drag ----------------------------------------------------------------------------------------

double particleReynolds(const CarrierFluid& fluid, double radius, double speed);  // 2 rho |v| a / mu
double dragCorrection(double reynolds);                                           // 1 + 0.15 Re^0.687
double stokesDragCoefficient(const CarrierFluid& fluid, double radius);           // 6 pi mu a, N s/m
// The speed at which the corrected drag equals `force`.
double terminalSpeed(const CarrierFluid& fluid, double radius, double force);
inline constexpr double kMaximumReynolds = 800.0;

// --- contact -------------------------------------------------------------------------------------

struct ContactMaterial {
    std::string name;
    double youngsModulus = 0.0;  // Pa
    double poissonRatio = 0.0;
    double restitution = 0.5;    // normal coefficient of restitution against a like body (stated)
    std::string basis;
    Status validate() const;
};
// Nominal, stated values (illustrative, not a measured batch); the elastic constants as in
// coupling/AcousticRadiationForce's particles.
ContactMaterial expandedPolystyreneContact();  // E 5 MPa, nu 0.1, e 0.5
ContactMaterial polystyreneContact();          // E 3.6 GPa (from c_l 2350 m/s, nu 0.35), e 0.8
ContactMaterial silicaContact();               // E 73 GPa, nu 0.17, e 0.9
ContactMaterial acrylicWall();                 // PMMA: E 3.2 GPa, nu 0.35, e 0.8

// Tsuji's alpha for a coefficient of restitution: the root of the dimensionless collision
// x'' = -x^(3/2) - alpha x^(1/4) x' (force clamped at zero), x(0) = 0, x'(0) = 1, leaving at -e.
double tsujiAlpha(double restitution);
// The dimensionless collision's exit speed for alpha (for the test).
double tsujiRestitution(double alpha);

struct HertzContact {
    double effectiveModulus = 0.0;  // E*, Pa: 1 / ((1 - nu1^2) / E1 + (1 - nu2^2) / E2)
    double effectiveRadius = 0.0;   // R*, m (a wall: the particle's radius)
    double reducedMass = 0.0;       // m*, kg (a wall: the particle's mass)
    double stiffness = 0.0;         // k = (4/3) E* sqrt(R*): F = k delta^(3/2)
    double restitution = 0.0;       // the pair's: the smaller of the two
    double alpha = 0.0, damping = 0.0;  // Tsuji: eta = alpha sqrt(m* k)
};
// radius2 = 0 and mass2 = 0: a rigid plane.
HertzContact hertzContact(double radius1, double mass1, const ContactMaterial& material1, double radius2, double mass2,
                          const ContactMaterial& material2);
// The elastic collision's duration, 2.868 (m*^2 / (R* E*^2 v))^(1/5), and its largest overlap,
// (15 m* v^2 / (16 E* sqrt(R*)))^(2/5), at impact speed v (Hertz; Johnson, Contact Mechanics, 11.2).
double hertzContactTime(const HertzContact& c, double speed);
double hertzMaximumOverlap(const HertzContact& c, double speed);

// --- the run -------------------------------------------------------------------------------------

struct DynamicParticle {
    SmallParticle particle;
    ContactMaterial material;
    Vec3 position = Vec3::Zero();
    Vec3 velocity = Vec3::Zero();
};

struct ContactWall {
    RigidPlane plane;
    ContactMaterial material;
};

enum class ParticleRegime { Automatic, Inertial, Overdamped };
std::string toString(ParticleRegime regime);

struct ParticleRunSettings {
    std::vector<DynamicParticle> particles;
    CarrierFluid fluid;
    Vec3 gravity = Vec3(0.0, 0.0, -9.81);
    std::vector<ContactWall> walls;
    Vec3 regionLower = Vec3::Constant(-1.0), regionUpper = Vec3::Constant(1.0);  // a particle that leaves is lost
    double duration = 0.0;     // s
    int frames = 101;          // recorded, evenly spaced, the first at t = 0
    ParticleRegime regime = ParticleRegime::Automatic;
    double overdampedLimit = 0.05;     // the response time against the force's time scale, at most
    double relativeTolerance = 1e-8;   // Dormand-Prince, on scaled states
    bool checkFields = true;           // the radiation model's region check on each field (RES-VMF-032)
    RadiationForceLimits limits;

    Status validate() const;
};

struct EnergyLedger {
    double kineticStart = 0.0, kineticEnd = 0.0;
    double radiationStart = 0.0, radiationEnd = 0.0;  // sum of U
    double gravityStart = 0.0, gravityEnd = 0.0;      // sum of -W . x
    double contactStart = 0.0, contactEnd = 0.0;      // Hertz elastic energy, (2/5) k delta^(5/2)
    double fieldWork = 0.0;          // the jumps of U at the field's updates
    double dragDissipation = 0.0, contactDissipation = 0.0;
    double residual = 0.0;           // (end - start) - (field work - dissipation)
    double relativeResidual = 0.0;   // over the largest change, work, dissipation or energy (not the gravitational energy)
    nlohmann::json toJson() const;
};

struct ParticleRun {
    std::string regime;         // "inertial" or "overdamped"
    std::string regimeReason;   // the numbers behind the choice
    double responseTime = 0.0;  // s: the largest (m + m_a) / (6 pi mu a)
    double forceTimeScale = 0.0;  // s: the shortest time over which the force on a particle changes
    std::vector<double> times;
    std::vector<std::vector<Vec3>> positions, velocities;      // [frame][particle]
    std::vector<std::vector<double>> radiationForce, speed;    // [frame][particle], N and m/s
    std::vector<double> radii;
    std::vector<int> lostAtFrame;        // -1: kept
    std::vector<std::string> lostReason;
    long collisions = 0, wallCollisions = 0;
    double largestReynolds = 0.0;
    double largestOverlapRatio = 0.0;    // overlap / the smaller radius
    long fieldUpdates = 0;
    EnergyLedger ledger;
    dynamics::Diagnostics diagnostics;
    std::string fidelity;
    std::vector<std::string> assumptions;
    nlohmann::json toJson() const;  // the summary (not the frames)
};

Result<ParticleRun> runParticles(const FieldSchedule& schedule, const ParticleRunSettings& settings, JobContext* context = nullptr);

// The trajectories as a particle dataset (simulated grains, persistent identity), with the speed and the
// radiation force's magnitude per frame; lost particles stay where they were lost.
Result<visualization::ParticleDataset> particleTrajectories(std::shared_ptr<const ParticleRun> run);

}  // namespace resonant::coupling
