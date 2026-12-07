// A LumaForge project: the design as data, independent of any window (REQ-CHAT-20261206-013,
// RES-LUMA-008, ADR-000337).
//
// The project holds what the user chose in each stage of the guided workflow, the optical
// assembly and the results once they exist (later phases fill them), the revisions, the notes
// and the binary files (blobs) the package carries. The GUI session is never the only place a
// design exists: everything shown is derived from this object.
//
// The document form (lumaforge.json):
//   {
//     "format": "lumaforge-project", "schemaVersion": 1,
//     "application": {"name": "LumaForge", "version": "0.1.0"},
//     "software": {...},             // the RESONANT core and optical engine it was made with
//     "project": {"id", "name", "createdUtc", "modifiedUtc", "origin"},
//     "workflow": {"confirmed": [1, 2, ...]},
//     "target": {...}, "light": {...}, "projection": {...}, "design": {...}, "fabrication": {...},
//     "assembly": {...}, "history": [...], "exports": [...],
//     "revisions": [{"id", "parent", "createdUtc", "summary", "snapshot", "metrics"}],
//     "files": [{"path", "bytes", "sha256"}],   // the blobs, each checked when loaded
//     "extensions": {...}                       // preserved as found
//   }
#pragma once

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace lumaforge {

using resonant::Result;
using resonant::Status;

// Stage 1: what the light should draw.
struct TargetSettings {
    std::string kind = "none";    // none | text | image | pattern | custom
    std::string mode = "binary";  // binary | grayscale
    std::string text;             // kind text
    std::string weight = "bold";  // kind text: the engine font's weight (light, regular, bold, black)
    std::string pattern;          // kind pattern: a pattern id (ChoiceCatalog)
    std::string image;            // kind image: the package path of the imported file
    std::string imageName;        // the imported file's own name (shown; never its folder)
    std::string fit = "contain";  // kind image: keep the picture's shape (contain) or fill the target (stretch)
    nlohmann::json definition = nlohmann::json::object();  // kind custom: an engine target specification
                                                           // (kinds shapes, points or values; metres)
    // The target's size on the projection surface. Its width is the projected image's width
    // (ProjectionSettings::size; the service keeps them equal); its height follows from the
    // proportions, which an import takes from the picture.
    double width = 0.20;          // m
    double height = 0.20;         // m
    nlohmann::json processing = nlohmann::json::array();  // the recorded processing pipeline (TargetProcessing)

    bool hasContent() const;
};

// Stage 2: what illuminates it.
struct LightSettings {
    std::string preset = "sunlight";  // a light preset id (ChoiceCatalog)
    nlohmann::json parameters = nlohmann::json::object();  // the preset's parameters the user changed
    nlohmann::json sources = nlohmann::json::array();      // further sources (the data model allows several)
};

// Stage 3: where the light should go.
struct ProjectionSettings {
    std::string preset = "flat-screen";  // a projection preset id
    double distance = 1.0;               // m, from the optic to the target surface
    double size = 0.20;                  // m, the projected image's width
    nlohmann::json advanced = nlohmann::json::object();
};

// Stage 4 and 5: the optical design and how it is calculated.
struct DesignSettings {
    std::string architecture = "recommended";  // recommended or an architecture id
    std::string material = "pmma";             // a material id of the optical engine's catalogue
    std::string goal = "balanced";             // best-image | best-brightness | simplest | balanced
    std::string quality = "design";            // preview | design | validation
    nlohmann::json advanced = nlohmann::json::object();
};

// Stage 6: the physical object.
struct FabricationSettings {
    std::string workflow = "none";  // none | negative-mold | positive-master
    nlohmann::json advanced = nlohmann::json::object();
};

struct Revision {
    std::string id, parent, createdUtc, summary;
    nlohmann::json snapshot = nlohmann::json::object();  // the design sections at that time
    nlohmann::json metrics = nlohmann::json::object();
};

struct ProjectInfo {
    std::string id;
    std::string name = "Untitled design";
    std::string createdUtc, modifiedUtc;
    std::string origin;  // "" for a new design, "example:<id>" or "duplicate:<project id>"
};

struct LumaProject {
    ProjectInfo info;
    // Schema 2 (REQ-CHAT-20261206-023, RES-LUMA-036): the kind of optic (freeform: the six-stage
    // workflow; diffractive: the diffractive designer; hologram: a computer-generated hologram,
    // designed in the same designer (REQ-CHAT-20261206-025); hybrid: a Hybrid Optical Assembly,
    // REQ-CHAT-20261206-026), the design of that kind (DiffractiveDesign.h's JSON, or for a hybrid
    // project HybridBench.h's assembly; empty for a freeform project), and the
    // laboratory's experiments and calibration references (filled from phase 7).
    std::string kind = "freeform";
    nlohmann::json diffractive = nlohmann::json::object();
    nlohmann::json experiments = nlohmann::json::array();
    nlohmann::json calibrations = nlohmann::json::array();
    // The fabrication engineering (REQ-CHAT-20261206-027, FabricationEngineering.h): the chosen
    // process, device, material, replication chain and job settings, and the project's own copies
    // of device, process, material and chain profiles (`calibrations` holds its calibration
    // profiles). Optional in the document: empty when nothing was chosen.
    nlohmann::json fabricationEngineering = nlohmann::json::object();
    TargetSettings target;
    LightSettings light;
    ProjectionSettings projection;
    DesignSettings design;
    FabricationSettings fabrication;
    std::set<int> confirmed;  // workflow stages (1..6) the user has confirmed
    nlohmann::json assembly = nlohmann::json::object();  // the optical assembly (from phase 2)
    nlohmann::json history = nlohmann::json::array();    // simulations and optimizations
    nlohmann::json exports = nlohmann::json::array();    // generated physical geometry
    std::vector<Revision> revisions;
    std::string notes;
    std::map<std::string, std::string> blobs;  // package path -> bytes
    nlohmann::json extensions = nlohmann::json::object();

    // A new design with a fresh id and the current time.
    static LumaProject create(std::string name = {});

    // The design sections (target, light, projection, design, fabrication, assembly, and the kind
    // and the diffractive design): what a
    // revision snapshots and what Compare revisions compares.
    nlohmann::json designSnapshot() const;
    Status restoreSnapshot(const nlohmann::json& snapshot);
};

// The allowed values of the enumerated fields.
const std::vector<std::string>& targetKinds();
const std::vector<std::string>& targetModes();
const std::vector<std::string>& qualityLevels();
const std::vector<std::string>& designGoals();
const std::vector<std::string>& fabricationWorkflows();
const std::vector<std::string>& projectKinds();  // freeform, diffractive, hologram, hybrid

nlohmann::json toJson(const TargetSettings& v);
nlohmann::json toJson(const LightSettings& v);
nlohmann::json toJson(const ProjectionSettings& v);
nlohmann::json toJson(const DesignSettings& v);
nlohmann::json toJson(const FabricationSettings& v);
// Fields not given keep `base`'s value; a wrong type or an unknown value is refused, naming the field.
Result<TargetSettings> targetFromJson(const nlohmann::json& j, const TargetSettings& base = {});
Result<LightSettings> lightFromJson(const nlohmann::json& j, const LightSettings& base = {});
Result<ProjectionSettings> projectionFromJson(const nlohmann::json& j, const ProjectionSettings& base = {});
Result<DesignSettings> designFromJson(const nlohmann::json& j, const DesignSettings& base = {});
Result<FabricationSettings> fabricationFromJson(const nlohmann::json& j, const FabricationSettings& base = {});

// The document (without the blobs' bytes, which it lists with their SHA-256).
nlohmann::json toDocument(const LumaProject& project);
// Reads a document of the current schema version (LumaPackage migrates older ones first).
// Every listed file must be among `blobs` with its SHA-256. A project loads completely or not at all.
Result<LumaProject> fromDocument(const nlohmann::json& document, const std::map<std::string, std::string>& blobs);

}  // namespace lumaforge
