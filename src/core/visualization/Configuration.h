#pragma once

// Visualization configuration and reproducibility (REQ-CHAT-20261128-029, RES-VIS-081..083,
// ADR-000272): everything that makes a picture - the datasets it shows (by registry id and the
// result each comes from), the layer stack with its quantities, colour scales and transfer
// functions, the encodings, the camera, the probes, the slice planes, the time and playback, the
// display options and the rendering parameters - as one versioned document
// ("resonant.vis-configuration"). Reading an older version migrates it step by step and records
// each step; a newer version is refused. Saving what was read writes the same document.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/Presets.h"
#include "visualization/TransferFunction.h"
#include "visualization/VisualizationScene.h"

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <vector>

namespace resonant::visualization {

inline constexpr int kConfigurationVersion = 2;

struct CameraState {
    Vec3 target = Vec3::Zero();
    double distance = 8.0, yaw = 0.0, pitch = 0.0, verticalFov = 0.7853981633974483;  // m, rad
};

struct SlicePlane {
    std::string id;
    Vec3 origin = Vec3::Zero(), axisU = Vec3::UnitX(), axisV = Vec3::UnitY();
    int nu = 64, nv = 64;
};

struct Playback {
    double time = 0.0, speed = 1.0;
    bool playing = false, loop = false, reverse = false;
    std::map<std::string, double> bookmarks;
};

struct DatasetReference {
    std::string id;             // registry id
    std::string sourceSolver;   // as the dataset states it
    std::string sourceResult;
    std::string quantity, unit;
};

struct VisualizationConfiguration {
    std::string name;
    std::vector<DatasetReference> datasets;
    LayerStack layers;
    std::map<std::string, std::vector<Encoding>> encodings;    // by layer id
    std::map<std::string, TransferFunction> transferFunctions;  // by layer id (volumes)
    CameraState camera;
    std::vector<Vec3> probes;
    std::vector<SlicePlane> slices;
    Playback playback;
    std::map<std::string, std::string> display;    // legend, labels, lighting, background
    std::map<std::string, double> rendering;       // steps, resolution, line width
    std::vector<std::string> migrations;           // what reading an older document changed

    // The datasets the configuration needs and the registry lacks, or that come from another solver or
    // are another quantity or unit: a restore refuses them.
    std::vector<std::string> missing(const DatasetRegistry& registry) const;
    // The datasets that are the same solver's same quantity but another result (a rerun): a restore
    // shows them and says so.
    std::vector<std::string> differences(const DatasetRegistry& registry) const;
};

nlohmann::json toJson(const VisualizationConfiguration& c);
Result<VisualizationConfiguration> configurationFromJson(const nlohmann::json& value);
// The references of the datasets a stack's layers use, read from the registry.
std::vector<DatasetReference> referencesOf(const LayerStack& layers, const DatasetRegistry& registry);

}  // namespace resonant::visualization
