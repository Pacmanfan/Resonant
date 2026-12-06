# Several illuminations and several wavelengths

**Status:** current (REQ-CHAT-20261206-004, Sculpting Light phase 3). Requirements
`RES-COPT-021..024`, with `RES-COPT-007` and `RES-COPT-019`
(`docs/requirements/computational_optics.md`); decision ADR-000336; the architecture in
`docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md`. It builds on inverse design
(`docs/optics/INVERSE_DESIGN.md`) and the engine (`docs/optics/OPTICAL_ENGINE.md`).

Phase 3 asks two questions of a designed element:
- What does it show under light it was not designed for?
- Can one element show different pictures under different light?

The answers are measured with the same forward tracer as every other result. Nothing is
drawn or swapped.

The code is in `src/core/optics`:

| Unit | Does |
|---|---|
| `MultiConditionDesign` | one element for several illuminations: aperture bands, joint correction, the separation matrix, the transitions, the resolution bound (demonstration D) |
| `ChromaticAnalysis` | a design traced at several wavelengths and under white light; chromatic scale, lateral colour and centroid spread, traced and predicted; studies of variants (demonstration E) |
| `SpectralColour` | CIE 1931 colour matching, XYZ to linear sRGB, gamut mapping, colour pictures of spectral results |
| `CausticDesign` | the design loop of phase 2, also as `prepareDesign`, `designRound`, `correctDistribution` and `designScore` for the multi-condition loop |

## One element, several illuminations (D)

### Why bands

A smooth surface sends each point's light one way for a given incidence. Tilt the light
and the whole picture moves and distorts; it is not replaced by another one
(`OpticsDemonstrations.ATiltedSunMovesTheWordAsGeometryPredicts`). One continuous
surface cannot hold two unrelated pictures for two directions.

So the aperture is divided into bands, one per condition, along the axis the
conditions' light differs along. Each band is designed for its condition's source and
target. Under condition k, band k draws picture k in the window: the screen. The other
bands, designed for light from elsewhere, throw their pictures aside by about
L (tan θ_k − tan θ_j). The light of theirs that still falls in the window is cross-talk.
The bands' widths are in proportion to the conditions' weights.

Bands designed for different directions differ mainly by a tilt along that axis. The
seams therefore run across it, and a constant per band matches the heights at each seam.
The step left is reported (0.2 mm for D). Bands laid along the other axis left steps of
millimetres in the prototypes.

### Joint correction

Every round:
1. assembles the one element from the bands;
2. traces it under every condition;
3. measures each condition's picture against its target, cross-talk included;
4. corrects that condition's band for the next round, by the ratio of target to result
   (the correction of phase 2).

The round with the best weighted score over all the conditions is kept. With
`"joint": false`, each band is instead corrected by tracing it alone, as separate designs
would be. Both start from the same first round, so the comparison is fair
(`OpticsMultiCondition.JointCorrectionIsComparedWithSeparateDesigns`).

### What is reported

The report is `resonant.multi-condition-report` version 1. For every condition it gives:
- its picture, its efficiency and its score;
- for a collimated or sun source, its own fraction: the share of the window's light
  that came through its own band;
- the normalized cross-correlation of its picture with every target. These rows form
  the separation matrix, shown beside the targets' own similarity.

It also gives:
- **the transitions:** the light moved in steps from each condition to the next. A
  collimated source's direction is interpolated on the sphere, a point source's
  position on a line. Each step is traced in the window and on a view three times its
  size.
- **the resolution bound** for each pair of neighbouring conditions;
- the element's sag, slope and seam steps, and the rounds.

### The limit on separation

The window must be narrower than the throw between conditions:
S < L·Δtan θ. Every point is blurred by the source's angular diameter, L·2α. A window
therefore holds at most about Δtan θ / (2α) resolvable cells across. For the sun
(2α = 0.53°) with 15° between conditions, that is 29 cells. Each picture also gets only
its band's share of the light. Nearer conditions, a larger source or more conditions
leave pictures that are blurred, dimmer or overlapping.

### Demonstration D

`examples/optics/d-angular-multiplexing.json` describes the set-up:
- a polished aluminium mirror, 100 × 100 mm;
- sunlight 20° from its normal;
- a 160 mm screen 0.7 m along the specular direction.

The sun at three positions 15° apart, about an hour of its motion, shows RESONANT, a
ring around a triangle, and LIGHT. These are the results at standard fidelity (44 s):

| Condition (sun) | Its picture against: RESONANT | symbol | LIGHT | SSIM | Efficiency | Own fraction |
|---|---|---|---|---|---|---|
| 15° one way | **0.71** | 0.24 | 0.33 | 0.79 | 0.29 | 1.00 |
| middle | 0.20 | **0.94** | 0.20 | 0.53 | 0.30 | 0.98 |
| 15° the other way | 0.28 | 0.27 | **0.87** | 0.74 | 0.29 | 1.00 |

The targets' own similarity is 0.16 to 0.18. The surface has a sag of 5.6 mm and a
largest slope of 0.30, with seam steps of 0.2 mm or less. Joint correction raised the
weighted score from 0.82 to 0.84.

Halfway between two positions, at 7.5°, the window matches no target better than 0.25.
The three pictures are sliding across it together, as the wide view shows. The bound
is 29 resolvable cells for each pair. The words are readable, with the sun's 6.5 mm blur
at 0.7 m. Each picture has a third of the light.

A version with three lamps, point sources 0.5 m from the mirror, is tested as well
(`OpticsMultiConditionDesign.ThreeLampPositionsAreMultiplexedToo`).

A refractive version was prototyped: a 5 mm PMMA plate with the sun 15° apart and a
200 mm screen at 1 m. It separated about as well, with NCC 0.71, 0.93 and 0.84. It
needed slopes of 1.17 and 22 mm of relief, because a plate deflects light by about
(n − 1) times its tilt and a mirror by twice its tilt. The mirror is the demonstration.

## Wavelength-dependent optics (E)

### The model

Every medium in the library has a dispersion formula, with its source
(`OpticalMaterialData`): one of two Sellmeier forms, a formula for gases, or a table of n
and k. PMMA and polycarbonate are Sultanova et al.'s fits (2009). A ray carries one wavelength and refracts by that
wavelength's index. The catalogue's N-BK7 is Schott's Sellmeier formula: a 30° prism
deviates each wavelength exactly as Snell's law with those indices predicts, to 10⁻⁹ rad
(`OpticsSpectralPhysics.APrismDispersesAsSellmeierPredicts`).

The ambient air has its own index, 1.00028. Glass indices are as their catalogues
publish them, which is relative to air. Snell's law at a glass–air face therefore uses
an index ratio about 3·10⁻⁴ below the catalogue's. That shifts a 30° prism's deviation by
3·10⁻⁴ rad. The difference is below every other modelling error here, and is stated
rather than corrected.

A source with a broad spectrum (a blackbody, a table, Gaussian bands, a white LED) draws
each ray's wavelength from it. A target can record its power in wavelength bands beside
the total, and the bands sum to the total
(`OpticsSpectralPhysics.BandPowersSumToTheTotalAndSpreadAsAPrismSpectrum`).

### Colour

`SpectralColour` turns a spectral result into what a person would see:
- **Colour matching:** the CIE 1931 2° colour-matching functions, by the multi-lobe
  Gaussian fit of Wyman, Sloan and Shirley (2013). It is within about 1% of the tables
  over 380–780 nm.
- **XYZ to sRGB:** tristimulus values go to linear sRGB (IEC 61966-2-1, D65).
- **Out of gamut:** a spectral line lies outside sRGB. A colour with a negative component
  is desaturated, with equal parts of every primary added until none is negative. It is
  never clipped, so its hue stays as near as sRGB allows.
- **White balance:** the picture is balanced to the source's own spectrum, so unaltered
  source light is white.

A 450, 532 and 630 nm line comes out blue, green and red. A 6504 K blackbody lies within
0.006 of the Planckian locus's (0.3135, 0.3236) in xy, near D65's white
(`OpticsSpectralPhysics.ColourMatchingGivesTheHuesOfSpectralLines`).

### The chromatic analysis

`analyseChromatic` takes a finished design. It traces the design at each channel's
wavelength, by default 630, 532 and 450 nm. Each channel is traced twice:
- **under the design's own source:** the picture, its comparison with the target, and
  its efficiency;
- **under a perfectly collimated beam:** the image's centroid and rms size. These are
  measured on a detector three times the screen's width and height, so no light is
  clipped from the measure. A design fills its screen, so the light from the element's
  rim lands on the screen's border. A clipped measure would jump as a scale of a fraction
  of a percent moved whole rows of light across it.

The size against the reference channel's (the one nearest the design wavelength) is the
chromatic scale. The spread of the sizes is the lateral colour, and the largest distance
between two channels' centroids is the centroid spread.

All three are checked against a prediction that uses no tracer. Snell's law with n(λ) is
applied at the continuous surface, from a grid four times finer than its nodes. Each ray
is carried straight to the screen, weighted by its faces' Fresnel transmission. The
nodes alone were too coarse a sample of a strongly curved surface: their rms radius was
1.4% off.

The analysis also traces the design under white light: by default the sun's spectrum, a
5778 K blackbody, in 16 bands. That gives the colour picture of the design in sunlight.

For a refracting face the lateral colour is about (x_screen − x_plate)·Δn / (n − 1), where
x_screen − x_plate is how far the light is moved across, from where it leaves the element
to where it lands. It is the same for any screen distance that keeps that movement.
Three consequences follow:
- for a given picture, the colour falls inversely as the Abbe number;
- a picture the element's own size has little;
- a mirror has none.

### Demonstration E

`examples/optics/e-chromatic-caustics.json` is a caustic design with a `chromatic` block:
- a 100 × 100 × 5 mm PMMA plate;
- the Resonant logo (the SVG of demonstration B) on a 300 mm screen 0.5 m away;
- five variants, each a JSON merge patch on the design.

`runChromaticStudy` designs and analyses each case. These are the results at standard
fidelity:

| Case | Abbe number (catalogue) | Design NCC | NCC in sunlight | Lateral colour, traced (predicted) | Centroid spread, traced (predicted) |
|---|---|---|---|---|---|
| PMMA, 300 mm screen | 53.2 | 0.99 | 0.99 | 1.55 mm (1.49) | 0.00 mm |
| fused silica | 67.8 | 0.99 | 0.99 | 1.18 mm (1.14) | 0.00 mm |
| N-BK7 | 64.1 | 0.99 | 0.99 | 1.25 mm (1.21) | 0.00 mm |
| polycarbonate | 27.8 | 0.99 | 0.99 | 2.95 mm (2.84) | 0.00 mm |
| PMMA, 100 mm screen (unit magnification) | 53.2 | 0.96 | 0.96 | 0.18 mm (0.18) | 0.00 mm |
| polycarbonate, picture 150 mm aside | 27.8 | 0.95 | 0.79 | 0.42 mm (0.35) | 8.6 mm (8.3) |

The sun's own blur is 4.6 mm at 0.5 m, and 4.8 mm for the deflected case.

**Chromatic aberration.** Blue is refracted most and draws the largest picture. Red
draws the smallest. For PMMA the scales against green are 1.009 and 0.994, and Snell's
law predicts 1.009 and 0.994. Lateral colour times the Abbe number is the same for the four
media within 3% (79.9 to 82.2 mm).

The prediction by Snell's law alone agrees with the trace as follows:
- within 4% for the four media and for the small screen;
- within 3% for the deflected picture's centroid spread;
- within 0.07 mm for the deflected picture's lateral colour of 0.42 mm

(`OpticsSpectral.LateralColourFollowsTheAbbeNumberAndItsPrediction`).

**Geometries that reduce the separation:**
- a low-dispersion medium: fused silica has 24% less colour than PMMA, polycarbonate
  90% more;
- a picture the element's own size: almost nine times less (0.18 mm);
- a mirror: none (`OpticsSpectralPhysics.AMirrorHasNoLateralColour`).

On the axis the colour is far below the sun's blur, and in sunlight the logo is white with
a faint fringe at its rim.

**Wavelength-selective targets, explored.** A picture thrown 150 mm aside through
polycarbonate (16.7°) separates the colours' pictures by 8.6 mm. That is 1.8 times the
sun's blur, and the sunlit picture shows rainbow fringes: its red and blue parts are 9 mm
apart (`OpticsSpectral.WhiteLightKeepsTheDesignAndShowsItsColourFringes`).

That is how far refraction goes here. The colours make shifted copies of one picture,
not different pictures. For different pictures, the separation would have to exceed the
picture's size, 100 mm, rather than 9% of it. That would need Δn/(n − 1) about ten times
that of any transparent medium in the library, or deflections a plate cannot make. With
broadband light, the copies merge into a continuous spectrum. With narrow lines (lasers
or LEDs) they stay apart, but they are still the same picture.

Selecting a picture by wavelength would need diffraction, interference or absorbing
filters. None of these is modelled, and none is claimed (RES-COPT-007).

The study's pictures are as follows:
- `target.png`, `channel-<nm>nm.png`, `combined.png` and `white-light.png` for each case;
- `report.json` for each case;
- `study.json` for the whole study.

`writeChromaticStudy` writes them. The tests keep them when `RESONANT_OPTICS_OUTPUT`
names a folder.

## Verification

| Test | Shows |
|---|---|
| `OpticsMultiCondition.TheMirrorShowsEachConditionsOwnPicture` | D: each picture matches its own target by 0.25 more than any other, own fraction > 0.9, the bands tile the aperture, one geometry under every condition, the ledger closes |
| `OpticsMultiCondition.TheTransitionMovesThePicturesThroughTheWindow` | the transition: at the conditions their pictures, halfway none, the pictures moving together in the wide view |
| `OpticsMultiCondition.TheResolutionBoundFollowsTheSourcesSize` | Δtan θ / (2α) for the sun |
| `OpticsMultiCondition.JointCorrectionIsComparedWithSeparateDesigns` | the same first round; both keep their best |
| `OpticsMultiConditionDesign.WeightsShareTheApertureAndTheScore` | weights 1:2:1 give bands 1:2:1, twice the light, the weighted score |
| `OpticsMultiConditionDesign.ThreeLampPositionsAreMultiplexedToo` | three point sources |
| `OpticsMultiConditionDesign.AnInvalidSpecificationIsRefusedWithItsReason` | the format's refusals and round trip |
| `OpticsSpectralPhysics.APrismDispersesAsSellmeierPredicts` | Schott's Sellmeier formula, and Snell's law per wavelength to 10⁻⁹ rad |
| `OpticsSpectralPhysics.ColourMatchingGivesTheHuesOfSpectralLines` | the colour-matching fit, hues, gamut mapping, the Planckian white |
| `OpticsSpectralPhysics.BandPowersSumToTheTotalAndSpreadAsAPrismSpectrum` | bands sum to the total; a prism's spectrum in order, blue to red |
| `OpticsSpectralPhysics.AMirrorHasNoLateralColour` | demonstration C's mirror |
| `OpticsSpectralPhysics.AChromaticStudyRefusesAnInvalidVariant` | the study's refusals |
| `OpticsSpectral.LateralColourFollowsTheAbbeNumberAndItsPrediction` | E: four media against their Abbe numbers and Snell's law |
| `OpticsSpectral.TheScreensSizeAndPositionChangeTheColourSeparation` | E: unit magnification and the deflected picture |
| `OpticsSpectral.WhiteLightKeepsTheDesignAndShowsItsColourFringes` | E: the sunlit picture, white on the axis and fringed aside |

The tests run at preview fidelity. The tables above are at standard fidelity.

## Limitations

- Geometric optics of incoherent light only. There is no diffraction, interference,
  polarization transport or coherent colour mixing (`docs/optics/OPTICAL_ENGINE.md`).
- A multi-condition element is designed band by band. Each picture gets only its band's
  share of the light, and the seams are small steps that scatter the light crossing them.
- The separation is bounded by the source's angular size and by the angle between
  conditions. Neighbouring conditions closer than about the window's angular size
  overlap.
- A design is made at one wavelength; the chromatic analysis measures the others. No
  design yet corrects colour, for example with two media.
- The glass indices are relative to air as published, and the ambient air's index is
  applied on top: an error of about 3·10⁻⁴ in the index ratio, stated above.
- Manufacturing is out of scope (RES-COPT-009).

## References

- C. Wyman, P.-P. Sloan, P. Shirley, "Simple analytic approximations to the CIE XYZ color
  matching functions", *Journal of Computer Graphics Techniques* 2(2), 1–11 (2013).
- IEC 61966-2-1:1999, *Multimedia systems and equipment — Colour measurement and
  management — Part 2-1: Default RGB colour space — sRGB*.
- SCHOTT AG, *Optical Glass Data Sheets*, N-BK7 (Sellmeier coefficients).
- M. Born, E. Wolf, *Principles of Optics*, 7th ed., Cambridge University Press (1999),
  §4.7 (dispersion by a prism) and §4.9 (chromatic aberration).
- N. Sultanova, S. Kasarova, I. Nikolov, "Dispersion properties of optical polymers",
  *Acta Physica Polonica A* 116, 585–587 (2009).
- G. Wyszecki, W. S. Stiles, *Color Science*, 2nd ed., Wiley (1982), §3.3 (the Planckian
  locus).
