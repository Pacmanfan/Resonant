#pragma once

// Visualization personalities, presets and multidimensional encodings (REQ-CHAT-20261128-027,
// RES-VIS-074..077, ADR-000270).
//
// A preset is a rule that builds a layer stack from the datasets at hand - engineering
// (colour maps with contours and numeric labels, arrows, the geometry), cinematic (volumes with a
// luminous transfer function, streamlines with moving tracers, smooth camera moves), analytical
// (dense glyphs, cross-sections, probes, residual and uncertainty layers), material science
// (region maps, interfaces, anisotropy glyphs, property fields) - on the same layers and
// renderers as everything else: a preset never adds a renderer and never changes data. Custom
// presets are saved layer stacks with a name.
//
// An encoding maps a physical quantity to a visual channel of a layer - hue, brightness,
// opacity, size, orientation, length, texture, animation speed, trail persistence or surface
// deformation - with its own scale; a layer may carry several, and each has a legend entry that
// says what the channel shows and in which unit.

#include "foundation/Result.h"
#include "visualization/VisualizationScene.h"

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

enum class Channel { Hue, Brightness, Opacity, Size, Orientation, Length, Texture, AnimationSpeed, TrailPersistence, Deformation };
std::string_view toString(Channel c);
std::optional<Channel> channelFromString(std::string_view text);

struct Encoding {
    Channel channel = Channel::Hue;
    std::string dataset;          // registry id (often the layer's own)
    QuantitySelection quantity;
    ColorScale scale;             // range and scaling of the channel (colour map for hue)
};

nlohmann::json toJson(const Encoding& encoding);
Result<Encoding> encodingFromJson(const nlohmann::json& value);
nlohmann::json toJson(const QuantitySelection& quantity);
QuantitySelection quantitySelectionFromJson(const nlohmann::json& value);

// Channels a technique can show, and the rank a channel needs.
bool supports(Technique technique, Channel channel);
Status checkEncoding(const Layer& layer, const Encoding& encoding, const DatasetRegistry& registry, const LayerStack& stack);

struct EncodingLegend {
    Channel channel;
    std::string quantity, unit, statement;  // "hue: phase of E (rad), cyclic"
};
Result<std::vector<EncodingLegend>> legendsOf(const Layer& layer, const std::vector<Encoding>& encodings, const DatasetRegistry& registry,
                                              const LayerStack& stack);

struct PresetInfo {
    std::string id, name, description;
};
const std::vector<PresetInfo>& builtInPresets();

struct PresetResult {
    LayerStack stack;
    std::map<std::string, std::vector<Encoding>> encodings;  // by layer id
    std::map<std::string, std::string> display;              // camera smoothing, legend, labels, lighting: what the viewer sets
    std::vector<std::string> notes;                          // what was not available for the preset (never invented)
};

// The preset's layers for the datasets (registry ids) given.
Result<PresetResult> applyPreset(std::string_view preset, const DatasetRegistry& registry, const std::vector<std::string>& datasets);

// Custom presets: a named stack with its encodings and display settings ("resonant.vis-preset").
nlohmann::json savePreset(const std::string& name, const PresetResult& preset);
Result<PresetResult> loadPreset(const nlohmann::json& value);

}  // namespace resonant::visualization
