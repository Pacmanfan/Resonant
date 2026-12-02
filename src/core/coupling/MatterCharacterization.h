#pragma once

// Characterization of architected materials in the laboratory
// (REQ-CHAT-20261128-108, RES-FAM-052): which model each kind of measurement is
// compared with, whether a study's specimen is the material the model describes,
// and measured geometry as an as-built revision.
//
// The laboratory itself (imports that keep the original file, comparisons with
// residuals and uncertainty, calibration and validation) is unchanged; this
// connects it to architectures.

#include "foundation/Result.h"
#include "laboratory/Laboratory.h"
#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant {
class Project;
}

namespace resonant::coupling {

// One kind of measurement and the prediction it is compared with.
struct CharacterizationKind {
    std::string id, title;
    std::string measured;     // the measured quantity and its axis
    std::string model;        // the laboratory model that predicts it (empty: none)
    std::string analysis;     // for matter.stack-metric: the stack analysis ...
    std::string metric;       // ... and its metric
    std::string axisOption;   // the analysis option the measurement's axis sets, if any
    std::string comparison;   // scalar, response, transient, field
    std::string status;       // supported, partial, not modeled
    std::string note;         // what is and is not compared
};
const std::vector<CharacterizationKind>& characterizationKinds();

// Whether the specimen of a study is the material its linked architectures describe:
// the recorded revision against the current one, the process against the architecture's
// processes, and what the record does not state with what that costs.
nlohmann::json specimenAssessment(const laboratory::Study& study, const Project& project);

// Measured geometry as a revision: the study's deviations named "feature.<id>.<dimension>"
// and "layer.<stack>.<layer>.thickness" applied to a copy of the architecture marked
// as-built, each value with provenance "measured", its source and its uncertainty.
// {"architecture", "request", "applied", "notApplied"}; nothing is changed. Refused when
// no deviation names a dimension of the architecture.
Result<nlohmann::json> asBuiltPlan(const matter::Architecture& architecture, const laboratory::Study& study);

}  // namespace resonant::coupling
