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
