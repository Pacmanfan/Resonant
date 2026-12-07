# What LumaForge models

LumaForge designs freeform optics with geometric optics: light is traced as rays by RESONANT's
shared optical engine. Its diffractive surface designer and Demo Studio compute diffractive
elements (gratings, zone plates, beam splitters, vortex plates, inverse-designed beam shapers,
computer-generated holograms) with the same engine's scalar wave optics.
This page lists what is calculated, what is only recorded and what is not modelled. The same
table is in **Help > About LumaForge**. How each effect is calculated, which numbers are
approximations or assumptions, and the scientific references are in
[How LumaForge calculates](SCIENCE.md).

| Effect | Status | Note |
|---|---|---|
| Geometric ray tracing | Modelled | Rays traced by the shared optical engine |
| Refraction | Modelled | Snell's law with the material's index at each ray's wavelength |
| Reflection | Modelled | The law of reflection; metals by their complex refractive index |
| Fresnel effects | Modelled | Reflected and transmitted fractions, averaged over polarization |
| Total internal reflection | Modelled | Light that cannot leave a material is reflected back |
| Absorption and transmission | Modelled | Beer-Lambert absorption inside materials |
| Extended sources | Modelled | Sources with a size and an angular spread (the sun's disc, an LED) |
| Wavelength-dependent materials | Modelled | Dispersion from published data |
| Custom materials | Modelled | Your own refractive index and absorption, as a constant medium (no dispersion) |
| Several light sources | Modelled | Further lights shine with the first; the design is made for the first |
| Chromatic analysis | Modelled | The designed optic traced at red, green and blue and under white light |
| Multi-condition design | Modelled | One surface for up to four lights, each picture checked by its own simulation |
| Robustness analysis | Modelled | The optic traced with its light, placement, manufacture and material a little off |
| Polarization | Recorded only | Kept with a source; not transported through the system |
| Diffraction | Modelled for diffractive elements | Scalar wave optics (angular spectrum, Fresnel, Fraunhofer) in the diffractive surface designer, the Optical Playground and the Demo Studio; a freeform design's picture is traced with rays and its diffraction blur estimated |
| Interference | Modelled for diffractive elements | Grating orders, a zone plate's foci, split beams, a vortex's ring, a shaped beam and a hologram's picture come from the computed field; not for a freeform design's picture |
| Coherence effects | Not modelled | Partial coherence (a broad source, a short coherence length) is not modelled; the wave optics assumes fully coherent light, so a hologram's speckle is computed and measured |
| Thermal effects | Not modelled | A future coupled-physics capability |

## What this means for a design

- A laser design shows where the light goes, not its diffraction pattern or speckle. A hologram
  ([Designing a diffractive surface](DIFFRACTIVE_DESIGNER.md)) shows its speckle: its picture is
  the computed coherent light.
- Colour separation from dispersion is calculated for a design; colour from a grating is computed
  in the Demo Studio (demonstration A) and the Optical Playground, not yet designed for several
  wavelengths at once (phase 5).
- A diffractive surface ([Designing a diffractive surface](DIFFRACTIVE_DESIGNER.md)) is designed
  for one wavelength as a thin element in scalar theory: its orders' directions are exact, their
  efficiencies approximate when the period nears the wavelength, and its feasibility is judged
  against generic process templates (nominal values, nothing demonstrated).
- A clear optic only moves light: no part of an image can be brighter than the light allows.

## This version

LumaForge 0.1.0 configures designs, keeps them in projects, calculates the optic from the
target by the optical engine's inverse design ([Calculating the design](DESIGN.md)), simulates
the light through the optic with the optical engine (forward ray tracing, as above) and makes
the optic's physical geometry: a negative mold or a positive master, checked and exported
([Making the physical object](FABRICATION.md)). Geometry made before a design exists is the
unshaped blank, labelled as such.

A design is judged only by an independent forward simulation of the designed optic, never by
the solver's own estimate, and by several measures at once. It is designed at one wavelength
(the light's mean) and assumes an optic made and placed exactly; the tolerance traces (the
light turned by half a degree, the surface 5 % nearer and further) show what small errors do.
This version designs one shaped surface aimed at a flat surface, and refractive designs need
parallel light. Several separate spots on that surface, each with its share of the light, are
one target (the example Many Places at Once); spots or images at different places in space are
not designed.

The examples ([The example library](EXAMPLES.md)) are designs LumaForge calculated and
simulated, with their numbers; they are rebuilt from their recipes by the tests.

A target is checked before any design (**Can an optic make this?**, [Your target](TARGETS.md))
by two geometric-optics bounds: the energy a clear optic can gather and concentrate, and the
blur of the light's angular size at the projection distance. They say what cannot be drawn;
they are not a design, and the design calculation is the full answer.

Physical geometry is checked as geometry (closed, manifold, oriented, no self-intersections)
and as an optical surface (its deviation from the design at and between the design's samples).
A valid mesh is not an optically adequate surface: the printed optic's quality also depends on
the printer, the finish and the casting material, which LumaForge does not model.
