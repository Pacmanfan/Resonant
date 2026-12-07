# Sculpting Light: caustic design specifications

Each file is a `resonant.caustic-design` specification (version 1). It names:
- a source;
- a flat plate or mirror;
- a screen;
- the distribution the screen should show.

`runDesign` (`src/core/optics/CausticDesign.h`) designs the surface. It traces the flat
and the designed element with the forward tracer and reports the comparison. The method,
the formats and measured results are in `docs/optics/INVERSE_DESIGN.md`. Requirements
`RES-COPT-016..020`. Tests `OpticsDemonstrations.*` design each of these at preview
fidelity.

D is a `resonant.multi-condition-design`: one element, several conditions
(`runMultiConditionDesign`, `src/core/optics/MultiConditionDesign.h`). E is a caustic design
with a `chromatic` study (`runChromaticStudy`, `src/core/optics/ChromaticAnalysis.h`).
They are described in `docs/optics/MULTI_CONDITION_AND_SPECTRAL.md`, requirements
`RES-COPT-021..024`, and tested by `OpticsMultiCondition.*` and `OpticsSpectral.*`.

F and H are caustic designs whose targets are not pictures. G is a
`resonant.spatial-design`: its target is a set of parts in three dimensions
(`runSpatialDesign`, `src/core/optics/SpatialDesign.h`). They are described in
`docs/optics/SPATIAL_AND_BEAM_SHAPING.md`, requirements `RES-COPT-025..030`, and tested by
`OpticsSpatialGenerators.*`, `OpticsSpatial.*` and `OpticsBeam.*`.

| File | Shows | Assumptions and limits |
|---|---|---|
| `a-refractive-typography.json` | Sculpting Light A: sunlight (550 nm) through a 100 × 100 × 5 mm PMMA plate writes RESONANT in the built-in bold stroke font on a 300 mm screen 0.5 m away | geometric optics of incoherent light; the sun's 0.53° disc blurs each point by about 4.6 mm; designed at the mean wavelength |
| `b-grayscale-caustics.json` | Sculpting Light B: the same plate and a 200 mm screen; three named targets: `portrait` (selected), `logo` and `abstract` | change `selected` to design another; grey levels are relative irradiance, linear light |
| `c-reflective-caustics.json` | Sculpting Light C: sunlight (three bands, 400–700 nm) on a 100 × 100 mm aluminium mirror at 20° from its normal; named targets `word` (LIGHT, selected), `symbol` and `pattern` | the coating's reflectance (complex index) is in the forward trace, not the design model; change `coating` to `stainless-steel` or `gold` to compare |
| `d-angular-multiplexing.json` | Sculpting Light D: a 100 × 100 mm aluminium mirror with sunlight 20° from its normal; the sun at three positions 15° (one hour) apart shows RESONANT, a ring around a triangle, and LIGHT on a 160 mm screen 0.7 m away; the transition traced in 13 steps | the aperture is divided in three bands, one per position, so each picture gets a third of the light; separation bounded by the sun's size (29 resolvable cells) |
| `e-chromatic-caustics.json` | Sculpting Light E: demonstration B's logo through a 100 × 100 × 5 mm PMMA plate on a 300 mm screen 0.5 m away, traced at 630, 532 and 450 nm and in sunlight (a 5778 K blackbody, 16 bands); variants: fused silica, N-BK7, polycarbonate, a 100 mm screen, and the picture thrown 150 mm aside through polycarbonate | designed at 550 nm; refractive dispersion makes shifted copies of one picture, never different pictures; no diffraction |
| `f-focal-patterns.json` | Sculpting Light F: a collimated 550 nm beam through a 100 × 100 × 5 mm PMMA plate onto a 120 mm screen 0.5 m away; named targets `single-focus`, `focal-points` (selected: four spots with their own powers and sizes), `grid`, `ring`, `rectangle`, `line` and `regions` (three levels, with an explicit mask) | geometric optics; a ring is not convex, so its transport is discontinuous and light gathers at its inner edge |
| `g-volumetric-caustics.json` | Sculpting Light G: the same plate sends light to three focal points at 300, 450 and 600 mm, a focal line along the axis, five points on a helix, and two detector planes (a ring at 350 mm, a cross at 600 mm) | the aperture is shared in tiles, one per part, joined with steps; concentrations of rays, not a three-dimensional image |
| `h-beam-shaping.json` | Sculpting Light H: a 532 nm Gaussian laser beam (1/e² radius 15 mm) through a 50 × 50 × 4 mm fused-silica plate onto a 100 mm work plane 0.4 m away; named fields `uniform-rectangle` (selected), `uniform-disc`, `ring`, `line`, `regions` and `custom` (a ramp) | the laser is traced as incoherent rays: no speckle, no diffraction |
| `sculpting-light.resonant` | the project "Sculpting Light": the eight configurations kept as the scenes "Sculpting Light A" to "H", each with its demonstration's target, for the Optical Engineering workspace and Demo Studio's Optics A–H (REQ-CHAT-20261206-007, `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md`) | the scenes name no folder: their pictures are read from this installation's `examples/optics` |

## Assets

| File | Source | License |
|---|---|---|
| `assets/fresnel-portrait.png` | A 512 × 512 grayscale crop of "File:Augustin Fresnel.jpg" on Wikimedia Commons (3502 × 4398). The Commons record: artist "E Rosette after a painting by A Tardieu"; credit "Plate II, Light and Colour, by RA Houstoun, 1903". Original file SHA-256 `59ac9065eb54945814fcd6226ab9b2424527023726de4cc09be0885b07e297c1` | public domain (Commons: "Public domain", not copyrighted) |
| `assets/resonant-logo.svg` | drawn for Resonant: a faint disc, an outer ring, two wave rings, a central resonator and a standing-wave path | part of Resonant |
