// LumaForge's Optical Playground (REQ-CHAT-20261206-023, RES-LUMA-035): an interactive bench
// where a structure, the light and a screen are changed and the result recomputed by the shared
// engine. Nothing is a stored picture:
//   wave       the structure's transmission (optics/DiffractiveStructure) on the lit area, the
//              field carried to the screen by the engine's wave propagation, the far field and
//              the orders or the focus computed by the diffractive designer (DiffractiveDesign.h);
//   geometric  rays from the lit area, bent by the structure's local grating equation into the
//              orders −1, 0 and +1 and drawn where they meet the screen: directions only, with no
//              interference and no efficiency (what a ray model can and cannot say);
//   hybrid     the engine's hybrid coordinator (optics/HybridOptics, REQ-CHAT-20261206-026): a
//              linear or blazed grating's orders become the engine's sources, traced to the screen
//              by its tracer (coupling 1: power and direction, any light); the other structures
//              take the laser's field through the structure and return it as rays from the field's
//              local spatial frequencies (coupling 2: a laser only).
// The light is coherent (a laser) or partially coherent (an LED, a lamp or the sun of a given
// angular size): the latter is the engine's incoherent sum (optics/BroadbandWave) of plane waves
// over its spectrum and its disc, each propagated coherently, their irradiances resampled onto
// one screen and summed, and shown in colour.
// A preview (a coarser grid) comes first; the full calculation follows it.
#pragma once

#include "DemoStudio.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace lumaforge {

struct PlaygroundSettings {
    std::string element = "grating";  // grating | blazed | crossed | radial | zone-plate
    std::string optics = "wave";      // wave | geometric | hybrid
    double period = 4e-6;             // the gratings' period [m]
    double orientation = 0.0;         // the grating vector's direction [rad]
    double focalLength = 0.05;        // the zone plate's [m]
    double wavelength = 633e-9;       // the light's vacuum wavelength [m]
    double designWavelength = 633e-9; // the wavelength the structure's phase is designed for [m]
    double incidence = 0.0;           // the illumination's angle in the x-z plane [rad]
    double observation = 0.0;         // the direction the far-field view is centred on [rad]
    double phaseDepth = 3.141592653589793;  // the profile's phase depth at the design wavelength [rad]
    std::string material = "pmma";    // the relief's material (its dispersion scales the phase)
    double distance = 0.05;           // the screen's distance [m]
    double aperture = 0.5e-3;         // the lit area's diameter [m]
    std::string coherence = "coherent";  // coherent (a laser at `wavelength`) | partial (the broadband `light`)
    std::string light = "white-led";     // partial: white-led | sunlight | halogen-lamp
    double sourceSize = 0.00872664626;   // partial: the source's angular radius [rad] (0.5°)
    nlohmann::json toJson() const;
};
resonant::Result<PlaygroundSettings> playgroundSettingsFromJson(const nlohmann::json& j, const PlaygroundSettings& base = {});

struct PlaygroundPreset {
    std::string id, label, explanation;
    PlaygroundSettings settings;
};
// Beginner presets: each a working bench with a sentence on what to try.
const std::vector<PlaygroundPreset>& playgroundPresets();

struct PlaygroundResult {
    std::string optics;
    bool preview = false;
    std::vector<DemoView> views;
    nlohmann::json values = nlohmann::json::object();  // the numbers the views show
    std::vector<std::string> statements;               // the models and their limits
    std::string summary;
    double seconds = 0.0;
    nlohmann::json toJson(bool withValues = false) const;
};
resonant::Result<PlaygroundResult> computePlayground(const PlaygroundSettings& settings, bool preview = false,
                                                     resonant::compute::ThreadPool* pool = nullptr);

}  // namespace lumaforge
