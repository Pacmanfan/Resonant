#pragma once

// Structural and material visualization (REQ-CHAT-20261128-021, RES-VIS-047..051, ADR-000264).
//
// - The outer surface of a solid mesh (tetrahedra, hexahedra, 20-node hexahedra): the faces that
//   belong to one cell only, as triangles (a 20-node face through its corner and mid-edge nodes),
//   each remembering its cell and region, so point values, cell values and regions can be drawn on
//   it - a field on a solid becomes a field on its surface without a value being changed.
// - Deformation: the geometry moved by a displacement dataset (frame, phase of a mode or a
//   harmonic, or an instant of a transient) times a scale. A scale other than 1 is an
//   exaggeration and is always stated with the largest true displacement; the reference shape
//   stays available.
// - Region maps: the region (layer, grain, inclusion, ...) of every cell as a categorical
//   dataset, for layer stacks, coatings and microstructures.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/DataGeometry.h"
#include "visualization/FieldDataset.h"

#include <memory>
#include <string>
#include <vector>

namespace resonant::visualization {

struct SolidSurface {
    std::shared_ptr<const Geometry> geometry;   // triangles on the solid's points (the same points, no copy)
    std::vector<std::size_t> cellOfTriangle;    // the solid cell each surface triangle belongs to
    std::size_t faces = 0;                      // outer faces found
    std::vector<std::string> notes;
};

Result<SolidSurface> outerSurface(const Geometry& solid);
// A dataset on the solid as a dataset on its outer surface: point values stay at their points,
// cell values go to the triangles of their cells, regions follow.
Result<FieldDataset> onSurface(const FieldDataset& dataset, const SolidSurface& surface);

struct Deformation {
    double scale = 1.0;        // 1: true scale
    double largest = 0.0;      // m, the largest true displacement
    bool exaggerated = false;  // scale != 1
    std::string statement;     // "displacement drawn x 250 (exaggerated): the largest true displacement is 0.012 mm"
};

// The geometry moved by `scale` x the displacement (a real vector dataset of length unit at the
// geometry's points). A complex (modal or harmonic) displacement is shown at `phase`
// (Re{U e^{j phase}}); a mode's amplitude is arbitrary and is said so.
Result<std::pair<Geometry, Deformation>> deformed(const Geometry& reference, const FieldDataset& displacement, std::size_t frame, double scale,
                                                  double phase = 0.0);
// The scale at which the largest displacement is `fraction` of the geometry's extent.
double automaticDeformationScale(const Geometry& reference, const FieldDataset& displacement, std::size_t frame, double fraction = 0.05);

// The region index of every cell, with the regions' labels as categories.
Result<FieldDataset> regionMap(std::shared_ptr<const Geometry> geometry, const std::string& sourceResult);

}  // namespace resonant::visualization
