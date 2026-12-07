#include "PropagationModels.h"

#include "ChoiceCatalog.h"
#include "LumaScene.h"

#include "optics/OpticsFidelity.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

const std::vector<PropagationModel>& propagationModels()
{
    static const std::vector<PropagationModel> list = {
        {"geometric", "Geometric optics (ray tracing)", true,
         "Rays traced by the shared optical engine: refraction by Snell's law with the material's dispersion, reflection, Fresnel losses, "
         "absorption and the light's spectrum. Accurate while the picture's details are much larger than the diffraction blur (see the "
         "diffraction estimate).",
         ""},
        {"scalar-wave", "Scalar wave propagation (angular spectrum, Fresnel, Fraunhofer)", false,
         "Propagates the complex field leaving the optic to the projection surface, so diffraction and interference (speckle with a laser) "
         "appear in the picture.",
         "Not used for a freeform design's picture in this version: the shared optical engine's wave optics computes diffractive elements "
         "(gratings, zone plates, beam splitters, vortex plates, beam shapers, holograms with their speckle) in the diffractive designer, "
         "the Demo Studio and the wave operations, and a diffractive plate's field through lenses in a Hybrid Optical Assembly; a "
         "freeform optic's field from its relief is not computed."},
        {"partially-coherent", "Partially coherent propagation", false,
         "Wave propagation summed over the source's extent and spectrum (sunlight's coherence width at the optic is about 0.06 mm).",
         "Not for a freeform design's picture: the Optical Playground sums broadband, extended light incoherently over its spectrum "
         "and its disc for diffractive structures, and the colour of a structure is integrated over the light's spectrum."},
    };
    return list;
}

const PropagationModel* findPropagationModel(const std::string& id)
{
    for (const PropagationModel& m : propagationModels())
        if (m.id == id)
            return &m;
    return nullptr;
}

json propagationModelsJson()
{
    json list = json::array();
    for (const PropagationModel& m : propagationModels())
        list.push_back({{"id", m.id}, {"name", m.name}, {"available", m.available}, {"description", m.description},
                        {"unavailableReason", m.unavailableReason}});
    return list;
}

json DiffractionEstimate::toJson() const
{
    return {{"wavelength", wavelength}, {"distance", distance}, {"feature", feature}, {"patch", patch}, {"blur", blur},
            {"ratio", ratio},           {"coherence", coherence}, {"regime", regime},  {"summary", summary},
            {"estimate", true}};
}

DiffractionEstimate diffractionEstimate(const LumaProject& p)
{
    DiffractionEstimate e;
    e.wavelength = 550e-9;
    if (p.light.preset == "laser")
        e.wavelength = p.light.parameters.value("wavelength", 532e-9);
    e.distance = p.projection.distance;
    const auto fidelity = optics::fidelityFromString(fidelityOfQuality(p.design.quality));
    const int cells = std::max(8, fidelity ? optics::fidelityPreset(*fidelity).targetResolution : 128);
    const OpticGeometry g = opticGeometry(p);
    e.feature = p.projection.size / cells;
    e.patch = std::max(1e-9, std::min(g.width, g.height) / cells);
    e.blur = e.wavelength * e.distance / e.patch;
    e.ratio = e.feature > 0 ? e.blur / e.feature : 0.0;
    if (p.light.preset == "sunlight")
        e.coherence = e.wavelength / (2.0 * std::max(1e-6, p.light.parameters.value("angularRadius", 4.65e-3)));
    e.regime = e.ratio < 0.3 ? "geometric" : e.ratio < 1.0 ? "marginal" : "wave";
    char b[400];
    std::snprintf(b, sizeof b,
                  "Estimate: each detail of the picture (%.2f mm) is formed by about %.2f mm of the optic, whose diffraction blurs it by "
                  "about %.2f mm at %.0f nm over %.2f m (%.0f %% of the detail).",
                  1e3 * e.feature, 1e3 * e.patch, 1e3 * e.blur, 1e9 * e.wavelength, e.distance, 100.0 * e.ratio);
    e.summary = b;
    if (e.regime == "geometric")
        e.summary += " Geometric optics describes this picture well.";
    else if (e.regime == "marginal")
        e.summary += " Diffraction softens the finest details a little beyond what the ray tracing shows.";
    else
        e.summary += " Diffraction blurs the finest details more than the ray tracing shows: expect a softer picture, and speckle with a laser.";
    if (p.light.preset == "laser")
        e.summary += " A laser's light is coherent: interference (speckle) is not simulated.";
    return e;
}

}  // namespace lumaforge
