#pragma once

// Stability and bifurcation analysis of dynamic systems (REQ-CHAT-20261128-124, RES-ADS-008,
// RES-ADS-009, ADR-000244). Established numerical methods, each with what it establishes:
//
//   equilibria          Newton's method on f(x) = 0; the eigenvalues of the Jacobian
//                       (central differences) classify the equilibrium LOCALLY: the
//                       linearization says nothing about the basin of attraction, and it is
//                       inconclusive when an eigenvalue has a zero real part.
//   periodic responses  shooting: the fixed point of the flow over one period; the
//                       eigenvalues of the monodromy matrix are the Floquet multipliers. A
//                       periodic response is locally asymptotically stable when all
//                       multipliers lie inside the unit circle. An autonomous limit cycle
//                       has one trivial multiplier 1 (along the orbit) and an unknown period.
//   continuation        pseudo-arclength continuation of the shooting problem in one
//                       parameter, which follows a branch around its turning points. A
//                       bifurcation is reported only with its evidence: a fold where the
//                       branch turns back AND a multiplier crosses +1; a period doubling
//                       where a multiplier crosses -1; a Neimark-Sacker bifurcation where a
//                       complex pair crosses the unit circle; a Hopf bifurcation of an
//                       equilibrium where a complex pair of eigenvalues crosses the
//                       imaginary axis.
//
// Not provided: branch switching at bifurcations, continuation of period-doubled or torus
// branches, global (Lyapunov-function) stability, basins of attraction.

#include "dynamics/Integrators.h"

#include <Eigen/Dense>

#include <complex>
#include <functional>
#include <string>
#include <vector>

namespace resonant::dynamics {

// An autonomous vector field dx/dt = f(x).
using Field = std::function<void(const Vector& x, Vector& dx)>;

// The Jacobian df/dx by central differences (step: relative to max(1, |x_i|)).
Eigen::MatrixXd jacobian(const Field& f, const Vector& x, double relativeStep = 1e-6);

inline constexpr const char* kLocalStabilityScope =
    "local: the linearization about this solution; it does not give the size of the basin of attraction and does not hold for large disturbances";

struct Equilibrium {
    Vector state;
    double residual = 0.0;   // |f(x)|
    int iterations = 0;
    std::vector<std::complex<double>> eigenvalues;
    // stable node, stable focus, unstable node, unstable focus, saddle, or "inconclusive
    // (non-hyperbolic)" when an eigenvalue's real part is zero within the tolerance.
    std::string classification;
    bool stable = false;      // every real part negative (locally asymptotically stable)
    bool hyperbolic = false;  // no real part within the tolerance of zero
    std::string scope = kLocalStabilityScope;
};
// The eigenvalues and classification at a given point (which must be an equilibrium).
Equilibrium classifyEquilibrium(const Field& f, const Vector& x, double zeroTolerance = 1e-7);
Result<Equilibrium> findEquilibrium(const Field& f, const Vector& guess, double tolerance = 1e-10, int maximumIterations = 60);

// A change of an equilibrium's stability along a parameter, with its evidence.
struct StabilityChange {
    std::string kind;  // "hopf" (a complex pair crosses the imaginary axis) or "real-eigenvalue" (a real eigenvalue crosses zero: a fold, transcritical or pitchfork bifurcation - which one this analysis does not decide)
    double parameter = 0.0;  // linear interpolation of the real part between the two bracketing values
    double frequency = 0.0;  // hopf: the imaginary part at the crossing, rad/s
    std::string evidence;
};
struct EquilibriumPath {
    std::vector<double> parameter;
    std::vector<Equilibrium> equilibria;
    std::vector<StabilityChange> changes;
};
// Follows one equilibrium through the parameter values (each solve starts from the
// previous equilibrium) and reports where its stability changes.
Result<EquilibriumPath> followEquilibrium(const std::function<Field(double parameter)>& family, const Vector& guess, const std::vector<double>& parameters);

struct ShootingOptions {
    int stepsPerPeriod = 400;        // Runge-Kutta 4
    double tolerance = 1e-10;        // on |flow(x) - x|, relative to max(1, |x|)
    int maximumIterations = 40;
    double differenceStep = 1e-6;    // for the monodromy matrix, relative to max(1, |x_i|)
};

struct PeriodicOrbit {
    Vector state;                    // a point of the orbit (forced: at the start of a drive period)
    double period = 0.0;
    double residual = 0.0;
    int iterations = 0;
    Eigen::MatrixXd monodromy;
    std::vector<std::complex<double>> multipliers;
    double largestMultiplier = 0.0;  // magnitude; an autonomous orbit's trivial multiplier 1 is left out
    bool stable = false;             // largestMultiplier < 1
    // Where the largest multiplier sits: "real-positive", "real-negative" or "complex". It
    // tells which bifurcation the orbit is closest to (+1: fold or symmetry breaking; -1:
    // period doubling; complex: Neimark-Sacker); it is not itself a bifurcation.
    std::string leading;
    std::string scope = kLocalStabilityScope;
};
// The periodic response of dx/dt = f(t, x), f periodic in t with the given period, near the guess.
Result<PeriodicOrbit> periodicOrbit(const Rhs& f, const Vector& guess, double period, const ShootingOptions& options = {});
// The Floquet multipliers about a known point of a periodic response (no Newton iteration).
PeriodicOrbit floquet(const Rhs& f, const Vector& onOrbit, double period, const ShootingOptions& options = {});
// A limit cycle of an autonomous field: the period is an unknown, fixed by a phase condition.
Result<PeriodicOrbit> limitCycle(const Field& f, const Vector& guess, double periodGuess, const ShootingOptions& options = {});

struct BranchPoint {
    double parameter = 0.0;
    Vector state;
    double period = 0.0;
    std::vector<std::complex<double>> multipliers;
    double largestMultiplier = 0.0;
    bool stable = false;
};
struct Bifurcation {
    std::string kind;       // "saddle-node", "period-doubling", "neimark-sacker" or "turning-point" (a fold of the branch without the multiplier evidence)
    double parameter = 0.0;
    Vector state;
    std::string evidence;   // what was computed
};
struct Branch {
    std::vector<BranchPoint> points;         // in the order followed
    std::vector<Bifurcation> bifurcations;
    bool complete = false;                   // reached the other end of the parameter range
    std::string stopped;                     // why it ended otherwise
};
struct ContinuationOptions {
    double from = 0.0, to = 0.0;        // the parameter range; the branch starts at `from`
    double step = 0.0;                  // the first arclength step, in scaled units (0: 1/200)
    double minimumStep = 1e-7, maximumStep = 0.02;
    int maximumPoints = 5000;
    std::vector<double> stateScale;     // the size of each state (default 1), so that the arclength weighs states and parameter alike
    ShootingOptions shooting;
};
// Follows the periodic responses of dx/dt = f(t, x; parameter) from the response near
// `start` at parameter `from`. `period(parameter)` is the forcing period at a parameter.
Result<Branch> continuePeriodicOrbits(const std::function<Rhs(double parameter)>& family, const std::function<double(double parameter)>& period,
                                      const Vector& start, const ContinuationOptions& options, JobContext* context = nullptr);

}  // namespace resonant::dynamics
