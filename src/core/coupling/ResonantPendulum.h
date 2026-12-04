#pragma once

// Demonstration N, the Resonant Pendulum (REQ-CHAT-20261128-053, RES-ADS-033..036, ADR-000300):
// the calculation behind every scene. Two identical pendulums are clamped on one steel
// torsion rod that runs between two bearings; the rod's piece between the clamps twists
// by the difference of their angles and is the only thing that couples them.
//
// The model is a nonlinear lumped network (oscillators/NonlinearNetwork.h) with two angle
// coordinates:
//
//     m L^2 theta_1'' + c theta_1' + c2 theta_1' |theta_1'| + m g L sin theta_1 + kappa (theta_1 - theta_2) = tau(t)
//     m L^2 theta_2'' + c theta_2' + c2 theta_2' |theta_2'| + m g L sin theta_2 + kappa (theta_2 - theta_1) = 0
//
// - each pendulum a point mass m on a rigid massless rod of length L with its full gravity
//   torque (a `pendulum` element: no small-angle linearization);
// - the coupling kappa = G J / s, the torsional stiffness of the rod's free piece of length s
//   between the clamps (G = E / (2 (1 + nu)) from the rod's material, J = pi d^4 / 32): a linear
//   twist, exact for an elastic rod; the rod's own inertia is neglected;
// - only in the damped and driven scenes: a viscous damper c at each pivot and the air's
//   quadratic drag on each bob, c2 = rho C_d A L^3 / 2 (a `quadratic-drag` element; the rods'
//   drag neglected);
// - only in the driven scenes: a harmonic torque tau(t) = tau_0 cos(omega t) on pendulum 1's pivot.
//
// The masses, the coupling and the drag follow from the apparatus' geometry and the
// project's materials; nothing is fitted and nothing is measured. Every number a scene shows
// is read from the result of computeResonantPendulum, whose energies are the network's own
// ledger: each pendulum's energy (kinetic plus gravity), the rod's twist energy (counted once,
// the coupling's), the work of the drive and the dissipation by damper and by drag; the
// residual of supplied = delta stored + dissipated is reported per run.

#include "foundation/Result.h"
#include "materials/Material.h"
#include "oscillators/EnergyTransfer.h"
#include "oscillators/NonlinearNetwork.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
class Project;
}  // namespace resonant

namespace resonant::coupling {

inline constexpr const char* kResonantPendulumExtension = "resonantPendulum";
inline constexpr const char* kResonantPendulumReportFormat = "resonant.resonant-pendulum-report";

// The apparatus as the project stores it (extension "resonantPendulum", {"version": 1, "apparatus": {...}}).
struct PendulumApparatus {
    std::string name = "Two pendulums on one steel torsion rod";
    // Geometry, m. The rod runs along X at `pivotHeight` above the base; pendulum 1 is clamped at
    // x = -spacing / 2, pendulum 2 at +spacing / 2; they swing in the Y-Z plane.
    double length = 0.5;          // the rod's axis to the bob's centre
    double bobRadius = 0.025;     // a solid sphere, its mass taken at its centre
    double spacing = 0.3;         // the rod's free piece between the clamps (its twisting length)
    double rodDiameter = 0.0018;  // the torsion rod
    double pivotHeight = 0.7;     // drawing only
    // Materials: ids in the project's library.
    std::string bobMaterial = "mat-steel", rodMaterial = "mat-steel", airMaterial = "mat-air";
    double dragCoefficient = 0.47;  // a sphere in the subcritical range (Re about 1e3 to 2e5), handbook value
    double gravity = 9.80665;       // m/s^2
    // The scenes.
    double releaseAngle = 0.3;      // rad: pendulum 1 held there and released at t = 0, pendulum 2 hanging at rest
    double pivotDamping = 0.01;     // N m s/rad: the damper at each pivot in the damped and driven scenes
    double driveTorque = 0.022;     // N m: the amplitude of the torque on pendulum 1's pivot in the driven scenes
    double freeDuration = 40.0;     // s, the free (lossless) release and the two mode runs
    double drivenDuration = 60.0;   // s, each driven build-up from rest
    double dampedDuration = 60.0;   // s, the damped release
    double sweepFromHz = 0.6, sweepToHz = 0.9;
    int sweepPoints = 121;
    int samplesPerSecond = 60;      // stored samples of each run (the integration step is finer)

    Status validate() const;
};
nlohmann::json toJson(const PendulumApparatus& apparatus);
Result<PendulumApparatus> pendulumApparatusFromJson(const nlohmann::json& j);
// The project's apparatus (the first of the extension), or why there is none.
Result<PendulumApparatus> pendulumApparatusOf(const Project& project);

// The model's parameters derived from the apparatus and the materials, each with where it comes from.
struct PendulumModel {
    double mass = 0.0;         // kg: rho_bob 4/3 pi r^3
    double inertia = 0.0;      // kg m^2: m L^2
    double shearModulus = 0.0; // Pa: E / (2 (1 + nu)) of the rod's material
    double coupling = 0.0;     // kappa, N m/rad: G (pi d^4 / 32) / s
    double gravityStiffness = 0.0;  // m g L, N m/rad (the small-angle stiffness of the gravity torque)
    double airDensity = 0.0;   // kg/m^3
    double drag = 0.0;         // c2, N m s^2/rad^2: rho C_d (pi r^2) L^3 / 2
    double damping = 0.0;      // c, N m s/rad
    std::vector<std::pair<std::string, std::string>> sources;  // quantity -> where it comes from
};
Result<PendulumModel> pendulumModel(const PendulumApparatus& apparatus, const MaterialLibrary& materials);
// The network of the model: coordinates "pendulum 1", "pendulum 2" (rad, N m); the coupling spring
// "torsion rod"; with losses the dampers "pivot damper 1" / "pivot damper 2" and the elements
// "air drag 1" / "air drag 2".
oscillators::NonlinearNetwork pendulumNetwork(const PendulumModel& model, double length, double gravity, bool losses);

// One computed motion of the pair.
struct PendulumRun {
    std::string id;     // free, in-phase, anti-phase, driven-in-phase, driven-anti-phase, damped
    std::string title;
    bool losses = false;
    double driveHz = 0.0;  // 0: no drive
    std::vector<double> initialAngle, initialRate;
    oscillators::NonlinearRecord record;
    // The ledger at the end: each pendulum's energy, the rod's, supplied and dissipated (J), and the residual.
    double energy1 = 0.0, energy2 = 0.0, rodEnergy = 0.0, supplied = 0.0, dissipated = 0.0;
};

struct PendulumResonance {
    std::vector<double> frequencyHz;
    std::vector<double> amplitude1, amplitude2;      // rad, first harmonic of the stepped sweep (nonlinear)
    std::vector<double> linear1, linear2;            // rad, the network linearized about rest (small-amplitude reference)
    std::vector<bool> converged;
    double peakLowHz = 0.0, peakHighHz = 0.0;        // the sweep's maxima of pendulum 1 below and above the modes' midpoint
    double peakLowAmplitude = 0.0, peakHighAmplitude = 0.0;
    // The steady state at each peak: the drive's mean power and the mean dissipated power (W) over one period.
    double suppliedLow = 0.0, dissipatedLow = 0.0, suppliedHigh = 0.0, dissipatedHigh = 0.0;
    std::vector<double> phaseLow, phaseHigh;         // rad, the pendulums' phases at each peak
    std::vector<double> steadyLow, steadyHigh;       // rad, the pendulums' amplitudes at each peak
};

struct ResonantPendulumResult {
    PendulumApparatus apparatus;
    PendulumModel model;
    // The small-amplitude modes of the network about rest (linearized), and their closed forms.
    std::vector<oscillators::NetworkMode> modes;
    double inPhaseHz = 0.0, antiPhaseHz = 0.0;                  // from the linearized network
    double inPhaseClosedFormHz = 0.0, antiPhaseClosedFormHz = 0.0;  // sqrt(g/L) / 2 pi, sqrt(g/L + 2 kappa / (m L^2)) / 2 pi
    double beatPeriod = 0.0;                                     // 1 / (f_anti - f_in), s
    double initialEnergy = 0.0;                                  // m g L (1 - cos theta_0), J
    std::vector<PendulumRun> runs;
    oscillators::EnergyTransfer transfer;  // of the free run, pendulum 1 -> 2
    oscillators::EnergyTransfer dampedTransfer;
    PendulumResonance resonance;
    double seconds = 0.0;  // compute time

    const PendulumRun* run(const std::string& id) const;
};

// Every run, the modes and the sweep. Cancelled through the context.
Result<ResonantPendulumResult> computeResonantPendulum(const PendulumApparatus& apparatus, const MaterialLibrary& materials, JobContext* context = nullptr);

// The pendulums' angles and rates at a time of a run (cubic Hermite between the stored samples,
// which uses the stored rates: exact at the samples). Time is clamped to the run.
struct PendulumState {
    double time = 0.0;
    double angle[2] = {0.0, 0.0}, rate[2] = {0.0, 0.0};
};
PendulumState pendulumStateAt(const PendulumRun& run, double time);
// A sample index at or before the time.
size_t pendulumSampleAt(const PendulumRun& run, double time);

// A number of the result by key ("mode.in-phase.frequency", "free.transfer.fraction", ...), SI units.
std::optional<double> pendulumQuantity(const ResonantPendulumResult& result, const std::string& key);
std::vector<std::string> pendulumQuantityKeys();
// The report: the apparatus, the model with its sources, every key quantity, each run's ledger.
nlohmann::json pendulumReport(const ResonantPendulumResult& result);

}  // namespace resonant::coupling
