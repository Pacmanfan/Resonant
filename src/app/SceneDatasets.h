// The datasets of a studio's scene in the visualization workspace (REQ-CHAT-20261128-178): a scene
// document ({"items": [{"id", "presentation", "dataset"}]}, as the distributed and field-programmable
// studios' "scene" evaluations write it with values) registered under "<prefix>/<dataset id>", and one
// of them shown as a layer - a colour map for planes, points, lines and cells, glyphs for vectors,
// tensor glyphs for tensors, the magnitude (or an instant) of complex phasors. Series are plotted by the
// panels, not drawn in the viewport. No physics here.
#pragma once

#include "foundation/Result.h"

#include <QString>
#include <QStringList>

#include <nlohmann/json.hpp>

class VisualizationWorkspace;

// Returns the ids registered; fails when the chosen dataset cannot be shown as a layer.
resonant::Result<QStringList> showSceneInViewport(VisualizationWorkspace* workspace, const QString& prefix, const nlohmann::json& scene,
                                                  const QString& show);
