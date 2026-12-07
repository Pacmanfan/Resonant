# How LumaForge calculates

This page explains the optics behind LumaForge: the ideas a design rests on, how each result is
calculated, what is established physics and what is approximation or assumption, what is not
modelled, and where the methods come from. The other guide pages say what to do; this one
says why the numbers are what they are.

LumaForge implements no optics of its own. Every ray, material, source, target, design and
measure comes from RESONANT's shared optical engine (`src/core/optics`,
[docs/optics/OPTICAL_ENGINE.md](../optics/OPTICAL_ENGINE.md)). LumaForge composes the engine's
problems from your choices and presents what the engine calculates.

## The ideas

- **Light as rays.** While the details of a picture are much larger than the wavelength of
  light times the distance over the size of the optic's patch that forms them, light travels
  in straight lines between surfaces and can be followed as rays. This is geometric optics.
- **Bending light.** At a boundary between two materials a ray refracts (Snell's law,
  n₁ sin θ₁ = n₂ sin θ₂) and partly reflects (the Fresnel equations). A mirror reflects it at
  the angle it arrived. A curved surface bends each ray by the slope where it crosses, so a
  surface with the right slopes everywhere sends each part of a beam to a chosen place.
- **A clear optic only moves light.** It creates no light: the picture's bright parts are made by
  taking light from where the picture is dark. A picture's total power is the power through the
  optic less the reflections and absorption, and no part can be brighter than the light can be
  gathered onto it.
- **The light's size limits the detail.** Light that arrives from a range of directions (the
  sun's disc, a lamp's emitter) still arrives from that range after any passive optic: its
  étendue is conserved. Each point of a picture is therefore a small image of the source, which
  sets the finest detail and the highest concentration (Nonimaging Optics, below).
- **Design is the inverse problem.** A forward simulation answers "what does this optic do?".
  A design answers "which optic does this?" for a target picture. LumaForge solves the inverse
  problem, then checks the answer with the forward simulation it would have been judged by
  anyway.

## How each result is calculated

**The target.** Text is drawn by the engine's stroke font, pictures are read by its image
readers (PNG, JPEG, BMP, SVG), patterns and custom definitions are drawn by it, then adjusted by
LumaForge's recorded steps. The result is a distribution of relative irradiance on a grid over
the projection surface ([Your target](TARGETS.md)).

**The forward simulation.** The engine's tracer emits rays from the source, each with an equal
share of the power, drawn from the source's positions, directions and spectrum
([Choosing the light](LIGHTS.md)). Each ray goes to the nearest surface. At a boundary it
splits into a reflected and a transmitted branch with the Fresnel power fractions (averaged over
polarization), or is totally reflected beyond the critical angle; a metal reflects by its
complex index and absorbs the rest; inside a material the power falls by Beer-Lambert
absorption. A branch ends when it reaches the projection surface, leaves the scene, or falls
below a power threshold, and every watt is counted in the energy ledger (on the surface,
reflected, absorbed, escaped, truncated), which closes. The irradiance on the surface is the
power of the rays arriving in each cell divided by the cell's area. The rays are split into
fixed blocks with their own random streams, so a simulation gives the same result on any number
of threads.

**The design.** The engine's inverse caustic design ([Calculating the design](DESIGN.md)):

1. *Where each part of the light should go.* The light arriving on the optic and the target are
   two distributions of power. The transport map that moves the first onto the second at the
   least total squared distance is the gradient of a convex function (Brenier's theorem); the
   engine computes it with the back-and-forth method of Jacobs and Léger, which also guarantees
   a map that does not fold.
2. *The surface that sends it there.* For each point of the optic, the vector form of Snell's law
   (or the law of reflection for a mirror) gives the surface normal that sends the arriving ray
   to its assigned target point. The normals give the surface's slopes, and the heights are their
   least-squares integral (a Poisson equation with Neumann boundary conditions). A normal field
   from a transport map is integrable only approximately; the remaining slope mismatch is
   reported.
3. *Correction rounds.* The shaped surface is traced. Where the traced picture has too little or
   too much light, the next round asks for correspondingly more or less, which compensates what
   the design model leaves out (the Fresnel losses, the sun's size, the slope mismatch). The round
   that scores best on the goal's weighting is kept.
4. *The independent check.* The designed optic is put into the scene and traced again with other
   rays by the same forward simulation as any other optic. Every result of the design is from
   this trace, never from the solver's own prediction.

**The measures.** The traced picture is compared with the target: the normalized
cross-correlation (similarity), the structural similarity index of Wang et al., the root mean
square error and PSNR, the share of the light in the picture, contrast, edge width, coverage,
uniformity, placement and the regional errors of grey targets. A verdict needs several measures
to agree ([Calculating the design](DESIGN.md)).

**Studies.** Sweeps, the robustness analysis and the colour analysis trace the designed optic
again with one thing changed: the distance, the sun's angle, the wavelength, the material,
small errors of placement and manufacture ([Advanced functions](ADVANCED.md)).

**The physical object.** The shaped face becomes a triangle mesh exactly through the design's
samples; the mold or master is built around it. Each solid is checked as geometry (closed,
manifold, consistently oriented, no self-intersections) and its optical faces are traced against
the design between the samples ([Making the physical object](FABRICATION.md)).

**Fabrication engineering.** A diffractive relief is judged against the limits of a process as
a device runs it, each limit nominal, demonstrated or unknown, never filled with another
machine's value. The relief as made is the design's relief with the process's limits applied
geometrically (narrow steps closed, a continuous relief averaged over the smallest feature and
rounded to the depth step, walls no steeper than the process cuts, the depth clipped) and is
propagated by the same wave optics as the design. A replica is the made relief inverted at each
mold, shrunk uniformly across and in depth, averaged over the material's corner radius and
cleared of detail below its smallest feature; its heights are propagated on the master's grid,
and its lateral scale is stated as the angles it changes (the grating equation with the period
scaled), since a thin element's efficiencies in scalar optics do not depend on its scale. A
calibration's measurements are combined conservatively (the largest of a smallest feature, the
smallest of a deepest relief) ([Fabrication engineering](FABRICATION_ENGINEERING.md)).

**Measurements.** The Laboratory analyses measured pictures with the engine's measurement
functions ([The Laboratory](LABORATORY.md)). Two pictures are registered by phase correlation:
the normalized cross-power spectrum of the two (median-subtracted, Tukey-windowed, regularized
against noise), whose peak gives the translation, refined to a fraction of a pixel by a
parabola through the logarithm of the peak and its neighbours. Diffraction orders are the
spots above a threshold, each assigned to the predicted order nearest its expected position on
a screen normal to the axis; a spot at (X, Y) on a screen at L travels along (X, Y, L)/|(X, Y,
L)|, and the grating's period along x is m λ / (s_x(m) − s_x(0)) averaged over the orders. A
beam's diameter is the ISO 11146 second-moment width D4σ = 4σ within an integration window
iterated to three times that width; a focus scan fits a parabola to the squared widths along
the axis. A reconstruction compares the registered measurement with the predicted picture by
normalized correlation, RMSE, PSNR and SSIM, with the difference map. A calibration run's
deviations are each step's measured value minus its nominal value; what the run supports
follows the artifact's rule (the narrowest step from which every wider one came out, a depth per
pass fitted through zero, the steepest wall kept within 10 %).

## Established physics, approximations, assumptions and what is not implemented

### Established physics

What LumaForge's results rest on, as standard optics states it:

- Snell's law of refraction and the law of reflection, in vector form.
- The Fresnel equations for the reflected and transmitted power, with complex refractive indices
  for metals; total internal reflection beyond the critical angle.
- Beer-Lambert absorption along a path, exp(−4πkL/λ).
- Material dispersion from published measurements (Sellmeier formulas and measured n, k tables,
  [Materials](MATERIALS.md)).
- Planck's law for the blackbody spectra of sunlight and the Gaussian-beam relation for a laser's
  far-field divergence, θ = M²λ/(πw₀).
- Conservation of energy (the energy ledger) and of étendue (the blur and concentration bounds).
- Optimal transport: Brenier's theorem and its dual formulation.

### Numerical approximations

How the calculation samples that physics; each is controlled by the quality level and reported:

- **Monte Carlo sampling.** A picture is formed by a finite number of rays (100 000 at Preview,
  1 000 000 at Design, 8 000 000 at Validation), so each cell carries noise that falls as one
  over the square root of the rays in it. The measures are computed on the noisy picture.
- **Grids.** The target and the irradiance are cells (64 × 64 to 256 × 256); the surface is a
  height field on a grid of nodes, triangulated for tracing and for fabrication. Detail finer than
  a cell is not represented.
- **The transport map** is solved on a grid to a tolerance, its push-forward estimated by
  sampling (a floor of a few percent of its own); convergence is reported.
- **Surface integration** is a least-squares fit: the slopes the surface actually has differ from
  the ones the map asked for by the reported slope mismatch.
- **Correction rounds** are a fixed number of corrections by a damped ratio of target to result,
  not a convergence to an optimum; the best round is kept, so a design is the best found, not a
  proven optimum.
- **The design wavelength.** The surface is designed at the light's mean wavelength; the forward
  simulation traces all of them.
- **Branch truncation.** Rays below a power threshold or past a number of interface events are
  dropped and counted as truncated in the ledger.

### Engineering assumptions

What a design takes as given and what a real object may not satisfy:

- The optic is made exactly as designed, with smooth, clean faces: no surface roughness,
  scattering, waviness or residual stress. The tolerance traces and the robustness analysis show
  what small errors of placement and manufacture do; they do not model a process.
- The optic is placed exactly: its distance, its tilt and the light's direction are as designed.
- Light is unpolarized at every surface (the Fresnel fractions averaged over polarization).
- Sunlight is a uniform disc of 4.65 mrad radius with a 5778 K blackbody spectrum; a lamp is an
  emitting disc with a cos^m beam and a phosphor-white LED spectrum; ambient light is uniform
  radiance over the hemisphere in front of the optic.
- Light from the sun, a laser and ambient light reaches only the optic's aperture, as if the optic
  sat in an opaque holder.
- Materials are at room temperature (about 20 °C) and homogeneous; sapphire's birefringence is
  ignored (ordinary ray); materials without published absorption are treated as clear.
- The projection surface records the irradiance arriving on it; how the surface itself scatters
  the light towards a viewer (its brightness as seen) is not modelled.
- A valid mesh is not an optically adequate surface: the printer's resolution, layer lines, the
  finish and the casting's shrinkage decide the real surface, and LumaForge does not model them.
- A diffractive relief as made models the process's stated limits, not its physics: ablation,
  exposure, development and curing are not simulated, and roughness and the heat-affected zone
  are checked against stated limits without changing the simulated relief. A replica's shrinkage
  is uniform; flow, bubbles and release layers are not modelled.

### Not implemented (future capabilities)

Listed as such in the application ([What LumaForge models](CAPABILITIES.md), the **Light models**
tab):

- wave optics for a freeform design's picture: its diffraction, interference and laser speckle
  (the scalar-wave model is computed by the engine for diffractive elements and holograms in the
  diffractive designer, the Demo Studio, the Optical Playground and Hybrid Optical Assemblies,
  `docs/optics/WAVE_OPTICS.md`);
- partially coherent propagation of sunlight through a freeform design (the Optical Playground
  sums broadband, extended light incoherently over its spectrum and its disc for diffractive
  structures);
- a Hybrid Optical Assembly with a lens before its plate on the ray route, a point source or two
  plates (the engine's tracer does not yet start from given rays);
- polarization carried through the optic, and birefringence;
- thermal effects;
- designs for curved projection surfaces, optics of two shaped faces and compound assemblies
  (simulated where they can be described, not designed);
- importing a custom projection surface mesh;
- characterized casting resins with measured dispersion (a constant-index material of your own is
  available);
- targets at several places in space designed into one optic;
- measuring instruments driven by LumaForge (cameras, spectrometers, profilometers): measurements
  arrive as files and values; rotation and magnification between a measured and a predicted
  picture are not estimated (translation only).

## What the results mean

A LumaForge projection is the irradiance that geometric optics predicts for the stated light,
material and geometry, with the sampling noise of its quality level. It is a calculated
prediction, not a guarantee: a real object differs by everything listed above as an assumption
or as not implemented, most visibly by diffraction (estimated in the **Light models** tab),
surface finish and placement. The measures say how close the prediction is to the target, not
how close a made object will be to the prediction.

## References

Optics and ray tracing:

- M. Born and E. Wolf, *Principles of Optics*, 7th ed., Cambridge University Press (1999):
  refraction, reflection, the Fresnel equations, total internal reflection, absorbing media.
- E. Hecht, *Optics*, 5th ed., Pearson (2017): the same at an introductory level.
- M. Pharr, W. Jakob and G. Humphreys, *Physically Based Rendering*, 3rd ed., Morgan Kaufmann
  (2016): Monte Carlo ray tracing and its sampling noise.
- R. Winston, J. C. Miñano and P. Benítez, *Nonimaging Optics*, Elsevier Academic Press (2005):
  étendue, its conservation and the concentration limit.
- A. E. Siegman, *Lasers*, University Science Books (1986): Gaussian beams and the beam quality M².
- J. W. Goodman, *Introduction to Fourier Optics*, 3rd ed., Roberts and Company (2005): the
  diffraction scale behind the diffraction estimate; the angular spectrum, Fresnel and
  Fraunhofer propagation, gratings and zone plates of the Demo Studio.
- D. G. Voelz, *Computational Fourier Optics: A MATLAB Tutorial*, SPIE Press (2011): the
  sampling of the Fresnel transfer function and the single-transform method, and when each is
  adequate (the engine's propagation checks).
- K. Matsushima and T. Shimobaba, Band-limited angular spectrum method for numerical
  simulation of free-space propagation in far and near fields, *Optics Express* 17,
  19662-19673 (2009): the band limit of the angular spectrum method.
- D. C. O'Shea, T. J. Suleski, A. D. Kathman and D. W. Prather, *Diffractive Optics: Design,
  Fabrication, and Test*, SPIE Press (2004): the scalar efficiencies of binary, multilevel and
  blazed gratings and zone plates.

Inverse design:

- Y. Brenier, Polar factorization and monotone rearrangement of vector-valued functions,
  *Communications on Pure and Applied Mathematics* 44, 375-417 (1991).
- M. Jacobs and F. Léger, A fast approach to optimal transport: the back-and-forth method,
  *Numerische Mathematik* 146, 513-544 (2020): the transport solver.
- Y. Schwartzburg, R. Testuz, A. Tagliasacchi and M. Pauly, High-contrast computational caustic
  design, *ACM Transactions on Graphics* 33(4), 74 (2014): optimal transport for caustic design.
- Y. Yue, K. Iwasaki, B.-Y. Chen, Y. Dobashi and T. Nishita, Poisson-based continuous surface
  generation for goal-based caustics, *ACM Transactions on Graphics* 33 (2014): the grid
  deformation the engine tried first and rejected for high-contrast targets.

Measures:

- C. D. Kuglin and D. C. Hines, The phase correlation image alignment method, *Proceedings of
  the IEEE International Conference on Cybernetics and Society*, 163-165 (1975): registration
  by phase correlation.
- ISO 11146-1:2021, Lasers and laser-related equipment — Test methods for laser beam widths,
  divergence angles and beam propagation ratios: the second-moment beam width.
- Z. Wang, A. C. Bovik, H. R. Sheikh and E. P. Simoncelli, Image quality assessment: from error
  visibility to structural similarity, *IEEE Transactions on Image Processing* 13(4), 600-612
  (2004).

Material data (each with its catalogue entry, [Materials](MATERIALS.md)): Malitson (1965) for
fused silica; Malitson and Dodge (1972) for sapphire; Sultanova, Kasarova and Nikolov (2009) for
PMMA and polycarbonate; Daimon and Masumura (2007) for water; the SCHOTT data sheets for N-BK7
and BOROFLOAT 33; Rakić (1995) for aluminium; Karlsson and Ribbing (1982) for stainless steel;
Johnson and Christy (1972) for gold.
