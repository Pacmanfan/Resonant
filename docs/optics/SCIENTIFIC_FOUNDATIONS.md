# Computational optics in Resonant: the science

**Status:** current (REQ-CHAT-20261206-008, Sculpting Light PART IX). This is the
scientific reference of the computational optics domain. It covers the physics the engine
models, the published methods it builds on, the algorithms that are Resonant's own, and what
none of them can do.

- Requirements: `docs/requirements/computational_optics.md` (RES-COPT-001..033 and
  RES-COPT-034).
- Architecture: `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md`.
- Implementation detail: the engine (`docs/optics/OPTICAL_ENGINE.md`), inverse design
  (`docs/optics/INVERSE_DESIGN.md`), several conditions and wavelengths
  (`docs/optics/MULTI_CONDITION_AND_SPECTRAL.md`), and spatial targets and beam shaping
  (`docs/optics/SPATIAL_AND_BEAM_SHAPING.md`).

## How to read this document

Every section is labelled with what kind of knowledge it states:

| Label | Meaning |
|---|---|
| **Established physics** | textbook optics, valid within the stated approximations, checked in Resonant against closed forms |
| **Published method** | a numerical method from the cited literature, implemented as published or with the stated changes |
| **Resonant-specific** | an algorithm designed for Resonant, implemented and tested here; not taken from a publication |
| **Exploratory** | implemented and tested, but beyond what the literature or Resonant's tests establish; its results are concentrations of rays to be judged with care |

| § | Topic | Label |
|---|---|---|
| 1 | Geometric optics | Established physics |
| 2 | Ray tracing | Published method |
| 3 | Reflection | Established physics |
| 4 | Refraction | Established physics |
| 5 | Fresnel equations | Established physics |
| 6 | Caustic formation | Established physics |
| 7 | Computational caustics | Published method (survey) |
| 8 | Inverse optical design | Published method, Resonant-specific loop |
| 9 | Optimal transport | Published method |
| 10 | Irradiance reconstruction | Published method |
| 11 | Chromatic dispersion | Established physics, published data |
| 12 | Multi-condition optimization | Resonant-specific |
| 13 | Three-dimensional ray distributions | Resonant-specific, exploratory |
| 14 | Beam shaping | Published method, Resonant-specific metrics |
| 15 | Numerical accuracy | Resonant-specific (measured) |
| 16 | Simulation limitations | — |

Symbols: n refractive index, k extinction coefficient, λ wavelength in vacuum, d a ray's
unit direction, N a surface's unit normal pointing against the incoming ray (d·N < 0)
unless stated, θ an angle from the normal, P power (W), E irradiance (W/m²).

## 1. Geometric optics

*Established physics.* [BW §3.1–3.2], [Hecht ch. 4–5]

When the wavelength is small against every length the light meets (apertures, radii of
curvature, the scale over which the index changes), Maxwell's equations reduce to the
eikonal equation

|∇S|² = n²(r),

whose characteristics are rays: curves along ∇S that carry energy along themselves. In a
homogeneous medium they are straight lines. At an interface they reflect and refract by
the laws of §3–§5. Power is carried along a bundle of rays and conserved between
interfaces, apart from absorption.

Resonant models **incoherent** light: the powers of different rays add, and their phases
are not kept. Every result states the model it was computed with:

> Geometric optics of incoherent light: rays with Fresnel reflection and refraction
> (unpolarized), total internal reflection, absorption in media (Beer-Lambert) and at
> metal surfaces. Not modelled: diffraction, interference, polarization transport,
> scattering, fluorescence and coherence.

Absorption in a medium of extinction coefficient k follows the Beer-Lambert law,

P(L) = P₀ e^(−αL), α = 4πk / λ.

**Where it holds.** The approximation fails where ray optics predicts infinite irradiance
(at a caustic, §6), near the edges of apertures (diffraction), and for features near the
wavelength. A designed caustic surface has features of millimetres to centimetres and
throws its light over tens of centimetres. Its irradiance pattern is therefore well
described by rays at the resolution of the target grid. The fine structure of light at a
sharp caustic (Airy fringes) is not (§6, §16).

## 2. Ray tracing

*Published method.* [Whitted 1980], [Halton 1960], [Möller and Trumbore 1997],
[Amanatides and Woo 1987]

The forward tracer is **non-sequential**. A ray goes to the nearest surface whatever order
the elements are in, as in Whitted's recursive ray tracer:

- at each boundary it splits into a reflected and a transmitted branch;
- each branch carries its Fresnel fraction of the power (§5).

A branch ends when one of these happens:

- it reaches an absorbing target;
- it escapes the scene;
- its power falls below a set fraction of its emitted ray's power;
- it exceeds a maximum number of events.

The power of a branch ended early is counted as truncated.

**Sampling.** The source emits N rays, each carrying P/N, with positions, directions and
wavelengths drawn from the source's distributions. The samples form a Halton
low-discrepancy sequence rotated by a seed. Quasi-random points cover the domain more
evenly than independent random points, so integrals over the aperture converge faster
than the Monte Carlo rate 1/√N.

**Intersections:**

| Surface | Method |
|---|---|
| planes, spheres | exact |
| triangle meshes | Möller–Trumbore, under a bounding-volume hierarchy |
| freeform height fields | a march through the field's bounds, then bisection on the Catmull-Rom bicubic surface (continuous slopes) |

Volumes are crossed voxel by voxel (Amanatides–Woo).

**Determinism.** *Resonant-specific.* A ray's samples depend only on the seed and the
ray's index. The rays are traced in a fixed number of blocks, each with its own sums,
merged in order. The result is therefore bit-identical for any number of threads.

**The energy ledger.** *Resonant-specific.* Every emitted watt is followed to where it
ends: on each target, absorbed in each medium or at each surface, escaped, truncated, or
lost to inconsistent geometry. The ledger closes to the emitted power to rounding.

## 3. Reflection

*Established physics.* [BW §1.5], [Hecht §4.3]

The law of reflection in vector form:

r = d − 2 (d·N) N.

The angle of reflection equals the angle of incidence, in the plane of incidence. A
**mirror** is a surface with a metal coating of complex index n + ik. It reflects the
fraction R given by the Fresnel equations with that index (§5) and absorbs the rest. At
normal incidence

R = ((n − 1)² + k²) / ((n + 1)² + k²).

The coatings' optical constants are published measurements:

- aluminium [Rakić 1995];
- gold [Johnson and Christy 1972];
- stainless steel [Karlsson and Ribbing 1982].

## 4. Refraction

*Established physics.* [BW §1.5], [Hecht §4.4]

Snell's law, n₁ sin θ₁ = n₂ sin θ₂, in vector form with η = n₁/n₂ and c = −d·N:

t = η d + (η c − √(1 − η²(1 − c²))) N.

When η²(1 − c²) > 1, there is no transmitted ray: **total internal reflection**. The
critical angle is θ_c = arcsin(n₂/n₁).

**The inverse problem.** Inverse design (§8) uses the same law backwards. Given the
incoming direction d_in and the wanted outgoing direction d_out, the surface normal that
refracts one into the other is

N ∝ n_in d_in − n_out d_out (refraction), N ∝ d_out − d_in (reflection).

A height field z = h(x, y) with that normal has the slopes

h_x = −N_x / N_z, h_y = −N_y / N_z.

## 5. Fresnel equations

*Established physics.* [BW §1.5.2], [Hecht §4.6]

At an interface from n₁ to n₂ (complex in general), with θ_i the angle of incidence and
θ_t the angle of refraction, the amplitude reflection coefficients are

r_s = (n₁ cos θ_i − n₂ cos θ_t) / (n₁ cos θ_i + n₂ cos θ_t),

r_p = (n₂ cos θ_i − n₁ cos θ_t) / (n₂ cos θ_i + n₁ cos θ_t).

Light is treated as **unpolarized** at every event, R = (|r_s|² + |r_p|²) / 2, and for a
dielectric T = 1 − R. Polarization is not carried from one event to the next (§16).

Consequences the tests check against closed forms:

- **R + T = 1** for each polarization.
- **Brewster's angle.** At tan θ_B = n₂/n₁, r_p = 0.
- **A clear plate.** Its incoherent transmission over all internal reflections, without
  absorption, is T = 2n / (n² + 1): 0.92 for n = 1.5. That is why a clear plate's
  efficiency in demonstrations A, B and E is about 0.9.

## 6. Caustic formation

*Established physics.* [Berry and Upstill 1980], [BW §3.2]

Map each point x of the element's aperture to the point y(x) where its ray meets the
target. Power is conserved along each ray tube, so the irradiance on the target is

E_target(y) = E_aperture(x) / |det J(x)|, J = ∂y/∂x

(each image point summing over all the aperture points that reach it). Where the map
compresses (|det J| < 1), the light concentrates. Where it folds (det J = 0), ray
optics predicts infinite irradiance. The set of such points is a **caustic**: the
envelope of the family of rays.

Catastrophe theory classifies the stable forms of caustics: the fold (a bright line),
the cusp, and higher forms. Wave optics replaces the infinity with a finite peak and
fringes, whose scale depends on the wavelength [Berry and Upstill 1980].

**How Resonant uses this.** A *designed* caustic avoids folds. The map from aperture to
target is made smooth and invertible (§9), so the light is redistributed without
crossing and the irradiance stays finite. The picture is then formed by where the map
compresses and where it stretches, not by fold lines. A natural caustic (the bright
lines of a swimming pool) is the opposite case: random folds.

## 7. Computational caustics

*Published method (survey).* Computational caustic design asks the inverse question:
which surface makes a given irradiance pattern? Five lines of work lead to the method in
Resonant:

| Work | Approach | Notes |
|---|---|---|
| [Papas et al. 2011], *Goal-based caustics* | the target decomposed into anisotropic Gaussian kernels, each made by one small curved facet | discontinuous surface of microfacets; the image is a sum of overlapping facet patches |
| [Kiser et al. 2012], *Architectural caustics* (EPFL Computer Graphics and Geometry Laboratory) | the surface geometry optimized so that its caustic forms a chosen shape; prototypes built | caustics as an architectural element |
| [Yue et al. 2014], *Poisson-based continuous surface generation* | a grid on the target deformed iteratively by Poisson equations until its cells receive the wanted power; normals integrated into a continuous surface | continuous surface; difficulty with high contrast |
| [Schwartzburg et al. 2014], *High-contrast computational caustic design* (EPFL, SIGGRAPH 2014) | an optimal transport map from the aperture to the target, then a surface whose normals realize it, optimized for integrability | continuous, high contrast, including black regions |
| [Meyron, Mérigot and Thibert 2018], *Light in power* | semi-discrete optimal transport on visibility (Laguerre) diagrams; one parameter-free algorithm for eight mirror and lens design problems | collimated and point sources, mirrors and lenses |

The underlying problem is older than computer graphics. Illumination engineers design
freeform surfaces for a prescribed irradiance by "tailoring" [Ries and Muschaweck 2002].
The design of beam-shaping reflectors and lenses has been formulated as Monge–Ampère and
optimal transport problems [Oliker 2003]. Non-imaging optics provides the étendue
arguments that bound what any such design can do [Winston, Miñano and Benítez 2005].

## 8. Inverse optical design

*Published method, Resonant-specific loop.* The parts are published; their combination,
the forward-validated correction and the report are Resonant's
(`docs/optics/INVERSE_DESIGN.md`).

1. **Target distribution.** Text, a picture, an SVG drawing, shapes, points or values,
   rasterized to a relative irradiance T on the target's grid, peak 1.
2. **Source distribution.** The source's irradiance S on the element's aperture: uniform,
   or Gaussian for a laser. A refractive design needs collimated light; a mirror also
   takes a point source.
3. **Transport map.** The L²-optimal map y = T(x) that pushes S onto T (§9), following
   [Schwartzburg et al. 2014] in using optimal transport.
4. **Surface.** For each node of the height field, the wanted outgoing direction is from
   its exit point to its assigned target point. The normal comes from the inverse
   Snell's law (§4), and the slopes from the normal. The heights are the least-squares
   fit to the slopes: a Poisson equation ∇²h = ∇·g with Neumann boundary conditions,
   solved by a discrete cosine transform. The exit points move with the heights, so
   normals and integration alternate until the heights change by less than 10⁻⁷ m.
5. **Forward validation.** *Resonant-specific.* The designed element is traced by the
   same tracer as any scene (§2), with what the design model leaves out:
   - Fresnel losses and internal reflections;
   - the sun's 0.53° disc;
   - the coating's reflectance;
   - the source's spectrum.

   Every picture Resonant shows of a design is this trace. The design model never draws
   the picture.
6. **Correction rounds.** *Resonant-specific.* The distribution given to the transport is
   multiplied by (T/R)^γ, where R is the traced result at the same total, the ratio is
   clamped to [0.25, 4] and blurred, and γ = 0.6. The design is rebuilt and traced again.
   The round with the best score is kept: by default the normalized cross-correlation,
   optionally weighted with SSIM, RMSE and efficiency.

Energy is conserved by construction: the map redistributes the power that arrives and
cannot create any. A target is a relative distribution.

## 9. Optimal transport

*Published method.* [Brenier 1991], [Villani 2009], [Caffarelli 1992],
[Jacobs and Léger 2020]

Given two densities μ (the source's power on the aperture) and ν (the target's), Monge's
problem asks for the map T with T#μ = ν that minimizes ∫|x − T(x)|² dμ. Brenier's theorem
[Brenier 1991] says the minimizer exists and is unique, and is the gradient of a convex
function: T = ∇u. Its potential solves the Monge–Ampère equation

μ(x) = ν(∇u(x)) det D²u(x).

Two properties make the L²-optimal map right for caustic design:

- **No folds.** A gradient of a convex function is monotone, so rays do not cross between
  the element and the target, and no fold caustic forms (§6).
- **Smoothness where it can be.** Caffarelli's regularity theory [Caffarelli 1992] gives a
  smooth map when the densities are positive and bounded and the target domain is convex.
  For a target that is not convex (a ring, separated spots), the map is discontinuous,
  and a continuous surface can only approximate it (§16).

**The solver.** Resonant computes the map by the back-and-forth method [Jacobs and Léger
2020]:

- gradient ascent on the dual Kantorovich functional, in the H¹ metric (one Neumann
  Poisson solve per step);
- alternating between the two potentials φ and ψ, each the c-transform of the other,
  computed by separable discrete Legendre transforms in linear time.

*Resonant-specific details:*

- an adaptive step (σ₀ = 4 / max density, raised by 1.25 or lowered by 0.8 against
  Armijo-type bounds);
- stopping when the dual functional rises by less than 10⁻⁷ (relative) over 10
  iterations, or when the push-forward's L1 distance to the target falls below 0.01;
- the best map seen is kept.

**Alternatives.** Other numerical routes to the same map include a least-squares method
for the Monge–Ampère equation [Prins et al. 2015] and semi-discrete transport on Laguerre
cells [Meyron, Mérigot and Thibert 2018]. A Poisson grid deformation [Yue et al. 2014]
was implemented first in Resonant and rejected: on high-contrast targets its cells
sheared to zero area and the iteration stalled (`docs/optics/INVERSE_DESIGN.md`).

## 10. Irradiance reconstruction

*Published method.*

**The estimator.** A target records the rays that reach it on an nx × ny grid. The
irradiance of a cell is the power of its rays over its area,

E_cell = Σ P_i / A_cell (W/m²),

a histogram (cell-average) estimate of the irradiance. Each cell also sums the squared
powers. Its relative standard error, if the rays were independent, is

σ_E / E = √(Σ P_i²) / Σ P_i,

which is about 1/√(rays in the cell) for equal powers. The Halton sequence usually does
better than that bound (§2, §15).

**Volumes.** In a volume, every ray segment adds its power times its length in each voxel
it crosses: the track-length estimator of particle transport [Lux and Koblinger 1991].
It gives:

- the fluence rate Φ = Σ P·L / V (W/m²);
- the energy density u = Σ P·L·n / (c V) (J/m³).

These are the light present in the volume, not the irradiance on a surface (§13).

**Comparing with the target.** The result is scaled to the target's total, so the measures
compare the distribution, not the power:

- normalized cross-correlation;
- RMSE as a fraction of the peak;
- PSNR;
- the structural similarity index SSIM [Wang et al. 2004];
- the share of power in the target's bright cells, and the contrast of bright against
  dark.

**Display.** A heat map shows the cells as they are (cell-centred, each value over its
whole cell). The "cinematic presentation" is a tone-mapped display of the same irradiance
in the colour of the source's spectrum. It is not a measurement, and is labelled so.

## 11. Chromatic dispersion

*Established physics, published data.* [BW §2.3, §4.7], [Malitson 1965],
[Sultanova et al. 2009], SCHOTT data sheets

**Dispersion data.** Glasses and polymers are described by the Sellmeier formula

n²(λ) = 1 + Σᵢ Bᵢ λ² / (λ² − Cᵢ),

with each material's published coefficients:

| Material | Source |
|---|---|
| fused silica | [Malitson 1965] |
| PMMA, polycarbonate | [Sultanova et al. 2009] |
| N-BK7 | the SCHOTT data sheet |
| sapphire | [Malitson and Dodge 1972] |

Metals are described by tables of n and k. A material's dispersion is summarized by its
**Abbe number**

V_d = (n_d − 1) / (n_F − n_C)

at 587.6, 486.1 and 656.3 nm. High V means low dispersion. From the catalogue's own
coefficients: fused silica 67.8, N-BK7 64.2, PMMA 53.2 and polycarbonate 27.9.

The two polymers' one-term fits give lower values than manufacturers' data sheets, which
quote about 57–58 for acrylic and about 30 for polycarbonate. The catalogue therefore
overstates both polymers' dispersion somewhat, and the coloured fringes of demonstration E
are wider than a data-sheet material would give. The glasses' values agree with their data
sheets.

**Tracing.** Each ray carries one wavelength and refracts by that wavelength's index.
Broadband sources (a 5778 K blackbody for the sun, LED spectra) draw each ray's wavelength
from their spectrum.

**Colour.** A spectral result becomes a colour picture through the CIE 1931 colour-matching
functions (the analytic fit of [Wyman, Sloan and Shirley 2013]) and the sRGB transform
(IEC 61966-2-1).

**Lateral colour.** *Resonant-specific derivation, checked against an independent
prediction.* A caustic surface is designed at one wavelength. At another, each refracting
face bends the light by a slightly different angle. To first order, a point moved across
by Δx = x_screen − x_plate is displaced by about Δx · Δn / (n − 1). The coloured fringes
therefore scale as 1/V, are small for a picture the element's own size, and vanish for a
mirror. Demonstration E checks this order: lateral colour below 2 mm for fused silica and
above 2 mm for polycarbonate. Refractive dispersion shifts copies of one picture; it
never makes different pictures at different wavelengths.

## 12. Multi-condition optimization

*Resonant-specific* (`docs/optics/MULTI_CONDITION_AND_SPECTRAL.md`).

**What one surface cannot do.** A smooth surface sends each point's light one way for a
given incidence. Tilt the light by δ and the whole picture moves, by about L·δ at
distance L, and distorts; it is not replaced by another picture. Resonant's tests show
this (`OpticsDemonstrations.ATiltedSunMovesTheWordAsGeometryPredicts`). One continuous
surface therefore cannot hold unrelated pictures for different directions.

**The method.** The aperture is divided into bands, one per condition, along the axis in
which the conditions differ. Their widths are in proportion to the conditions' weights.

- Under condition k, band k draws picture k on the screen.
- The other bands throw their pictures aside by about L (tan θ_k − tan θ_j). What
  still reaches the screen is cross-talk.
- **Joint correction.** Every round traces the assembled element under every condition,
  then corrects each band by its own picture's ratio to its target, cross-talk included
  (§8).

**The bound.** Each point is blurred by the source's angular diameter 2α. A window of
width S must also be narrower than the throw between conditions. So a picture holds at
most about Δtan θ / (2α) resolvable cells across: 29 for the sun with 15° between
positions. Each picture also gets only its band's share of the light.

What is reported:

- the separation matrix (each picture correlated with every target);
- the transitions between conditions;
- the seam steps.

## 13. Three-dimensional ray distributions

*Resonant-specific, exploratory* (`docs/optics/SPATIAL_AND_BEAM_SHAPING.md`).

**The method.** Light is sent to places in space instead of one screen: points at several
depths, a focal line, points on a helix, planes at different depths. The aperture is
shared among the targets in tiles with areas in proportion to their weights:

- a point's tile is a lens zone focusing on it;
- a line's tile sends equal lengths of the line equal areas of the tile, the
  geometric-optics counterpart of an axicon's focal line;
- a plane's tile is a complete caustic design (§8).

The tiles are joined on one grid. A constant per tile, chosen by least squares, best
matches their heights at the seams, and the steps that remain are reported.

**How it is measured:**

- probes at each point, and before and after it along its beam;
- probes along each line;
- the energy density in a volume (§10);
- the irradiance on each plane against its distribution.

**What it is not.** A set of concentrations at chosen depths is not a three-dimensional
image. Between and beyond them, the same light is spread out and would light anything
placed there. The label "exploratory" marks that no publication or test establishes how
far such a design generalizes. Its results are reported as concentrations of rays.

## 14. Beam shaping

*Published method, Resonant-specific metrics.* [Dickey 2014], [Oliker 2003]

A refractive beam shaper redistributes a beam, typically a laser's Gaussian, into a
prescribed profile such as a uniform rectangle (a "flat top"). In geometric optics this is
the same mapping problem as a caustic (§8, §9):

- the source density is the Gaussian, I(r) ∝ exp(−2r²/w²);
- the target density is the flat top;
- the surface realizes the transport map between them.

Beam-shaping practice [Dickey 2014] notes the conditions this needs:

- a beam large enough for geometric optics to hold;
- alignment of the shaper to its beam;
- a profile that keeps the edge roll-off allowed by diffraction.

**Metrics.** *Resonant-specific.* Over the target region, inset by whole cells at its edge,
`analyseBeam` reports:

- uniformity 1 − σ/μ, minimum over maximum, and minimum over mean;
- the rms and maximum deviation from the wanted shape;
- the optical efficiency;
- the power outside the region;
- an upper bound on the sampling noise.

The unmodified beam is measured the same way.

**Sensitivity sweeps** trace the design again with one parameter changed: the beam's
direction, angular extent, position, the target distance, the relief's scale, the index,
the wavelength and the ray count. They show how quickly a beam shaper degrades. For
demonstration H at standard fidelity, the uniformity falls from 0.98 to 0.64 with a 1°
tilt of the beam.

## 15. Numerical accuracy

*Resonant-specific (measured).*

**Verified against closed forms.** Each of these is a test in the suite
(`docs/optics/OPTICAL_ENGINE.md` § Verification):

- the law of reflection and Snell's law;
- the critical angle and Brewster's angle;
- the Fresnel equations, R + T = 1, and metal reflectance;
- the published indices at the d line;
- the inverse-square and cos³θ law of a point source;
- a slab's transmission 2n/(n² + 1);
- Beer-Lambert absorption;
- a plano-convex lens's back focal length;
- a biconvex lens's energy-density peak;
- a prism's dispersion (to 10⁻⁹ rad);
- spectral band powers summing to the total;
- bit-identical results across thread counts.

**Sampling.** The fidelity presets set the ray count and the grids:

| Preset | Rays | Target grid | Design grid | Iterations |
|---|---|---|---|---|
| preview | 10⁵ | 64² | 65² | 20 |
| standard | 10⁶ | 128² | 129² | 40 |
| high | 8 × 10⁶ | 256² | 257² | 80 |

Each irradiance cell reports its relative error bound (§10). Preview runs are for
exploring, and their metrics are coarser. The demonstrations' checked ranges hold at
preview fidelity. The figures quoted in the phase documents are at standard fidelity.

**Discretization.**

- **Integration.** The design's surface is a least-squares integration of the wanted
  slopes. Its residual is reported, and the forward trace measures what the integrated
  surface actually does.
- **Transport.** The push-forward's L1 distance has a floor of a few percent from its
  own sampling, so convergence is judged by the dual functional (§9).
- **Interpolation.** The height field is a Catmull-Rom bicubic. Its overshoot between
  nodes (up to 9/32 of the node range) is accounted for in the intersection bounds.

**Systematic differences, stated rather than corrected.** Catalogue glass indices are
relative to air, and the ambient air (n = 1.00028) is applied on top. The index ratio at a
glass–air face is therefore about 3·10⁻⁴ below the catalogue's, below every other
modelling error here.

## 16. Simulation limitations

- **No wave optics.** There is no diffraction, interference, polarization transport,
  coherence, speckle, scattering or fluorescence. A laser is traced as incoherent rays.
  Caustic fold lines have no Airy fringes. The edge sharpness of a shaped beam is not
  limited by diffraction in the model, as it is in reality.
- **An irradiance map is a concentration of rays,** not an image formed by a lens. A
  continuous surface cannot keep a dark cell completely dark between bright ones. The
  contrast reached is measured, not assumed. For targets that are not convex, the
  optimal map is discontinuous and the surface approximates it.
- **What the design model leaves out.** A design is made for the source's central
  direction and mean wavelength. The sun's extent, broad spectra, Fresnel losses and
  coating angle dependence are left to the forward trace, and the correction rounds
  compensate part of them.
- **Sources and surfaces.** Refractive designs need a collimated source. Extended sources
  other than the sun are not designed for. Sources emit into the ambient medium; the sun
  has no limb darkening; a lens has no edge surface.
- **Several conditions and spatial targets** share the aperture in bands or tiles, so
  each gets only its share of the light, and seams scatter a little. Spatial designs are
  exploratory (§13).
- **Manufacturing is out of scope** (RES-COPT-009). Resonant exports the geometry (STL,
  OBJ, CSV heights) and checks sag and slope limits. It does not model machining,
  tolerances, surface roughness or material defects. A designed surface is not claimed
  to be manufacturable as is.
- **Every result is a simulation** of the stated model, and says so. None is a
  measurement.

## References

**Optics and physics**

- [BW] M. Born, E. Wolf, *Principles of Optics*, 7th ed., Cambridge University Press
  (1999).
- [Hecht] E. Hecht, *Optics*, 5th ed., Pearson (2017).
- M. V. Berry, C. Upstill, "Catastrophe optics: morphologies of caustics and their
  diffraction patterns", in *Progress in Optics* XVIII (ed. E. Wolf), North-Holland
  (1980), pp. 257–346.
- R. Winston, J. C. Miñano, P. Benítez, *Nonimaging Optics*, Elsevier Academic Press
  (2005). ISBN 978-0-12-759751-5.
- F. M. Dickey (ed.), *Laser Beam Shaping: Theory and Techniques*, 2nd ed., CRC Press
  (2014).

**Materials and colour**

- I. H. Malitson, "Interspecimen comparison of the refractive index of fused silica",
  *J. Opt. Soc. Am.* 55, 1205–1208 (1965).
- I. H. Malitson, M. J. Dodge, "Refractive index and birefringence of synthetic sapphire",
  *J. Opt. Soc. Am.* 62, 1405 (1972).
- N. Sultanova, S. Kasarova, I. Nikolov, "Dispersion properties of optical polymers",
  *Acta Physica Polonica A* 116, 585–587 (2009).
- A. D. Rakić, "Algorithm for the determination of intrinsic optical constants of metal
  films: application to aluminum", *Appl. Opt.* 34(22), 4755–4767 (1995).
  doi:10.1364/AO.34.004755.
- P. B. Johnson, R. W. Christy, "Optical constants of the noble metals", *Phys. Rev. B* 6,
  4370–4379 (1972).
- B. Karlsson, C. G. Ribbing, "Optical constants and spectral selectivity of stainless
  steel and its oxides", *J. Appl. Phys.* 53, 6340–6346 (1982).
- SCHOTT AG, *Optical Glass Data Sheets*, N-BK7.
- C. Wyman, P.-P. Sloan, P. Shirley, "Simple analytic approximations to the CIE XYZ color
  matching functions", *J. Computer Graphics Techniques* 2(2), 1–11 (2013).
- IEC 61966-2-1:1999, default RGB colour space sRGB.

**Ray tracing and sampling**

- T. Whitted, "An improved illumination model for shaded display", *Commun. ACM* 23(6),
  343–349 (1980). doi:10.1145/358876.358882.
- J. H. Halton, "On the efficiency of certain quasi-random sequences of points in
  evaluating multi-dimensional integrals", *Numer. Math.* 2, 84–90 (1960).
  doi:10.1007/BF01386213.
- T. Möller, B. Trumbore, "Fast, minimum storage ray-triangle intersection", *J. Graphics
  Tools* 2(1), 21–28 (1997). doi:10.1080/10867651.1997.10487468.
- J. Amanatides, A. Woo, "A fast voxel traversal algorithm for ray tracing", Eurographics
  1987, pp. 3–10.
- I. Lux, L. Koblinger, *Monte Carlo Particle Transport Methods: Neutron and Photon
  Calculations*, CRC Press (1991).
- Z. Wang, A. C. Bovik, H. R. Sheikh, E. P. Simoncelli, "Image quality assessment: from
  error visibility to structural similarity", *IEEE Trans. Image Process.* 13(4), 600–612
  (2004).

**Computational caustics and inverse design**

- M. Papas, W. Jarosz, W. Jakob, S. Rusinkiewicz, W. Matusik, T. Weyrich, "Goal-based
  caustics", *Computer Graphics Forum* 30(2), 503–511 (2011), Eurographics 2011.
  doi:10.1111/j.1467-8659.2011.01876.x.
- T. Kiser, M. Eigensatz, M. M. Nguyen, P. Bompas, M. Pauly, "Architectural caustics —
  controlling light with geometry", in *Advances in Architectural Geometry 2012*,
  Springer, Vienna, pp. 91–106. doi:10.1007/978-3-7091-1251-9_7.
- Y. Yue, K. Iwasaki, B.-Y. Chen, Y. Dobashi, T. Nishita, "Poisson-based continuous surface
  generation for goal-based caustics", *ACM Trans. Graph.* 33(3), 31 (2014).
- Y. Schwartzburg, R. Testuz, A. Tagliasacchi, M. Pauly, "High-contrast computational
  caustic design", *ACM Trans. Graph.* 33(4), 74 (2014), SIGGRAPH 2014.
- J. Meyron, Q. Mérigot, B. Thibert, "Light in power: a general and parameter-free
  algorithm for caustic design", *ACM Trans. Graph.* 37(6) (2018), SIGGRAPH Asia 2018.
  doi:10.1145/3272127.3275056.
- H. Ries, J. Muschaweck, "Tailored freeform optical surfaces", *J. Opt. Soc. Am. A* 19(3),
  590–595 (2002).
- V. Oliker, "Mathematical aspects of design of beam shaping surfaces in geometrical
  optics", in *Trends in Nonlinear Analysis*, Springer (2003), pp. 193–224.
  doi:10.1007/978-3-662-05281-5_4.

**Optimal transport**

- Y. Brenier, "Polar factorization and monotone rearrangement of vector-valued
  functions", *Comm. Pure Appl. Math.* 44, 375–417 (1991).
- L. A. Caffarelli, "The regularity of mappings with a convex potential", *J. Amer. Math.
  Soc.* 5, 99–104 (1992).
- C. Villani, *Optimal Transport: Old and New*, Grundlehren der mathematischen
  Wissenschaften 338, Springer (2009). doi:10.1007/978-3-540-71050-9.
- M. Jacobs, F. Léger, "A fast approach to optimal transport: the back-and-forth method",
  *Numer. Math.* 146, 513–544 (2020).
- C. R. Prins, R. Beltman, J. H. M. ten Thije Boonkkamp, W. L. IJzerman, T. W. Tukker, "A
  least-squares method for optimal transport using the Monge–Ampère equation", *SIAM J.
  Sci. Comput.* 37(6), B937–B961 (2015). doi:10.1137/140986414.
- F. Aurenhammer, F. Hoffmann, B. Aronov, "Minkowski-type theorems and least-squares
  clustering", *Algorithmica* 20, 61–76 (1998).
