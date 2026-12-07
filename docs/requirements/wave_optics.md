# Wave optics in the shared optical engine

**Owner of:** `RES-WOPT-001..014`
**Source:** REQ-CHAT-20261206-021 (LumaForge Prompt 2: "Computational Optical Design, Diffractive Engineering & Microfabrication"), its sections 5–10, 14, 15 and 29. Its phases 1–5 (REQ-CHAT-20261206-022..026) implement this document.
**Decisions:** ADR-000338 (builds on ADR-000336 and ADR-000337)
**Documents:** `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (audit, architecture, plan)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

The shared optical engine (`src/core/optics`, ADR-000336) traces rays: geometric optics of
incoherent light. Diffraction, interference, phase structures and holograms need the light
as a complex field. This document specifies the wave-optics part of the same engine: new,
separately named components beside the tracer, consumed by LumaForge and by any RESONANT
tool. Geometric and wave optics keep clear boundaries; where they meet, the coupling and its
assumptions are explicit.

### RES-WOPT-001 — Two engines, one boundary

Wave optics lives in the shared engine beside the ray tracer, never in an application. Every
result states the model that produced it (geometric, scalar wave by a named propagation
method, hybrid by a named coupling) with its approximations and fidelity, as the tracer's
results already do. A geometric result is never presented as a wave result.
*Verification:* review; each result type's tests check its statement.

### RES-WOPT-002 — Complex fields with their sampling

A field is a complex amplitude on a regular grid with:
- its pitch in each direction and its extent;
- its wavelength (or its spectral sample) and the medium's refractive index;
- its plane's position and orientation;
- the units of its amplitude (the square root of irradiance), so that the power on a plane
  is the sum of |U|² times the cell area.

Fields are resampled, cropped and padded explicitly; power is conserved by construction where
the physics conserves it and reported where it does not.
*Verification:* tests of power and of resampling (phase 1).

### RES-WOPT-003 — The Fourier transform

A two-dimensional FFT of any grid size (not only powers of two) serves every propagation:
a CPU reference that is multithreaded and deterministic, with reusable plans and buffers. A
GPU implementation is optional; when it exists it is checked against the CPU reference within
a stated tolerance.
*Verification:* tests against the direct DFT and of Parseval's theorem (phase 1).

### RES-WOPT-004 — Propagation methods, chosen by the physics

The engine provides:
- angular-spectrum propagation (exact for scalar waves; band-limited to avoid aliasing);
- Fresnel propagation (transfer-function and single-FFT forms);
- Fraunhofer (far-field) propagation and lens Fourier transforms.

It recommends the method from the Fresnel number, the distance, the extent and the sampling,
and states why. A caller may choose another method; the result then says which conditions it
violates.
*Verification:* tests against analytical solutions: a Gaussian beam's width and phase, the
Fresnel and Fraunhofer patterns of a slit, a rectangle and a circular aperture (phase 1).

### RES-WOPT-005 — Numerical diagnostics, never a plausible but invalid result

Each propagation checks and reports:
- the sampling against the Nyquist limit of the field's phase and of the propagation kernel;
- aliasing and wrap-around, and the padding that prevents them;
- the grid's size and the memory it needs;
- the numerical precision.

An undersampled or unreliable request is refused with the reason, or computed only when the
caller accepts a result marked as unreliable; it is never silently returned.
*Verification:* tests that undersampled requests are reported (phase 1).

### RES-WOPT-006 — Thin optical elements

A structure that modulates the light is a transmission or reflection function: amplitude,
phase or both, from a relief by
Δφ = (2π/λ)(n_structure − n_environment) h for a transmissive relief and
Δφ = (4π/λ) n_environment h cos θ for a reflective one, with binary, multilevel or
continuous levels. The thin-element approximation and its validity (features much larger
than the wavelength, depths that keep the light within the feature) are stated with every
result; where it fails, the result says so.
*Verification:* tests of the relief-to-phase conversion and of level quantization (phase 2).

### RES-WOPT-007 — Gratings

Gratings follow the grating equation d (sin θ_m − sin θ_i) = m λ for transmission, with the
reflection convention documented and used consistently, for linear, crossed and
two-dimensional periodic gratings. The engine gives:
- each propagating order's direction, and which orders are evanescent;
- the scalar diffraction efficiencies of binary, multilevel, blazed and sinusoidal profiles;
- the wavelength dependence of both.

*Verification:* tests against the grating equation for several wavelengths, periods,
incidence angles and orders, and against the closed-form efficiencies (phase 1).

### RES-WOPT-008 — Zone plates

Fresnel zone plates (binary and multilevel, amplitude or phase) are generated from their
wavelength, focal length and aperture: zone radii r_n² = n λ f + (n λ / 2)², the focal
lengths of the higher orders, the axial intensity and the focal spot. Propagating a zone
plate's field finds its focus where the analysis predicts.
*Verification:* tests of the focal position for several wavelengths, apertures, zone counts
and focal lengths (phase 1).

### RES-WOPT-009 — Sources as fields

Wave sources include plane waves and tilted plane waves, Gaussian beams, Laguerre-Gaussian
beams and vortices of a given topological charge, and finite apertures. Broadband light is
computed wavelength by wavelength and summed in intensity. Partially coherent light is a sum of
mutually incoherent fields (points of an extended source, spectral samples), stated as such.
Polarization is carried through an extensible Jones representation; a component that is not
polarization-aware says so. The engine's sources (`OpticalSource`) map onto fields where the
mapping is physical.
*Verification:* tests of each source's field and of vortex phase winding (phases 1 and 3).

### RES-WOPT-010 — Computer-generated holograms

Holograms are computed by algorithms behind one interface: Fourier and Fresnel holograms,
phase-only, amplitude and complex holograms. The first implemented and validated algorithm is
Gerchberg–Saxton (iterative Fourier transform); phase retrieval and multi-plane optimization
follow behind the same interface. Every hologram is propagated by the engine and its
reconstruction compared with its target: reconstruction error, correlation, uniformity,
efficiency, energy outside the target, speckle contrast, and the sensitivity to wavelength,
distance and fabrication error.
*Verification:* tests of convergence, reproducibility and reconstruction quality (phase 4).

### RES-WOPT-011 — Inverse design for wave optics

An inverse design takes a desired optical behaviour (an intensity at a plane, a set of spots, a
beam shape, images under several conditions), the light, the material and the geometry's
constraints, chooses a model, generates an initial structure and optimizes it with a
replaceable method. Several conditions (illumination angle, observation angle, wavelength,
polarization, distance) are optimized together and their compromises reported. Fabrication
constraints enter the optimization and the constrained design is simulated again. Every
result is evaluated by an independent forward propagation, never by the optimizer's own
estimate.
*Verification:* tests that each design improves over its initial state by forward
propagation, under each of its conditions (phases 3–5).

### RES-WOPT-012 — Hybrid ray–wave simulation

A coordinator lets the tracer and the wave engine work together on one assembly. The first
couplings are:
- a diffractive surface met by rays: each ray continues in the directions of the grating's
  propagating orders with their efficiencies;
- coherent illumination of a diffractive element: the field at the element from the
  incident beam, propagated by the wave engine, and the result returned to the assembly as
  a field or as rays.

Each coupling states its assumptions. Phase and coherence are never invented from an
incoherent ray distribution.
*Verification:* tests of energy and directions through each coupling (phase 5).

### RES-WOPT-013 — Colour from structure

The colour of a structure under broadband light is calculated from its wavelength-dependent
response (the diffraction orders or a thin-film stack) integrated with the illuminant's
spectrum and the CIE colour-matching functions, for given illumination and viewing angles.
It is never painted from a palette.
*Verification:* tests that the colour follows the grating equation and the spectrum (phase 5).

### RES-WOPT-014 — Validated against references

The wave engine is validated against analytical results and trusted references: the grating
equation, zone-plate focal lengths, Gaussian-beam propagation, the Fresnel integrals and the
Fraunhofer patterns of apertures, the vortex's phase winding and dark core, beam-shaping energy
accounting, and hologram convergence. Tolerances are stated and physically meaningful.
*Verification:* the core test suite (phases 1–5).

## Delivered

- Phase 1 (REQ-CHAT-20261206-022): RES-WOPT-001..005, -007, -008, -014 and the plane-wave,
  Gaussian, aperture and spectrum part of RES-WOPT-009 - `src/core/dsp/FourierTransform`,
  `src/core/optics/{WaveField, WavePropagation, WaveSources, GratingOptics, ZonePlate}`, tested
  against analytical references in `tests/core/test_fourier_transform.cpp`,
  `test_wave_propagation.cpp`, `test_wave_gratings.cpp`, `test_wave_zone_plates.cpp`,
  `test_wave_sources.cpp` (`docs/optics/WAVE_OPTICS.md`). RES-WOPT-006 (thin elements as
  structures) follows with the diffractive structures of phase 2.
- Phase 2 (REQ-CHAT-20261206-023): RES-WOPT-006 and the structures of RES-WOPT-007 -
  `src/core/optics/DiffractiveStructure` (fourteen primitives: linear, radial, concentric,
  crossed and two-dimensional periodic gratings, variable-period and variable-orientation
  gratings, blazed gratings, binary, multilevel and continuous reliefs, zone plates, phase maps
  and composites), sampled as a thin element's transmission with the sampling refused when it
  cannot carry the structure, quantized to levels, converted to heights both ways in
  transmission and reflection, and its phase scaled to another wavelength or material by the
  optical path; the thin-element validity stated with every result (`structureValidity`).
  `DirectionSpectrum::powerNear`. Tested in `tests/core/test_diffractive_structures.cpp`
  (the sampled gratings' exact Fourier coefficients, quantization, crossed gratings, composites,
  relief and phase, validity, every primitive's JSON round trip). Holograms as phase maps
  follow in phase 4.
- Phase 3 (REQ-CHAT-20261206-024): the Laguerre-Gaussian and vortex part of RES-WOPT-009, and
  RES-WOPT-011 for one condition.
  - `WaveSources`: Laguerre-Gaussian beams LG_p^l.
  - Spiral phase plates as the radial grating of l blazed 2π sectors, a negative l allowed.
  - `src/core/optics/WaveFieldAnalysis`: phase winding, radial profile, azimuthal (spiral)
    spectrum and centroid, read off the computed field.
  - `src/core/optics/WaveDesign`: the problem in the Fourier-lens and Fresnel geometries; the
    built-in targets (ring, rectangle, line, spots, top hat); Gerchberg-Saxton and the
    adjoint-gradient L-BFGS behind `WaveDesignAlgorithm`, and both in turn; the projection onto
    phase levels with its cost stated; and the independent validation by the engine's own lens
    or Fresnel transform, with the energy ledger. Every reported metric comes from that
    validation.
  - Tests in `tests/core/test_wave_vortex.cpp`: LG beams against the closed form, propagated
    with the Gouy phase; a spiral plate's focal plane against a Hankel-transform quadrature; a
    staircase's spiral spectrum against sinc²(q + 1/L).
  - Tests in `tests/core/test_wave_design.cpp`: the adjoint gradient against finite
    differences; each algorithm improving the independently propagated result; every shape made
    with its energy accounted for; levels; the Fresnel geometry; reproducibility.

  Several conditions at once (the rest of RES-WOPT-011) followed in phase 5.
- Phase 4 (REQ-CHAT-20261206-025): RES-WOPT-010 for one plane.
  - `src/core/optics/Hologram`: a picture placed on the output grid as the target; Fourier and
    Fresnel holograms; the phase-only encoding by Gerchberg-Saxton (the validated algorithm),
    the adjoint gradient or both, and the complex and amplitude encodings by the direct
    algorithm. Hybrid input-output and multi-plane optimization are listed behind the same
    interface as not available yet.
  - Every hologram is reconstructed by an independent propagation of its element (flat pixels,
    a padded window, the engine's transform), with the reconstruction error, correlation,
    uniformity, efficiency, light outside the picture, speckle contrast and the energy ledger
    (with what an absorbing element absorbs).
  - The sensitivities: the same element at another wavelength (its relief's optical path),
    another distance, another relief depth and another incidence.
  - `DiffractiveStructure`'s `phase-map` carries the amplitude of a complex or an amplitude
    hologram, refused as a relief.
  - Tests in `tests/core/test_wave_holograms.cpp`: the picture on the grid; convergence from a
    random phase; the reconstruction computed from the element; each encoding's energy; the
    sensitivities against λ/λ_d, |⟨e^{isφ}⟩|² and f sin θ; a Fresnel hologram at its distance;
    reproducibility; the algorithms' list.
- Phase 5 (REQ-CHAT-20261206-026): RES-WOPT-011 for several conditions, the extended and
  broadband part of RES-WOPT-009, RES-WOPT-012 and RES-WOPT-013.
  - `src/core/optics/WaveConditions`: one phase element for two to four conditions (the light's
    angle, its wavelength through the relief's optical path, the observation plane), designed by
    a joint iterative Fourier transform and a joint L-BFGS whose gradient sums each condition's
    adjoint. Every figure comes from an independent propagation under each condition. Each
    condition is also designed alone so that the compromise is measured, and each output is
    correlated with every target. The physics is stated before designing (the angle's shift, the
    depth that separates wavelengths, the depth of focus between planes); conflicts and
    unreachable tilts are refused. Polarization is stated as not a condition a scalar thin
    element can tell apart.
  - `src/core/optics/BroadbandWave`: an extended broadband source as mutually incoherent plane
    waves over its spectrum and its disc, the incoherent sum, and its coherence length and width.
  - `src/core/optics/StructuralColour`: a grating's colour (reflective or transmissive, any
    profile, any orientation) from its orders' scalar efficiencies, the coating's Fresnel
    reflectance, the source's and viewer's cones, the illuminant's spectrum and the CIE 1931
    functions; the matched pigment; the hue's change with the angle. LumaForge adds a
    free-standing thin film through the engine's layered-media solution.
  - `src/core/optics/HybridOptics`: coupling 1, a diffractive face met by collimated light,
    each order at each wavelength an engine source traced by the engine's tracer, the ledger
    closed. Coupling 2, a Gaussian by the ABCD law through an element and ideal thin lenses,
    propagated by the wave engine, returned as a field and as rays from its local spatial
    frequencies. Each coupling states its assumptions; neither invents phase or coherence.
  - Tests in `tests/core/test_wave_conditions.cpp`, `test_broadband_wave.cpp`,
    `test_structural_colour.cpp`, `test_hybrid_optics.cpp` (`docs/optics/WAVE_OPTICS.md`
    "Validation").
  - Not delivered: a point source, a lens before the face or a second face on coupling 1 (the
    tracer cannot start from given rays); a thin film on a substrate (the layered-media
    solution takes no substrate half-space); three or more conditions in LumaForge (the engine
    takes four).
