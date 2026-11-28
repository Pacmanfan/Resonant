#pragma once

// The optimizer's adapter for architectures (REQ-CHAT-20261127-001, RES-FAM-014;
// REQ-CHAT-20261128-007, RES-FAM-023).
// - Design variables: layer thicknesses, in-plane angles and electrode coverage;
//   the material of a region (among stated choices); interface parameters; the
//   exponent of a power-law material field.
// - Quantities: the metrics of the stack analyses and of the manufacturing check
//   (violations, feasibility, residual-stress and interface margins).
// Every candidate is evaluated on its own copy of the design.
//
// Manufacturing is never relaxed silently:
// - "constrain" (default): the adapter requires manufacturing.violations <= 0 as a
//   hard constraint of every problem (RES-OPT-026), so a design that breaks a
//   stated process constraint is infeasible and cannot reach the Pareto front;
// - "reject": such a design is an invalid design;
// - "report": constraints are evaluated and reported but not enforced, and every
//   violating evaluation says so.
// "ignore" is refused. An optimized architecture is a prediction, not a validated
// design: every evaluation says so.
//
//   matter/layer/<stack>/<index>/thickness   m
//   matter/layer/<stack>/<index>/angle       rad
//   matter/layer/<stack>/<index>/coverage    the electrode span's end (segmented pattern)
//   matter/region/<id>/material              categorical: index into the stated choices
//   matter/interface/<id>/<model>/<param>    the interface model's parameter (its unit)
//   matter/field/<id>/exponent               a power-law material field's exponent

#include "foundation/Result.h"
#include "matter/MatterArchitecture.h"
#include "optimization/Problem.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <vector>

namespace resonant::optimization {
class AdapterRegistry;
class DesignEvaluator;
}  // namespace resonant::optimization

namespace resonant::coupling {

inline constexpr const char* kMatterAdapterId = "matter";

// configuration: {"architecture", "stack", "analyses": [{"analysis", "options"}],
//                 "materialChoices": {"<region>": ["<material id>", ...]},
//                 "variables": ["<binding>", ...] (default: thicknesses, interface resistances,
//                 angles of anisotropic layers, coverages of transduction layers, choices),
//                 "manufacturing": "constrain" (default), "reject" or "report"}
Result<std::shared_ptr<const optimization::DesignEvaluator>> bindMatterAdapter(const nlohmann::json& snapshot, const nlohmann::json& configuration);
void registerMatterOptimization(optimization::AdapterRegistry& registry);

// The manufacturing tolerances of a stack as uncertain parameters for robust
// optimization: each layer's thickness, normally distributed with the relative
// standard deviation its process states as its repeatability (the source says
// so). Layers whose process states no repeatability are left out: no tolerance is
// invented.
std::vector<optimization::UncertainParameter> manufacturingTolerances(const matter::Architecture& architecture, const std::string& stack);

}  // namespace resonant::coupling
