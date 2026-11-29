#pragma once

// Nonlinear lumped networks (REQ-CHAT-20261128-123, RES-ADS-004, RES-ADS-005, ADR-000244):
// a linear network (LumpedNetwork.h) with nonlinear elements attached to a coordinate or
// between two coordinates,
//
//     M x'' + C x' + K x + sum_e G_e f_e(x_e, v_e) = F(t),     x_e = x_i - x_j, v_e = x_i' - x_j'
//
// Each element kind is one entry of a closed catalog with its law, its parameters and
// their units, its stored energy (a conservative element) or dissipated power (a
// dissipative one), its range and its limitations. There are no free-form expressions.
//
// Energy: the ledger of the linear networks, extended. Kinetic 1/2 v^T M v; the linear
// springs' 1/2 x^T K x; each conservative element's stored energy U_e(x_e); dissipation per
// damping mechanism and per dissipative element; supply integral F . v. The element works
// integral f_e v_e dt are integrated with the same stages as the state, so
//   supplied = delta stored + dissipated                  (the whole network)
//   work of a conservative element = delta U_e            (each element, independently)
// hold to integration accuracy; the residuals are reported.

#include "dynamics/Integrators.h"
#include "dynamics/SystemModel.h"
#include "oscillators/LumpedNetwork.h"
#include "oscillators/Nonlinear.h"

#include <map>
#include <string>
#include <vector>

namespace resonant::oscillators {

struct ComponentParameter {
    std::string name, unit, meaning;
    double lower = 0.0, upper = 0.0;  // inclusive bounds
    bool required = true;
    double fallback = 0.0;
};

struct NonlinearComponent {
    std::string kind, title;
    std::string definition;   // the force f(x, v) the element exerts against the relative motion
    std::string energy;       // the stored energy U(x), or the dissipated power P(x, v)
    bool conservative = true; // otherwise dissipative
    std::vector<ComponentParameter> parameters;
    std::string range;        // where the law applies
    std::string limitations;
};
// polynomial-stiffness, pendulum, piecewise-stiffness, saturating-spring, quadratic-drag,
// amplitude-dependent-damping, coulomb-friction
const std::vector<NonlinearComponent>& nonlinearComponents();
const NonlinearComponent* findNonlinearComponent(std::string_view kind);

struct NonlinearElement {
    std::string kind, name;
    int i = 0, j = -1;  // between i and j, or to ground (j = -1)
    std::map<std::string, double> parameters;

    // Parameters known to the kind, inside their bounds, required ones present.
    Status validate() const;
    // The force against a relative displacement x and velocity v (the force on i is -force,
    // on j +force); the stored energy; the dissipated power; d force / d x at v = 0.
    double force(double x, double v) const;
    double stored(double x) const;
    double dissipation(double x, double v) const;
    double tangent(double x) const;
    bool conservative() const;
};

struct NonlinearNetwork {
    Network linear;
    std::vector<NonlinearElement> elements;
    // The units of the coordinates and of the generalized forces (a pendulum: rad and N m).
    std::string coordinateUnit = "m", forceUnit = "N";
    Status validate() const;
};

struct NonlinearOptions {
    double duration = 0.0;
    std::vector<double> x0, v0;  // default zero
    std::function<std::vector<double>(double)> force;  // per coordinate; empty: free response
    // The method; an RK4 step of 0 is 1/200 of the shortest period of the network linearized
    // about its initial state (a hardening element shortens the period with amplitude: check
    // with a convergence study).
    dynamics::IntegrationOptions solver;
    int samples = 400;
    // > 0: the run fails when any |x_i| exceeds it (a softening element's potential well left).
    double escapeDisplacement = 0.0;
};

struct NonlinearElementHistory {
    std::string name, kind;
    int i = 0, j = -1;
    bool conservative = true;
    std::vector<double> work;    // cumulative integral f v dt: stored (conservative) or dissipated
    std::vector<double> stored;  // U(x) at the sample (zero for a dissipative element)
    std::vector<double> force;   // the force against the motion at the sample
};

struct NonlinearRecord {
    std::vector<double> time;
    std::vector<std::vector<double>> displacement, velocity;  // [coordinate][sample]
    // [coordinate][sample]: kinetic + the coordinate's own (grounded) linear stiffness and
    // grounded conservative elements. Elements and springs between two coordinates are the
    // coupling's, never both resonators'.
    std::vector<std::vector<double>> energy;
    std::vector<double> couplingEnergy;
    std::vector<double> kinetic, potential;     // the whole network, per sample
    std::vector<double> supplied, dissipated;   // cumulative, per sample
    std::map<std::string, double> dissipatedByMechanism;  // total: linear mechanisms and dissipative elements (by name)
    std::vector<NonlinearElementHistory> elements;
    double residual = 0.0;          // max |supplied - (stored - stored(0)) - dissipated| / max energy scale
    double residualAbsolute = 0.0;
    double elementResidual = 0.0;   // max over conservative elements of |work - delta U| / max energy scale
    double step = 0.0;              // the RK4 step taken: the configured one, or shorter so that it divides the sample interval (0: adaptive)
    dynamics::Diagnostics diagnostics;
};
Result<NonlinearRecord> integrate(const NonlinearNetwork& network, const NonlinearOptions& options, JobContext* context = nullptr);

// --- harmonic steady state -------------------------------------------------------------

struct HarmonicDrive {
    int coordinate = 0;
    double amplitude = 0.0;  // F in F cos(omega t)
    double omega = 0.0;      // rad/s
};

struct SteadyOptions {
    std::vector<double> x0, v0;   // the state at t = 0 (which branch is reached depends on it)
    int stepsPerPeriod = 200;     // RK4
    int maximumPeriods = 4000;
    int window = 10;              // periods over which the response must hold still
    double tolerance = 1e-5;      // relative spread of the first-harmonic amplitude in the window; ten times that, in radians, for the phase
    int observe = -1;             // the coordinate tested for convergence (-1: the driven one)
    double escapeDisplacement = 0.0;
};

// The response after the transient, by time integration. The first harmonic of each
// coordinate is x_i ~ A_i cos(omega t - phi_i), projected over one drive period. `converged`
// says whether amplitude and phase held still over the window: a response that is not
// periodic with the drive (subharmonic, quasi-periodic, chaotic) or decays too slowly is
// reported as not converged. The steady state reached depends on the initial state; it is
// not assumed unique.
struct SteadyState {
    bool converged = false;
    int periods = 0;                       // integrated
    double spread = 0.0;                   // the amplitude's relative spread over the last window
    std::vector<double> amplitude, phase;  // per coordinate
    std::vector<double> peak;              // max |x_i| over the last period
    double distortion = 0.0;               // observed coordinate: the share of the mean square not in the first harmonic (and its mean)
    double suppliedPower = 0.0, dissipatedPower = 0.0;  // means over the last period
    std::vector<double> x, v;              // the state at the end (a whole number of periods: drive phase 0)
    dynamics::Diagnostics diagnostics;
};
Result<SteadyState> steadyState(const NonlinearNetwork& network, const HarmonicDrive& drive, const SteadyOptions& options = {},
                                JobContext* context = nullptr);

// --- as a state model, and the reference oscillators -----------------------------------------

// States: every displacement, then every velocity. Inputs: a force on every coordinate
// (excitations). Outputs: displacements, velocities and accelerations (measurable) and the
// stored energy and the dissipated power (derived). Parameters: masses, spring and damper coefficients (element
// structure only) and every element parameter.
Result<dynamics::StateModel> stateModel(const NonlinearNetwork& network);

// The network under F cos(omega t) on one coordinate as dx/dt = f(t, x), x = (displacements,
// velocities): the same equations as the state model, with its work arrays allocated once
// (for the many flows of shooting and continuation). One returned function serves one thread.
Result<dynamics::Rhs> drivenField(const NonlinearNetwork& network, const HarmonicDrive& drive);

// m x'' + c x' + k x + alpha x^3 = F(t): one coordinate "x", a cubic polynomial-stiffness element.
NonlinearNetwork duffingNetwork(const DuffingOscillator& d);
// The hilltops of a softening oscillator's potential, sqrt(k / |alpha|); 0 when hardening or linear.
double duffingEscapeDisplacement(const DuffingOscillator& d);

struct Pendulum {
    double mass = 1.0;        // kg (a point mass)
    double length = 1.0;      // m
    double gravity = 9.80665; // m/s^2
    double damping = 0.0;     // N m s/rad at the pivot
};
// m L^2 theta'' + c theta' + m g L sin(theta) = torque: one coordinate "theta" (rad), the
// inertia m L^2, a pendulum element; no small-angle linearization.
NonlinearNetwork pendulumNetwork(const Pendulum& p);

}  // namespace resonant::oscillators
