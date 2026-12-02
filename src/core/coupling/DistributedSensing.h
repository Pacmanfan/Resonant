#pragma once

// Local sensing, clocks and state estimation of a distributed system's nodes (Prompt 38 stage 3,
// REQ-CHAT-20261128-175; RES-DPS-014, -016, ADR-000286).
//
// A node knows its world through its instruments and its clock:
//
//   true phasor P (from the network operator)
//     -> the node's clock: a node that reads a phasor against its local time t + delta sees
//        P e^{-j w delta}; a phasor it emits against its local time appears as B e^{+j w delta}
//     -> bandwidth: a first-order low-pass on the demodulated phasor (exact discretization)
//     -> drift: the bias grows by driftPerSecond t
//     -> control::Sensor on the in-phase and the quadrature component (gain error, bias, noise,
//        saturation per component, quantization, calibration, latency, dropouts; seeded)
//     -> failure: after failsAt, dead (no reading) or stuck (the last reading repeats)
//
// The reading is a measurement, never the state; the estimator's output is an estimate, never
// the measurement. The record keeps the three apart.
//
// Estimation: control::KalmanFilter on a random walk of the phasor's two components (the field
// at a node changes in steps when the network's commands change; the walk's variance per update
// says how fast the filter follows). Assumptions: white Gaussian measurement noise of the
// sensor's stated standard uncertainty; the phasor's change is white. The normalized innovation
// squared is reported as the filter's consistency check. Clock estimation (synchronization) is
// in coupling/DistributedCoordination.h.
//
// Not added: an unscented Kalman filter. The models of this stage are linear in the estimated
// state (the phasor; the clock offset), where the Kalman filter is exact; control::
// ExtendedKalmanFilter covers nonlinear state models. A UKF is added only with a model that needs it.

#include "control/Estimators.h"
#include "control/Sensors.h"
#include "distributed/DistributedSystem.h"
#include "foundation/Result.h"
#include "foundation/Types.h"

#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

// A node's clock as the simulation knows it: its true offset from the global time, and the
// correction its synchronization has applied (what the node subtracts from its raw local time).
struct NodeClock {
    distributed::ClockModel model;
    double correction = 0.0;  // s
    double rawOffset(double t) const { return model.offset + model.driftPpm * 1e-6 * t; }
    double offset(double t) const { return rawOffset(t) - correction; }  // the node's local time minus the true time
    double local(double t) const { return t + offset(t); }
};

// The phase error a clock offset makes at a frequency: 2 pi f delta (rad).
double timingPhaseError(double frequencyHz, double offset);
// The coherence left when emitters focus by phase conjugation of a pilot with clocks off by
// delta_i: the pilot's phasor read against a local clock and the conjugate emitted against the
// same clock carry the offset twice. With weights w_i = the magnitude of each emitter's
// contribution at the target (A_i |H_i| for phase-only conjugation at amplitude A_i):
// |sum w_i e^{2 j w delta_i}|^2 / (sum w_i)^2 (1: perfect focus).
double conjugationCoherence(const std::vector<double>& weights, const std::vector<double>& offsets, double frequencyHz);
// Its expectation for many equal emitters with Gaussian offsets of standard deviation sigma:
// |E e^{2 j w delta}|^2 = exp(-(2 w sigma)^2).
double expectedConjugationCoherence(double frequencyHz, double sigma);

// The control::SensorModel of a declared sensor (one component). Without characteristics the
// instrument is ideal; a sample rate of 0 means one reading per control period.
control::SensorModel sensorModelOf(const distributed::SensorDeclaration& sensor, double controlPeriod, std::uint64_t seed);

struct PhasorReading {
    std::string sensor;
    double sampledAt = 0.0, availableAt = 0.0;  // s, true time
    Complex value{0.0, 0.0};                    // against the node's local clock; NaN when not valid
    bool valid = false;
    bool clipped = false;
    bool stuck = false;  // the record's knowledge: the node cannot tell a stuck reading from a good one
};

// A lock-in measurement of a harmonic quantity at a node: two channels of the declared
// characteristics, through the node's clock.
class PhasorSensor {
public:
    static Result<PhasorSensor> create(const distributed::SensorDeclaration& sensor, double controlPeriod, std::uint64_t seed);
    // t: true time of the tick; truePhasor: the field (true time reference); clockOffset: the node's offset now.
    std::optional<PhasorReading> sample(double t, Complex truePhasor, double clockOffset, double frequencyHz, double tick);
    const distributed::SensorDeclaration& declaration() const { return declaration_; }
    double standardUncertainty() const;  // of one component of a reading

private:
    PhasorSensor(const distributed::SensorDeclaration& d, control::Sensor in, control::Sensor quadrature)
        : declaration_(d), in_(std::move(in)), quadrature_(std::move(quadrature))
    {
    }
    distributed::SensorDeclaration declaration_;
    control::Sensor in_, quadrature_;
    Complex filtered_{0.0, 0.0};
    double lastTime_ = -1.0;
    std::optional<PhasorReading> lastValid_;
};

// A Kalman filter of a phasor at a node: state [Re, Im], random walk of variance q per update.
class PhasorEstimator {
public:
    static Result<PhasorEstimator> create(double measurementVariance, double walkVariance, Complex initial = {0.0, 0.0},
                                          double initialVariance = 1.0);
    Status update(const std::optional<Complex>& measurement);  // predict, then update when there is a measurement
    Complex estimate() const;
    double variance() const;          // of one component
    double innovationNorm() const;    // the last normalized innovation squared (2 degrees of freedom)

private:
    explicit PhasorEstimator(control::KalmanFilter f, double r) : filter_(std::move(f)), r_(r) {}
    control::KalmanFilter filter_;
    double r_ = 0.0;
};

}  // namespace resonant::coupling
