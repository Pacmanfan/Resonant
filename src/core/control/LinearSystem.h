#pragma once

// Linear state-space models and their analysis (REQ-CHAT-20261128-127, ADR-000244).
//
//     continuous (sampleTime = 0):   dx/dt  = A x + B u        y = C x + D u
//     discrete   (sampleTime = T):   x[k+1] = A x[k] + B u[k]  y[k] = C x[k] + D u[k]
//
// What is provided, and the mathematics of each:
//
//   linearize        A = df/dx, B = df/du, C = dg/dx, D = dg/du of a dynamics::StateModel at an
//                    operating point (x0, u0), by central differences (truncation error
//                    h^2 f'''/6 with h = 6e-6 max(1, |x_i|)). The result describes small
//                    DEVIATIONS from the operating point and nothing else. The residual
//                    |f(x0, u0)| is returned: when it is not zero the point is not an
//                    equilibrium and the deviations are from a moving reference.
//   matrixExponential  e^M by scaling and squaring: M / 2^s with a norm of at most 1/2, the
//                    Taylor series to rounding, then s squarings.
//   discretize       the exact zero-order-hold equivalent: Ad = e^{A T},
//                    Bd = integral_0^T e^{A s} ds B, both read from the exponential of the
//                    augmented matrix [[A, B], [0, 0]] T. Exact for an input that is constant
//                    between the sampling instants, and only for such an input.
//   controllability, observability   the Kalman rank tests, with the singular values of
//                    [B, AB, ..., A^(n-1) B] (and of the dual): the rank counts the singular
//                    values above a relative tolerance. The matrices are built for a similar,
//                    diagonally balanced and time-scaled pair (T^-1 A T / |.|, T^-1 B): the rank
//                    is the same and does not depend on the units of the states. A rank from
//                    finite-precision singular values
//                    is a numerical statement: the singular values and the condition number are
//                    returned so that a nearly uncontrollable pair is seen as such.
//   poles, stable    the eigenvalues of A; strictly stable when all have Re < 0 (continuous) or
//                    |z| < 1 (discrete). For a linearization this is LOCAL stability of the
//                    operating point, never a statement about the nonlinear system at large.
//   frequencyResponse  G = C (p I - A)^-1 B + D at p = j omega (continuous) or p = e^{j omega T}.
//   stabilityMargins the gain, phase and delay margins of a loop transfer function L(j omega).
//
// Not provided: balanced realizations and model reduction, transmission zeros, the
// staircase (numerically robust) controllability form, multi-input pole placement, and any
// nonlinear stability analysis.

#include "dynamics/SystemModel.h"
#include "foundation/Result.h"

#include <Eigen/Dense>

#include <complex>
#include <functional>
#include <string>
#include <vector>

namespace resonant::control {

struct LinearSystem {
    Eigen::MatrixXd A, B, C, D;  // n x n, n x m, p x n, p x m (B, C may be empty: no inputs / outputs; an empty D is zero)
    double sampleTime = 0.0;     // 0: continuous
    std::vector<std::string> stateNames, inputNames, outputNames;  // empty, or one per state / input / output

    int order() const { return static_cast<int>(A.rows()); }
    int inputs() const { return static_cast<int>(B.cols()); }
    int outputs() const { return static_cast<int>(C.rows()); }
    bool discrete() const { return sampleTime > 0.0; }
    double feedthrough(int output, int input) const { return D.size() == 0 ? 0.0 : D(output, input); }
    // Consistent sizes (at least one state), finite entries, a sample time >= 0, names that
    // match the sizes when given.
    Status validate() const;
};

struct Linearization {
    LinearSystem system;        // continuous; in deviations from (x0, u0)
    double residual = 0.0;      // |f(x0, u0)|, Euclidean, in the units of the state derivatives
    bool equilibrium = false;   // residual <= 1e-9 (1 + |A| |x0| + |B| |u0|)
    std::string scope;          // what the linear model is valid for
};
// The model is evaluated at the time `time` (a model that depends on time explicitly is
// linearized at that instant only). Refused when the sizes do not match the model or the
// model returns a non-finite value near the operating point.
Result<Linearization> linearize(const dynamics::StateModel& model, const dynamics::Vector& x0, const dynamics::Vector& u0, double time = 0.0);

// e^M of a square matrix. A matrix that is not square gives an empty matrix, a non-finite
// one a matrix of NaN.
Eigen::MatrixXd matrixExponential(const Eigen::MatrixXd& m);

// The zero-order-hold equivalent of a continuous system at the sample time (C and D are
// unchanged). Refused for a system that is already discrete or a sample time that is not > 0.
Result<LinearSystem> discretize(const LinearSystem& continuous, double sampleTime);

struct RankTest {
    int rank = 0;
    int order = 0;
    bool full = false;                    // rank == order
    std::vector<double> singularValues;   // of the Kalman matrix of the balanced pair, descending
    double conditionNumber = 0.0;         // largest / smallest singular value (infinite when the smallest is zero)
    int deficiency() const { return order - rank; }  // the number of unreachable / unobservable directions
};
// rank: the singular values above relativeTolerance times the largest. An invalid system
// gives rank 0 of order 0.
RankTest controllability(const LinearSystem& s, double relativeTolerance = 1e-10);
RankTest observability(const LinearSystem& s, double relativeTolerance = 1e-10);

std::vector<std::complex<double>> poles(const LinearSystem& s);
// Strictly: every pole has Re < 0 (continuous) or |z| < 1 (discrete). A pole on the boundary
// is not stable. Of a linearization: local to the operating point.
bool stable(const LinearSystem& s);

// From one input to one output. NaN for an index outside the system; not finite at a pole.
std::complex<double> frequencyResponse(const LinearSystem& s, double omega, int input = 0, int output = 0);

// Margins of a loop transfer function L(j omega) (negative feedback, the closed loop is
// 1 + L = 0), given as a callable so that a pure delay e^{-j omega tau} is included exactly.
//
//   phase crossover   L is real and negative (the phase is -180 degrees modulo 360);
//                     gain margin = 1 / |L| there, the smallest over all such frequencies
//   gain crossover    |L| = 1; phase margin = 180 degrees + arg L, wrapped into
//                     (-180, 180], the smallest over all such frequencies
//   delay margin      the smallest phase margin [rad] / omega over the gain crossovers: the
//                     additional pure delay that brings a crossover to -180 degrees. Zero when
//                     a phase margin is not positive.
//
// The crossings are found between the points of a logarithmic grid on [omegaMin, omegaMax]
// and refined by bisection: a crossover outside the interval, or a pair of crossings between
// two neighbouring grid points, is not seen. Without a crossover the margin is infinite and
// the `has...` flag is false. The numbers are margins of the LINEAR loop L; they say that
// the closed loop is stable only together with Nyquist's criterion (for a loop that is
// open-loop stable and has one crossover of each kind: both margins positive / above one).
struct Margins {
    bool valid = false;            // false: the arguments were unusable (see reason); the numbers are NaN
    std::string reason;
    double gainMargin = 0.0;       // factor (> 1: the gain may rise by it)
    double gainMarginDb = 0.0;
    double phaseCrossover = 0.0;   // rad/s, of the smallest gain margin (0 without one)
    bool hasPhaseCrossover = false;
    double phaseMarginDeg = 0.0;
    double gainCrossover = 0.0;    // rad/s, of the smallest phase margin (0 without one)
    bool hasGainCrossover = false;
    double delayMargin = 0.0;      // s
    std::vector<double> phaseCrossovers, gainCrossovers;  // all that were found, ascending
    std::string scope;
};
Margins stabilityMargins(const std::function<std::complex<double>(double omega)>& loop, double omegaMin, double omegaMax, int points = 4000);

}  // namespace resonant::control
