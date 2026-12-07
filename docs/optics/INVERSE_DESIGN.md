# Inverse design: surfaces that put light where it is wanted

**Status:** current (REQ-CHAT-20261206-003, Sculpting Light phase 2). Requirements
`RES-COPT-016..020`, with `RES-COPT-004`, `RES-COPT-005` and `RES-COPT-009`
(`docs/requirements/computational_optics.md`); decision ADR-000336; the architecture in
`docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` §4; the engine it validates with
in `docs/optics/OPTICAL_ENGINE.md`. Phase 3 (REQ-CHAT-20261206-004) runs this loop for
several illuminations at once and traces its designs at several wavelengths:
`docs/optics/MULTI_CONDITION_AND_SPECTRAL.md`.

A design takes:
- a scene: a collimated source, one plate or mirror, and a target screen;
- a target distribution: what the screen should show.

It gives back:
- the freeform surface that sends the light there;
- the forward trace of that surface by the same tracer, compared with the target.

The design model never computes the picture. Every image a design shows is the
tracer's irradiance (RES-COPT-005).

The code is in `src/core/optics`:

| Unit | Does |
|---|---|
| `TargetDistribution` | text, pictures, SVG, shapes, points or values → a relative irradiance on the target's grid |
| `StrokeFont`, `SvgShapes`, `ImageFile`, `VectorRaster` | the built-in font, the SVG reader, picture and font files (stb), filling and stroking |
| `TransportMap`, `NeumannPoisson` | the L²-optimal transport map from the source's irradiance on the aperture to the target |
| `SurfaceDesign` | normals from the map, the height field integrated from them |
| `CausticDesign` | the design specification, the design loop, the report, the pictures; the loop's parts (`prepareDesign`, `designRound`, `correctDistribution`, `designScore`) for multi-condition design |
| `ImageMetrics` | the comparison of a result with its target |

## The design loop

1. **The target distribution** (`makeTargetDistribution`) is built on the target's grid:
   64², 128² or 256² cells by fidelity (RES-COPT-015), along the longer side. Its peak is
   1, and its mask marks the cells of at least half the peak.
2. **The source.** A plate needs a collimated source: directional, sun or laser. Other
   sources are refused in this version. A mirror also accepts a point-like source, with
   the rays taken from the source's position and its emission pattern weighting the
   aperture. Unless `fillElement` is false, such a source is aimed at the element's centre
   and its cone opened just enough to cover the element (phase 3; demonstration D's lamp
   variant, `OpticsMultiConditionDesign.ThreeLampPositionsAreMultiplexedToo`). Likewise
   a collimated beam is fitted to the element's aperture, so all its power reaches the
   element. Its irradiance across the
   aperture is uniform, or Gaussian for a Gaussian profile or a laser.
3. **The flat element** is traced first. This is the baseline every improvement is
   measured against.
4. **The transport map** (RES-COPT-017) sends each part of the aperture to the part of
   the target that should receive its power. Both are mapped onto the unit square. A
   flat-surface Jacobian (`AxisAlignment`) states how the aperture's axes land on the
   screen. For a screen facing the element, the aperture's first axis arrives reversed.
5. **The surface** (RES-COPT-018). For each node of the height field:
   - its ray's exit point and its assigned target point give the wanted outgoing
     direction;
   - the vector form of Snell's law, N ∝ n_in d_in − n_out d_out, gives the normal;
     for a mirror, the law of reflection gives N ∝ d_out − d_in;
   - the normal gives the slopes h_x = −N_x / N_z, h_y = −N_y / N_z.

   The heights are the least-squares fit to these slopes. A Neumann Poisson solve
   (discrete cosine transform) does the fit, with optional smoothing. The exit points
   move with the heights, so normals and integration alternate until the heights
   change by less than 10⁻⁷ m. The relief is shifted so that its lowest point is zero.
   A plate is designed on its front (exit) face, with the light entering the flat back
   face. A mirror's surface is the designed face.
6. **Forward validation.** The designed element is traced at the requested fidelity.
   The trace includes Fresnel losses, internal reflections, the sun's 0.53° disc,
   the coating's reflectance and the source's spectrum.
7. **Correction rounds** (`corrections`, default 2). The design model has no Fresnel
   losses and no angular extent, so the traced image differs from the target. The
   distribution given to the transport is multiplied by (T / R)^γ, where:
   - T is the target and R the traced result, scaled to the same total;
   - the ratio is limited to [0.25, 4] and blurred by 0.7 cells;
   - γ is 0.6 by default.

   The design is then rebuilt and traced again. Every round is kept in the report, and
   the best is chosen by a weighted score. By default the score is the normalized
   cross-correlation; SSIM, RMSE and efficiency can be weighted in.

Energy is conserved by construction: the transport only redistributes the power that
arrives. A target is a relative distribution and cannot ask for more power.

### Why optimal transport

A Poisson grid deformation (Yue et al. 2014) was implemented first, as the plan said.
It was rejected. On high-contrast targets, the cells next to a corner shear to zero area
while still short of power, and the iteration stalls. The L²-optimal map
T(x) = x − ∇ψ(x) has no mesh to fold. Being the gradient of a convex function, it is
monotone, which is what a smooth refracting surface can produce.

The map is computed by the back-and-forth method of Jacobs and Léger (2020):
- gradient ascent on the dual Kantorovich functional in the H¹ metric, one Neumann
  Poisson solve per step;
- alternating between the potentials φ and ψ, each the c-transform of the other
  (separable discrete Legendre transforms, linear time);
- an adaptive step: σ₀ = 4 / max density, raised by 1.25 or lowered by 0.8 against the
  Armijo-type bounds.

The push-forward T#μ is estimated by sampling each source cell at least 3 × 3 times and
depositing bilinearly. Its L1 distance to the target is reported, but it has a floor of
a few percent from its own sampling: a moiré where the map compresses, and the bilinear
blur of sharp edges. Convergence is therefore judged by the dual functional. The
iteration stops when the functional has risen by less than 10⁻⁷ (relative) over 10
iterations, or when the L1 distance meets its tolerance of 0.01. The best map seen is
kept.

## Target distributions

A distribution is a JSON object (RES-COPT-016). Common keys:
- `region`: `[x, y, w, h]` on the target, in metres from its centre (default: the whole
  target);
- `margin`: a fraction of the region (default 0.06);
- `fit`: `contain` or `stretch`;
- `processing`: applied in this order: `invert`, `gamma`, `threshold`, `blur` (cells),
  then the peak set to 1 and the mask taken, then `floor` (the least value) and
  `background` (added to every cell, then renormalized).

| `kind` | Keys | Notes |
|---|---|---|
| `text` | `text`, `font` (`builtin` or a `.ttf` path), `weight` (light, regular, bold, black), `letterSpacing`, `lineSpacing`, `capHeight` (m) | the built-in sans-serif stroke font has A–Z, 0–9 and `. , - ! ? ' : / + & ( )`; lower case is drawn as capitals, anything else as `?`; `\n` starts a new line, lines centred |
| `image` | `path`, `channel` (luminance, red, green, blue), `linear` (default true: sRGB decoded) | anything stb_image reads: PNG, JPEG, BMP, TGA, GIF (first frame), PSD, HDR, PNM |
| `svg` | `path` or inline `svg` | paths (all commands, arcs converted by SVG F.6), rect, circle, ellipse, polygon, polyline, line, groups, `transform`, `style`, fill rules, strokes, opacities; text, gradients, clips, images and `<use>` are skipped and counted |
| `shapes` | `shapes`: a list painted in order (a later shape covers an earlier one) | `rectangle` (center, size, rotation), `disc`, `ring`, `polygon`, `line` (width), `gaussian` (sigma), `linear-gradient` and `radial-gradient` (over the whole target), `checker`; each has a `value` |
| `points` | `points`: position, `power`, `radius` | Gaussian spots, relative powers |
| `grid` | `rows`, `columns`, `center`, `pitch`, `radius`, `power` | a grid of equal Gaussian spots (phase 4) |
| `values` | `nx`, `ny`, `values` | a grid, resampled to the target's |

`mask: {"shapes": [...]}` gives the lit cells explicitly, whatever their level (phase 4):
without it, a region meant to receive less than half the peak would count as dark. Focal
points, grids, illumination patterns, the spot metrics, light in three dimensions and beam
shaping are in `docs/optics/SPATIAL_AND_BEAM_SHAPING.md`.

A specification that names an unknown kind or weight, cannot read its file or font,
gives an empty or dark target, or a negative value, is refused with the reason.

## The design specification

`resonant.caustic-design` version 1 (`DesignSpec`):

| Key | |
|---|---|
| `kind` | `refractive` (an element of type `plate`) or `reflective` (a `mirror`) |
| `ambient`, `media` | as in the scene format (`docs/optics/OPTICAL_ENGINE.md`) |
| `source` | an optical source; `fillElement` (default true) fits its beam to the element |
| `element` | the plate or mirror, flat: its centre, normal, up, width, height, thickness, medium or coating |
| `target` | an optical target: the screen and its size |
| `distribution` | one target distribution, or `targets` (named) with `selected` |
| `settings` | `fidelity`; `targetCells`, `transportCells`, `nodes`, `rays` and `seed` to override it; `corrections`, `correctionGamma`, `surfaceIterations`, `smoothing`, `maxSlope`, `maxSag`, `weights` (`ncc`, `ssim`, `rmse`, `efficiency`), `transport` (`maxIterations`, `tolerance`, `dualTolerance`, `stallIterations`, `samples`) |

The direction of the light is checked. It must enter a plate through its back face, or
reach a mirror's front face.

## The report

`resonant.design-report` version 1 (RES-COPT-019):
- `method`: the transport, the surface law, the correction, the axis alignment, the
  design wavelength and the indices;
- `target`: the grid and size, the lit fraction, the description;
- `source` and `sourceModel`;
- `element`: before and after (the surface designed, sag, maximum slope, base and
  maximum thickness, nodes, slope residual);
- `forward`: the flat and the designed element's traces (their summaries with the
  stated model), metrics and efficiency;
- `improvement`: each metric before and after;
- `convergence`: every round's transport (L1, iterations, converged), surface
  (residual, invalid nodes), metrics, efficiency, score and time, and the best round;
- `sampling`: rays, seed and grids;
- `energy`: both ledgers;
- `constraints`: each limit, the value and whether it is met;
- `settings`, `seconds` and `limitations`.

The metrics (`compareImages`) scale the result to the target's total first, so they
measure the distribution and not the power:
- `ncc`: normalized cross-correlation (1 is a perfect match of shape, 0 is uniform);
- `rmse`: as a fraction of the target's peak;
- `psnr`;
- `ssim`: Gaussian window, σ = 1.5 cells;
- `maskPower` and `targetMaskPower`: the share of power in the target's bright cells;
- `contrast` and `targetContrast`: mean bright over mean dark.

Compare a contrast with the target's contrast: a higher contrast is not better.
`writeDesignOutputs` writes the following to a folder, all sRGB with y up:
- `target.png`;
- `initial.png` and `final.png`, on the target's scale, so brighter cells clip;
- `difference.png`: red where the result is too bright, blue where too dark;
- `surface.png`: the heights;
- `report.json`.

## Demonstrations A, B and C

The specifications are in `examples/optics` (`examples/optics/README.md`). Measured at
standard fidelity: 10⁶ rays, 128² target and transport cells, 129² surface nodes,
seed 1, on 16 threads. The values are the flat element → the designed one.

| Design | NCC | SSIM | Contrast (target) | Efficiency | Sag, max slope | Time |
|---|---|---|---|---|---|---|
| A: RESONANT, PMMA plate | 0.19 → 0.95 | 0.16 → 0.95 | 23.1 (37.7) | 0.91 | 12.9 mm, 0.52 | 12 s |
| B: portrait | 0.03 → 0.95 | 0.01 → 0.56 | 2.72 (3.35) | 0.90 | 13.2 mm, 0.29 | 14 s |
| B: logo (SVG) | 0.25 → 0.99 | 0.04 → 0.87 | 7.27 (8.85) | 0.92 | 5.5 mm, 0.28 | 11 s |
| B: abstract | 0.35 → 0.98 | 0.03 → 0.69 | 3.72 (4.15) | 0.91 | 8.4 mm, 0.28 | 11 s |
| C: LIGHT, aluminium mirror | 0.29 → 0.97 | 0.15 → 0.93 | 26.6 (39.9) | 0.90 | 3.4 mm, 0.15 | 5 s |
| C: symbol | 0.28 → 0.98 | 0.12 → 0.86 | 22.1 (36.9) | 0.90 | 3.4 mm, 0.15 | 6 s |
| C: pattern | 0.65 → 0.98 | 0.01 → 0.61 | 2.51 (2.63) | 0.89 | 4.1 mm, 0.15 | 3 s |

No power is lost in any of them: every watt reaches the screen, is reflected or
absorbed, or escapes, and the ledger says which. (Before the plate's edges were
clipped to its faces, a refractive design lost up to 4% where a ray leaving the front
face met an edge standing above it.)

- **A.** Sunlight at 550 nm enters a 100 × 100 × 5 mm PMMA plate. The screen is 0.3 m
  wide, 0.5 m away. The word is readable, with a halo: the sun's 0.53° disc spreads every
  point over 4.6 mm, about two cells. The plate reflects about 8% at its two faces
  (Fresnel). The ledger accounts for the rest of the loss.
  Tilting the sun by 2° moves the word by L·tan 2° = 17 mm, and the word stays readable
  (`ATiltedSunMovesTheWordAsGeometryPredicts`).
- **B.** A public-domain engraving of Augustin Fresnel, a logo drawn in SVG, and an
  abstract image of five grey levels on a radial gradient. The dark disc, the squares
  and the triangle receive light in the order of their levels. The portrait's fine texture is beyond a 128² transport. Its SSIM
  is the lowest of the series because of that, and because of the sun's blur. Comparisons:
  - grayscale against a binary (thresholded) portrait;
  - a 24² transport against the preset's;
  - 10⁴ against 10⁵ rays.

  Each is measured, not assumed (`BGrayscaleBeatsBinaryAndResolutionAndRaysAreCompared`).
- **C.** Sunlight falls on an aluminium mirror at 20° from its normal, in three bands
  (400–500, 500–600 and 600–700 nm). The coating absorbs about 8%, and the ledger shows
  it at the mirror. The same surface is traced with:
  - aluminium, which reflects the most;
  - polished stainless steel;
  - gold, which reflects red far better than blue.

  The image's shape is the same for all three. The same word made by a PMMA plate and
  by a mirror is compared. The mirror needs less than a third of the slope (0.14 against
  0.51 at preview fidelity), because a mirror turns light by twice its tilt, while a PMMA
  face turns it by about half its tilt.

The Demo Studio demonstrations, their views and interaction are phase 5
(REQ-CHAT-20261206-007).

## Verification

| Test | Shows |
|---|---|
| `OpticsTargets.*` | one lit shape per letter, cap height, weights, a TrueType font; SVG paths, arcs, fill rules, transforms and opacity, a circle's area; pictures through PNG and back in linear light, channels; shapes painted in order, every processing step, points, values, resampling; refusals; metrics independent of the result's scale |
| `OpticsInverse.ThePoissonSolverInvertsTheGridLaplacianWithZeroFluxEdges` | the Neumann solve to 10⁻⁹, and the least-squares integration of an exact gradient |
| `OpticsInverse.TheTransportMapPutsTheSourcesPowerWhereTheTargetWantsIt` | a bright square receives its share from uniform and Gaussian sources; the map is monotone; a smooth target converges |
| `OpticsInverse.SnellsLawInVectorFormRefractsAndReflectsTotally` | Snell's law, total internal reflection |
| `OpticsInverse.AUniformTargetGivesAUniformlyLitScreenByRefractionAndByReflection` | a plate and a mirror designed for an even screen light it within 15% |
| `OpticsDemonstrations.ARefractiveTypographyProjectsAReadableResonant` | demonstration A: NCC > 0.85, contrast > 8, the ledger closes, the report's sections |
| `OpticsDemonstrations.ATiltedSunMovesTheWordAsGeometryPredicts` | the image moves by L·tan δ |
| `OpticsDemonstrations.BGrayscaleImagesAreReproducedWithMeasuredImprovement` | the portrait; the grey levels' order; energy within the ledger |
| `OpticsDemonstrations.BGrayscaleBeatsBinaryAndResolutionAndRaysAreCompared` | the three comparisons |
| `OpticsDemonstrations.CAReflectiveSurfaceWritesAWordWithItsReflectivityLosses` | specular reflection of the flat mirror; the coating's absorption; every watt accounted for |
| `OpticsDemonstrations.CCoatingsDifferInReflectanceAndColour` | aluminium, steel and gold |
| `OpticsDemonstrations.TheSameWordByRefractionAndByReflection` | the plate against the mirror |
| `OpticsDemonstrations.SlopeAndSagLimitsAreAppliedAndReportedAndADesignCanBeCancelled` | the slope limit applied, the sag checked, both reported; progress to 1; cancellation |
| `OpticsDemonstrations.DesignSpecificationsRoundTripAndBadOnesAreRefused` | the format, and refused specifications |
| `OpticsConvergence.ThePoissonSolverIsSecondOrderInTheGridSpacing` | the solve of a known field: error ∝ h^2.00 from 16 to 128 cells a side |
| `OpticsConvergence.TheTransportMapConvergesInItsIterationsAndUnderRefinement` | the residual falls from 0.36 to about 0.03 (the push-forward's floor), the dual rises, the map converges as cells^-1.04 |
| `OpticsConvergence.ADesignDoesNotGetWorseWithMoreCorrectionsOrAFinerGrid` | A's NCC with 0 and 2 correction rounds, and on a 24-cell grid (`docs/optics/VERIFICATION.md`) |

The tests run at preview fidelity. Set `RESONANT_OPTICS_OUTPUT` to a folder to keep every
design's pictures and report.

## Limitations

The report states these:
- Geometric optics of incoherent light only (`docs/optics/OPTICAL_ENGINE.md`).
- The map and the surface are computed for the source's central direction and its mean
  wavelength. The sun's extent and a broad spectrum blur the image; the forward trace
  shows by how much.
- A continuous surface cannot keep a dark cell completely dark between bright ones. The
  contrast reached is measured, not assumed. For a target that is not convex (a ring,
  separated spots) the transport itself is discontinuous, and the surface approximates
  it (`docs/optics/SPATIAL_AND_BEAM_SHAPING.md`).
- The normals are integrated in the least-squares sense. The surface's slope residual is
  reported, and the forward trace measures what the integrated surface does.
- A slope limit acts on the wanted normals. The integrated surface can exceed it
  slightly, and the report says whether it is met. The sag limit is checked, not
  enforced.
- Refractive designs need a collimated source. The light enters the plate's flat back
  face. A mirror also takes a point source (phase 3). Extended sources other than the sun
  are for later phases.
- Fresnel losses and the coating's angle dependence are not in the design model. The
  forward trace includes them, and the correction rounds compensate part of them.
- Manufacturing is out of scope (RES-COPT-009).

## References

- M. Jacobs, F. Léger, "A fast approach to optimal transport: the back-and-forth method",
  *Numerische Mathematik* 146, 513–544 (2020).
- Y. Brenier, "Polar factorization and monotone rearrangement of vector-valued
  functions", *Comm. Pure Appl. Math.* 44, 375–417 (1991).
- Y. Schwartzburg, R. Testuz, A. Tagliasacchi, M. Pauly, "High-contrast computational
  caustic design", *ACM Trans. Graph.* 33(4), 74 (2014).
- Y. Yue, K. Iwasaki, B.-Y. Chen, Y. Dobashi, T. Nishita, "Poisson-based continuous
  surface generation for goal-based caustics", *ACM Trans. Graph.* 33(3), 31 (2014).
- Z. Wang, A. C. Bovik, H. R. Sheikh, E. P. Simoncelli, "Image quality assessment: from
  error visibility to structural similarity", *IEEE Trans. Image Process.* 13(4),
  600–612 (2004).
- W3C, *Scalable Vector Graphics (SVG) 1.1*, Appendix F.6, elliptical arc implementation
  notes.
