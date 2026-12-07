// LumaForge's Demo Studio (REQ-CHAT-20261206-022, RES-LUMA-034, ADR-000338 decision 9): the nine
// demonstrations of the second prompt, each a definition (demo.json in the Demo Studio's
// directory: explanation, objective, parameters with their ranges, limitations) and a
// calculation by the shared optical engine's wave optics.
//
// runDemo() computes a demonstration and returns what it found: the views (numbers on grids, with
// their method, quantity, unit and normalization), the measurements, the acceptance criteria of
// the prompt (demo.json, evaluated by core/demo against the run's computed values; each value
// compares the propagated field with an independent reference: the grating equation, the scalar
// efficiencies, the zone plate's focal length, the Airy radius), the model statements, the
// limitations and the manufacturing status. Nothing in a view is drawn: every value comes from
// a propagated field or, where a view says "analytical", from a closed form shown beside it.
//
// The demonstrations arrive by phase: A (Rainbow Signature), B (Light Splitter) and C (Flat Lens)
// in REQ-CHAT-20261206-022; F and H in -024; D and E in -025; G and I in -026. A demonstration of
// a later phase is listed with its phase and cannot be run.
#pragma once

#include "demo/Demo.h"
#include "optics/WaveField.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace lumaforge {

// An acceptance criterion of the demonstration (demo.json "criteria": core/demo's
// VerificationCriterion, reading the run manifest's "values") with its result.
struct DemoCriterion {
    resonant::demo::VerificationCriterion criterion;
    resonant::demo::VerificationResult result;
    nlohmann::json toJson() const;
};

// A computed picture or plot: a grid of numbers with what they are. Row 0 is at the bottom.
struct DemoView {
    std::string id, title;
    std::string kind;           // "intensity", "phase", "relief", "map", "colour", "plot", "bars", "difference" (signed, about 0)
    std::string method;         // the calculation that produced it
    std::string quantity, unit; // "irradiance", "relative"; "phase", "rad"; ...
    std::string normalization;  // "relative to the peak", "W/m²", "−π..π at 633 nm"
    std::size_t nx = 0, ny = 0;
    double x0 = 0.0, dx = 0.0, y0 = 0.0, dy = 0.0;  // the axes' first values and steps
    std::string xLabel, yLabel;
    std::vector<double> values;                // ny rows of nx
    std::vector<std::array<double, 3>> rgb;    // "colour": sRGB (0..1) per cell
    std::vector<std::string> labels;           // "bars": one per value
    std::vector<double> reference;             // "bars", "plot": the independent reference beside the values
    std::string referenceLabel;
    double minimum = 0.0, maximum = 0.0;
    int logDecades = 0;  // > 0: shown on a logarithmic scale over this many decades below the maximum
    nlohmann::json toJson(bool withValues) const;
};

struct DemoRun {
    std::string id, letter, title;
    bool passed = false;
    std::vector<DemoCriterion> criteria;
    std::vector<DemoView> views;
    nlohmann::json values = nlohmann::json::object();       // the computed numbers the criteria read
    nlohmann::json measurements = nlohmann::json::array();  // [{id, name, value, unit, reference?}]
    nlohmann::json model = nlohmann::json::array();         // the model statements used
    std::string manufacturing;                              // what has been made: "simulated only" here
    std::string feasibility;                                // the design resolution and what assesses it
    nlohmann::json fabrication = nlohmann::json::array();   // the relief assessed against each process profile
    std::vector<std::string> limitations;
    nlohmann::json parameters;                              // what was computed
    double seconds = 0.0;
    nlohmann::json toJson(bool withValues = false) const;
};

struct DemoInfo {
    std::string id, letter, title, objective, explanation;
    int phase = 1;                  // the prompt's phase that delivers it
    std::string request;            // the request that delivers it
    bool available = false;         // this version can run it
    nlohmann::json parameters;      // {name: {value, unit, min?, max?, choices?, label, advanced?}}
    std::vector<resonant::demo::VerificationCriterion> criteria;  // read from manifest.json's /values
    std::vector<std::string> limitations;
    std::string directory;          // where its definition was read
    nlohmann::json toJson() const;
};

// The view builders the Demo Studio, the diffractive designer and the Playground share.
// finishView sets a view's minimum and maximum from its values.
void finishView(DemoView& view);
// A field's irradiance (a centred crop of `crop` samples a side, 0: all) relative to its peak,
// at most 512 cells a side; the axes in `unitName` (`unitScale` per metre).
DemoView intensityView(std::string id, std::string title, const resonant::optics::WaveField& field, const std::string& method,
                       std::size_t crop = 0, double unitScale = 1e3, const std::string& unitName = "mm");
// A field's phase (−π..π), a centred crop of `crop` samples a side (0: all), the axes in mm.
DemoView phaseView(std::string id, std::string title, const resonant::optics::WaveField& field, std::size_t crop = 0);
// A view back from its JSON (DemoView::toJson with values), as an operation returned it
// (REQ-CHAT-20261206-029: the Advanced Workspace draws what the operations return).
DemoView demoViewFromJson(const nlohmann::json& json);

// Reads the catalogue (catalog.json listing the demos in order) and each demo.json.
resonant::Result<std::vector<DemoInfo>> loadDemoCatalogue(const std::string& directory);
const DemoInfo* findDemo(const std::vector<DemoInfo>& demos, const std::string& id);

// Computes a demonstration; `parameters` overrides its defaults (unknown names or values out of
// range are refused).
resonant::Result<DemoRun> runDemo(const DemoInfo& demo, const nlohmann::json& parameters = nlohmann::json::object(),
                        resonant::compute::ThreadPool* pool = nullptr);

// Writes manifest.json (the run without its grids), views.json (with them) and one PNG per view.
resonant::Status writeDemoRun(const DemoRun& run, const std::string& directory);

}  // namespace lumaforge
