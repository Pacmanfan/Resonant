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

// A kept calibration of an architecture's parameters (the laboratory models matter.stack-metric
// and matter.cell-property) as the plan of a calibrated revision (REQ-CHAT-20261128-109,
// RES-FAM-053). Each identified parameter becomes the value with provenance "calibrated", its
// standard error as uncertainty and the calibration as source. A parameter that is not
// identified is NOT applied - it keeps the source's value - and is listed with the reason;
// "acceptPoorlyIdentified": true applies the poorly identified ones, marked as such.
// `validations` are the validation records of this calibration: they are evidence of the
// revision, kept apart from the calibration data. Without one the plan says that the revision
// is calibrated and not validated.
// {"architecture", "request", "applied", "notApplied", "validation", "warnings"}; nothing is changed.
Result<nlohmann::json> calibratedRevisionPlan(const matter::Architecture& source, const nlohmann::json& calibration, const nlohmann::json& validations,
                                              const nlohmann::json& options = nlohmann::json::object());

}  // namespace resonant::coupling
