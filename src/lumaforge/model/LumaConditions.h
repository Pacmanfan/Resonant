// Several illumination conditions of one optic (REQ-CHAT-20261206-019, RES-LUMA-012): the
// multi-condition design of the prompt's Phase 7 and Example 6, "One Object, Two Images".
//
// The project's own light and target are the first condition. Further conditions are kept in
// the design's advanced settings, so that they are part of the design input (its hash, its
// revisions) without a new section of the project:
//   design.advanced.conditions = [
//     {"id": "condition-2", "name": "The sun 20° lower",
//      "light": {"tilt": 0.349},          // the project's light preset with these parameters changed (SI)
//      "target": {"kind": "text", "text": "MOON", ...},  // text, pattern or custom; the size is the project's
//      "weight": 1},                      // its share of the optic's aperture and of the design score
//     ...]
// One optic is designed for all of them together by the optical engine's multi-condition design
// (optics/MultiConditionDesign): its aperture is shared in bands, every round traces the one
// element under every condition. Each condition's picture is then checked by its own independent
// forward simulation of that one optic. Nothing is swapped between conditions: no separate
// geometry or texture stands in for one.
#pragma once

#include "LumaProject.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct IlluminationConditionSettings {
    std::string id, name;
    nlohmann::json light = nlohmann::json::object();  // parameters of the project's light preset
    TargetSettings target;
    double weight = 1.0;
    nlohmann::json toJson() const;
};

constexpr int kMaxExtraConditions = 3;

// design.advanced.conditions checked: at most three, each with an id, a light object of numbers,
// a target of kind text, pattern or custom (no imported picture), and a weight from 0.1 to 10.
Status validateConditions(const nlohmann::json& conditions);

// The further conditions (empty when there are none or they are invalid).
std::vector<IlluminationConditionSettings> extraConditions(const LumaProject& project);
bool hasConditions(const LumaProject& project);

// Condition k of the project: 0 is the project itself, k >= 1 its k-th further condition (its
// light parameters merged over the project's, its target with the project's size), without the
// further conditions. An index out of range gives the project.
LumaProject conditionProject(const LumaProject& project, std::size_t k);

// The name shown for condition k ("Your light" for the project's own).
std::string conditionName(const LumaProject& project, std::size_t k);

// Every condition (0: the project's own light and target) for the API: {conditions: [{index, id,
// name, light: {preset, parameters}, target, weight}], max}.
nlohmann::json conditionsJson(const LumaProject& project);

// A new further condition for the project: the sun turned by `tilt` (radians, the light preset's
// "tilt") showing `text`.
IlluminationConditionSettings textCondition(const std::string& id, const std::string& text, double tilt);

}  // namespace lumaforge
