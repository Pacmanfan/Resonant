// The datasets of a studio's scene in the visualization workspace (REQ-CHAT-20261128-178): a scene
// document ({"items": [{"id", "presentation", "dataset"}]}, as the distributed and field-programmable
// studios' "scene" evaluations write it with values) registered under "<prefix>/<dataset id>", and one
// of them shown as a layer - a colour map for planes, points, lines and cells, glyphs for vectors,
// tensor glyphs for tensors, the magnitude (or an instant) of complex phasors. Series are plotted by the
// panels, not drawn in the viewport. No physics here.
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
