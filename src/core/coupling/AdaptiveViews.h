#pragma once

// Plot data of adaptive-study results (REQ-CHAT-20261128-131, RES-ADS-028, ADR-000244): for
// each result the views it supports, each a set of curves taken from the result's own
// numbers. Nothing is drawn that the model did not compute: a branch is dashed where the
// multipliers say unstable, a marker is a bifurcation or an adjustment listed in the result,
// and a view that the result cannot support is not offered.
//
// Views with a time axis share it: valuesAt(views, t) gives every time-based curve's value
// at one time (linear interpolation between the result's samples), which is what a
// synchronized cursor shows.
//
// This is data for the existing plots (the application's line plot). It is not a renderer;
// field animation, 3D geometry in step with the plots, and stress or strain maps are the
// visualization engine's (Prompt 28) and are not provided here.

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::coupling {

struct ViewCurve {
    std::string label;
    std::vector<double> x, y;
    std::string style = "line";  // line, dashed, points
};

struct AdaptiveView {
    std::string id, title;
    std::string xLabel, xUnit, yLabel, yUnit;
    std::vector<ViewCurve> curves;
    std::vector<double> markers;     // x positions (bifurcations, adjustments, jumps)
    std::vector<std::string> markerLabels;
    bool timeAxis = false;
    std::string note;                // what the view shows and its limits
};

// The views of a result of runAdaptiveStudy (empty for an unknown kind).
std::vector<AdaptiveView> adaptiveViews(const nlohmann::json& result);
nlohmann::json toJson(const std::vector<AdaptiveView>& views);
// {"time": t, "values": [{"view", "curve", "value", "unit"}, ...]} over the time-based views.
nlohmann::json valuesAt(const std::vector<AdaptiveView>& views, double time);
// The common time range of the time-based views ({0, 0} when there is none).
std::pair<double, double> timeRange(const std::vector<AdaptiveView>& views);

}  // namespace resonant::coupling
