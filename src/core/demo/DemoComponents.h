// Reusable demonstration components (RES-DEMO-029, REQ-CHAT-20261128-045): parts of a
// demonstration written once and used by many - camera sequences, visualization presets,
// presentation sequences, annotation sets, recording profiles and scientific data displays. A
// component is a file (resonant.demo-component, version 1) with parameters (`${name}` in its body)
// and a body of its kind. A sequence names one with a `use` step (its steps take the use step's
// place) or an annotation of kind `set` (its annotations take that one's place); expanded before a
// demonstration is checked, laid out or run, so the engine sees ordinary steps. Recording profiles
// are offered beside the built-in ones. A component file is read through the versioning migrations, and an
// imported package's own components resolve its uses (REQ-CHAT-20261204-005). Data and pure functions.
#pragma once

#include "demo/Demo.h"
#include "demo/PresentationTimeline.h"
#include "demo/Recording.h"
#include "demo/Versioning.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace resonant::demo {

inline constexpr const char* kComponentFormat = "resonant.demo-component";
inline constexpr int kComponentFormatVersion = 1;

// camera-sequence, visualization-preset, presentation-sequence, annotation-set, recording-profile, data-display.
const std::vector<std::string>& componentKinds();

struct ComponentParameter {
    std::string name, description;
    nlohmann::json defaultValue;  // null: the use must give it
    nlohmann::json example;       // a value the component is checked with when it has no default (null: a placeholder text)
};

struct DemoComponent {
    std::string id, kind, name, description;
    std::string version = "1";
    std::vector<ComponentParameter> parameters;
    // The body of its kind: `steps` (camera-sequence: camera steps only; presentation-sequence; data-display),
    // `params` (visualization-preset: the parameters of a `layers` or `visualization` step, with `action`),
    // `annotations` (annotation-set), `profile` (recording-profile: a recording profile's fields).
    nlohmann::json body = nlohmann::json::object();
    std::string origin;  // bundled, user, package (not stored)
    std::string sha256;  // of the file as read (not stored)
    MigrationRecord migration;  // how the file was read through the versioning migrations (not stored)
    Status validate() const;
};
// Read through the versioning migrations (RES-DEMO-030, migrateDocument): an older file is read as the
// current version, in memory; one without a version, older than the oldest supported or written by a newer
// Resonant is refused with the reason.
Result<DemoComponent> componentFromJson(const nlohmann::json& j);
nlohmann::json toJson(const DemoComponent& c);

struct ComponentLibrary {
    std::vector<DemoComponent> components;  // later ones replace earlier ones with the same id: bundled, user, package
    std::vector<std::string> errors;
    const DemoComponent* find(const std::string& id) const;
    void add(DemoComponent c);
};
// The components of a folder (<folder>/*.json), with their origin; a broken file is reported, not skipped silently.
void loadComponents(ComponentLibrary& library, const std::filesystem::path& folder, const std::string& origin);

// The folder of an imported demonstration's own components: <package>/demos/components.
std::filesystem::path packageComponentFolder(const LoadedDemo& demo);
// The library a demonstration's uses resolve to (REQ-CHAT-20261204-005): `base` (the bundled components,
// then the user's) and, for a demonstration imported as a package (RES-DEMO-030), the package's own
// components (origin "package"), loaded with it after those, so they replace a bundled or user component
// of the same id - for this demonstration only. A package component that cannot be read is reported in
// `errors`, named with the demonstration. Any other demonstration gets `base` as it is.
ComponentLibrary componentLibraryFor(const LoadedDemo& demo, const ComponentLibrary& base);

// The body with its parameters filled in: `with` over the defaults; a string that is exactly
// "${name}" takes the value (any JSON), "${name}" inside a longer string takes its text. A
// parameter neither given nor defaulted, or a name the component does not declare, is refused.
Result<nlohmann::json> instantiate(const DemoComponent& c, const nlohmann::json& with);

// One use of a component in a sequence, as it was expanded (for the run's reproduction record).
struct ComponentUse {
    std::string step;       // the use step (or the step whose annotations use a set)
    std::string component, kind, origin, sha256, version;
    nlohmann::json with = nlohmann::json::object();
    std::vector<std::string> steps;  // the step ids it became
    nlohmann::json toJson() const;
};

// The sequence with every `use` step replaced by its component's steps (their ids "<use>.<id>") and
// every annotation of kind `set` by its set's annotations. Refused with the reason when a component is
// missing, of a kind that does not fit, given wrong parameters, or when the expanded sequence is not
// valid. A sequence without uses is returned as it is.
// `origin`, when given, receives for every expanded step the index of the written step it comes from.
Result<DemoSequence> expandComponents(const DemoSequence& sequence, const ComponentLibrary& library, std::vector<ComponentUse>* uses = nullptr,
                                      std::vector<int>* origin = nullptr);
bool usesComponents(const DemoSequence& sequence);

// The timeline of a sequence as written, laid out from its expansion: a use step lasts as long as the
// steps it becomes, and their camera moves, calculations, annotations and narration are its items.
// Without uses (or when they cannot be expanded) it is buildTimeline's.
PresentationTimeline buildComponentTimeline(const DemoSequence& sequence, const ComponentLibrary& library, const TimelineOptions& options = {});

// The recording profile a recording-profile component describes (checked).
Result<RecordingProfile> recordingProfileOf(const DemoComponent& c);

// A component made from parts of a demonstration (the authoring workspace's Save as Component):
// steps (camera-sequence, presentation-sequence, data-display), a step's parameters
// (visualization-preset), annotations (annotation-set). Checked.
Result<DemoComponent> componentFromSteps(const std::string& id, const std::string& kind, const std::string& name, const std::vector<DemoStep>& steps);
Result<DemoComponent> componentFromAnnotations(const std::string& id, const std::string& name, const std::vector<StepAnnotation>& annotations);

}  // namespace resonant::demo
