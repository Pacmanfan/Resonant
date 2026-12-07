// Building and checking the example library (REQ-CHAT-20261206-018, RES-LUMA-016).
//
// A finished example is made, never drawn: its catalogue entry holds a recipe, the operations
// that make it through LumaForgeService exactly as a user (or a script) would:
//   project.new, the recipe's workflow.update steps (a step {"importImage": "<file>"} imports a
//   picture from the catalogue's folder), workflow.confirm 1-4, design.run (the inverse design,
//   its independent forward validation and the analysis), project.setNotes (the recipe's
//   notes file, followed by the calculated numbers), project.save as a folder.
// The catalogue entry also holds the expected metrics, versioned, with their tolerances. The
// regression check opens the stored example (it must hold a current, validated design and its
// simulation, matching the expected metrics) and builds it again from its recipe (the rebuilt
// metrics must match within the tolerances): each example is a regression test of the optical
// engine and of LumaForge.
#pragma once

#include "ExampleCatalog.h"
#include "LumaProject.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace lumaforge {

// The numbers an example is checked by (from its design entry's analysis).
struct ExampleMetrics {
    double ncc = 0, ssim = 0, efficiency = 0, blankNcc = 0;
    std::string verdict, quality;
    nlohmann::json toJson() const;
    static ExampleMetrics fromJson(const nlohmann::json& j);
};
ExampleMetrics exampleMetrics(const nlohmann::json& designEntry);

// The versioned expectation in the catalogue: {"version", "quality", "metrics", "tolerance"}.
struct ExampleExpectation {
    int version = 1;
    ExampleMetrics metrics;
    double toleranceNcc = 0.02, toleranceSsim = 0.03, toleranceEfficiency = 0.02;
    nlohmann::json toJson() const;
    static ExampleExpectation fromJson(const nlohmann::json& j);
};

struct BuiltExample {
    std::string id;
    std::filesystem::path folder;
    std::string designId;
    ExampleMetrics metrics;
    double seconds = 0;
};

// Builds the example `id` from its recipe into `folder` (replaced if it exists), and writes its
// thumbnail (the validated simulation of the design, never the target) to `thumbnail` if given.
Result<BuiltExample> buildExample(const ExampleCatalog& catalog, const std::string& id, const std::filesystem::path& folder,
                                  const std::filesystem::path& thumbnail = {});

// The thumbnail: the design's independent forward simulation over the intended image, as seen
// (scaled to its brightest cell, display gamma), letterboxed into width x height.
Status writeExampleThumbnail(const LumaProject& project, const std::filesystem::path& png, int width = 320, int height = 180);

// Builds every example that has a recipe (or the one named) into the catalogue's own folder,
// writes the thumbnails, and records the new expectations, the thumbnail and the folder in
// catalog.json; an expectation whose metrics change gets the next version number. Used by
// `lumaforge --build-examples` when the engine or a recipe changes.
Result<std::vector<BuiltExample>> rebuildExampleLibrary(const std::filesystem::path& root, const std::string& only = {});

// The regression check of one example.
struct ExampleCheck {
    std::string id;
    bool ok = true;
    std::vector<std::string> problems;
    ExampleMetrics stored, rebuilt;
    ExampleExpectation expected;
    bool wasRebuilt = false;
    nlohmann::json toJson() const;  // {"id", "ok", "problems", "stored", "rebuilt"?, "expected"}
};
// Checks the stored project (complete: target, light, material, assembly, projection, a current
// validated design, its simulation, notes) against the expectation; with `rebuildInto`, also
// builds the example again there and checks the rebuilt metrics.
ExampleCheck checkExample(const ExampleCatalog& catalog, const std::string& id, const std::filesystem::path& rebuildInto = {});

}  // namespace lumaforge
