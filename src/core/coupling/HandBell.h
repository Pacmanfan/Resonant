#pragma once

// A hand bell struck by its clapper (REQ-CHAT-20261129-006): the bell that rings, so that the
// Electric Bell starts from a real source instead of a prescribed one.
//
// The chain, every stage computed:
// 1. the bell: a bronze shell of revolution (an illustrative hand-bell profile, labelled as such:
//    no particular bell is copied), held at its crown by the handle, meshed with the layered
//    solid's 20-node elements (mechanics/LayeredSolid, revolution);
// 2. its modes: the finite-element eigenproblem, each mode classified by its nodal meridians n
//    (diameters) and nodal circles m, degenerate pairs kept, mass-normalized;
// 3. the strike: a clapper ball meets the lip with a stated speed; the Hertz contact force
//    F = K d^(3/2) acts between the ball and the bell's modal motion until they separate;
//    then the bell rings freely with a stated modal damping (assumed, and said so);
// 4. its sound: the bell's own vibrating surface radiates into the air. The full-wave solver
//    (fdtd) holds the bell as a rigid voxelized body and receives the surface's normal
//    velocity as volume-velocity sources in the fluid cells next to both faces; validated on a
//    pulsating sphere. Each mode's complex transfer from its modal velocity to the pressure at
//    the probe points is computed by a harmonic run at its frequency, so seconds of ringing
//    are a sum of modal contributions (valid for lightly damped, well separated modes);
// 5. the electrical chain: the bell's pressure on the resonator's face (on a rigid baffle)
//    drives the existing coupled transient of the cantilever, transducer and load;
// 6. what is heard: the pressure at a listener point, sampled as audio.
//
// Energy: the clapper's kinetic energy enters; after the contact the clapper keeps its rebound
// energy and the bell its modal energy (the Hertz contact is elastic: the difference is the
// numerical residual); the bell loses its energy to its structural damping and to radiation;
// the resonator receives the work of the sound on its face, and the load its share.

#include "acoustics/FieldGrid.h"
#include "coupling/ElectricBell.h"
#include "coupling/ElectricBellResponse.h"
#include "foundation/Result.h"
#include "manipulators/Helmholtz.h"
#include "mechanics/LayeredSolid.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

// The bell's definition.
struct HandBell {
    std::string id, name;
    // The inner surface's meridian from the lip (bottom) to the crown (top), (r, z) in m.
    std::vector<std::array<double, 2>> profile;
    double lipThickness = 0.0, crownThickness = 0.0;  // m, the wall varies linearly along the meridian
    mechanics::ElasticMaterial material;              // bronze, with its provenance
    double dampingRatio = 0.0;                        // every mode's; stated as assumed
    // The clapper: a ball on the bell's axis-plane, striking the inside of the lip.
    double clapperRadius = 0.0, clapperMass = 0.0;    // m, kg
    double clapperModulus = 0.0, clapperPoisson = 0.0;
    double strikeSpeed = 0.0;                         // m/s, at contact
    double strikeHeight = 0.0;                        // m above the lip where it hits (on the profile)
    Vec3 position = Vec3::Zero();                     // world: the lip's centre
    Vec3 axis = Vec3(0, 0, 1);                        // from the lip towards the crown
    // The mesh: 20-node solids. The reference resolves the partials with n >= 2 to within 0.5 % of a finer
    // mesh around the circumference, and the rocking pair (n = 1) with a meridian graded towards the
    // crown's clamp (REQ-CHAT-20261130-020).
    int elementsAlong = 20, elementsAround = 48, elementsThrough = 2;
    double gradingAlong = 0.85;  // the ratio of consecutive element lengths from the lip to the crown
    Status validate() const;
    nlohmann::json toJson() const;
    static Result<HandBell> fromJson(const nlohmann::json& j);
    // An illustrative hand bell: about 100 mm across the lip, bronze typical of bell metal
    // (E = 100 GPa, nu = 0.34, rho = 8600 kg/m^3), clapper of hardened steel.
    static HandBell reference();
};

// The bell as a layered body, held at the crown (the handle's clamp).
Result<mechanics::LayeredBody> handBellBody(const HandBell& bell);
mechanics::LayeredSupports handBellSupports();

struct HandBellMode {
    double frequency = 0.0;  // Hz
    std::string kind;        // bending (the lip moves radially), torsional (it turns about the axis), axial
    int nodalDiameters = 0;  // n: the number of nodal meridians is 2n
    int nodalCircles = 0;    // m (bending modes)
    int partner = -1;        // the other mode of a degenerate pair (n > 0), or -1
    Eigen::VectorXd shape;   // full dofs, mass-normalized
    double lipNormal = 0.0;  // the shape's normal displacement at the strike point (per unit modal coordinate)
};

struct HandBellModes {
    mechanics::LayeredMesh mesh;
    std::vector<HandBellMode> modes;
    int strikeNode = -1;     // the mesh node the clapper meets
    Vec3 strikeNormal = Vec3::Zero();  // into the bell's wall at that node (the clapper's direction)
    mechanics::CurvedWallCheck curvedWall;  // the mesh's curved walls (RES-MECH-025), stated in the assumptions
    std::vector<std::string> assumptions;
    nlohmann::json toJson() const;  // without the shapes
};
// A job's context, when given, is asked during the eigensolve whether to stop (REQ-CHAT-20261204-009); a
// cancelled calculation here and below fails with "cancelled".
Result<HandBellModes> handBellModes(const HandBell& bell, int count = 12, JobContext* context = nullptr);

struct HandBellStrike {
    std::vector<double> time, force, indentation;  // s, N, m during the contact
    double contactDuration = 0.0, peakForce = 0.0;
    double clapperEnergyIn = 0.0, clapperEnergyOut = 0.0, bellEnergy = 0.0, residual = 0.0;  // J
    double clapperVelocityOut = 0.0;  // m/s along the strike's normal after separation (negative: it rebounds)
    Eigen::VectorXd displacement, velocity;  // modal coordinates at separation
    std::vector<std::string> assumptions;
    nlohmann::json toJson() const;
};
Result<HandBellStrike> strikeHandBell(const HandBell& bell, const HandBellModes& modes, JobContext* context = nullptr);

struct HandBellRingingOptions {
    double duration = 2.0;           // s of ringing heard and fed to the chain
    double sampleRate = 44100.0;     // Hz, of the audio and of the chain's pressure input
    Vec3 listener = Vec3(-0.3, -0.5, 0.3);  // world, m
    double cellsPerWavelength = 10.0;       // of the full-wave runs at each kept mode
    int modes = 6;                   // radiating modes kept in the sound (the lowest the clapper excites)
    std::optional<acoustics::GridFrame> field;  // also each kept mode's pressure on this grid (for a volume view)
    bool chain = true;               // drive the system's resonator, transducer and load with the face's pressure
    // Where the bell hangs, mouth down towards the resonator's wall: its lip this high above the
    // wall's plane and its axis this far to the side of the face's centre, m. Not on the face's
    // axis: a bell's partials with n > 0 radiate nothing straight down its axis (their pressure is
    // antisymmetric about it), so a face right under the mouth hears only the n = 0 modes. The
    // clapper strikes on the side towards the face.
    double height = 0.12, offset = 0.12;
    double cellSize = 0.0;           // m, of the full-wave grid; 0: from the wall's thickness (at most 6 mm)
    double minimumFrequency = 0.0;   // Hz: partials below it are not kept in the sound
    // The radiated numbers' uncertainty: every partial is run again on a grid this much coarser,
    // and the change between the two resolutions is stated with each radiated number (the
    // staircase error of a body on the grid is first order in the cell size). 0: no second run.
    double resolutionCheck = 1.4;
    // A Helmholtz resonator between the bell's sound and the cantilever (REQ-CHAT-20261129-008):
    // its mouth flush in the wall where the face was, its cavity behind the wall with the
    // cantilever as part of the cavity's back wall, tuned to the partial the cantilever uses.
    bool helmholtz = true;
    std::optional<manipulators::HelmholtzSpec> helmholtzSpec;  // not given: neck 5 mm x 10 mm, cavity 15 mm radius, its length tuned
    int threads = 0;                 // of the full-wave runs; 0: every hardware thread
};

// The Helmholtz resonator between the bell's sound and the cantilever (owner's decision,
// REQ-CHAT-20261129-009; two-way since REQ-CHAT-20261129-011): its mouth flush in the wall where
// the cantilever's face was, the cantilever in its cavity's back wall. The lumped model
// (manipulators/Helmholtz) and the cantilever are solved together in time from the bell's blocked
// pressure at the mouth (solveCavityChain): the cantilever's swept volume loads the cavity.
struct HandBellHelmholtz {
    manipulators::HelmholtzSpec spec;
    manipulators::HelmholtzResult analysis;  // f0, Q, losses, the gain at resonance
    double tunedTo = 0.0;                    // Hz, the partial it is tuned to
    double gainAtPartial = 0.0;              // |p_cavity / p_incident| there (the blocked mouth pressure is twice the incident)
    std::vector<double> mouthPressure, cavityPressure;  // Pa, on HandBellRinging::time
    // Over the duration, J: the bell's sound's work at the mouth, and what the resonator does with it.
    // workOnBeam: the cavity's pressure's work on the cantilever's face; residual = mouth work -
    // re-radiated - viscous - stored (at the end) - work on the beam.
    double mouthWork = 0.0, reradiated = 0.0, viscousLoss = 0.0, stored = 0.0, workOnBeam = 0.0, residual = 0.0;
    double coupledGain = 0.0;      // |p_cavity / p_mouth| at the partial, steady, with the cantilever acting back
    double complianceRatio = 0.0;  // the cantilever's static volume compliance a^2 / k against the cavity's
    std::vector<std::string> assumptions;
    nlohmann::json toJson(bool withSeries = false) const;
};
// The cantilever retuned to a partial: its length scaled until its load-power resonance is at
// `frequency` (as ringHandBell does before the chain), the source's frequency set to it.
Result<ElectricBellSystem> tunedToPartial(const ElectricBellSystem& system, double frequency);
// The bell's prime: the first mode with two nodal diameters and no nodal circle at or above
// `minimumFrequency` (-1: none). ringHandBell tunes to it when it is among the kept partials.
int handBellPrime(const HandBellModes& modes, double minimumFrequency = 0.0);

// The default resonator tuned to `frequency` alone (the cavity's length found for it).
Result<manipulators::HelmholtzSpec> tunedHelmholtz(double frequency, double density = 1.204, double soundSpeed = 343.2);

// The cantilever in the back wall of the resonator's cavity, two-way (REQ-CHAT-20261129-011). With
// X the volume in through the neck and q the cantilever's tip deflection into the cavity (a its
// face's displaced volume per unit tip deflection, from the static shape):
//   M X'' + (R_rad + R_visc) X' + p_c = p_mouth(t),   p_c = (X + a q) / C
//   m q'' + c q' + k q + theta V = -a p_c,             E V' + A V = theta q'
// The cantilever reduced-order, the load linear (a rectifier is refused). The energies are carried
// along by the same fourth-order Runge-Kutta rule. The chain's three stages report their joins
// independently: what the resonator passes on is its own balance (mouth work - re-radiated -
// viscous - stored), what the cantilever receives is the cavity's pressure's work on its face.
struct HandBellCavityChain {
    HandBellHelmholtz helmholtz;
    // helmholtz-resonator -> resonator -> transducer-and-circuit; work is the mouth's, radiated the
    // re-radiation, structuralLoss the cantilever's; the samples' pressure is the cavity's.
    BellTransientResult chain;
};
// Over the mouth's own samples (from rest at the first), the cavity's pressure kept on each.
Result<HandBellCavityChain> solveCavityChain(const ElectricBellSystem& system, const manipulators::HelmholtzSpec& spec, const BellPressureInput& mouth,
                                             double tunedTo = 0.0, int samples = 4000, double stepsPerPeriod = 100.0, JobContext* context = nullptr);
// Steady at one frequency: the load's time-averaged power per squared blocked mouth amplitude
// (W/Pa^2), the cavity's pressure and the tip's deflection over the mouth's pressure.
struct HandBellCavityHarmonic {
    double frequency = 0.0, loadPower = 0.0, cavityGain = 0.0, tipPerPascal = 0.0;
};
Result<HandBellCavityHarmonic> cavityChainHarmonic(const ElectricBellSystem& system, const manipulators::HelmholtzSpec& spec, double frequency);
// The default resonator with the cavity's length that gives the load the most power at
// `frequency`, the cantilever acting back (scanned from 2 mm to 0.5 m, then refined).
Result<manipulators::HelmholtzSpec> tunedCavityForLoad(const ElectricBellSystem& system, double frequency);

// One kept mode's ringing after the strike: q(t) = Re(amplitude e^{s t}) for t >= 0 (from
// separation), s = -zeta w + j w sqrt(1 - zeta^2); its radiation as complex transfers from the
// modal velocity to the pressure (harmonic full-wave runs at its frequency).
struct HandBellPartial {
    int mode = 0;                       // index into HandBellModes::modes
    double frequency = 0.0, dampingRatio = 0.0;
    std::complex<double> amplitude;     // modal displacement, from the strike
    std::complex<double> faceTransfer, listenerTransfer;  // Pa per (m/s of modal velocity)
    std::vector<std::complex<double>> fieldTransfer;      // on options.field, the same
    double radiatedPower = 0.0;         // W per unit modal velocity amplitude: the flux through a box around the bell
    double surfacePower = 0.0;          // W, the same from the surface's own work on the air (an independent check)
    // The same on the coarser grid of the resolution check, and the relative change of each.
    std::complex<double> coarseFaceTransfer, coarseListenerTransfer;
    double coarseRadiatedPower = 0.0;
    double faceUncertainty = 0.0, listenerUncertainty = 0.0, powerUncertainty = 0.0;
    double radiationDampingRatio = 0.0; // the share of the decay that is radiation: P_rad / (2 w E) per unit amplitude
};

struct HandBellRinging {
    HandBell bell;
    HandBellModes modes;
    HandBellStrike strike;
    std::vector<HandBellPartial> partials;
    std::vector<double> time, facePressure, listenerPressure;  // s from the strike, Pa
    BellTransientResult chain;          // the resonator, transducer and load driven by the face's (or the cavity's) pressure
    bool chained = false;
    ElectricBellSystem chainSystem;     // the system as solved: the retuned cantilever
    std::optional<HandBellHelmholtz> helmholtz;  // the resonator between the bell's sound and the cantilever
    // The ledger from the strike to the load, J over the duration.
    double strikeEnergy = 0.0, bellEnergy = 0.0, radiatedEnergy = 0.0, dampedEnergy = 0.0, faceWork = 0.0, loadEnergy = 0.0;
    // The radiated numbers' relative uncertainty, from the two resolutions: the RMS of the change of
    // the face's and the listener's pressure against their RMS, and the change of the radiated energy.
    double faceUncertainty = 0.0, listenerUncertainty = 0.0, powerUncertainty = 0.0;
    double cellSize = 0.0, cellsAcrossRadius = 0.0;  // of the full-wave grid
    // Where the bell hangs: the world point of its lip's centre and its frame (columns: x towards
    // the face, y, z up its axis); the modes' mesh is in this frame.
    Vec3 origin = Vec3::Zero();
    Eigen::Matrix3d rotation = Eigen::Matrix3d::Identity();
    std::optional<acoustics::GridFrame> fieldFrame;  // the grid of the partials' fieldTransfer (options.field)
    std::vector<double> fieldDelay;                  // s, each grid point's travel time from the bell's centre
    std::vector<std::string> assumptions, fidelity;
    // The bell's displacement (full dofs of modes.mesh) at time t after the strike: sum of the
    // kept and the other modes' free ringing (physical size: a view that magnifies it says so).
    Eigen::VectorXd displacementAt(double t) const;
    // The pressure on options.field at time t (the kept partials' sum, each point from its travel
    // time from the bell's centre: the sound leaves the bell), Pa.
    std::vector<float> fieldAt(double t) const;
    nlohmann::json toJson(bool withSeries = false) const;
};
// The struck bell ringing, its sound at the face of the system's resonator and at the listener,
// and (options.chain) the electrical chain driven by it. The bell hangs beside the resonator's
// face (options.height, options.offset); the system's own source is not used.
// A job's context, when given, receives the progress of each part (the modes, the strike, each partial's
// full-wave runs, the sound in time, the chain) and is asked inside each whether to stop.
Result<HandBellRinging> ringHandBell(const HandBell& bell, const ElectricBellSystem& system, const HandBellRingingOptions& options = {},
                                     JobContext* context = nullptr);
// The same from the bell's modes already computed, handBellModes(bell, handBellRingingModeCount(options)),
// such as the demonstration's preview: the same result without solving the eigenproblem again (on the
// converged reference mesh the solve takes tens of seconds, REQ-CHAT-20261130-020).
Result<HandBellRinging> ringHandBell(const HandBell& bell, HandBellModes modes, const ElectricBellSystem& system, const HandBellRingingOptions& options = {},
                                     JobContext* context = nullptr);
// How many of the bell's lowest modes the ringing computes: its strike is integrated through them.
int handBellRingingModeCount(const HandBellRingingOptions& options);

// The listener's pressure as audio: 16-bit PCM, normalized to its peak (the scale is stated in
// the returned description), and written to a WAV file.
Status writeHandBellSound(const HandBellRinging& ringing, const std::string& path, std::string* description = nullptr);

}  // namespace resonant::coupling
