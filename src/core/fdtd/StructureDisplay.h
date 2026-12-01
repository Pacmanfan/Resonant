#pragma once

// Engineered wave structures for the existing displays (RES-META-030). Nothing
// here draws: these functions turn the structure and its computed fields into
// the data the application already shows - a steady acoustic field result
// for the field planes and the field analysis, curves for the plots, an
// outline of the structure for an overlay - and into difference maps for
// comparisons. A second visualization system is not built; where a display
// asked for does not exist yet (isosurfaces, volume rendering, intensity
// glyphs, particle tracers, linked comparison views), the data is offered and
// the missing display is stated.
#include "acoustics/FieldGrid.h"
#include "acoustics/FocusMetrics.h"
#include "fdtd/FocusExperiment.h"
#include "metastructure/CellAssembly.h"

namespace resonant::fdtd {

// The steady field of a focusing experiment as an acoustic field result: the complex pressure at the cell
// centres of the computed region, with the frequency, the background medium and the experiment's
// assumptions. `reference`: the run without the structure. The existing field display (magnitude, phase,
// instantaneous pressure, decibels) and field comparison take it like any other field.
Result<std::shared_ptr<const acoustics::FieldResult>> fieldResultOf(const FocusResult& result, const acoustics::StructureMaterial& background,
                                                                   bool reference = false);

// A map of the pointwise difference of two maps on the same grid (a - b), and of their ratio where b is
// positive, with summary numbers for a quantitative comparison.
struct MapComparison {
    acoustics::ScalarMap difference;  // a - b; may be negative: `values` are signed here
    acoustics::ScalarMap ratio;       // a / b, 0 where b is zero
    double largestIncrease = 0.0, largestDecrease = 0.0;  // extremes of a - b
    Vec3 largestIncreaseAt = Vec3::Zero();
    double meanA = 0.0, meanB = 0.0;
    double totalA = 0.0, totalB = 0.0;  // integrals over the map (times the cell area)
    nlohmann::json toJson() const;
};
Result<MapComparison> compareMaps(const acoustics::ScalarMap& a, const acoustics::ScalarMap& b);


// The structure as shapes in world coordinates, for an overlay and for inspection: each cell's outline
// (its corner and translations), and each region with its shape, role, material, treatment and the index
// of its cell; cells changed by a defect or a grading are marked. Lumped resonators are listed with
// their positions and kinds.
nlohmann::json structureOutline(const metastructure::ResolvedAssembly& structure, const metastructure::Assembly& description);

}  // namespace resonant::fdtd
