#pragma once

// The views of physical computing results (REQ-CHAT-20261128-149, RES-PHC-037, ADR-000259):
// plot data built from a result's own numbers (coupling::AdaptiveView, the application's
// line-plot model), the wave field of a free-field configuration computed on a plane by the
// acoustic field evaluator and wrapped as a dataset of the visualization engine, and the
// pipeline that links the views in the operation's order: input, physical field, network
// state, measured output, decoded result, digital reference, error. Nothing is drawn that a
// solver or a measurement did not produce.

#include "computing/PhysicalComputing.h"
#include "coupling/AdaptiveViews.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <map>
#include <string>
#include <vector>

namespace resonant::coupling {

// Views of a run (format resonant.computing-run), a transition, a characterization or a benchmark.
std::vector<AdaptiveView> computingViews(const nlohmann::json& result);

// The stages of an operation and the views that show each one ({"stage", "meaning", "views"}).
nlohmann::json computingPipeline(const nlohmann::json& result, const std::vector<AdaptiveView>& views);

// The pressure field of a free-field configuration on a plane through its nodes at one
// frequency, driven by the given volume-velocity phasors per input channel: a visualization
// dataset (complex harmonic pressure, Pa) with the sources and points, computed by
// acoustics::FieldEvaluator with the free-field model.
struct FieldPlane {
    int samplesU = 81, samplesV = 81;
    double margin = 0.3;  // m around the nodes
};
Result<nlohmann::json> interferenceField(const computing::PhysicalComputingDesign& design, std::string_view configuration, double frequencyHz,
                                         const std::map<std::string, std::complex<double>>& inputs, const FieldPlane& plane = {});

}  // namespace resonant::coupling
