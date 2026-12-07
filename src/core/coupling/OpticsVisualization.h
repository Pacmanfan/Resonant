// The Optical Engineering workspace's views of an optics run (REQ-CHAT-20261206-007, RES-COPT-033):
// what the engine computed, as datasets of the visualization engine with the layers that show them,
// and a picture for presentation. No physics here: the geometry is the run's own scene, the values
// its own trace and design; this only arranges them for drawing.
//
// Six views:
//   engineering   the elements' surfaces, the sources' apertures and directions, the targets with
//                 their irradiance, the volumes and probes: the layout, to scale
//   rays          the recorded ray paths, coloured by wavelength (several) or by power (one)
//   surface       the designed face, its heights exaggerated by a stated factor, coloured by height
//   irradiance    each target's irradiance on its own plane, and a two-dimensional heat map of one
//   volume        the volumes' energy density, for volume rendering, with its peak
//   presentation  the light on the screen as a person would see it in a dark room: the colour of
//                 the source's spectrum (or the spectral picture of a chromatic study), exposed and
//                 tone-mapped, with a little bloom; a display, not a measurement
// A design run is shown at its final trace unless "case": "initial" asks for the trace before the
// design; a multi-condition design under one of its conditions ("condition": id or index, the first
// by default); a chromatic study at its base case or a variant ("variant": id).
#pragma once

// The engine's OpticalSource has a member function named `emit`, one of Qt's keyword macros: the
// application includes this header after Qt, so the macro is set aside while the engine's headers
// are read (as src/lumaforge/model/OpticsEngine.h does).
#if defined(emit)
#pragma push_macro("emit")
#undef emit
#define RESONANT_OPTICS_EMIT_MACRO_PUSHED
#endif

#include "coupling/OpticsOperations.h"
#include "foundation/Result.h"
#include "geometry/TriangleMesh.h"
#include "visualization/FieldDataset.h"
#include "visualization/VisualizationScene.h"

#if defined(RESONANT_OPTICS_EMIT_MACRO_PUSHED)
#pragma pop_macro("emit")
#undef RESONANT_OPTICS_EMIT_MACRO_PUSHED
#endif

#include <nlohmann/json.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace resonant {
class MaterialLibrary;
}

namespace resonant::coupling {

// engineering, rays, surface, irradiance, volume, presentation.
const std::vector<std::string>& opticsViews();

// An 8-bit sRGB picture, row 0 at the top.
struct OpticsPicture {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgb;
    bool empty() const { return rgb.empty(); }
};

struct OpticsView {
    std::string view;
    // {"view", "title", "case", "notes": [...], "quantities": [{"name", "value", "unit"}], "datasets": [ids],
    //  "heatmap": id (irradiance), "camera"}
    nlohmann::json summary;
    std::vector<std::pair<std::string, std::shared_ptr<const visualization::FieldDataset>>> fields;
    std::vector<visualization::Layer> layers;  // drawing order
    // The irradiance view's map in the target's own frame (x and y in mm), for a heat map with axes.
    std::shared_ptr<const visualization::FieldDataset> heatmap;
    // irradiance of a design: the distribution it was designed for on the same target, in the same frame and cells
    // as `heatmap` (relative, peak 1), to be shown beside it (REQ-CHAT-20261206-009); null for a forward simulation.
    std::shared_ptr<const visualization::FieldDataset> intendedHeatmap;
    Aabb bounds;
    std::string camera;  // "top", "front", "right", "oblique" or "facing the target"
    // For "facing the target": the unit vector from the target towards the eye (the side the light arrives from,
    // where the target's picture reads as designed) and the target's up, to be the picture's up. For "oblique"
    // (every view of a scene with a target but the surface view): the eye's direction from the scene, obliquely on
    // the side the light reaches the first target, so that its picture reads as designed (REQ-CHAT-20261206-009).
    Vec3 eyeDirection = Vec3::Zero(), screenUp = Vec3::Zero();
    OpticsPicture picture;  // presentation
};

// options: {"case", "condition", "variant", "target" (id of the map shown), "rays" (most segments
// drawn, 4000), "exaggeration" (the surface's, automatic: its sag a tenth of its width), "exposure"
// (presentation, 1.6), "bloom" (presentation, 0.25)}. `prefix` begins every dataset id.
Result<OpticsView> opticsView(const OpticsRunObjects& run, const std::string& view, const nlohmann::json& options,
                              const MaterialLibrary* materials, const std::string& prefix = "optics");

// The view for the automation interface: the summary, the picture as base64 RGB and, with
// `datasets`, each dataset in the visualization engine's JSON form with the layer that shows it
// ({"items": [{"id", "presentation", "dataset"}]}).
nlohmann::json opticsViewJson(const OpticsView& view, bool datasets);

// A design document's editable parameters, as the workspace's design editor shows them:
// {"kind", "material", "materialKey" ("medium" or "coating"), "elementWidth", "elementHeight",
//  "elementThickness" (m), "sourceKind", "sourcePower" (W), "wavelength" (m, monochromatic only),
//  "sourceTilt" (degrees from the element's normal), "targetDistance" (m, from the element's centre),
//  "targetTilt" (degrees from facing the element), "targetWidth", "targetHeight" (m), "fidelity",
//  "rays", "nodes", "targetCells", "surfaceIterations", "corrections"}; a member the document does
// not have is absent.
nlohmann::json opticsDesignParameters(const nlohmann::json& document);
// The document with the parameters given changed (the others kept): the target moved along the line
// from the element's centre to keep its direction at a new distance, turned about its own horizontal
// axis for a tilt; the source's direction turned about the element's horizontal axis. Refused when a
// value is not a number where one is needed. The engine validates the result where it is kept.
Result<nlohmann::json> withOpticsDesignParameters(const nlohmann::json& document, const nlohmann::json& parameters);

}  // namespace resonant::coupling
