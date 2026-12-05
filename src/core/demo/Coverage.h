// Demonstration coverage (RES-DEMO-031, REQ-CHAT-20261128-054, ADR-000317): a persistent registry
// (demos/coverage.json) of the application's major capabilities, each with the demonstrations
// meant to show it, the evidence a demonstration's sequence must hold to show it, its help topic
// and documentation; and its assessment against the demonstrations as they are: a category
// (demonstrated, partially demonstrated, demonstration prepared, not demonstrated, not currently
// supported), the demonstrations' status, objective and visualization techniques, the
// verification status and the screenshots. A capability is demonstrated only when an available
// demonstration runs a step that does it: a screenshot or a panel on screen is never evidence.
// Data only: nothing here runs a demonstration.
#pragma once

#include "demo/Demo.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::demo {

inline constexpr const char* kCoverageFormat = "resonant.demo-coverage";

enum class CoverageCategory { Demonstrated, Partial, Prepared, NotDemonstrated, NotSupported };
std::string_view toString(CoverageCategory category);  // demonstrated, partially demonstrated, ...

// What a step that shows a capability does: a `run` of one of `runs`, a step whose action is one of
// `actions`, a `project-action` of one of `projectActions`, "action:op" in `operations` (for example
// "layers:compare", "camera:orbit"; "camera:shot" for any camera shot), or a step with one of `fields`
// (annotations, transition, pace, narration, sounds). One matching step of an available
// demonstration is the evidence.
struct CoverageEvidence {
    std::vector<std::string> runs, actions, projectActions, operations, fields;
    bool empty() const { return runs.empty() && actions.empty() && projectActions.empty() && operations.empty() && fields.empty(); }
    bool matches(const DemoStep& step) const;
};

// A demonstration meant to show the capability, and whether it shows all of it (`partial`: it shows
// a part, said in `scope`).
struct CoverageDemonstration {
    std::string id;
    bool partial = false;
    std::string scope;  // what of the capability it shows (required when partial)
};

struct CoverageEntry {
    std::string id, name, domain;
    std::string introduced = "existing";  // existing (in the earlier documentation coverage report) or new
    bool supported = true;
    std::string unsupported;              // when not supported: what is missing
    std::string helpTopic;                // its in-app help topic
    std::string documentation;            // its main document (relative to the source tree)
    CoverageEvidence evidence;
    std::vector<CoverageDemonstration> demonstrations;
    std::vector<std::string> prepared;    // scenario files or planned profiles that prepare a demonstration
    std::vector<std::string> screenshots; // screenshots beside the help topic's own
    bool topicScreenshots = true;         // false: the help topic's screenshots do not show this capability (a part of a larger topic)
    std::string notes;
    Status validate() const;
};

struct CoverageRegistry {
    std::vector<CoverageEntry> entries;
    const CoverageEntry* find(const std::string& id) const;
};
Result<CoverageRegistry> coverageFromJson(const nlohmann::json& j);
nlohmann::json toJson(const CoverageEntry& e);
Result<CoverageRegistry> loadCoverage(const std::filesystem::path& file);

// A help topic as its source page states it (help/src: the front matter's id and status, and the
// screenshots the page shows).
struct HelpTopicInfo {
    std::string id, title, status, file;
    std::vector<std::string> screenshots;
};
std::map<std::string, HelpTopicInfo> readHelpTopics(const std::filesystem::path& helpSource);

// One capability assessed.
struct CoverageAssessment {
    CoverageEntry entry;
    CoverageCategory category = CoverageCategory::NotDemonstrated;
    struct Shown {
        std::string id, name, status;  // the demonstration and its status (available, partial)
        bool partial = false;
        std::string scope;
        std::vector<std::string> steps;  // the steps that show the capability
    };
    std::vector<Shown> shownBy;
    std::string objective;               // the demonstrations' scientific objectives
    std::vector<std::string> visualization;  // techniques the demonstrations use, read from their sequences
    std::string verification;            // numerically checked (criteria), checked by step expectations, shown and not checked, none
    std::vector<std::string> screenshots;    // the help topic's and the entry's
    bool screenshotsCaptured = false;    // every one exists and is captured from the application (the screenshot manifest)
    std::string helpStatus;              // the help topic's status, or "missing"
    std::vector<std::string> problems;   // a demonstration listed that does not show it, a missing file or topic
};

struct CoverageReport {
    std::vector<CoverageAssessment> rows;
    std::map<CoverageCategory, int> counts;
    int withScreenshots = 0, numericallyChecked = 0;
    std::vector<std::string> problems;
    // The report as Markdown (docs/demos/DEMONSTRATION_COVERAGE.md).
    std::string markdown() const;
};

// The registry assessed against the demonstrations of `library`, the help topics and the screenshots
// under `sourceRoot` (help/src, help/screenshots/manifest.json, demos/scenarios).
CoverageReport assessCoverage(const CoverageRegistry& registry, const DemoLibrary& library, const std::filesystem::path& sourceRoot);

// The visualization techniques a sequence uses, in words, read from its steps.
std::vector<std::string> visualizationTechniques(const DemoSequence& sequence);

}  // namespace resonant::demo
