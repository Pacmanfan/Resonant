// Control of programmable structures (REQ-CHAT-20261128-138, RES-PGM-032..034): the models
// the planning and the supervisor use (transitions from the transition mechanics, performance
// maps from the wave analysis), and the stability of a controller in each configuration with
// configuration-specific gains (gain scheduling) and a passive fallback.
//
// A controller tuned for one configuration may not be stable in another: the plant changes
// with the configuration. Each configuration's loop is analysed on its own lumped network
// (coupling/ProgrammableNetworks) as a state model, with the control module's linearized loop
// analysis (pidLoopStability: margins and the sampled loop's poles, delays included). The
// statement is about the linearized loop only, as that analysis says.
#pragma once

#include "control/Actuators.h"
#include "control/ClosedLoop.h"
#include "control/Controllers.h"
#include "control/Sensors.h"
#include "coupling/ProgrammableTransitions.h"
#include "coupling/ProgrammableWaves.h"
#include "foundation/Result.h"
#include "programmable/ConfigurationPlanning.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

// The transition model of saved configurations: planned and simulated (rigid-body mechanics);
// energy = electrical input of the drives + the stated switching energies, duration = until the
// engagements have completed.
programmable::TransitionEvaluator transitionEvaluator(const programmable::Structure& structure, const TransitionSettings& settings = {},
                                                      const programmable::PlanSettings& plan = {});

// The band-free performance of configurations over frequency: the transmission to one port
// ("transmission") or one minus it ("attenuation"), from each configuration's computed response.
Result<programmable::PerformanceMap> wavePerformanceMap(const programmable::Structure& structure, const std::vector<std::string>& configurations,
                                                        const WaveSettings& settings, const std::vector<double>& frequenciesHz,
                                                        const std::string& port, const std::string& objective = "transmission");

// A feedback loop on the structure's lumped network along a direction: a force on one
// component's coordinate, from the velocity a sensor reads on another (or the same).
struct ConfigurationLoop {
    Vec3 direction = Vec3::UnitX();
    std::string actuated, measured;
    control::SensorModel sensor;       // its output index is set to the measured velocity
    control::ActuatorModel actuator;
    double controlSampleTime = 1e-3;   // s
    double computationDelay = 0.0;     // s
};

struct LoopCheck {
    std::string configuration;
    control::PidGains gains;
    bool scheduled = false;            // the configuration's own gains (else the fixed ones)
    bool passive = false;              // the schedule switches the controller off here (the fallback)
    bool stable = false;
    double spectralRadius = 0.0;
    control::Margins margins;
    std::string note;
};

// Each configuration's loop with the fixed gains, and with its scheduled gains when the
// schedule names them (zero gains: the passive fallback).
Result<std::vector<LoopCheck>> checkGainSchedule(const programmable::Structure& structure, const std::vector<std::string>& configurations,
                                                 const ConfigurationLoop& loop, const control::PidGains& fixed,
                                                 const std::map<std::string, control::PidGains>& schedule);

}  // namespace resonant::coupling
