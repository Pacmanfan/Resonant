#include "SourcePresets.h"

#include <map>
#include <set>
#include <cmath>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;
using resonant::Vec3;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;

}  // namespace

const std::vector<LightPreset>& lightPresetDefinitions()
{
    static const std::vector<LightPreset> list = [] {
    std::vector<LightPreset> presets = {
        {"sunlight",
         "sun",
         {{"irradiance", "Sunlight strength", "W/m²", 1.0, 1000.0, 10.0, 1400.0, 0,
           "Direct sunlight on a clear day is about 1000 W/m²; haze and a low sun give less."},
          {"tilt", "Sun's angle from straight on", "°", kDeg, 0.0, -60.0 * kDeg, 60.0 * kDeg, 1,
           "0° when the sunlight meets the optic head-on. A positive angle: the light arrives tilted downwards by this angle; a "
           "negative one: upwards."},
          {"angularRadius", "Sun's angular radius", "mrad", 1e-3, 4.65e-3, 0.0, 20e-3, 2,
           "The sun is a disc 4.65 mrad in radius seen from the Earth; 0 gives perfectly parallel light (a reference, not real sunlight)."}},
         "Sunlight over the optic's aperture (as if the optic sat in an opaque holder), directions uniform over the solar disc "
         "(no limb darkening), a 5778 K blackbody spectrum between 400 and 700 nm."},
        {"laser",
         "laser",
         {{"power", "Laser power", "mW", 1e-3, 5e-3, 1e-6, 5.0, 2, "A laser pointer is 1 to 5 mW."},
          {"wavelength", "Colour (wavelength)", "nm", 1e-9, 532e-9, 400e-9, 700e-9, 0, "Green pointers are 532 nm, red ones 635 to 650 nm."},
          {"beamDiameter", "Beam diameter after the beam expander", "mm", 1e-3, 0.06, 1e-4, 0.5, 1,
           "The 1/e² diameter of the expanded beam that meets the optic; a bare pointer's beam is about 1 mm."},
          {"m2", "Beam quality M²", "", 1.0, 1.2, 1.0, 20.0, 2, "1 for an ideal Gaussian beam; diode lasers are 1.1 to 2."}},
         "An expanded Gaussian laser beam traced as rays at one wavelength; its coherence (interference, speckle) and diffraction are "
         "not modelled."},
        {"flashlight",
         "led",
         {{"power", "Light output", "W", 1.0, 0.5, 1e-3, 20.0, 2, "Optical power: a 150 lm torch emits about 0.5 W of light."},
          {"distance", "Distance in front of the optic", "mm", 1e-3, 0.30, 0.01, 5.0, 0, "From the torch's front to the optic."},
          {"emitterDiameter", "Torch head diameter", "mm", 1e-3, 0.025, 1e-3, 0.2, 1, "The opening the light leaves from."},
          {"beamAngle", "Beam half-angle", "°", kDeg, 10.0 * kDeg, 1.0 * kDeg, 60.0 * kDeg, 1,
           "Where the intensity has fallen to half of its value on the axis."}},
         "A torch as an emitting disc with a cos^m beam (m from the half-angle at half intensity) and a phosphor-white LED spectrum."},
        {"white-led",
         "led",
         {{"power", "Light output", "W", 1.0, 0.3, 1e-3, 20.0, 2, "Optical power: a 100 lm LED emits about 0.3 W of light."},
          {"distance", "Distance in front of the optic", "mm", 1e-3, 0.10, 0.005, 5.0, 0, "From the LED to the optic."},
          {"emitterDiameter", "Emitter diameter", "mm", 1e-3, 0.003, 1e-4, 0.05, 1, "The glowing area of the LED."}},
         "A bare LED as a Lambertian emitting disc (cos^1) with a phosphor-white spectrum (a 450 nm blue die and a broad band "
         "around 560 nm)."},
        {"ambient",
         "extended",
         {{"irradiance", "Light strength at the optic", "W/m²", 1.0, 100.0, 0.1, 1000.0, 1,
           "An overcast sky gives 100 to 300 W/m², a lit room a few W/m²."},
          {"exponent", "Directionality", "", 1.0, 1.0, 0.0, 50.0, 1,
           "1: light from every direction in front of the optic (a uniform sky); larger: more of it from straight ahead."}},
         "Diffuse light of uniform radiance arriving at the optic from all directions in front of it (a cos^m angular distribution "
         "over the optic's aperture), a 5778 K blackbody spectrum."},
        {"custom", "any", {}, "Any engine source, given in the engine's own terms (the advanced source description)."},
    };
    // The simple properties a first-time user changes in the step itself (REQ-CHAT-20261206-015):
    // strength, colour, direction, distance, beam size or spread.
    static const std::map<std::string, std::set<std::string>> simple = {
        {"sunlight", {"irradiance", "tilt"}},
        {"laser", {"power", "wavelength", "beamDiameter"}},
        {"flashlight", {"power", "distance", "beamAngle"}},
        {"white-led", {"power", "distance"}},
        {"ambient", {"irradiance"}},
    };
    for (LightPreset& p : presets)
        if (auto it = simple.find(p.id); it != simple.end())
            for (PresetParameter& q : p.parameters)
                q.simple = it->second.count(q.id) > 0;
    return presets;
    }();
    return list;
}

const LightPreset* findLightPreset(const std::string& id)
{
    for (const LightPreset& p : lightPresetDefinitions())
        if (p.id == id)
            return &p;
    return nullptr;
}

double presetValue(const LightPreset& preset, const LightSettings& light, const std::string& parameter)
{
    for (const PresetParameter& p : preset.parameters)
        if (p.id == parameter) {
            const auto it = light.parameters.find(parameter);
            if (it != light.parameters.end() && it->is_number())
                return it->get<double>();
            return p.value;
        }
    return 0.0;
}

Status validateLightParameters(const LightSettings& light)
{
    const LightPreset* preset = findLightPreset(light.preset);
    if (!preset)
        return Status::failure("light: unknown preset '" + light.preset + "'");
    if (!light.parameters.is_object())
        return Status::failure("light.parameters must be an object");
    for (auto it = light.parameters.begin(); it != light.parameters.end(); ++it) {
        if (preset->id == "custom") {
            if (it.key() != "source")
                return Status::failure("light.parameters: a custom source takes only 'source' (the engine's source description)");
            auto s = optics::OpticalSource::fromJson(it.value());
            if (!s)
                return Status::failure("light.parameters.source: " + s.message());
            if (Status v = s.value().validate(); !v)
                return Status::failure("light.parameters.source: " + v.message());
            continue;
        }
        const PresetParameter* found = nullptr;
        for (const PresetParameter& p : preset->parameters)
            if (p.id == it.key())
                found = &p;
        if (!found)
            return Status::failure("light.parameters: '" + it.key() + "' is not a parameter of the " + preset->id + " preset");
        if (!it.value().is_number())
            return Status::failure("light.parameters." + it.key() + " must be a number");
        const double v = it.value().get<double>();
        if (!std::isfinite(v) || v < found->minimum || v > found->maximum)
            return Status::failure("light.parameters." + it.key() + " must lie between " + std::to_string(found->minimum / found->scale) +
                                   " and " + std::to_string(found->maximum / found->scale) + " " + found->unit);
    }
    return Status::success();
}

Result<optics::OpticalSource> buildSource(const LightSettings& light, const ApertureFrame& aperture)
{
    using R = Result<optics::OpticalSource>;
    if (Status s = validateLightParameters(light); !s)
        return R::failure(s.message());
    const LightPreset& preset = *findLightPreset(light.preset);
    auto value = [&](const std::string& id) { return presetValue(preset, light, id); };
    const double area = aperture.width * aperture.height;

    optics::OpticalSource s;
    s.id = "light";
    s.name = preset.id;
    s.direction = Vec3(0, 0, 1);
    s.up = Vec3(0, 1, 0);
    if (preset.id == "sunlight") {
        const double tilt = value("tilt");
        s.kind = optics::SourceKind::Sun;
        s.direction = Vec3(0, -std::sin(tilt), std::cos(tilt));
        s.up = Vec3(0, std::cos(tilt), std::sin(tilt));
        s.apertureShape = "rectangle";
        s.apertureWidth = aperture.width;
        s.apertureHeight = aperture.height * std::cos(tilt);
        s.position = Vec3(0, 0, aperture.front) - 0.01 * s.direction;
        s.angularRadius = value("angularRadius");
        s.power = value("irradiance") * s.apertureWidth * s.apertureHeight;
        s.spectrum = optics::Spectrum::blackbody(5778.0, 400e-9, 700e-9);
    } else if (preset.id == "laser") {
        s.kind = optics::SourceKind::Laser;
        s.power = value("power");
        s.spectrum = optics::Spectrum::monochromatic(value("wavelength"));
        s.waist = 0.5 * value("beamDiameter");
        s.m2 = value("m2");
        s.position = Vec3(0, 0, aperture.front - 0.05);
    } else if (preset.id == "flashlight" || preset.id == "white-led") {
        s.kind = optics::SourceKind::Led;
        s.power = value("power");
        s.spectrum = optics::Spectrum::whiteLed();
        s.apertureShape = "disc";
        s.apertureWidth = s.apertureHeight = value("emitterDiameter");
        s.position = Vec3(0, 0, aperture.front - value("distance"));
        s.exponent = 1.0;
        if (preset.id == "flashlight")
            s.exponent = std::log(0.5) / std::log(std::cos(value("beamAngle")));
    } else if (preset.id == "ambient") {
        s.kind = optics::SourceKind::Extended;
        s.apertureShape = "rectangle";
        s.apertureWidth = aperture.width;
        s.apertureHeight = aperture.height;
        s.position = Vec3(0, 0, aperture.front - 1e-4);
        s.exponent = value("exponent");
        s.power = value("irradiance") * area;
        s.spectrum = optics::Spectrum::blackbody(5778.0, 400e-9, 700e-9);
    } else {  // custom
        const auto it = light.parameters.find("source");
        if (it == light.parameters.end()) {
            s.kind = optics::SourceKind::Directional;
            s.apertureWidth = aperture.width;
            s.apertureHeight = aperture.height;
            s.position = Vec3(0, 0, aperture.front - 0.01);
            s.power = 1.0;
        } else {
            auto parsed = optics::OpticalSource::fromJson(*it);
            if (!parsed)
                return R::failure("light.parameters.source: " + parsed.message());
            s = parsed.take();
        }
    }
    if (Status v = s.validate(); !v)
        return R::failure("light: " + v.message());
    return s;
}

json lightPresetsJson()
{
    json list = json::array();
    for (const LightPreset& p : lightPresetDefinitions()) {
        json params = json::array();
        for (const PresetParameter& q : p.parameters)
            params.push_back({{"id", q.id},
                              {"label", q.label},
                              {"unit", q.unit},
                              {"scale", q.scale},
                              {"default", q.value},
                              {"minimum", q.minimum},
                              {"maximum", q.maximum},
                              {"help", q.help},
                              {"simple", q.simple}});
        list.push_back({{"id", p.id}, {"engineKind", p.engineKind}, {"assumptions", p.assumptions}, {"parameters", params}});
    }
    return list;
}

}  // namespace lumaforge
