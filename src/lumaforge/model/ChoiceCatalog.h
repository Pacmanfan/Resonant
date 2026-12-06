// The plain choices of the guided workflow and what each one means (REQ-CHAT-20261206-013,
// RES-LUMA-004, RES-LUMA-005, RES-LUMA-006, RES-LUMA-010).
//
// Every choice has a plain label and description for the default experience, and a technical
// detail for the "Why?" and advanced views. Materials come from the shared optical engine's
// catalogue with their provenance; quality levels state the engine's fidelity numbers. Nothing
// here computes optics: the light presets name the engine source kind they become (phase 2
// binds their parameters), the patterns the engine's geometric generators.
#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct Choice {
    std::string id;
    std::string label;        // plain, short
    std::string description;  // plain, one or two sentences
    std::string detail = {};  // technical, for "Why?" and advanced views
    std::string group = {};   // optional grouping (a material's category, ...)
};

const std::vector<Choice>& lightPresets();       // sunlight, laser, flashlight, white-led, ambient, custom
const std::vector<Choice>& projectionPresets();  // flat-screen, curved-surface, custom-surface, beam, ring-or-line, multiple-regions, custom-pattern, reflective
const std::vector<Choice>& architectures();      // recommended, single-freeform, two-sided-freeform, compound, reflective, multi-component
const std::vector<Choice>& goalChoices();        // best-image, best-brightness, simplest, balanced
const std::vector<Choice>& qualityChoices();     // preview, design, validation (with the engine's fidelity numbers)
const std::vector<Choice>& patternChoices();     // spot, ring, rectangle, line, dot-grid, two-spots, soft-spot, gradient (group "grayscale": a grey target)
const std::vector<Choice>& fabricationChoices(); // none, negative-mold, positive-master
const std::vector<Choice>& targetKindChoices();  // text, image, pattern, custom
// The optical engine's reference catalogue: transparent materials (group "transparent") for
// refractive designs and metals (group "reflective") for mirrors, each with its source.
const std::vector<Choice>& materialChoices();

const Choice* findChoice(const std::vector<Choice>& choices, const std::string& id);
// The engine fidelity a quality level runs at ("preview" -> "preview", "design" -> "standard",
// "validation" -> "high").
std::string fidelityOfQuality(const std::string& quality);

// Every list, for an interface or the automation API.
nlohmann::json choicesJson();

}  // namespace lumaforge
