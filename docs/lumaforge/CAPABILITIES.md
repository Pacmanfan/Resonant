# What LumaForge models

LumaForge uses geometric optics: light is traced as rays by RESONANT's shared optical engine.
This page lists what is calculated, what is only recorded and what is not modelled. The same
table is in **Help > About LumaForge**.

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
| Polarization | Recorded only | Kept with a source; not transported through the system |
| Diffraction | Not modelled | A future wave-optics capability |
| Interference | Not modelled | A future wave-optics capability |
| Coherence effects | Not modelled | No speckle or laser coherence |
| Thermal effects | Not modelled | A future coupled-physics capability |

## What this means for a design

- A laser design shows where the light goes, not its diffraction pattern or speckle.
- Colour separation from dispersion is calculated; colour from diffraction is not.
- A clear optic only moves light: no part of an image can be brighter than the light allows.

## This version

LumaForge 0.1.0 configures designs, keeps them in projects and simulates the light through the
optic with the optical engine (forward ray tracing, as above). It does not yet calculate a
design or generate geometry: the workspace says so at steps 5 and 6.
