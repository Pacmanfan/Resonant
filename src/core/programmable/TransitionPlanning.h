// Planning a transition between two configurations (REQ-CHAT-20261128-135, RES-PGM-016): the
// sequence of physical actions that takes the structure from one state to the other, timed
// from the actuators' stated limits, never a jump.
//
// A transition has three phases:
//   release   connections that end less engaged (unlatched, separated, softened) switch first,
//             and material states change, each in its mechanism's switching time;
//   motion    the driven joints move along trapezoidal velocity profiles (triangular when the
//             stroke is too short to reach the speed limit) within each actuator's speed and
//             acceleration limits, all finishing together (synchronized) or one mechanism after
//             another (sequential); joints moved by a manual mechanism move linearly over the
//             phase and are marked idealized;
//   engage    connections that end more engaged switch last, and components are put in or out
//             of service.
// A connection that stays rigid through the motion must not be strained by it: the motion
// check refuses a plan that would pull a latched pair apart. The commanded state at any time
// is the plan's own; the transition mechanics (coupling/ProgrammableTransitions) compute
// forces, energy and feasibility along it.
#pragma once

#include "foundation/Result.h"
#include "programmable/Actuation.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::programmable {

struct JointMotion {
    std::string joint, mechanism;
    double from = 0.0, to = 0.0;
    double start = 0.0, duration = 0.0;   // s
    double peakSpeed = 0.0;               // of the profile
    double acceleration = 0.0;            // of the profile
    double speedLimit = 0.0;              // the actuator's
    double accelerationLimit = 0.0;       // the actuator's
    std::string profile;                  // "trapezoidal", "triangular", "linear (idealized: manual)", "none"
    double at(double t) const;            // the commanded coordinate at time t
    double speedAt(double t) const;
};

struct SwitchAction {
    std::string item;                     // the connection or component
    std::string kind;                     // "connection", "material", "service"
    std::string from, to;
    std::string mechanism;
    double start = 0.0, duration = 0.0;   // s
    double energy = 0.0;                  // J, the stated switching energy
    bool idealized = false;               // no switching model (manual or material mechanism, or no stated time)
};

enum class Sequencing { Synchronized, Sequential };

struct PlanSettings {
    Sequencing sequencing = Sequencing::Synchronized;
    double manualDuration = 1.0;          // s, the time given to a manual motion (idealized)
};

struct TransitionPlan {
    std::string from, to;                 // configuration ids ("" = not a saved configuration)
    ConfigurationState start, target;
    ConfigurationState moving;            // the connection, material and service states during the motion
    std::vector<SwitchAction> releases, engagements;
    std::vector<JointMotion> motions;
    double motionStart = 0.0, motionEnd = 0.0, duration = 0.0;  // s
    std::vector<std::string> idealizations;  // every part of the plan that is not physically modelled
    // The commanded state at time t: each switch takes effect when it completes, the joints
    // follow their profiles.
    ConfigurationState at(double t) const;
    nlohmann::json toJson() const;
};

// Plans the transition between two valid states. Refused when a moving joint has no mechanism
// (a passive joint's motion is not commanded; closed loops move it through its constraints)
// or a mechanism has no usable characteristic.
Result<TransitionPlan> planTransition(const Structure& structure, const ConfigurationState& from, const ConfigurationState& to,
                                      const PlanSettings& settings = {});
Result<TransitionPlan> planTransition(const Structure& structure, const std::string& fromConfiguration,
                                      const std::string& toConfiguration, const PlanSettings& settings = {});

}  // namespace resonant::programmable
