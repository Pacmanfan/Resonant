// The datasets of a studio's scene in the visualization workspace (REQ-CHAT-20261128-178): a scene
// document ({"items": [{"id", "presentation", "dataset"}]}, as the distributed and field-programmable
// studios' "scene" evaluations write it with values) registered under "<prefix>/<dataset id>", and one
// of them shown as a layer - a colour map for planes and surface cells, glyphs for vectors, tensor glyphs
// for tensors, the magnitude (or an instant) of complex phasors. Series ("plot") are plotted by the
// panels and values a panel reads in a table ("table") are not drawn in the viewport. A scalar known only at
// its points (a node's value) is drawn on a small cube around each point, coloured by it, the studio's colour
// maps under it dimmed; a dataset of lines
// is refused (the studio draws couplings and channels on its map). An item's "colorRange" ({"minimum",
// "maximum", "meaning"}) fixes a colour map's scale, said in the layer's name. A colour
// map hides the same studio's earlier layers it covers (both lying across the same axis, overlapping
// with an area); a dataset shown again hides its earlier layer. An item's "magnify" (a fraction) draws
// its arrows with the longest that fraction of the dataset's size, the factor in the layer's name (a
// displacement far smaller than the device). No physics here.
//
// A studio whose datasets are built in a frame of their own (a region's, a plate's) gives where that
// frame lies in the scene: the matrix from the item's frame to the world. Each placed dataset's points
// are moved there and its metadata says so; without a placement a dataset is drawn in its own frame.
#pragma once

#include "foundation/Result.h"
#include "foundation/Types.h"

#include <QString>
#include <QStringList>

#include <nlohmann/json.hpp>

#include <functional>
#include <optional>
#include <string>

class VisualizationWorkspace;

struct SceneItemPlacement {
    resonant::Mat4 toWorld = resonant::Mat4::Identity();
    std::string where;  // said in the dataset's frame, e.g. "on the scene object 'epewl-patches'"
};
using SceneItemPlacer = std::function<std::optional<SceneItemPlacement>(const nlohmann::json& item)>;

// Returns the ids registered; fails when the chosen dataset cannot be shown as a layer.
resonant::Result<QStringList> showSceneInViewport(VisualizationWorkspace* workspace, const QString& prefix, const nlohmann::json& scene,
                                                  const QString& show, const SceneItemPlacer& place = {});
