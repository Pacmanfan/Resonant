// Studies of a designed optic (REQ-CHAT-20261206-019, RES-LUMA-013, RES-LUMA-020, RES-LUMA-022):
// the experiment workspace's parameter sweeps, the robustness analysis and the colour analysis.
//
// Every point of a study is a forward simulation of the project's optic (the designed one) by the
// shared optical engine, compared with the newest design's target on the design's grid. A study
// never changes the project: it traces copies of it with one thing changed.
//
//   Sweep       one parameter over a range: the projection distance, the light's angle (sunlight),
//               the laser's wavelength, or the optic's material (a list). Each point reports the
//               similarity, the structure, the light in the image and how far the picture moved,
//               and keeps its picture for a side-by-side view.
//   Robustness  the optic's tolerance to how it is made and set up: the light turned 0.5° each
//               way (or a lamp moved 2 mm), the surface 5 % nearer and further, the optic tilted
//               0.5° and moved 1 mm sideways, the relief 3 % shallower and deeper, a 2 µm ripple
//               of 5 mm period on the shaped face (tool marks), and the refractive index 0.01
//               higher (a constant index: the material's dispersion left out for that case).
//               Each case's drop in similarity is against the unchanged optic traced at the same
//               quality, so the drops measure the change, not the sampling.
//   Colour      the engine's chromatic analysis (optics/ChromaticAnalysis) of the design: the
//               picture at 630, 532 and 450 nm, the lateral colour (the channels' sizes), the
//               centroids' spread, the material's Abbe number, and the picture under the white
//               spectrum in colour.
#pragma once

#include "LumaProject.h"
#include "OpticsEngine.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <string>
#include <vector>

namespace lumaforge {

struct StudyControl {
    std::function<bool()> cancelled;
    std::function<void(double fraction, const std::string& stage)> progress;
};

// --- Sweeps -------------------------------------------------------------------------------------

struct SweepParameter {
    std::string id, label, unit;
    double scale = 1.0;        // shown = SI / scale
    double from = 0, to = 0;   // the suggested range (SI)
    double current = 0;        // the project's value (SI)
    bool categorical = false;  // material: the values are material ids
    std::string description;
};
// The parameters the project's light and optic allow: distance always; light-angle for sunlight;
// wavelength for a laser; material for a refractive optic.
std::vector<SweepParameter> sweepParameters(const LumaProject& project);

struct SweepPoint {
    double value = 0;            // SI (0 for a material)
    std::string label;           // as shown ("0.45 m", "N-BK7")
    double ncc = 0, ssim = 0;
    double efficiency = 0;       // power in the intended image / power reaching the optic
    double shift = 0;            // m: how far the picture's centre moved from the target's
    resonant::optics::Raster picture;  // W/m² on the design's grid
};

struct SweepResult {
    SweepParameter parameter;
    std::string quality;
    std::vector<SweepPoint> points;
    resonant::optics::Raster target;
    double width = 0, height = 0;  // m: the intended image
    std::vector<std::string> notes;
    nlohmann::json toJson() const;  // without the pictures
};

// `values`: SI numbers, or for the material the ids in `materials`. At most 24 points.
Result<SweepResult> runSweep(const LumaProject& project, const std::string& parameter, const std::vector<double>& values,
                             const std::vector<std::string>& materials = {}, const std::string& quality = "preview",
                             const StudyControl& control = {});
// `steps` values evenly from `from` to `to` (both included).
std::vector<double> sweepValues(double from, double to, int steps);

// --- Robustness ---------------------------------------------------------------------------------

struct RobustnessCase {
    std::string id, label, group;  // group: light | placement | manufacture | material
    double ncc = 0, efficiency = 0, shift = 0;
    double drop = 0;               // the nominal similarity minus this case's
    std::string rating;            // good (drop <= 0.05) | fair (<= 0.15) | poor
};

struct RobustnessResult {
    std::string quality;
    double nominalNcc = 0, nominalEfficiency = 0;
    std::vector<RobustnessCase> cases;
    double worstDrop = 0;
    std::string worst;    // the worst case's label
    std::string verdict;  // good | fair | poor (the worst case's rating)
    std::string summary;
    nlohmann::json toJson() const;
};

Result<RobustnessResult> robustnessAnalysis(const LumaProject& project, const std::string& quality = "preview",
                                            const StudyControl& control = {});

// --- Colour -------------------------------------------------------------------------------------

struct ColourStudy {
    resonant::optics::ChromaticResult chromatic;
    resonant::optics::Raster target;
    double width = 0, height = 0;  // m
    std::string material;
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};

// The newest design must be current (its surface is the project's optic). A mirror's colour is the
// light's own (no dispersion); the analysis says so.
Result<ColourStudy> colourAnalysis(const LumaProject& project, const std::string& quality = "preview", const StudyControl& control = {});

}  // namespace lumaforge
