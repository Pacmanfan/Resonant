# Materials

The optic's material decides how much it can bend the light, how much light it loses at its
faces, how much colour it separates and how it can be made. Step 4 of the
[guided workflow](GUIDED_WORKFLOW.md) chooses it. A new design starts with PMMA (acrylic); a
mirror needs one of the metals, and the step says so when a clear material is chosen for one.

Every material is an entry of the shared optical engine's catalogue
(`src/core/optics/OpticalMaterialData`, [docs/optics/OPTICAL_ENGINE.md](../optics/OPTICAL_ENGINE.md)),
with its published source. The forward simulation uses its refractive index at each ray's
wavelength, so dispersion is part of every simulation.

## Clear materials (refractive optics)

The numbers below are calculated from the catalogue's dispersion formulas: the index at 550 nm
and at the helium d line (587.6 nm), the Abbe number V_d = (n_d − 1)/(n_F − n_C) (larger: less
colour separation), the largest bend light leaving the material can take (90° minus the critical
angle) and the reflection at each face for light arriving head-on, ((n − 1)/(n + 1))².

| Material | n (550 nm) | n_d | V_d | Largest bend | Reflection per face | Published data |
|---|---|---|---|---|---|---|
| PMMA (acrylic) | 1.4926 | 1.4906 | 53.2 | 47.9° | 3.9 % | Sultanova, Kasarova and Nikolov 2009 |
| Polycarbonate | 1.5892 | 1.5848 | 27.9 | 51.0° | 5.2 % | Sultanova, Kasarova and Nikolov 2009 |
| Optical glass N-BK7 | 1.5185 | 1.5168 | 64.2 | 48.8° | 4.2 % | SCHOTT data sheet (2017) |
| Fused silica | 1.4599 | 1.4585 | 67.8 | 46.8° | 3.5 % | Malitson 1965 |
| Borosilicate (BOROFLOAT 33) | 1.4730 | 1.4715 | 66.0 | 47.2° | 3.7 % | SCHOTT data sheet (2021) |
| Sapphire (ordinary ray) | 1.7704 | 1.7682 | 72.3 | 55.6° | 7.7 % | Malitson and Dodge 1972 |
| Water | 1.3347 | 1.3334 | 55.8 | 41.5° | 2.1 % | Daimon and Masumura 2007 |

- **PMMA** is the usual choice: clear, easy to cast and machine, moderate dispersion.
- **Polycarbonate** bends more but separates colours about twice as much (V_d 28): white-light
  pictures show stronger fringes.
- **Glass and fused silica** have the least dispersion and are the most durable, but are made by
  grinding and polishing, not by casting.
- **Sapphire** bends the most and reflects the most; it is birefringent, and only its ordinary
  ray is modelled.
- **Water** is for experiments (an optic of water in a shaped tray).

Absorption inside the material is modelled for N-BK7 and borosilicate from their data sheets
(Beer-Lambert along each ray's path); the others are treated as non-absorbing, as the catalogue
states. The colour analysis in the experiment workspace ([Advanced functions](ADVANCED.md))
traces the designed optic at red, green and blue and reports the material's Abbe number and the
lateral colour.

## Metals (mirrors)

| Metal | n + ik (550 nm) | Reflectance head-on | Published data |
|---|---|---|---|
| Aluminium (evaporated film) | 1.02 + 6.63i | about 92 % | Rakić 1995 |
| Stainless steel (polished) | 2.04 + 3.67i | about 64 % | Karlsson and Ribbing 1982 |
| Gold | 0.424 + 2.47i | about 79 %, less in the blue | Johnson and Christy 1972 |

A metal reflects by its complex refractive index at each wavelength (the Fresnel equations with
complex indices); what it does not reflect it absorbs. The reflectances above follow from those
indices for a clean, smooth surface; a real coating ages and scatters.

## Your own material

**Your own material** (Step 4) takes a refractive index (1.2 to 2.6) and an absorption (per
metre, at 550 nm). The engine traces it as a constant medium: one index at every wavelength.
Use it for a casting resin whose index you know at one wavelength. It has no dispersion, so it
shows no colour fringes; a resin with measured dispersion needs an entry in the engine's
catalogue ([Advanced functions](ADVANCED.md)).

## Material and making

The material also decides the fabrication workflow ([Making the physical object](FABRICATION.md)):
a cast optic (PMMA, a casting resin, water) suits the direct negative mold; glass and sapphire
are ground and polished to the designed surface, for which the exported optic (STEP, STL) is the
reference. The material's index is fixed when the design is calculated: casting in a resin of
another index changes how far each part of the picture is bent, which the experiment
workspace's material sweep shows.

## Through the API

`choices.list` lists the materials with their sources; `workflow.update` with
`{"stage": "design", "settings": {"material": "polycarbonate"}}` sets one, and
`{"settings": {"material": "custom", "advanced": {"customMaterial": {"name": "Resin", "index":
1.52, "absorption": 0.5}}}}` a material of your own.
