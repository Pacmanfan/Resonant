// The light presets as parameter sets of the optical engine's source kinds
// (REQ-CHAT-20261206-014, RES-LUMA-010, ADR-000337).
//
// LumaForge has no source model of its own: each preset is a choice of an engine source kind
// (optics::OpticalSource) and of its parameters, placed in LumaForge's scene frame (see
// LumaScene.h: the optic's centre at the origin, light travelling along +z):
//   sunlight    the engine's sun source: directions uniform over the solar disc (angular
//               radius 4.65 mrad), a 5778 K blackbody spectrum between 400 and 700 nm, over
//               the optic's aperture, power = irradiance x aperture area
//   laser       the engine's laser source: an expanded Gaussian beam (1/e^2 diameter, M^2) at
//               one wavelength; coherence is not modelled
//   flashlight  the engine's LED source: an emitting disc (the reflector's opening) with a
//               narrow cos^m beam, m from the beam's half-angle at half intensity, a white-LED
//               spectrum, at a distance in front of the optic
//   white-led   the engine's LED source: a small Lambertian disc (m = 1), white-LED spectrum
//   ambient     the engine's extended source: a Lambertian (cos^m) emitter over the optic's
//               aperture, just in front of it. A sky or room of uniform radiance L gives every
//               point of the optic irradiance pi L with this angular distribution, so the two
//               are the same light at the optic.
//   custom      any engine source, given as the engine's own JSON (`parameters.source`)
// The sunlight, laser and ambient presets illuminate the optic's aperture only, as if the
// optic sat in an opaque holder: light that would pass beside it is not traced.
//
// The user's changes are kept in the project's `light.parameters` by parameter id, in SI
// units; anything not given keeps the preset's default.
#pragma once

#include "LumaProject.h"

#include "OpticsEngine.h"

#include "foundation/Types.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

using resonant::Vec3;

struct PresetParameter {
    std::string id;
    std::string label;   // plain
    std::string unit;    // the unit shown ("W/m²", "mm", ...)
    double scale = 1.0;  // SI value = shown value * scale
    double value = 0.0;  // default, SI
    double minimum = 0.0, maximum = 0.0;  // SI
    int decimals = 1;    // shown
    std::string help;
    bool simple = false; // shown in the guided step itself (colour, power, direction, distance, beam size or spread);
                         // the others are under Advanced
};

struct LightPreset {
    std::string id;
    std::string engineKind;  // the engine source kind it becomes
    std::vector<PresetParameter> parameters;
    std::string assumptions; // what the preset assumes, in a sentence
};

const std::vector<LightPreset>& lightPresetDefinitions();
const LightPreset* findLightPreset(const std::string& id);

// The parameter's value in `light` (the user's, else the default), SI.
double presetValue(const LightPreset& preset, const LightSettings& light, const std::string& parameter);

// Every given parameter belongs to the preset, is a number and lies in its range; a custom
// source is a valid engine source.
Status validateLightParameters(const LightSettings& light);

// The optic's clear aperture the source illuminates (m), in the scene frame.
struct ApertureFrame {
    double width = 0.1, height = 0.1;
    double front = 0.005;  // z of the optic's front (light-facing) side
};

// The engine source of the project's light.
Result<resonant::optics::OpticalSource> buildSource(const LightSettings& light, const ApertureFrame& aperture);

// The presets and their parameters, for an interface or the automation API.
nlohmann::json lightPresetsJson();

}  // namespace lumaforge
