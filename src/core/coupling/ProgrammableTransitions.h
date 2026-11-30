// Transition mechanics of programmable structures (REQ-CHAT-20261128-135, RES-PGM-017..019):
// the motion a plan commands, through each actuator's command model (Milestone 34), the
// forces and torques it needs, the work, the energy drawn and recovered, the feasibility under
// the actuators' and the structure's limits, the switching effects and the transient of a
// spring-mounted base.
//
// Model ("dynamic (rigid bodies)"): the components are rigid bodies with their stated mass
// properties, moved by the driven joints; passive joints follow the closed loops (solved at
// every sample) or, in an open chain, must be held by their friction (else the transition is
// refused: forward dynamics of free joints is not modelled). The generalized forces come from
// Lagrange's equations, Q = d/dt(M qdot) - dT/dq + dV/dq + friction, with the mass matrix
// from the bodies' Jacobians, gravity and the compliant connections in V, Coulomb and viscous
// joint friction and connection damping; closed loops project Q onto the driven joints
// (ideal constraints do no work). Velocities and accelerations are differences of the sampled
// motion, so the work balance  actuator work = dT + dV + friction + damping  closes to the
// differencing error, which is reported as the residual.
//
// Electrical energy: motoring power / efficiency plus the holding power over the transition;
// braking power times the regeneration fraction is returned, the rest is lost in the drive.
//
// A base on compliant mounts is treated as rigid by the rigid-body model; its response to the
// actuators' reaction forces is computed afterwards on the lumped network of the moving state
// (one-way: the base's motion does not change the forces) - a staged approximation, labelled.
#pragma once

#include "foundation/Result.h"
#include "programmable/Connectivity.h"
#include "programmable/Interference.h"
#include "programmable/TransitionPlanning.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace resonant::coupling {

struct TransitionSettings {
    Vec3 gravity = Vec3(0, 0, -9.81);   // m/s^2
    double dt = 1e-3;                   // s
    double settleTolerance = 1e-6;      // m or rad from the target
    double settleSpeed = 1e-4;          // m/s or rad/s
    double settleTimeout = 1.0;         // s after the planned motion
    programmable::InterferenceSettings interference;
    int pathWaypoints = 60;             // states of the motion handed to the path check
    double mountWindow = 0.5;           // s after the transition over which a mounted base rings
};

struct ActuatorHistory {
    std::string mechanism, joint, forceUnit, motionUnit;
    std::vector<double> command, position, velocity, acceleration, force, power, electricalPower;
    double peakForce = 0.0, rmsForce = 0.0, peakSpeed = 0.0, peakAcceleration = 0.0, peakPower = 0.0;
    double work = 0.0, positiveWork = 0.0, negativeWork = 0.0;      // J, mechanical
    double electricalEnergy = 0.0, recovered = 0.0, holdingEnergy = 0.0, driveLoss = 0.0;  // J
    std::vector<std::string> exceeded;  // the limits the motion needs beyond the actuator's
};

struct TransitionEnergy {
    double actuatorWork = 0.0;      // net mechanical work of the actuators on the structure
    double kineticChange = 0.0;
    double gravityChange = 0.0;
    double elasticChange = 0.0;
    double frictionLoss = 0.0;      // joint friction
    double dampingLoss = 0.0;       // connection damping
    double residual = 0.0;          // actuatorWork - (dT + dVg + dVe + friction + damping)
    double electricalInput = 0.0;   // drawn from the supply by the drives (with holding power)
    double recovered = 0.0;         // returned to the supply by regeneration
    double driveLoss = 0.0;         // lost in the drives: input - recovered - net work
    double switchingEnergy = 0.0;   // stated energies of the switching actions
    double impactLoss = 0.0;        // relative kinetic energy lost when connections engage
    double storedChange() const { return gravityChange + elasticChange; }
    double dissipated() const { return frictionLoss + dampingLoss + driveLoss + impactLoss; }
};

struct SwitchRecord {
    std::string connection, from, to;
    double time = 0.0;
    double extension = 0.0, relativeVelocity = 0.0, reducedMass = 0.0;
    programmable::SwitchingEffect effect;
};

struct MountTransient {
    bool computed = false;
    std::string base;                // the coordinate's components
    std::string note;
    double peakDisplacement = 0.0;   // m
    double residualEnergy = 0.0;     // J, at the end of the window
    std::vector<double> time, displacement;
};

struct TransitionResult {
    programmable::TransitionPlan plan;
    std::string fidelity;            // "dynamic (rigid bodies)", "kinematic"
    bool feasible = false;
    std::vector<std::string> reasons;      // why the target is not reachable
    std::vector<std::string> limitations;  // what the model leaves out
    double completionTime = std::numeric_limits<double>::quiet_NaN();  // s: the target reached and settled
    std::vector<double> time;
    std::vector<programmable::ConfigurationState> states;
    std::vector<ActuatorHistory> actuators;
    TransitionEnergy energy;
    std::vector<SwitchRecord> switches;
    programmable::PathCheck path;
    MountTransient mount;
    nlohmann::json toJson(bool histories = false) const;
};

Result<TransitionResult> simulateTransition(const programmable::Structure& structure, const programmable::TransitionPlan& plan,
                                            const TransitionSettings& settings = {});

// Moves the structure through a feasible transition: the current state becomes the plan's
// target, recorded with the result's fidelity, timing and energy (refused when infeasible).
Status performTransition(programmable::Structure& structure, const TransitionResult& result, const std::string& cause = "transition");

}  // namespace resonant::coupling
