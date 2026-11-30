// Isosurfaces as display meshes (REQ-CHAT-20261128-018, RES-VIS-037): a surface's vertices with
// its shading normals (the data's gradient) and its oriented triangles, drawn by the mesh layer
// in one colour - opaque, or translucent so nested surfaces are seen through each other.
#pragma once

#include "Layers.h"

#include "visualization/ColorMap.h"
#include "visualization/Isosurfaces.h"

#include <memory>

namespace resonant::render {

std::shared_ptr<const TriangleMesh> isosurfaceMesh(const visualization::Isosurface& surface);
// One draw item per surface, the colour of each from the map at its level's place on the scale.
std::vector<DrawItem> isosurfaceItems(const visualization::IsosurfaceSet& set, const visualization::ColorScale& resolved,
                                      const visualization::ColorMap& map, float opacity = 1.0f);

}  // namespace resonant::render
