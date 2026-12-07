#include "CapabilityMatrix.h"

namespace lumaforge {

const std::vector<PhysicsCapability>& physicsCapabilities()
{
    static const std::vector<PhysicsCapability> list = {
        {"Geometric ray tracing", "modelled", "Light is traced as rays by RESONANT's shared optical engine."},
        {"Refraction", "modelled", "Snell's law at every surface, with the material's refractive index at each ray's wavelength."},
        {"Reflection", "modelled", "The law of reflection; metals by their complex refractive index."},
        {"Fresnel effects", "modelled", "Reflected and transmitted fractions from the Fresnel equations, averaged over polarization."},
        {"Total internal reflection", "modelled", "Light that cannot leave a material is reflected back into it."},
        {"Absorption and transmission", "modelled", "Absorption inside materials by the Beer-Lambert law."},
        {"Extended sources", "modelled", "Sources with a size and an angular spread (the sun's disc, an LED's emitter)."},
        {"Wavelength-dependent materials", "modelled", "Dispersion from published data, sampled at each ray's wavelength."},
        {"Polarization", "metadata", "Recorded with a source; Fresnel coefficients are averaged over polarization, not transported."},
        {"Custom materials", "modelled", "A material of your own: one refractive index at every wavelength and an absorption, traced as a "
                                         "constant medium (its dispersion is not modelled)."},
        {"Several light sources", "modelled", "Further lights shine together with the first in a simulation; the design is made for the first."},
        {"Chromatic analysis", "modelled", "The designed optic traced at red, green and blue wavelengths and under white light: the colour "
                                           "fringes from the material's dispersion."},
        {"Diffraction", "modelled", "Computed by the engine's scalar wave optics for diffractive elements (gratings, zone plates, beam "
                                    "splitters, spiral phase plates, inverse-designed beam shapers, computer-generated holograms, "
                                    "structures of your own) in the "
                                    "diffractive surface designer, the Optical Playground and the Demo Studio. A freeform design's picture is traced with rays; the experiment workspace "
                                    "estimates its diffraction blur."},
        {"Interference", "modelled", "Computed with diffraction: the grating orders, the zone plate's foci, the split beams and a "
                                     "hologram's picture are interference of the computed field. Not calculated for a freeform design's "
                                     "picture."},
        {"Coherence effects", "modelled", "A laser's light is fully coherent: a hologram's speckle is computed and measured. Broadband "
                                          "and extended light (an LED, a lamp, the sun) is partially coherent: the Optical Playground "
                                          "sums plane waves over its spectrum and its disc incoherently, each propagated coherently, and "
                                          "states its coherence length and width. Not calculated for a freeform design's picture."},
        {"Structural colour", "modelled", "The colour of a grating or a thin film from its computed spectral response under a broadband "
                                          "light and the CIE 1931 functions, at any light and viewing angle, beside the pigment that "
                                          "matches it; a grating's efficiencies are checked against the wave engine."},
        {"Hybrid optics", "modelled", "A Hybrid Optical Assembly couples rays and waves through the engine's coordinator: a grating's "
                                      "orders become sources traced through real lenses (power and direction), or a laser's field is "
                                      "propagated through the plate and ideal thin lenses (phase kept). One diffractive plate per "
                                      "assembly; no coherence is invented from rays."},
        {"Inverse design", "modelled", "One freeform surface (a plate's exit face or a mirror) designed by optimal transport, and one "
                                       "phase-only diffractive element designed by the iterative Fourier transform and the adjoint gradient "
                                       "to shape a lens's focal plane or to draw a picture (a hologram, also complex or amplitude only, in "
                                       "a lens's focal plane or at a distance); each checked by an independent forward simulation. Several surfaces "
                                       "at once are a future capability."},
        {"Multi-condition design", "modelled", "One surface designed for up to four lights at once, each showing its own picture: the "
                                               "aperture is shared in bands and every picture is checked by its own forward simulation. "
                                               "One diffractive element designed for two conditions (two angles of the light, two "
                                               "wavelengths or two planes), each picture checked by its own propagation and against an "
                                               "element designed for it alone."},
        {"Robustness analysis", "modelled", "The designed optic traced with the light turned, the optic tilted and moved, its relief scaled "
                                            "and rippled and its index changed; each change's effect on the picture."},
        {"Thermal effects", "future", "Not calculated. A future coupled-physics capability."},
    };
    return list;
}

std::string physicsStatement()
{
    return "Geometric optics for freeform designs: rays with refraction, reflection, Fresnel losses and absorption; diffraction and "
           "interference are not calculated for them. Scalar wave optics for diffractive surfaces, the Optical Playground and the "
           "Demo Studio; rays and waves coupled for a Hybrid Optical Assembly.";
}

bool designCalculationAvailable()
{
    return true;  // REQ-CHAT-20261206-016: LumaDesign on the engine's CausticDesign
}

bool geometryGenerationAvailable()
{
    return true;  // REQ-CHAT-20261206-017: src/core/fabrication
}

nlohmann::json capabilitiesJson()
{
    nlohmann::json physics = nlohmann::json::array();
    for (const PhysicsCapability& c : physicsCapabilities())
        physics.push_back({{"capability", c.capability}, {"status", c.status}, {"note", c.note}});
    return {{"physics", physics},
            {"statement", physicsStatement()},
            {"designCalculation", designCalculationAvailable()},
            {"geometryGeneration", geometryGenerationAvailable()}};
}

}  // namespace lumaforge
