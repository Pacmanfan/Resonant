#pragma once

// Manufacturing awareness (RES-FAM-015, RES-FAM-022): the process kinds an
// architecture can name, and the check of an architecture against the
// constraints its processes state:
// - layer thickness and feature size;
// - the aspect ratio of features, pattern lines and gaps;
// - the material classes a process makes, and those it can be applied onto (the
//   layer below);
// - the process temperature against the limits of every region already made;
// - dimensions;
// - a stated tolerance the process cannot hold (its repeatability);
// - built-in residual stress against the stated limits and the interface strength.
// Constraint values come from the architecture (with their source); none is
// invented here. A theoretical architecture is never reported feasible: idealized
// fields and missing limits are "not assessed".

#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace resonant::matter {

struct ProcessKind {
    std::string id, title;
    std::string category;  // additive, deposition, patterning, joining, thermal, subtractive, composite
    std::vector<std::string> constraints;  // the constraint keys that apply
    std::string description;
};
const std::vector<ProcessKind>& processKinds();
const ProcessKind* findProcessKind(const std::string& id);

// The constraints a process description may state (REQ-CHAT-20261128-103,
// RES-FAM-047): each with its unit and what it limits. Values are the
// architecture's, with their source; none is given here.
struct ConstraintKey {
    std::string key, unit;
    std::string type;  // number, list, flag
    std::string title, meaning;
};
const std::vector<ConstraintKey>& constraintKeys();
const ConstraintKey* findConstraintKey(const std::string& key);

// A process as it is described: what it states with its source, what its kind
// would have it state and it does not, and what is wrong with the description
// (a key that is no constraint, a value of the wrong type or sign, a build
// direction that is not a direction).
struct ProcessDescription {
    std::string process, kind, category;
    nlohmann::json stated = nlohmann::json::array();        // [{key, value, unit, title}]
    std::vector<std::string> notStated;                     // constraints of its kind it does not state: not assessed
    std::vector<Issue> issues;
    std::string source;                                     // where its values come from, when stated
    nlohmann::json buildDirection;                          // [x, y, z] in the object's frame, when stated
    nlohmann::json toJson() const;
};
ProcessDescription describeProcess(const Process& process);
// Errors and warnings of the processes' descriptions; called by validate().
void validateProcesses(const Architecture& architecture, std::vector<Issue>& out);

// The build direction a process states (parameters.buildDirection), as a unit vector.
std::optional<std::array<double, 3>> buildDirectionOf(const Process& process);

// A residual stress at an interface (computed by the lamination analysis from the
// process temperature), passed in so that this module needs no mechanics.
struct ResidualStress {
    std::string interface;
    std::string layer;   // the layer made at the process temperature
    double stress = 0.0; // Pa, the largest in-plane mismatch stress next to the interface
    double temperature = 0.0;  // K, the process temperature it was built in at
    std::string basis;
};

struct ManufacturingCheck {
    std::string status;  // feasible, infeasible, not-assessed
    std::vector<Issue> violations, unassessed, notes;
    // How far the assessed residual stresses are from their limits: the smallest
    // limit / |stress| over the interfaces (above 1 holds). Empty when not assessed.
    std::optional<double> residualStressMargin;  // against the processes' maxResidualStress
    std::optional<double> interfaceMargin;       // against the cohesive interfaces' strength
    nlohmann::json toJson() const;
};

ManufacturingCheck checkManufacturing(const Architecture& architecture, const std::vector<ResidualStress>& residual = {});

// The thickness tolerance each layer of a stack is made to: the repeatability its
// process states (a relative standard deviation), with that source. Layers whose
// process states none are not listed: no tolerance is invented.
struct ProcessTolerance {
    int layer = 0;
    std::string layerId, process;
    double relative = 0.0;  // standard deviation / thickness
    std::string source;
};
std::vector<ProcessTolerance> processTolerances(const Architecture& architecture, const std::string& stack);

}  // namespace resonant::matter
