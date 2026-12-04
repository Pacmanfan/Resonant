// Visualization choreography (RES-DEMO-026, REQ-CHAT-20261128-038, ADR-000307): how a
// demonstration changes what the visualization workspace shows while it runs - a layer's display
// changed over time (opacity, colour range, thresholds, density, glyph size, levels, the phase of a
// harmonic field, visibility), several layers at once (a spotlight on one phenomenon, the others
// dimmed), and the views checked to show one simulation time from one data source. Only display
// settings change: a transition never changes the dataset a layer reads or its values, and what
// cannot be interpolated (a colour map, a technique) switches at the transition's end. Data and
// pure functions; the application plays a transition on the wall clock or frame by frame
// (DemoController with its LayerAnimator).
#pragma once

#include "demo/CameraChoreography.h"
#include "foundation/Result.h"
#include "visualization/VisualizationScene.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace resonant::demo {

// One layer's display from `from` to `to` over `seconds`.
struct LayerTween {
    visualization::Layer from, to;
    double seconds = 0.0;
    Easing easing = Easing::Smooth;
    std::vector<std::string> interpolated;  // what moves continuously
    std::vector<std::string> switched;      // what changes at the end (a colour map, a technique, ...)
    // The layer t seconds in (clamped): continuous fields eased between their ends, discrete ones
    // as they were until the end. A layer being hidden fades to transparent and is hidden at the
    // end; a layer being shown is shown at the start, transparent, and fades in.
    visualization::Layer at(double t) const;
    nlohmann::json describe() const;
};
// Refused when the two are not the same layer reading the same data (a transition shows the same
// values differently; another dataset is another layer).
Result<LayerTween> planLayerTween(const visualization::Layer& from, const visualization::Layer& to, double seconds, Easing easing = Easing::Smooth);

// A spotlight (RES-DEMO-026): the layers that show the phenomenon kept as they are, every other
// visible layer dimmed to `dim` times its opacity (0: faded out and hidden). Returns the target of
// every layer of the stack, in order.
Result<std::vector<visualization::Layer>> spotlightTargets(const std::vector<visualization::Layer>& layers, const std::vector<std::string>& keep,
                                                          double dim);

// The frame a layer shows at a time: the last frame at or before it (the first before a series begins).
std::size_t frameAtOrBefore(const visualization::FieldDataset& dataset, double time);

// What every visible layer shows at one simulation time, and whether they agree (RES-DEMO-026).
struct ViewReading {
    std::string layer, dataset, technique;
    std::string sourceResult, sourceSolver;  // where its values come from (its metadata)
    std::string timeSource;                  // shared (the scene's time) or fixed
    bool series = false;                     // a time series (else static or harmonic)
    double frameTime = 0.0;                  // the time of the frame shown (a series)
    std::size_t frame = 0;
    bool inRange = true;                     // the time lies within the series' frames
};
struct SyncReport {
    double time = 0.0;
    std::vector<ViewReading> views;
    std::vector<std::string> problems;  // views that do not show this time or this source
    bool ok() const { return problems.empty(); }
    nlohmann::json toJson() const;
};
// `source`: the data source every view must show (a result's name, as its datasets state it); empty:
// every view that states its source must state the same one. Fixed-time layers are reported, and a
// problem when `allShared` asks every visible layer to follow the scene's time.
SyncReport synchronize(const visualization::LayerStack& stack, const visualization::DatasetRegistry& registry, double time,
                       const std::string& source = {}, bool allShared = false);

// The parameters of the `layers` operations this adds - animate, spotlight, sync, compare, ensemble -
// checked before a run (the other operations are the visualization workspace's own).
Status validateChoreography(const nlohmann::json& params);
bool isChoreography(const std::string& op);  // animate, spotlight, sync, compare, ensemble

}  // namespace resonant::demo
