// Whether a state is a physical configuration (REQ-CHAT-20261128-134, RES-PGM-011): the state
// rules, closed loops, connection integrity and interference, with every reason it is not.
//
// Connection integrity: a rigid or controlled connection can only be engaged with its
// attachment points at its rest length (within the engagement tolerance: a pin in its hole,
// a bar of that length), a contact only with them touching at it; a compliant connection
// reports its extension from it. A configuration the designer saves
// or sets as the current state must pass this check: an impossible configuration is refused,
// never stored.
#pragma once

#include "programmable/Interference.h"
#include "programmable/LoopClosure.h"
#include "programmable/StructureDesign.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::programmable {

struct ConnectionIntegrity {
    std::string connection;
    std::string state;
    std::string engagement;
    double gap = 0.0;          // m, the distance between the attachment points
    bool ok = true;
    std::string message;
};

struct CheckSettings {
    InterferenceSettings interference;
    double engageTolerance = 1e-6;    // m
    double closureTolerance = 1e-9;   // m or rad
};

struct ConfigurationCheck {
    bool valid = false;
    ValidationReport stateRules;
    std::vector<ConstraintResidual> constraints;
    InterferenceReport interference;
    std::vector<ConnectionIntegrity> connections;
    std::vector<std::string> problems;   // every reason the state is not a physical configuration
    std::string summary() const;
    nlohmann::json toJson() const;
};

ConfigurationCheck checkConfiguration(const Structure& structure, const ConfigurationState& state,
                                      const CheckSettings& settings = {});

}  // namespace resonant::programmable
