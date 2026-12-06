// Inverse caustic design: a surface that puts a source's light into a target distribution
// (REQ-CHAT-20261206-003, RES-COPT-016..019).
//
// The prompt's twelve-step workflow, refractive (a plate's freeform exit face) or reflective (a
// freeform mirror):
//   1-4  the target distribution, the source, the material and the initial (flat) element;
//   5-7  the initial forward trace (the flat element's irradiance, the baseline);
//   8    the transport map from the source's irradiance on the aperture to the target's;
//   9    the surface whose normals realize it (SurfaceDesign);
//   10   a forward trace of that surface; its irradiance is compared with the target, and the
//        distribution handed to the transport is corrected by (target / result)^gamma, so that
//        what the design model leaves out (Fresnel losses, the sun's angular extent, the slope
//        mismatch of the integration) is partly compensated; repeated `corrections` times;
//   11   the best iteration by the configured weighting is the design; its trace is the final one;
//   12   the report: target, initial and final geometry and results, metrics, convergence,
//        sampling, energy, constraints and known limitations.
// Energy is conserved by construction: the transport only redistributes the power that arrives,
// and every number on the target comes from the tracer's ledger.
#pragma once
#include "foundation/Result.h"
#include "optics/ImageMetrics.h"
#include "optics/OpticalScene.h"
#include "optics/SurfaceDesign.h"
#include "optics/TargetDistribution.h"
#include "optics/Tracer.h"
#include "optics/TransportMap.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <string>
#include <vector>

namespace resonant::optics {

struct DesignSettings {
    Fidelity fidelity = Fidelity::Standard;
    int targetCells = 0;        // cells along the target's longer side (0: the fidelity's)
    int transportCells = 0;     // cells per side of the transport grid (0: the fidelity's)
    int nodes = 0;              // nodes along the surface's longer side (0: the fidelity's)
    std::uint64_t rays = 0;     // forward rays (0: the fidelity's)
    std::uint64_t seed = 1;
    int corrections = 2;        // forward-validated corrections after the first design
    double correctionGamma = 0.6;
    int surfaceIterations = 10;
    double smoothing = 0.0;     // the surface's smoothing weight (SurfaceSettings)
    double maxSlope = 0.0;      // a limit on the surface's slope (0: none)
    double maxSag = 0.0;        // m: reported against (0: none)
    // The weighting that chooses the best iteration (the prompt's configurable objectives).
    double weightNcc = 1.0, weightSsim = 0.0, weightRmse = 0.0, weightEfficiency = 0.0;
    TransportSettings transport;
    nlohmann::json toJson() const;
    static Result<DesignSettings> fromJson(const nlohmann::json& j);
};

// A design problem (JSON form "resonant.caustic-design", version 1):
//   {"id", "name", "kind": "refractive" | "reflective", "ambient": "air", "media": [...],
//    "source": an optical source (a directional or sun source is given the element's aperture, and
//              a point source is aimed at the element with a cone just covering it, unless
//              "fillElement": false),
//    "element": refractive {"type": "plate", "medium", "center", "normal", "up", "width",
//                           "height", "thickness"} (the light enters the back face; the front
//                           face is designed),
//               reflective {"type": "mirror", "coating", "center", "normal", "up", "width", "height"},
//    "target": an optical target (a plane screen),
//    "distribution": a target distribution (TargetDistribution), or
//    "targets": {name: distribution, ...} with "selected": name,
//    "settings": DesignSettings}
struct DesignSpec {
    std::string id = "design", name;
    bool reflective = false;
    std::string ambient = "air";
    nlohmann::json media = nlohmann::json::array();
    OpticalSource source;
    bool fillElement = true;
    nlohmann::json element;
    OpticalTarget target;
    nlohmann::json distribution;
    nlohmann::json targets;       // optional named alternatives ("targets"), one "selected" as the distribution
    std::string selected;
    DesignSettings settings;
    std::string baseDirectory;  // resolves the distribution's files

    nlohmann::json toJson() const;
    static Result<DesignSpec> fromJson(const nlohmann::json& j, const std::string& baseDirectory = {});
    // The scene of this design with the element's freeform heights (none: flat).
    OpticalScene scene(const HeightField* field = nullptr) const;
};

struct DesignResult {
    DesignSpec spec;               // as run (the source fitted to the element)
    TargetDistribution target;     // on the target's grid
    OpticalScene initialScene, finalScene;
    TraceResult initialTrace, finalTrace;
    ImageComparison initialMetrics, finalMetrics;
    double initialEfficiency = 0, finalEfficiency = 0;  // power on the target / emitted
    SurfaceResult surface;         // the chosen design's
    TransportMap transport;        // the chosen design's
    AxisAlignment alignment;
    int best = 0;
    nlohmann::json iterations = nlohmann::json::array();
    nlohmann::json report;         // the design report (step 12)

    Raster targetRaster() const { return target.raster(); }
    Raster initialRaster() const;  // power per target cell (W)
    Raster finalRaster() const;
};

// The parts of a design that stay the same from round to round (steps 1-4): the target on its
// grid, the source fitted to the element, the light's geometry at the surface, the axis alignment,
// the source's density on the transport grid and the surface's node grid. A multi-condition design
// (MultiConditionDesign) prepares one per condition.
struct DesignProblem {
    DesignSpec spec;              // the source fitted to the element
    TargetDistribution target;
    OpticalSurface base = OpticalSurface::plane(Vec3::Zero(), Vec3::UnitZ(), Vec3::UnitY(), 0.1, 0.1);  // the designed face's base plane
    SurfaceGeometry geometry;
    AxisAlignment alignment;
    SurfaceSettings surface;
    std::vector<double> source;   // the source's relative density on the transport grid
    int transportCells = 64;
    double wavelength = 550e-9;   // the design wavelength: the source's mean
    TraceSettings trace;          // the forward traces'
};
Result<DesignProblem> prepareDesign(const DesignSpec& spec);

// One round: the transport map from the source to `distribution` (on the target's grid) and the
// surface that realises it, starting from `previous` (the same node grid) when given.
struct DesignRound {
    TransportMap map;
    SurfaceResult surface;
};
Result<DesignRound> designRound(const DesignProblem& problem, const Raster& distribution, const HeightField* previous = nullptr,
                                const std::function<bool()>& cancelled = {});

// The correction between rounds: `effective` multiplied by ((T + e) / (R' + e))^gamma, R' the result
// scaled to the target's total, e 2% of the mean target cell, the ratio limited to [0.25, 4] and
// blurred 0.7 cells. False (nothing changed) when the result is dark.
bool correctDistribution(Raster& effective, const Raster& target, const Raster& result, double gamma);

// The weighted score that chooses the best round (DesignSettings' weights).
double designScore(const DesignSettings& settings, const ImageComparison& metrics, double efficiency);

// Runs the design. `control.progress` receives the fraction of the whole design (each forward trace
// its share; 1 at the end); `control.cancelled` is polled during every trace and transport, and a
// cancelled design fails with "cancelled".
Result<DesignResult> runDesign(const DesignSpec& spec, const TraceControl& control = {});

// The power per cell of a trace's map of the target (equal-area cells of a plane target).
Raster irradianceRaster(const TraceResult& trace, const std::string& target);

// target.png, initial.png, final.png, difference.png, surface.png and report.json in `folder`.
Status writeDesignOutputs(const DesignResult& result, const std::string& folder);

}  // namespace resonant::optics
