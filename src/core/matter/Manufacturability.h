#pragma once

// The manufacturability of an architecture's internal geometry
// (REQ-CHAT-20261128-104, RES-FAM-049): a structured report, question by
// question, of what the stated process descriptions allow.
//
//   geometry       can the process make this kind of feature at all
//   feature-size   struts, walls and bodies against the minimum sizes
//   support        members inclined less than the overhang limit, bridges, enclosed voids
//   access         tools against channels and pockets; enclosed voids that cannot be reached
//   material       the feature's and the region's material class against the process
//   orientation    the same support question for other build directions
//   deviation      what the process's tolerance does to a dimension and to the solid fraction
//   layers         the stack's layers, substrates, temperatures and residual stress
//                  (the manufacturing check of matter/Manufacturing, unchanged)
//
// Every answer is one of: satisfied, violated, not-assessed (the process does not
// state what the question needs: nothing is assumed) or not-applicable. A design
// is feasible only when no answer is violated and none is left not assessed: valid
// geometry alone never makes it feasible.

#include "matter/Manufacturing.h"
#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::matter {

struct ManufacturabilityFinding {
    std::string question;  // geometry, feature-size, support, access, material, orientation, deviation, layers
    std::string element;   // the feature, region, layer or process it concerns
    std::string status;    // satisfied, violated, not-assessed, not-applicable
    std::string code;
    std::string message;
    nlohmann::json values = nlohmann::json::object();  // the numbers behind it
    nlohmann::json toJson() const;
};

struct ManufacturabilityReport {
    std::string status;  // feasible, infeasible, not-assessed
    std::vector<ManufacturabilityFinding> findings;
    nlohmann::json orientations = nlohmann::json::array();  // per feature: the build directions tried
    ManufacturingCheck layers;                              // the layer check it includes
    nlohmann::json toJson() const;
    int count(const std::string& question, const std::string& status) const;
};

// `residual`: the residual stresses of the layer check (computed by the lamination analysis).
ManufacturabilityReport manufacturabilityReport(const Architecture& architecture, const std::vector<ResidualStress>& residual = {});

}  // namespace resonant::matter
