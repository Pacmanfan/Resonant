// The actuators of a programmable structure (REQ-CHAT-20261128-135, RES-PGM-015): the stated
// characteristic of each actuator mechanism, read from its parameters, and its command
// behaviour as the control module's actuator model (Milestone 34: saturation, rate limit,
// lag, backlash, holding and travel energy).
//
//   kind "linear"   drives a prismatic joint: force (N), speed (m/s), acceleration (m/s^2)
//   kind "rotary"   drives a revolute joint: torque (N m), speed (rad/s), acceleration (rad/s^2)
//   kind "switch"   switches connections or material states: a switching time and energy
//                   (a solenoid latch, a clutch, a heater)
//
// Parameters (all stated by the user, none assumed): maxForce, maxSpeed, maxAcceleration,
// continuousForce (the thermal limit on the root-mean-square force; 0 = not stated),
// efficiency (mechanical output over electrical input when motoring, 0 < eta <= 1),
// regeneration (the fraction of braking power returned to the supply, 0 = none),
// holdingPower (W while the actuator holds or moves), standbyPower (W while idle),
// timeConstant (s), backlash (m or rad); for a switch: switchTime (s), switchEnergy (J).
// An actuator is a model: no motor, amplifier or thermal model stands behind the numbers.
#pragma once

#include "control/Actuators.h"
#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <string>

namespace resonant::programmable {

enum class ActuatorKind { Linear, Rotary, Switch };

struct ActuatorCharacteristic {
    std::string mechanism;
    ActuatorKind kind = ActuatorKind::Linear;
    double maxForce = 0.0;          // N or N m
    double maxSpeed = 0.0;          // m/s or rad/s
    double maxAcceleration = 0.0;   // m/s^2 or rad/s^2
    double continuousForce = 0.0;   // rms limit (0: not stated)
    double efficiency = 1.0;
    double regeneration = 0.0;
    double holdingPower = 0.0;      // W
    double standbyPower = 0.0;      // W
    double timeConstant = 0.0;      // s
    double backlash = 0.0;          // m or rad
    double switchTime = 0.0;        // s
    double switchEnergy = 0.0;      // J
    std::string forceUnit() const { return kind == ActuatorKind::Rotary ? "N m" : "N"; }
    std::string motionUnit() const { return kind == ActuatorKind::Rotary ? "rad" : "m"; }
};

// The characteristic of an actuator mechanism (refused for a manual or material mechanism,
// an unknown kind, or a missing or out-of-range parameter).
Result<ActuatorCharacteristic> actuatorCharacteristic(const Mechanism& mechanism);

// The control module's actuator model of a drive for a joint: the joint's range as its
// saturation, the speed limit as its rate limit, its lag, backlash and holding power.
control::ActuatorModel commandModel(const ActuatorCharacteristic& actuator, const Joint& joint, double initial);

}  // namespace resonant::programmable
