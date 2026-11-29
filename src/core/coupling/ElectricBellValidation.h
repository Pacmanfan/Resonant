#pragma once

// Validation of the Electric Bell's models on a given design (REQ-CHAT-20261128-064,
// RES-BELL-016, -017): analytical references, numerical convergence and independent
// formulations, computed for the user's own configuration and reported check by check.
//
// "Independent" is meant strictly: a check never compares a calculation with itself.
// - The coupled linear solve is compared with the scalar closed form of a single
//   mode, written out separately.
// - The frequency-domain solution is compared with the time-domain integration.
// - The direct solve is compared with a partitioned iteration between the structure
//   and the circuit.
// - Load and radiation, computed separately, are compared through the absorption
//   cross-section they must give together.
// A check that fails is reported as failed with its numbers; nothing is rescaled.

#include "coupling/ElectricBellResponse.h"

namespace resonant::coupling {

struct BellValidationCheck {
    std::string id, title;
    std::string kind;       // analytical, convergence, independent, conservation
    std::string reference;  // what the result is compared with
    double expected = 0.0, computed = 0.0;
    std::string unit;
    double error = 0.0;      // relative, |computed - expected| / |expected| (absolute when the expectation is 0)
    double tolerance = 0.0;
    bool passed = false;
    bool applicable = true;  // false: the check does not apply to this design (with the reason in `note`)
    std::string note;
    nlohmann::json toJson() const;
};

struct BellValidation {
    std::vector<BellValidationCheck> checks;
    int passed = 0, failed = 0, notApplicable = 0;
    bool valid = false;      // no applicable check failed
    std::string summary;
    nlohmann::json toJson() const;
};

struct BellValidationOptions {
    bool transients = true;  // the time-domain checks (a few tenths of a second of computing)
    int modes = 4;           // the largest mode count of the truncation check
};
Result<BellValidation> validateBell(const ElectricBellSystem& system, const BellValidationOptions& options = {});

}  // namespace resonant::coupling
