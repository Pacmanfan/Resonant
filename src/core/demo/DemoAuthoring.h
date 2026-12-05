// Demonstration authoring (RES-DEMO-028, REQ-CHAT-20261128-044, ADR-000311): the changes the
// authoring workspace makes to a demonstration - its steps (added from a template of their action,
// duplicated, removed, their content replaced), their presenter notes, a camera step's keyframes, a
// visualization step's state, and the profile's metadata, initial configuration and recording
// defaults. Like the presentation timeline's edits (RES-DEMO-025), each returns the changed
// demonstration checked as a file would be, or the reason it is refused: there is no second
// representation of a demonstration, only its profile and sequence. Data only: no Qt, no clock.
#pragma once

#include "demo/CameraChoreography.h"
#include "demo/Demo.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::demo {

// A step as a sequence file writes it, and read back (checked like a step of a sequence file).
nlohmann::json stepToJson(const DemoStep& step);
// A step on its own: what it reads from earlier steps is checked once it is in a sequence.
Result<DemoStep> stepFromJson(const nlohmann::json& j);

// A new step of `action` with the parameters it needs (placeholders where the author must choose, such
// as an object's name) and an id the sequence does not use yet ("<action>-<n>").
DemoStep stepTemplate(const std::string& action, const DemoSequence& sequence);
// A step inserted at `index` (0 .. size), removed, or duplicated (the copy follows it, with a new id).
// Refused when the sequence would not be valid: a step that reads a result still follows the step
// that calculates it, and an id is used once.
Result<DemoSequence> insertStep(const DemoSequence& sequence, int index, const DemoStep& step);
Result<DemoSequence> removeStep(const DemoSequence& sequence, const std::string& id);
Result<DemoSequence> duplicateStep(const DemoSequence& sequence, const std::string& id);
// Everything a sequence file says of the step replaced by `content`. A new id renames the references
// to it: verification steps, numbers shown by annotations.
Result<DemoSequence> replaceStep(const DemoSequence& sequence, const std::string& id, const DemoStep& content);
// The presenter notes of a step: the free text and the parts (talking points, explanation, key
// results, warnings, the suggested narration duration).
Result<DemoSequence> setStepNotes(const DemoSequence& sequence, const std::string& id, const std::string& text, const StepNotes& parts);
// A step's parameters replaced (a visualization state, a layers operation, a camera shot ...).
Result<DemoSequence> setStepParams(const DemoSequence& sequence, const std::string& id, const nlohmann::json& params);

// Camera keyframes (RES-DEMO-024): the keys of a camera step (empty unless it is a keyframe track), a
// key from a camera as it is (`time`, target, yaw, pitch, distance, fov), and a step made a keyframe
// track with these keys (sorted by time; its easing, transition and safety kept).
std::vector<nlohmann::json> cameraKeys(const DemoStep& step);
nlohmann::json cameraKey(double time, const CameraState& camera);
Result<DemoSequence> setCameraKeys(const DemoSequence& sequence, const std::string& id, std::vector<nlohmann::json> keys);

// A visualization state: the parameters of the `layers` steps that replace the workspace's layers with
// these (each layer as resonant.vis-layers writes it): one ensemble with replace for two layers or more
// (added together or not at all), a clear and an add for one. Empty for no layers.
std::vector<nlohmann::json> visualizationState(const nlohmann::json& layers);

// The profile changed by `changes`: the fields of a profile file (DEMO_PROFILE_FORMAT.md) merged in -
// metadata (name, description, audience, domain, status, objective, learningObjectives, durationMinutes,
// limitations, ...), initial configuration (project, workspace, camera, visualization, simulation,
// geometry, materials, timing) and recording defaults (export). Checked like a profile file; the id
// and the format stay.
Result<DemoProfile> editProfile(const DemoProfile& profile, const nlohmann::json& changes);

// A new demonstration: a profile (planned until it is checked and saved) and a sequence of one step.
struct DemoDraft {
    DemoProfile profile;
    DemoSequence sequence;
};
Result<DemoDraft> newDemonstration(const std::string& id, const std::string& name);

}  // namespace resonant::demo
