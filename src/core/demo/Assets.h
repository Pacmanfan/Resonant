// Demonstration assets and the demonstration catalog (RES-DEMO-010, REQ-CHAT-20261128-055,
// ADR-000320).
//
// Every demonstration has assets of eight kinds: a thumbnail, a preview image, screenshots, camera
// sequences, narration, captions, exported videos and a scientific result summary. Most of them
// are made from the demonstration's own files (the camera steps, the narration and the captions
// are written in its sequence) or are written by each run into its run folder (screenshots of
// `capture` steps, videos, the run manifest). The few that are kept in the repository - the
// preview, the thumbnail and the summary of a recorded run - live in demos/assets/<id>/ with an
// asset record (assets.json, `resonant.demo-assets`) that says, for each file, how it was made,
// from which run, and its SHA-256. A file there without an entry has no identifiable provenance
// and is reported.
//
// The catalog (docs/demos/DEMO_CATALOG.md) is generated from the demonstrations and their
// assets: name, scientific objective, duration, required capabilities, preview image,
// visualization techniques, execution instructions and limitations, with the inventory of
// assets and the recorded run. Data only: nothing here runs a demonstration or draws an image.
#pragma once

#include "demo/Demo.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace resonant::demo {

inline constexpr const char* kAssetsFormat = "resonant.demo-assets";
inline constexpr const char* kResultSummaryFormat = "resonant.demo-results";

// thumbnail, preview, screenshot, camera-sequence, narration, caption, video, result-summary.
const std::vector<std::string>& assetKinds();
// captured (from the running application), derived (made from another asset), computed (by a
// run of Resonant), authored (written by hand in a demonstration file), supplied (given material).
const std::vector<std::string>& assetProvenances();

// The width of a kept preview image and of its thumbnail, in pixels.
inline constexpr int kPreviewWidth = 960;
inline constexpr int kThumbnailWidth = 320;

// A file kept in a demonstration's asset folder and where it comes from.
struct AssetFile {
    std::string file;        // its name in demos/assets/<id>/ (a plain name)
    std::string kind;        // thumbnail, preview, result-summary (assetKinds())
    std::string provenance;  // captured, derived, computed (assetProvenances())
    std::string source;      // how it was made, in words
    std::string derivedFrom; // derived: the file of the folder it was made from
    std::string sha256;
    std::uint64_t bytes = 0;
    int width = 0, height = 0;  // images
};
nlohmann::json toJson(const AssetFile& f);

// demos/assets/<id>/assets.json: the kept assets of one demonstration, the run they come from and
// the command that makes them again.
struct AssetRecord {
    std::string demonstration;
    std::string previewStep;   // the step after which the preview was captured
    // The run they were made from: profileVersion, sequence, sequenceVersion, applicationVersion,
    // project, projectSha256, startedUtc, finishedUtc, status, mode, window ([width, height]).
    nlohmann::json run = nlohmann::json::object();
    std::string command;       // how to make them again
    std::vector<AssetFile> files;
    const AssetFile* find(const std::string& kind) const;
    Status validate() const;
};
Result<AssetRecord> assetRecordFromJson(const nlohmann::json& j);
nlohmann::json toJson(const AssetRecord& record);
Result<AssetRecord> loadAssetRecord(const std::filesystem::path& file);

// The record against its folder: every listed file exists with its size and SHA-256, and every
// file of the folder (beside assets.json) is listed. Each problem is one sentence; none: in order.
std::vector<std::string> checkAssetFolder(const AssetRecord& record, const std::filesystem::path& folder);

// The identity of a run, as an asset record keeps it (from its manifest and its profile).
nlohmann::json runIdentity(const DemoRun& run, const DemoProfile* profile);

// The scientific result summary of a run (results.json, `resonant.demo-results`): the run's
// identity, its status, each verification criterion's value and verdict, what its calculating
// steps recorded (their numbers - scalars and short lists - and their status or summary text,
// with the step's caption provenance), the files it exported with their SHA-256, the screenshots
// it wrote, and the provenance of its data (computed by the run; the datasets' origins).
nlohmann::json scientificResultSummary(const DemoRun& run, const DemoProfile* profile);

// The calculations a demonstration's sequence runs (the `run` kinds and the calculating actions,
// as checkDefinition reads them), in order of first use, without repetition.
std::vector<std::string> sequenceCalculations(const DemoSequence& sequence);

// One kind of asset of a demonstration, as the inventory lists it.
struct AssetEntry {
    std::string kind;
    std::string summary;     // what there is and where, in words
    std::string provenance;  // where it comes from, in words
    std::vector<std::string> files;  // files in the repository (relative to the source root)
    bool kept = false;       // kept in the repository (else written by each run, or none)
};

struct DemoAssetInventory {
    std::string id;
    std::optional<AssetRecord> record;  // demos/assets/<id>/assets.json, when there is one
    std::vector<AssetEntry> entries;    // one per kind, in the order of assetKinds()
    std::vector<std::string> problems;  // a record that does not match its folder, a missing file
    const AssetEntry* find(const std::string& kind) const;
};

// The assets of one demonstration: its asset folder under `sourceRoot`/demos/assets/<id>, the help's
// screenshots and their manifest (help/screenshots/manifest.json), its sequence, its recorded
// voice-overs and its profile's export defaults.
DemoAssetInventory inventoryAssets(const LoadedDemo& demo, const std::filesystem::path& sourceRoot);

// The demonstration catalog as Markdown (docs/demos/DEMO_CATALOG.md): every demonstration of the
// library with its name, status, scientific objective, duration, required capabilities, preview
// image, visualization techniques, execution instructions, limitations, story, checks, the
// recorded run and the inventory of its assets. `problems` receives each asset problem.
std::string catalogMarkdown(const DemoLibrary& library, const std::filesystem::path& sourceRoot, std::vector<std::string>* problems = nullptr);

}  // namespace resonant::demo
