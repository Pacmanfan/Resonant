// LumaForge's one implementation of every operation (REQ-CHAT-20261206-013, RES-LUMA-018,
// ADR-000337 decision 4).
//
// Operations take and return JSON by name, the convention of RESONANT's application services
// (ADR-000216). The GUI's controllers call them, and the automation transport (phase 8) will
// hand them the same JSON, so there is no GUI-only path. A call returns
//   {"ok": true, "result": ...}  or  {"ok": false, "error": {"code": ..., "message": ...}}
// with the codes invalid-argument, not-found, failed-precondition, unavailable and io.
//
// The service holds one open project (a session). It has no Qt and no window.
#pragma once

#include "ExampleCatalog.h"
#include "LumaPreferences.h"
#include "LumaDesign.h"
#include "LumaFabrication.h"
#include "SimulationRecord.h"
#include "LumaProject.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace lumaforge {

struct LaboratoryUpdate;  // LaboratoryOperations.h

struct OperationInfo {
    std::string name;
    std::string summary;
    bool mutating = false;
};

// What an operation needs, the automation transport's permission classes (phase 8): "read"
// (changes nothing), "modify" (changes the open design), "execute" (a calculation), "files"
// (reads or writes files).
std::string operationAccess(const std::string& operation);
// The access a call needs: the operation's, or "files" when it is given a path or a directory.
std::string requiredAccess(const std::string& operation, const nlohmann::json& arguments);

class LumaForgeService {
public:
    explicit LumaForgeService(std::filesystem::path examplesRoot = {});

    nlohmann::json call(const std::string& operation, const nlohmann::json& arguments = nlohmann::json::object());
    static const std::vector<OperationInfo>& operations();

    bool hasProject() const { return project_.has_value(); }
    const LumaProject& project() const { return *project_; }
    const std::filesystem::path& path() const { return path_; }  // empty: not saved yet (untitled)
    bool modified() const { return modified_; }
    std::uint64_t changeCount() const { return changes_; }       // increases with every change of the session

    const LumaPreferences& preferences() const { return preferences_; }
    void setPreferences(const LumaPreferences& preferences) { preferences_ = preferences; }
    void setExamplesRoot(std::filesystem::path root);
    const std::filesystem::path& examplesRoot() const { return examplesRoot_; }
    // The Demo Studio's demonstrations (catalog.json): the folder set, else the one beside the
    // example library (<prefix>/share/lumaforge/demos, or examples/lumaforge-demos in the source
    // tree). Empty when there is none.
    void setDemosRoot(std::filesystem::path root);
    std::filesystem::path demosRoot() const;
    // The user's fabrication library folder (devices/, processes/, materials/, chains/,
    // calibrations/; REQ-CHAT-20261206-027): read with the built-in profiles; empty: none.
    void setFabricationLibraryDirectory(std::filesystem::path directory) { fabricationLibrary_ = std::move(directory); }
    const std::filesystem::path& fabricationLibraryDirectory() const { return fabricationLibrary_; }
    // What the last open or example open noted (migrations applied, files ignored).
    const std::vector<std::string>& loadNotes() const { return loadNotes_; }

    // A forward simulation in two halves, so a window can trace in a background job:
    // prepare builds and compiles the open project's scene; record keeps a finished trace of a
    // scene prepared from this project in its history (the `simulation.run` operation does both).
    Result<PreparedSimulation> prepareSimulation(const SceneOptions& options = {}) const;
    Result<nlohmann::json> recordSimulation(const PreparedSimulation& prepared, const resonant::optics::TraceResult& result);

    // An inverse design in two halves, so a window can calculate it in a background job:
    // lumaforge::calculateDesign solves, validates and analyses a copy of the project; record keeps
    // the outcome while the project's configuration is the one it was calculated from (the
    // `design.run` operation does both).
    Result<nlohmann::json> recordDesign(const DesignOutcome& outcome);

    // Physical geometry in two halves, so a window can generate it in a background job:
    // generate derives it from the open project (a pure function of the project); record writes
    // a generation of the project as it is now and records the export (`fabrication.export` does
    // both).
    Result<GeneratedGeometry> generateGeometry(const nlohmann::json& overrides = nlohmann::json::object()) const;
    Result<nlohmann::json> recordExport(const GeneratedGeometry& geometry, const ExportRequest& request);
    // Keeps a study's summary (LumaStudies: sweep | robustness | colour) in the project's history
    // as {"kind": "study", "study", "id", "createdUtc", ...the summary}. Returns the entry.
    Result<nlohmann::json> recordStudy(const std::string& study, nlohmann::json summary);
    // A laboratory operation computed elsewhere (the GUI's background work on a copy of the
    // project, LaboratoryOperations.h) kept in the project; refused when the project changed after
    // `basedOn` (its changeCount when the work started).
    Result<nlohmann::json> recordLaboratory(const LaboratoryUpdate& update, std::uint64_t basedOn);

private:
    nlohmann::json dispatch(const std::string& operation, const nlohmann::json& arguments);
    LumaProject& requireProject();
    void touch();

    std::optional<LumaProject> project_;
    std::filesystem::path path_;
    bool modified_ = false;
    std::uint64_t changes_ = 0;
    LumaPreferences preferences_;
    std::filesystem::path examplesRoot_;
    std::filesystem::path demosRoot_;
    std::filesystem::path fabricationLibrary_;
    std::vector<std::string> loadNotes_;
};

}  // namespace lumaforge
