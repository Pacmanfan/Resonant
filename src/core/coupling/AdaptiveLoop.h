#pragma once

// The tracking and retuning loop of an adaptive resonator (REQ-CHAT-20261128-128, -129,
// RES-ADS-021, RES-ADS-022, RES-ADS-024, ADR-000244). Everything in it is a model: the
// plant (AdaptivePlant.h), a sensor, a resonance tracker, a decision rule, an actuator with
// its dynamics and energy, and a tuning mechanism that turns the actuator's output into a
// stiffness. Nothing here can reach an instrument.
//
// One pass of the loop, every control period:
//   1. the sensor samples its signal (at its own rate, with its noise and latency);
//   2. the tracker estimates the frequency with its uncertainty, confidence and lock state;
//   3. the estimate is compared with the resonance the plant has now;
//   4. an adjustment is decided only if the estimate is valid (and locked and confident
//      enough) and the difference exceeds the dead band;
//   5. the stiffness that would put the resonance on the estimate becomes the command,
//      limited to what the mechanism can give (a command at the limit is recorded as
//      saturated);
//   6. the actuator follows with its lag, rate limit and backlash, and uses energy;
//   7. the plant responds;
//   8. after the actuator has settled, the mean output power is compared with the mean
//      before the adjustment: the adjustment is recorded as improved or not. A good
//      frequency estimate does not guarantee a successful retune, and the record says
//      which it was.
//
// Three kinds of adaptation are kept apart (ADR-000244):
//   passive        the plant's own nonlinearity changes its response (a cubic stiffness);
//                  no sensor, no actuator, no control energy;
//   active         an actuator changes a physical parameter (the tuning spring);
//   computational  the controller changes a target or an operating mode without changing
//                  the structure (here: which resonance is placed on the estimate, and the
//                  supervisor's choice of the resonator to retune).
//
// Energy: gross output = the energy delivered to the loads. Control consumption = sensor
// and electronics power while the loop is on + standby power + the actuator's energy + the
// parametric work the actuator supplied (work it receives back is not credited). Net =
// gross * conditioning efficiency - consumption, with each term switchable (the boundary is
// part of the configuration and is written into the result).

#include "control/Actuators.h"
#include "control/ResonanceTracker.h"
#include "control/Sensors.h"
#include "coupling/AdaptivePlant.h"
#include "dynamics/Excitation.h"

#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

// How the actuator's output p becomes the tuning spring's stiffness.
struct TuningMechanism {
    std::string kind = "idealized";  // idealized: k = p (N/m); preload: k = k0 p / P_E (p a tension, N); shunt: k = theta^2 / (C + p) (p a capacitance, F)
    double baseStiffness = 0.0, eulerLoad = 0.0;  // preload
    double coupling = 0.0, capacitance = 0.0;     // shunt: of the tuning transducer
    Status validate() const;
    double stiffness(double actuatorOutput) const;
    double outputFor(double stiffness) const;      // the inverse (not range-checked: the actuator's range limits it)
    std::string outputUnit() const;                // N/m, N or F
    std::string label() const;                     // "idealized control input (no physical mechanism modelled)" ...
};

struct EnergyBoundary {
    bool sensor = true, electronics = true, standby = true, actuator = true, parametric = true;
    double conditioningEfficiency = 1.0;  // of the gross electrical output (1: none modelled)
};

struct TuningLoop {
    bool enabled = false;                // false: no sensor, tracker or actuator (fixed or passive operation)
    std::string sensed = "base-acceleration";  // or "<unit>.position", ".speed", ".acceleration", ".load-voltage"
    control::SensorModel sensor;
    control::TrackerOptions tracker;
    control::ActuatorModel actuator;     // output in the mechanism's unit
    TuningMechanism mechanism;
    int unit = -1;                       // the resonator that is retuned; -1: the supervisor chooses the tunable unit whose range holds the target and is nearest to it
    double controlPeriod = 0.0;          // s between decisions
    double deadbandHz = 0.0;             // no adjustment for a smaller difference
    double minimumConfidence = 0.0;      // of the estimate
    bool requireLock = true;
    bool compensateLatency = false;      // advance the estimate by its drift times its age
    std::string target = "short-circuit";  // the resonance placed on the estimate: short-circuit, open-circuit or mid (between them)
    double holdTimeout = 0.0;            // s without a valid estimate after which the loop reports "holding" (0: 5 control periods)
    double verifySeconds = 0.0;          // the averaging time for the before/after comparison (0: 20 control periods)
    double sensorPower = 0.0, electronicsPower = 0.0, standbyPower = 0.0;  // W
    Status validate(const AdaptivePlant& plant) const;
};

struct AdaptiveRunOptions {
    double duration = 0.0;
    dynamics::Excitation baseAcceleration;                 // m/s^2
    std::vector<dynamics::SchedulePoint> stiffnessDrift;   // N/m over time, added to every tunable unit's tuning spring (an environmental change of the resonators)
    int samples = 400;                                     // stored intervals
    int stepsPerTick = 0;                                  // Runge-Kutta steps per sensor tick (0: chosen for 60 steps per period of the highest frequency involved)
    EnergyBoundary boundary;
};

struct RetuneEvent {
    double time = 0.0;
    int unit = 0;
    double estimateHz = 0.0, uncertaintyHz = 0.0;
    double fromHz = 0.0, toHz = 0.0;     // the unit's resonance before, and commanded
    bool saturated = false;              // the command was limited by the mechanism's range
    double powerBefore = 0.0, powerAfter = 0.0;  // mean output power (W); the mean absorbed power for a unit without a load
    bool verified = false;               // the comparison could be made (enough time before and after)
    bool improved = false;
};

struct AdaptiveRecord {
    // Per stored interval (its end time):
    std::vector<double> time, excitationHz, estimateHz, estimateUncertaintyHz, command, actuatorOutput;
    std::vector<int> estimateValid, locked;
    std::vector<std::vector<double>> resonanceHz, loadPower, peakDisplacement, tuningStiffness;  // [unit][interval]; loadPower: the mean over the interval
    std::vector<double> grossEnergy, controlEnergy, netEnergy;  // cumulative
    std::vector<RetuneEvent> events;
    std::vector<std::string> log;        // loss of lock, holding, saturation: with their times
    // Totals over the run.
    double grossEnergy_ = 0.0, sensorEnergy = 0.0, electronicsEnergy = 0.0, standbyEnergy = 0.0, actuatorEnergy = 0.0, parametricSupplied = 0.0;
    double parametricWork = 0.0;         // signed, tuning and drift together
    double controlEnergy_ = 0.0, netEnergy_ = 0.0, netAveragePower = 0.0, grossAveragePower = 0.0;
    double inputWork = 0.0, mechanicalLoss = 0.0, ledgerResidual = 0.0;
    double trackingErrorRmsHz = 0.0;     // of the nearest unit's resonance against the excitation's carrier (0 when the excitation has no carrier)
    double timeInBandFraction = 0.0;     // the share of the time the carrier lies within the nearest unit's half-power band
    double peakDisplacement_ = 0.0;
    double actuatorTravel = 0.0, saturatedTime = 0.0;
    control::TrackingSummary tracking;
    std::string adaptation;              // "none (fixed)", "passive (nonlinear)", "active", with the mechanism's label
    dynamics::Diagnostics diagnostics;
};

Result<AdaptiveRecord> runAdaptive(const AdaptivePlant& plant, const TuningLoop& loop, const AdaptiveRunOptions& options, JobContext* context = nullptr);

}  // namespace resonant::coupling
