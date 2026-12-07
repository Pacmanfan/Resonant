// The narrated presentation of a Demo Studio demonstration (REQ-CHAT-20261207-003, RES-LUMA-040,
// ADR-000339): what its video shows, step by step, and what is said at each step. It is the file
// presentation.json beside the demonstration's demo.json.
//
// A step shows one part of the Demo Studio window (the title card, the explanation, the settings,
// the run, one computed view, the acceptance criteria, the measurements, or the model and
// limitations) and carries one narration line, which is both spoken and shown.
//
// No number in a narration is typed. A line holds placeholders, and the recorder fills them from
// the run it is recording:
//   {value:NAME}        a computed value of the run (manifest "values"; a.b for a nested one)
//   {measurement:ID}    a measurement of the run, in the unit the window shows it in
//   {criterion:ID}      the value an acceptance criterion measured
//   {parameter:NAME}    a setting of the run (a number or a choice's word)
//   {criteria}          how many acceptance criteria the demonstration has
//   {met}               how many of them the run met
// with an optional format after a bar: integer, fixed1, fixed2, fixed3, percent (a share as
// whole percent) or percent1. Without one a number is written with three significant digits.
// Outside its placeholders a line may hold no digit, and a step before the run may only name
// settings: it cannot state a result that has not been computed yet. How long the calculation
// took is not a placeholder: it differs from run to run, and the window shows it.
#pragma once

#include "DemoStudio.h"

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

inline constexpr const char* kDemoPresentationFormat = "lumaforge.demo-presentation";
inline constexpr int kDemoPresentationVersion = 1;
inline constexpr const char* kDemoPresentationFile = "presentation.json";

struct PresentationStep {
    std::string id;
    std::string show;       // title | explanation | settings | run | view | criteria | measurements | details
    std::string view;       // show == "view": the id of the computed view
    std::string narration;  // with its placeholders
    bool thumbnail = false;  // the video's still picture is taken at this step
};

struct DemoPresentation {
    std::string demo;  // the demonstration's id
    std::vector<PresentationStep> steps;
};

// The kinds of step, in the order a presentation may use them.
const std::vector<std::string>& presentationStepKinds();

// Reads and checks a presentation: the format and version; every step with an id of its own, a
// known kind and a narration; exactly one run step; a title first; views, criteria, measurements
// and details only after the run; well-formed placeholders; no digit outside them; no result
// named before the run. A failure names the step.
resonant::Result<DemoPresentation> presentationFromJson(const nlohmann::json& document, const DemoInfo& demo);
// <demo.directory>/presentation.json.
resonant::Result<DemoPresentation> loadDemoPresentation(const DemoInfo& demo);

// A narration line with every placeholder filled from the run. Fails naming the placeholder the
// run cannot fill (no such value, a value that is not a number where a format asks for one).
resonant::Result<std::string> narrate(const std::string& text, const DemoRun& run);
// Every step's narration filled from the run, in the presentation's order; a view step whose view
// the run does not have fails here too.
resonant::Result<std::vector<std::string>> narrateAll(const DemoPresentation& presentation, const DemoRun& run);

// The digits of a filled line outside what its placeholders wrote (empty: none, as required).
std::string typedDigits(const std::string& text);

// The video of a demonstration: its id ("lumaforge-a-rainbow-signature") and name
// ("LumaForge A. Rainbow Signature").
std::string demoVideoId(const DemoInfo& demo);
std::string demoVideoName(const DemoInfo& demo);

}  // namespace lumaforge
