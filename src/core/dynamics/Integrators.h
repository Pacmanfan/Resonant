#pragma once

// Time integration of dx/dt = f(t, x) (REQ-CHAT-20261128-123, RES-ADS-003, ADR-000244).
//
//   RungeKutta4      the classical fourth-order method with a fixed step: the local error is
//                    O(h^5), the global error O(h^4). For oscillators at a fixed number of
//                    steps per period (and for energies integrated with the same stages).
//   DormandPrince45  the Dormand-Prince 5(4) embedded pair with step-size control: a step is
//                    accepted when the scaled difference of the fifth- and fourth-order
//                    solutions is below one (scale = absolute + relative |x|), and the next
//                    step follows from the error. For transients whose time scales change.
//
// Both are explicit: a stiff system forces the adaptive step towards the stability limit;
// that is reported (a warning, or a failure at the minimum step), never integrated around.
// Implicit, Newmark, generalized-alpha and symplectic methods are not implemented.

#include "dynamics/SystemModel.h"

#include <functional>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::dynamics {

using Rhs = std::function<void(double t, const Vector& x, Vector& dx)>;

enum class Method { RungeKutta4, DormandPrince45 };
std::string_view toString(Method method);
Result<Method> methodFromString(std::string_view name);  // "rk4", "dopri45"

struct IntegrationOptions {
    Method method = Method::RungeKutta4;
    double step = 0.0;                 // RK4: the step (required); adaptive: the first step (0: chosen)
    double relativeTolerance = 1e-8;   // adaptive
    double absoluteTolerance = 1e-10;  // adaptive, in the units of each state
    double minimumStep = 0.0;          // adaptive; 0: 1e-12 of the interval
    double maximumStep = 0.0;          // adaptive; 0: the interval
    long maximumSteps = 20000000;
    Status validate() const;
};

struct Diagnostics {
    std::string method;
    double relativeTolerance = 0.0, absoluteTolerance = 0.0;  // adaptive only
    long steps = 0;        // accepted
    long rejected = 0;     // adaptive: steps repeated with a smaller size
    long evaluations = 0;  // of the right-hand side
    long restarts = 0;     // integrations started (one per interval between discontinuities)
    double smallestStep = 0.0, largestStep = 0.0;
    double runtimeSeconds = 0.0;
    bool failed = false;
    std::string failure;
    std::vector<std::string> warnings;
};

// Advances a state through intervals; the diagnostics accumulate. Advancing interval by
// interval is how a discontinuity (a controller update, a switched element, a new sample of
// an input) is handled: the caller ends an interval at the discontinuity and starts the
// next one there, so no step straddles it.
class Integrator {
public:
    explicit Integrator(IntegrationOptions options);
    // Integrates from t to tEnd (t < tEnd), updating t and x. RK4 divides the interval into
    // equal steps no longer than the configured step.
    Status advance(const Rhs& f, double& t, Vector& x, double tEnd);
    const Diagnostics& diagnostics() const { return d_; }
    const IntegrationOptions& options() const { return o_; }

private:
    void rk4(const Rhs& f, double t, Vector& x, double h);
    IntegrationOptions o_;
    Diagnostics d_;
    double h_ = 0.0;  // adaptive: the step proposed for the next call
    Vector k_[7], y_, g6_;
    long stiffSteps_ = 0;
};

struct Trajectory {
    std::vector<double> time;
    std::vector<Vector> state;  // [sample][state]
    Diagnostics diagnostics;
};
// The state at the given, increasing times (the first is the initial time).
Result<Trajectory> integrate(const Rhs& f, const Vector& x0, const std::vector<double>& times, const IntegrationOptions& options,
                             JobContext* context = nullptr);

// --- step convergence ---------------------------------------------------------------------

struct ConvergenceQuantity {
    std::string name;
    std::vector<double> values;     // at step, step/2, step/4 ...
    double observedOrder = 0.0;     // log2 of the ratio of the last two differences (NaN when undetermined)
    double estimatedError = 0.0;    // |finest - previous|: an estimate of the error of the previous level
    double relativeChange = 0.0;    // that difference relative to the finest value's magnitude
    bool converged = false;         // relativeChange <= tolerance
};
struct ConvergenceStudy {
    std::vector<double> steps;
    std::vector<ConvergenceQuantity> quantities;
    double tolerance = 0.0;
    bool converged = false;  // every quantity
};
// Runs `run(step)` at step, step/2, ... (levels >= 2; 3 for an observed order) and compares
// the quantities it returns. A quantity that still changes by more than the tolerance
// between the two finest levels is reported as not converged.
Result<ConvergenceStudy> stepConvergence(const std::function<Result<std::vector<double>>(double step)>& run, const std::vector<std::string>& names,
                                         double step, int levels = 3, double tolerance = 1e-3);

}  // namespace resonant::dynamics
