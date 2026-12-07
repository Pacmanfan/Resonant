// The optical engine's operations as documents (REQ-CHAT-20261206-006, RES-COPT-031): the one funnel
// through which OpticsService - and so the automation API, the Python client, the MCP tools, the
// Optical Engineering workspace and Demo Studio - runs the engine. Nothing here is a demonstration
// pathway: the eight Sculpting Light configurations (examples/optics) are documents like any other,
// run by the same operations.
//
// Documents (each the engine's own JSON form, parsed by the engine's own fromJson):
//   "scene"                  resonant.optical-scene: sources, media, elements, targets, volumes, probes
//   "caustic-design"         resonant.caustic-design (CausticDesign.h)
//   "chromatic-study"        a caustic design with a "chromatic" block (ChromaticAnalysis.h)
//   "multi-condition-design" resonant.multi-condition-design (MultiConditionDesign.h)
//   "spatial-design"         resonant.spatial-design (SpatialDesign.h)
// A request names its document in one of four ways:
//   "document": {...} (with "baseDirectory" for its relative files), "example": id (with "selected"),
//   "scene": the name of a document the project keeps, or "file": a path.
// "fidelity" (preview | standard | high) and "rays" override the document's settings.
//
// Operations (request "operation"):
//   validate     parse the document; nothing runs
//   forward      trace it: a scene as it is; a design's scene with its element unmodified
//   design       run the inverse design of a design document (the kind decides which)
//   analysis     beam and spot metrics of a caustic design's result, with chosen options
//   sensitivity  sweep one parameter of a caustic design's result (OpticalAnalysis.h)
//   compare      put several results' irradiance maps on one scale (and against a target)
// A result document ("resonant.optics-result", version 1) carries the engine's report, the
// irradiance maps (power per cell, W, with the cell area), the designed geometry (heights, m) and
// the designed scene (a scene document that traces the designed element).
#pragma once
#include "foundation/Result.h"
#include "optics/CausticDesign.h"
#include "optics/ChromaticAnalysis.h"
#include "optics/MultiConditionDesign.h"
#include "optics/OpticalAnalysis.h"
#include "optics/OpticalScene.h"
#include "optics/SpatialDesign.h"
#include "optics/Tracer.h"

#include <nlohmann/json.hpp>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
class MaterialLibrary;
}

namespace resonant::coupling {

// The folder of the eight Sculpting Light configurations (examples/optics): under
// RESONANT_RESOURCE_ROOT, or found upwards from the executable's folder (a build tree, a bundle),
// in an installation's share/resonant, or upwards from the working folder. Empty when none is found.
std::string opticsExamplesDirectory();

// What the engine offers: operations, document kinds, fidelities, source and surface kinds, target
// distribution kinds, reference materials (and the project's materials with an optical model),
// sensitivity parameters, export formats and the eight example configurations.
nlohmann::json opticsCatalog(const MaterialLibrary* projectMaterials);

struct OpticsDocument {
    std::string kind;           // see above
    nlohmann::json document;
    std::string baseDirectory;  // where its relative files (pictures, SVG) are found
    std::string origin;         // "document" | "example:<id>" | "scene:<name>" | "file:<path>"
};

// The kind of a document, by its "format" (a caustic design with "chromatic" is a chromatic study).
Result<std::string> opticsDocumentKind(const nlohmann::json& document);
// Parses the document as its kind: the engine's own validation. Nothing runs.
Status validateOpticsDocument(const OpticsDocument& document, const MaterialLibrary* materials);
// An example configuration by its id (its file name without ".json"); `selected` picks one of its
// named targets.
Result<OpticsDocument> opticsExample(const std::string& id, const std::string& selected = {});

// Everything a run computed, kept in memory after it for analysis, sensitivity and export.
struct OpticsRunObjects {
    std::string operation, kind;
    OpticsDocument input;
    std::optional<optics::DesignResult> design;
    std::optional<optics::ChromaticStudy> chromatic;
    std::optional<optics::MultiConditionResult> multiCondition;
    std::optional<optics::SpatialResult> spatial;
    std::optional<optics::CompiledScene> scene;  // forward
    std::optional<optics::TraceResult> trace;    // forward
    std::optional<optics::SensitivitySweep> sweep;
    std::optional<optics::Comparison> comparison;
    // The caustic design a run holds (its own, or a chromatic study's base case), if any.
    const optics::DesignResult* causticDesign() const;
};

struct OpticsRun {
    nlohmann::json document;  // "resonant.optics-result"
    std::shared_ptr<const OpticsRunObjects> objects;
};

// An earlier result: its document, and its objects while they are still kept (null after that).
struct OpticsPrevious {
    nlohmann::json document;
    std::shared_ptr<const OpticsRunObjects> objects;
};

struct OpticsInputs {
    const MaterialLibrary* materials = nullptr;                                 // the project's
    std::function<Result<OpticsDocument>(const std::string& name)> storedDocument;  // "scene": name
    std::function<std::optional<OpticsPrevious>(const std::string& id)> previous;   // "result": id
};

// Resolves the document a request names (see above), with the fidelity and ray overrides applied.
Result<OpticsDocument> resolveOpticsDocument(const nlohmann::json& request, const OpticsInputs& inputs);

// Runs one operation. `job` (may be null) receives progress and is polled for cancellation.
Result<OpticsRun> runOptics(const nlohmann::json& request, const OpticsInputs& inputs, JobContext* job = nullptr);

// The result document reduced to what `include` asks for: always the summary (the report, the
// analysis, and each map's and the geometry's size without their values); "maps", "geometry",
// "scene" add those in full; "all" everything.
nlohmann::json selectOpticsResult(const nlohmann::json& document, const nlohmann::json& include);

// Writes a result into `folder`: result.json; each map as CSV (W per cell); the geometry as CSV
// (heights, m) and as a closed solid (STL and OBJ: the element with its designed face, flat back);
// and, while the run's objects are kept, the engine's own outputs (pictures, reports, VTK volumes,
// ray paths). `formats` (empty: all) chooses among "json", "csv", "stl", "obj", "engine".
// Returns the files written, relative to `folder`.
Result<std::vector<std::string>> exportOptics(const nlohmann::json& document, const OpticsRunObjects* objects,
                                              const std::string& folder, const std::vector<std::string>& formats = {});

}  // namespace resonant::coupling
