#pragma once

// Nonlinear resonance analysis of lumped networks (REQ-CHAT-20261128-124, RES-ADS-007..009).
//
//   sweeps      stepped-sine sweeps in the order given: each point starts from the final
//               state of the previous one, as a slow laboratory sweep does. Sweeping up and
//               down shows hysteresis; a sweep reaches only stable responses and says
//               nothing about which branch it left.
//   jumps       an amplitude discontinuity between two neighbouring sweep points. A jump
//               is an observation of the sweep, not a bifurcation classification.
//   branches    the periodic responses by pseudo-arclength continuation of the shooting
//               problem (dynamics/Stability.h), with Floquet multipliers: stable and
//               unstable parts, and bifurcations with their evidence.
//   linear      the response of the network without its nonlinear elements, for comparison.
//   equilibria  the rest positions of the unforced network and their local stability.
//
// The steady state is not assumed unique: sweeps report what they reach, continuation
// reports every response on the branch it follows (isolated branches are not found).

#include "dynamics/Stability.h"
#include "oscillators/NonlinearNetwork.h"

namespace resonant::oscillators {

struct SweepPoint {
    double omega = 0.0, force = 0.0;
    std::vector<double> amplitude, phase;  // per coordinate, first harmonic
    std::vector<double> peak;
    double distortion = 0.0;
    double suppliedPower = 0.0;
    bool converged = false;
    int periods = 0;
};

struct SweepOptions {
    int coordinate = 0;   // driven
    SteadyOptions steady; // x0, v0: the state before the first point
};
// A frequency sweep at a constant force amplitude; `omegas` in sweep order (rising: up).
Result<std::vector<SweepPoint>> frequencySweep(const NonlinearNetwork& network, double force, const std::vector<double>& omegas, const SweepOptions& options = {},
                                               JobContext* context = nullptr);
// An amplitude sweep at a constant frequency; `forces` in sweep order.
Result<std::vector<SweepPoint>> amplitudeSweep(const NonlinearNetwork& network, double omega, const std::vector<double>& forces, const SweepOptions& options = {},
                                               JobContext* context = nullptr);

struct Jump {
    size_t index = 0;  // between the points index and index + 1
    double fromParameter = 0.0, toParameter = 0.0;
    double amplitudeBefore = 0.0, amplitudeAfter = 0.0;
};
// Discontinuities of the observed amplitude along a sweep: a change of more than `ratio`
// between neighbours that is also several times the changes next to it.
std::vector<Jump> findJumps(const std::vector<SweepPoint>& sweep, int coordinate, bool overFrequency = true, double ratio = 1.3);

struct Hysteresis {
    bool present = false;
    double low = 0.0, high = 0.0;  // the parameter interval where the two sweeps differ
    double area = 0.0;             // integral of |A_up - A_down| over the parameter
};
// Compares an up and a down sweep over the same parameter values (in any order).
Hysteresis hysteresis(const std::vector<SweepPoint>& up, const std::vector<SweepPoint>& down, int coordinate, bool overFrequency = true, double tolerance = 0.02);

// The first-harmonic amplitude of the linear part of the network (no nonlinear elements).
Result<std::vector<double>> linearAmplitude(const NonlinearNetwork& network, int driven, int observed, double force, const std::vector<double>& omegas);

struct ResponsePoint {
    double omega = 0.0, force = 0.0;
    double amplitude = 0.0, phase = 0.0;  // observed coordinate, first harmonic
    double peak = 0.0;
    bool stable = false;
    double largestMultiplier = 0.0;
};
struct ResponseBifurcation {
    std::string kind;      // saddle-node, period-doubling, neimark-sacker, multiplier-through-plus-one, turning-point
    double omega = 0.0, force = 0.0, amplitude = 0.0;
    std::string evidence;
};
struct ResponseCurve {
    std::vector<ResponsePoint> points;  // in the order the branch was followed
    std::vector<ResponseBifurcation> bifurcations;
    bool complete = false;
    std::string stopped;
    std::string scope = dynamics::kLocalStabilityScope;
};
struct CurveOptions {
    int coordinate = 0;         // driven
    int observe = -1;           // -1: the driven coordinate
    int stepsPerPeriod = 200;
    double maximumStep = 0.01;  // arclength, in units of the range and of the response's size
    int maximumPoints = 5000;
};
// The branch of periodic responses over the frequency at a constant force, starting from
// the response reached from rest at `omegaFrom`.
Result<ResponseCurve> frequencyResponseCurve(const NonlinearNetwork& network, double force, double omegaFrom, double omegaTo, const CurveOptions& options = {},
                                             JobContext* context = nullptr);
// The same over the force amplitude at a constant frequency.
Result<ResponseCurve> forceResponseCurve(const NonlinearNetwork& network, double omega, double forceFrom, double forceTo, const CurveOptions& options = {},
                                         JobContext* context = nullptr);

struct NetworkEquilibrium {
    std::vector<double> displacement;
    dynamics::Equilibrium analysis;  // eigenvalues, classification, local scope
    double potential = 0.0;          // the stored energy at the equilibrium
};
// The equilibria of the unforced network reached by Newton's method from the given
// displacements (zero velocity), without duplicates. Which equilibria exist beyond those
// reached from the guesses is not established.
Result<std::vector<NetworkEquilibrium>> equilibria(const NonlinearNetwork& network, const std::vector<std::vector<double>>& guesses);

}  // namespace resonant::oscillators
