// The LumaForge project package (REQ-CHAT-20261206-013, RES-LUMA-008, ADR-000337).
//
// A project is saved as `<name>.lumaforge`: a ZIP container of stored entries (the shared
// archive/ZipArchive) holding lumaforge.json, notes.md and the project's files (the imported
// target, results, geometry, exports), each listed in the document with its SHA-256. The same
// layout as a folder is read too; the example library ships its projects that way.
//
// Loading migrates an older schema version through the shared migration mechanism of
// project/ProjectSerializer (migrateDocument) and LumaForge's own steps, and refuses a newer
// one. A project loads completely or not at all. Saving is atomic.
#pragma once

#include "LumaProject.h"

#include "project/ProjectSerializer.h"

#include <filesystem>
#include <string>
#include <vector>

namespace lumaforge {

struct LoadedLumaProject {
    LumaProject project;
    std::vector<std::string> notes;  // migrations applied, files ignored
};

// The steps of LumaForge's schema history, keyed by the version they migrate from (empty
// while version 1 is current).
const resonant::MigrationSteps& lumaMigrationSteps();

// The package's entries for `project` (the document, the notes, the blobs).
std::vector<std::pair<std::string, std::string>> packageEntries(const LumaProject& project);

// Writes a .lumaforge package (ZIP) atomically.
Status saveLumaPackage(const LumaProject& project, const std::filesystem::path& file);
// Writes the folder form: lumaforge.json, notes.md and the blobs beneath `folder`.
Status saveLumaFolder(const LumaProject& project, const std::filesystem::path& folder);

// Reads a package file or a folder (detected from the path).
Result<LoadedLumaProject> loadLumaProject(const std::filesystem::path& path);
// Reads a document and its blobs, migrating with `steps` up to `targetVersion`.
Result<LoadedLumaProject> loadLumaDocument(nlohmann::json document, const std::map<std::string, std::string>& blobs,
                                           const resonant::MigrationSteps& steps, int targetVersion);

}  // namespace lumaforge
