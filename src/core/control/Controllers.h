#pragma once

// Controllers that act on a MODEL (REQ-CHAT-20261128-127, ADR-000244): a discrete PID with
// output limits, anti-windup, a filtered derivative on the measurement and feedforward; and
// single-input state feedback / single-output observer gains by pole placement. Nothing here
// drives hardware.
//
// The PID, sampled every T (e = setpoint - measurement, y = measurement):
//
//     P[k] = kp e[k]
//     I[k] = I[k-1] + ki T e[k]                         (backward rectangle; see anti-windup)
//     D[k] = Tf / (Tf + T) D[k-1] - kd / (Tf + T) (y[k] - y[k-1])
//     F[k] = feedforwardGain * feedforward[k]
//     v[k] = P + I + D + F                              (the unsaturated output)
//     u[k] = min(max(v[k], outputMin), outputMax)
//
// The derivative acts on the measurement, not on the error: a step of the setpoint produces
// no derivative kick. Tf is the time constant of its first-order filter (backward Euler);
// Tf = 0 is the plain difference -kd (y[k] - y[k-1]) / T, which amplifies measurement noise by
// kd / T. The first sample has no previous measurement and a zero derivative.
//
// Anti-windup, when v leaves [outputMin, outputMax]:
//     None             the integral keeps integrating (it winds up; for comparison).
//     Clamp            conditional integration: the integral is not advanced in a sample whose
//                      output is saturated when the error would drive it further into the limit.
//     BackCalculation  I[k] = I[k-1] + ki T e[k] + (T / Tt)(u[k] - v[k]): the integral is
//                      pulled back in proportion to the excess, with the tracking time Tt
//                      (0: sqrt(Ti Td) when there is a derivative, else Ti; Ti = kp / ki,
//                      Td = kd / kp; never below T, at which the excess is removed in one sample).
// The limits are the controller's own: anti-windup needs them to equal the actuator's range.
//
// frequencyResponse is the transfer function of the FEEDBACK path, from -y to u (equal to that
// from e to u but for the derivative, which the setpoint does not pass), unsaturated, in the
// discrete forms at z = e^{j omega T}:
//     C = kp + ki T / (1 - z^-1) + kd (1 - z^-1) / (Tf (1 - z^-1) + T).
//
// State feedback u = -K (x - x_ref) + N r for ONE input by Ackermann's formula
// K = [0 ... 0 1] [B, AB, ..., A^(n-1) B]^-1 phi(A), phi the desired characteristic polynomial.
// The formula inverts the Kalman matrix and is ill-conditioned for high orders: the gain is
// verified (the eigenvalues of A - B K against the request) and refused when they do not agree.
//
// Not provided: gain scheduling, auto-tuning, two-degree-of-freedom setpoint weighting, LQR /
// LQG synthesis, multi-input pole placement, model-predictive control.

#include "control/LinearSystem.h"
#include "foundation/Result.h"

#include <complex>
#include <limits>
#include <vector>

namespace resonant::control {

struct PidGains {
    double kp = 0.0, ki = 0.0, kd = 0.0;  // output per error, per error second, per error rate
};

struct PidOptions {
    enum class AntiWindup { None, Clamp, BackCalculation };
    PidGains gains;
    double sampleTime = 0.0;  // s, > 0 (a discrete controller)
    double outputMin = -std::numeric_limits<double>::infinity(), outputMax = std::numeric_limits<double>::infinity();
    double derivativeFilterTime = 0.0;  // s; 0: unfiltered difference
    AntiWindup antiWindup = AntiWindup::Clamp;
    double trackingTime = 0.0;          // s, back-calculation (0: chosen, see above)
    double feedforwardGain = 0.0;       // u += feedforwardGain * feedforward (a known disturbance or operating condition)
    Status validate() const;
};

class PidController {
public:
    static Result<PidController> create(const PidOptions& options);
    struct Output {
        double value = 0.0;        // u, within the limits
        double unsaturated = 0.0;  // v
        bool saturated = false;
        double proportional = 0.0, integral = 0.0, derivative = 0.0, feedforward = 0.0;  // the terms (the integral after anti-windup)
    };
    Output update(double setpoint, double measurement, double feedforward = 0.0);  // one sample
    // Clears the derivative's memory and sets the integral (a bumpless start: the output wanted at zero error).
    void reset(double integral = 0.0);
    std::complex<double> frequencyResponse(double omega) const;  // not finite at omega T = 2 pi k when ki != 0
    const PidOptions& options() const { return o_; }
    double trackingTime() const { return trackingTime_; }  // the one in use
    double integral() const { return integral_; }

private:
    explicit PidController(const PidOptions& options);
    PidOptions o_;
    double trackingTime_ = 0.0;
    double integral_ = 0.0, derivative_ = 0.0, previousMeasurement_ = 0.0;
    bool hasPrevious_ = false;
};

// The gain K (1 x n) with eig(A - B K) at the desired poles, for the input column `input` of a
// continuous or a discrete system (the poles are then in the s or the z plane; they are placed
// as given, stable or not). Refused when the pair is not controllable, when the number of
// poles is not the order, when complex poles do not come in conjugate pairs, or when the
// computed gain does not reproduce the poles to 1e-6 (relative to the largest).
Result<Eigen::RowVectorXd> placePoles(const LinearSystem& s, const std::vector<std::complex<double>>& desired, int input = 0);
// eig(A - B K), for the caller to check (empty when the sizes do not match).
std::vector<std::complex<double>> closedLoopPoles(const LinearSystem& s, const Eigen::RowVectorXd& K, int input = 0);
// The static prefilter N that gives unit DC gain from r to the output under u = -K x + N r:
// N = 1 / G0 with G0 = -(C - D K)(A - B K)^-1 B + D (continuous) or (C - D K)(I - A + B K)^-1 B + D
// (discrete). Refused when the closed loop has a pole at the origin (at z = 1) or G0 is zero.
// It removes the steady error for the MODEL: a disturbance or a model error is not removed
// by a prefilter (that takes integral action).
Result<double> referenceGain(const LinearSystem& s, const Eigen::RowVectorXd& K, int output = 0, int input = 0);
// The observer gain L (n x 1) with eig(A - L C) at the desired poles for the output row
// `output`, by duality: L = placePoles(A^T, C^T)^T. Refused as placePoles is (not observable ...).
Result<Eigen::VectorXd> placeObserverPoles(const LinearSystem& s, const std::vector<std::complex<double>>& desired, int output = 0);

}  // namespace resonant::control
