// The persistent form of programmable structures (RES-PGM-007): a versioned JSON document
// per structure, and the project extension that holds them.
//
// The document carries its format name and schema version. A document of a newer schema
// than this build reads is refused (never half-read); older schemas are migrated
// explicitly; absent optional fields take their documented defaults. Reading validates the
// design: an invalid structure is refused with the reasons, never repaired silently.
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant {
class Project;
}

namespace resonant::programmable {

nlohmann::json toJson(const Structure& structure);
Result<Structure> structureFromJson(const nlohmann::json& document);

nlohmann::json toJson(const ConfigurationState& state);
Result<ConfigurationState> stateFromJson(const nlohmann::json& document);

// The project extension "programmable" holds the structures of a project.
inline constexpr const char* kExtensionKey = "programmable";

// The structures stored in a project (refused, with the reason, when one fails to read).
Result<std::vector<Structure>> structuresOf(const Project& project);
// Stores a structure (replacing the one with its id); refused when it is invalid.
Status storeStructure(Project& project, const Structure& structure);
Status removeStructure(Project& project, const std::string& id);

}  // namespace resonant::programmable
