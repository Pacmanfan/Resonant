#pragma once

// A dynamic system in state-evolution form (REQ-CHAT-20261128-123, RES-ADS-002, ADR-000244):
//
//     dx/dt = f(x, u, p, t)        y = g(x, u, p, t)
//
// x: the physical state; u: the inputs, each an external excitation or a control input;
// p: the model parameters (held by the model; listed with their values); y: the outputs,
// each a measured output (a sensor may observe it) or a derived observable. Every variable
// has a name, a unit and a role. This module knows no physics: the domains (and the lumped
// networks) build their models in this form, and integrators, stability analysis,
// estimators and controllers act on it.

#include "foundation/Result.h"

#include <functional>
#include <string>
#include <vector>

namespace resonant::dynamics {

using Vector = std::vector<double>;

enum class Role { State, Parameter, Excitation, Control, Measured, Derived };
std::string_view toString(Role role);

struct Variable {
    std::string name;
    std::string unit;         // SI expression ("m", "m/s", "N/m^3", "rad", "1")
    std::string description;
    Role role = Role::State;
    double value = 0.0;       // a parameter's value; unused otherwise
};

struct StateModel {
    std::string id, title;
    std::vector<Variable> states;      // Role::State
    std::vector<Variable> inputs;      // Role::Excitation or Role::Control
    std::vector<Variable> parameters;  // Role::Parameter, with values
    std::vector<Variable> outputs;     // Role::Measured or Role::Derived
    std::vector<std::string> assumptions;
    std::string validity;
    // dx = f(x, u, t); dx has the size of x.
    std::function<void(double t, const Vector& x, const Vector& u, Vector& dx)> derivative;
    // y = g(x, u, t); empty when the model has no outputs.
    std::function<void(double t, const Vector& x, const Vector& u, Vector& y)> output;

    int order() const { return static_cast<int>(states.size()); }
    int find(const std::vector<Variable>& list, std::string_view name) const;  // -1: none
    // Names unique over all lists and not empty, roles in their lists, units that parse into
    // SI dimensions, a derivative, an output function when there are outputs.
    Status validate() const;
};

}  // namespace resonant::dynamics
