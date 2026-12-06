// What LumaForge models, what it records as metadata only and what it does not model
// (REQ-CHAT-20261206-013, RES-LUMA-022, the prompt's section 5.3), and which of its own
// capabilities this version provides. Shown in the application and the documentation; nothing
// claims more than this states.
#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct PhysicsCapability {
    std::string capability;
    std::string status;  // modelled | metadata | future
    std::string note;
};
const std::vector<PhysicsCapability>& physicsCapabilities();

// The sentence every result and the status bar carry.
std::string physicsStatement();

// Whether this version can calculate an optical design (stage 5) and generate physical
// geometry (stage 6). The workflow states what is not yet available instead of pretending.
bool designCalculationAvailable();
bool geometryGenerationAvailable();

nlohmann::json capabilitiesJson();

}  // namespace lumaforge
