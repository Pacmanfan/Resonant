# LumaForge optical engineering: audit, architecture and plan (Prompt 2)

**Request:** REQ-CHAT-20261206-021 (LumaForge Prompt 2, "Computational Optical Design, Diffractive
Engineering & Microfabrication", section 31 Phase 0)
**Decision:** ADR-000338 (builds on ADR-000336 and ADR-000337)
**Requirements:** RES-WOPT-001..014 (`docs/requirements/wave_optics.md`), RES-OFAB-001..010
(`docs/requirements/optical_fabrication.md`), RES-LUMA-024..039 (`docs/requirements/lumaforge.md`)
**Phases:** REQ-CHAT-20261206-022..029
**Status:** current; each phase corrects what it finds wrong here.

## 1. Scope

LumaForge (ADR-000337, `docs/architecture/LUMAFORGE_ARCHITECTURE.md`) designs freeform refractive and
reflective optics by geometric optics on RESONANT's shared optical engine. Prompt 2 extends it to
the complete engineering cycle

    design -> simulate -> optimize -> validate manufacturability -> fabricate -> measure -> refine

for microscopic diffractive structures, computer-generated holograms and hybrid assemblies, with
fabrication processes as profiles and experiments that compare made objects with their
predictions. This document is the prompt's Phase 0, written before any of its code:
- the audit of the repository (§2) and its discrepancies with the prompt (§3);
- the architecture (§4–§8);
- the data models (§5–§7);
- the test strategy (§8);
- the plan by request (§9), with what is deliberately left for later (§10).

## 2. The audit

The prompt's section 3 lists twelve things to inspect. Each finding below was read from the code
at the start of this request (master at 9b8af16a plus the phase 8 interim commit 7fd7aa5a).

### 2.1 What exists and is reused

| Area | Where | What it gives Prompt 2 |
|---|---|---|
| Geometric optics engine | `src/core/optics` (ADR-000336, lead-owned) | One Monte Carlo tracer (Snell, Fresnel averaged over polarization, total internal reflection, complex indices for metals, Beer-Lambert, dispersion); scenes, surfaces (flat, spherical, freeform height fields), `OpticalAssembly`; sources (directional, sun, point, lamp, laser with M²); irradiance with uncertainty and the energy ledger; caustic, spatial and multi-condition inverse design; chromatic analysis; `SpectralColour` (CIE 1931 by the Wyman–Sloan–Shirley fit); image, SVG and font readers; `ImageMetrics` (NCC, SSIM, RMSE, PSNR); fidelity statements; jobs. Preserved unchanged; the original LumaForge workflows keep using it. |
| Material catalogue | `optics/OpticalMaterialData`, `OpticalMedium` | Cited dispersion (Sellmeier, n-k tables) for glasses, polymers, water, sapphire, metals; `OpticalMedium::constant` for a user's constant index. Material profiles (§6.3) refer to it. |
| Exact electromagnetic solvers | `src/core/electromagnetics` | `LayeredMedia`/`ObliqueLayers`: exact transfer matrices, TE/TM at oblique incidence, for thin-film colour (demo I). `Yee`/`EmFullWave`: FDTD with a 2D TM mode, a rigorous reference for selected grating cases. `OpticalResonator`: paraxial Hermite-Gaussian modes, cross-checking the Gaussian beam. |
| Fourier transform | `src/core/dsp/Spectrum.h` | `dsp::fft`, a radix-2 1D transform, too narrow for wave optics. The new `dsp/FourierTransform` (§4.2) adds arbitrary-size, 2D and threaded transforms beside it. |
| Threads, GPU | `src/core/compute` (`ThreadPool`, `CudaRuntime` with a stub) | Data-parallel loops for the FFT and the propagators; the place a cuFFT path would go. |
| Optimization | `src/core/optimization` (sweep, Nelder–Mead, L-BFGS with finite-difference gradients, differential evolution, NSGA-II, Bayesian) | Few-parameter problems: grating period, depth and duty cycle; zone-plate levels; process parameters. Not for 10⁴–10⁶ phase pixels (§4.5). |
| Colour maps | `src/core/visualization/ColorMap` | Sequential maps for intensity, and the cyclic `phase-circle` (isoluminant OKLab) for phase maps. |
| Physical geometry | `src/core/fabrication` (ADR-000337) | Solids and molds from plain height functions (`ReliefSolid`, `FabricationGeometry`), mesh validation, STL, OBJ, PLY and 3MF writers (`MeshExport`). Microstructure reliefs (§6.2) build on them. |
| Archive, serialization | `src/core/archive` (stored ZIP), `foundation` migrations | The `.lumaforge` package and its schema migrations; version 2 (§7.1) is a migration step. |
| Laboratory | `src/core/laboratory` | Conventions reused: provenance (measured or synthetic), content fingerprints of linked revisions (`Sha256`), import reports that list every issue, CSV import (`LabImport`), scalar comparison with uncertainties (E_n, `Validation`). |
| Physical-output safety | `src/core/experiments/Safety` | The pattern any future machine integration must follow (`OutputAuthorization`, emergency stop). Nothing in this milestone drives a machine. |
| Demonstration conventions | `src/core/demo` (`DemoSequence`, `VerificationCriterion`, `VerificationResult`) | Data types for demonstration definitions and verification. LumaForge's Demo Studio (§7.5) uses them. |
| LumaForge | `src/lumaforge/{model,app,automation,main}` | A Qt-free model, the six-stage workflow, `LumaForgeService` (55 JSON operations by name; `kServiceApiVersion` 1) with its gRPC transport (`--serve`, `--automation`), the `.lumaforge` package (schema 1), preferences, the example library verified by `examples.check` (`examples/lumaforge`), the capability matrix, `PropagationModels` declaring wave optics unavailable, the numerical studies window, the guide, and the bundle with its launcher and package checks. |
| Process | `AGENTS.md`, `scripts/` | Requests, claims, work records, evidence, t2 runs, the completion gate, `tools/check_layering.py` (one-way dependencies and unique file names), the test manifest. Every phase follows them. |

### 2.2 What is missing

- **Wave optics.** No complex field, propagation, diffraction, interference, grating equation,
  zone plate, hologram, vortex or partial coherence exists anywhere in the core. The capability
  matrix and `PropagationModels` say so.
- **An FFT of arbitrary size or in two dimensions.**
- **Inverse design with analytic gradients for large phase maps.**
- **Fabrication processes, devices, process feasibility, microstructure reliefs (binary or
  multilevel), height-map and level-bitmap export, replication chains with shrinkage, jobs,
  process calibration.**
- **Material profiles with provenance classes and versions.** The catalogue has cited data,
  but no "manufacturer" or "measured by us" classes, no fabrication properties and no user
  versions.
- **Source profiles.** These are sources with coherence, polarization, a beam profile and a
  provenance class (idealized, manufacturer or characterized).
- **Optical measurement analysis.** This means registration, background, diffraction orders,
  beam profiles and focal position on images.
- **Physical experiment records, a laboratory window, a Demo Studio in LumaForge, an Optical
  Playground, and a multi-kind project.**

### 2.3 What is extended

- **`LumaForgeService`.** New operation groups (§7.4). The transport carries them unchanged.
- **The project package.** Schema 2 with a migration (§7.1).
- **`PropagationModels` and the capability matrix.** The scalar-wave model becomes available
  with its validity; hybrid couplings are listed.
- **The home screen.** The six creation choices (§7.2).
- **The example gallery.** It gains the Demo Studio tab.
- **The bundle.** `share/lumaforge/demos`, its package check and validation.
- **The guide.** New pages (§7.6).

### 2.4 What stays isolated

- **The tracer and the existing engine files.** They are not changed by this work. Tracer
  needs go to the engine's owner as path requests (§10.2).
- **`src/core/fabrication`.** It stays domain-free: no optics include (the rule of
  ADR-000337). Optical consequences of fabrication are computed in LumaForge's model (§6.5).
- **LumaForge.** It still includes nothing from `src/app` or `src/hardware`, and nothing
  includes LumaForge.
- **The experiment framework (`src/core/experiments`).** It is not bent to optical coupons
  (ADR-000338 alternatives).
- **The existing LumaForge workflows, examples and API.** They are unchanged. The
  `freeform` kind is the version-1 project.

### 2.5 Architectural changes and their ADRs

All of Prompt 2's architecture is decided in ADR-000338:
- wave optics in the engine;
- the FFT;
- the scalar model and its limits;
- inverse design;
- the fabrication libraries;
- no execution;
- schema 2;
- the application;
- the Demo Studio;
- the phases.

A phase that has to depart from it records a new ADR. Examples: a GPU path, a vector solver, a
tracer change, a different FFT.

### 2.6 Too large for one increment

The prompt says so itself (sections 8.2, 31 and 33). These are planned as separate steps or
left as interfaces (§10):
- the full set of hologram algorithms (Gerchberg–Saxton first);
- three-dimensional hologram targets;
- partially coherent propagation of extended sources at large grids;
- GPU acceleration;
- machine drivers and direct execution;
- camera integration;
- vector electromagnetics;
- full-colour holography.

## 3. Discrepancies between the prompt and the repository

The repository's architecture is followed (the prompt's section 3 asks for that):

1. **"Extend the existing automation/protobuf API."**
   - LumaForge has its own `LumaForgeService`: operations by name with JSON payloads, served
     in-process to the GUI and over gRPC by `--serve`.
   - The new operations are added to it, and the gRPC contract
     (`proto/resonant/v1/lumaforge`) is unchanged.
   - RESONANT's `OpticsService` (the lead's) is a separate adapter of the same engine. It may
     expose wave optics later.
2. **"The existing Demo Studio and demonstration infrastructure."**
   - RESONANT's Demo Studio executes in `src/app` (DemoController, recordings, narration).
     LumaForge must not include that.
   - The nine demonstrations are therefore LumaForge Demo Studio projects. They follow
     RESONANT's conventions and use `core/demo`'s verification types, and they run from the
     application and headless (`--run-demo`).
3. **"Expand the existing material library."**
   - The published catalogue is the engine's (lead-owned). It gains entries only through its
     owner, with citations.
   - Prompt 2's material profiles (provenance classes, versions, fabrication properties, custom
     dispersion) are a new layer that refers to it.
   - Tracing a custom dispersive material needs `OpticalMedium` to accept a dispersion model.
     That is requested from the owner (§10.2); until then the tracer takes a profile's index at
     the design wavelength, and says so.
4. **"Preserve and extend the geometric optics engine."**
   - It is preserved. Its extensions are the lead's (REQ-CHAT-20261206-002..010).
   - Multiple observation planes and extended sources already exist (`SpatialDesign`,
     `OpticalSource`).
5. **"Experiment" in LumaForge.**
   - Prompt 1's "experiment workspace" is numerical studies of a design.
   - Prompt 2's experiments are physical: a coupon, a process, measurements.
   - They get distinct names and windows ("Numerical experiments" and "Laboratory").
6. **Demo G in Prompt 1 and Prompt 2.**
   - The example `one-object-two-images` is a geometric two-condition caustic.
   - Prompt 2's demo G is a diffractive structure reconstructing two images under two
     illumination conditions.
   - Both remain; the guide explains the difference.
7. **"Material and process characterization ... a 20 W 1064 nm fiber laser."**
   - The machine's spot size, pulse duration and achievable resolution are unknown until
     characterized.
   - The profile records them as unknown. Feasibility against it reports "insufficient
     characterization data" until a calibration fills them, never a guess.

## 4. The optical engines

### 4.1 Boundaries

    src/core/optics  (one physics domain, ADR-000336)
      geometric:  Tracer, OpticalScene, OpticalSource, OpticalMedium, Irradiance, CausticDesign, ...
      wave:       WaveField, WavePropagation, WaveSources, DiffractiveStructure, GratingOptics,
                  ZonePlate, Hologram, WaveDesign, StructuralColour, OpticalMeasurement
      coupling:   HybridOptics  (uses both; states each coupling's assumptions)
    src/core/dsp/FourierTransform   (domain-free infrastructure)
    src/core/fabrication            (domain-free: processes, reliefs, feasibility, jobs, calibration)
    src/lumaforge/model             (composes both into projects; optical consequences of fabrication)

The wave components never trace rays. The tracer never propagates fields. `HybridOptics` is the
only place they meet, and each of its couplings declares:
- what it transfers (power and direction, or a complex field);
- which approximation it makes;
- when it is invalid.

Every result carries a model statement:
- the model: geometric, scalar wave, or hybrid;
- the method: angular spectrum, Fresnel transfer function, Fresnel single-FFT, Fraunhofer, or a
  named coupling;
- the approximations: thin element, paraxial, scalar, unpolarized;
- the numerical diagnostics (§4.3).

The application labels every view with it.

### 4.2 Data model of the wave engine

- **`WaveField`**: an `nx × ny` grid of `std::complex<double>`, with:
  - pitch `dx, dy` [m] and the plane's origin and frame;
  - vacuum wavelength λ₀ [m] and the medium's index n;
  - amplitude units √(W/m²), so the plane's power is Σ|U|² dx dy.

  Operations: power, resample, crop and pad (explicit, with the energy they keep), and
  intensity and phase maps. `PolarizedField` holds two such components (Jones x, y) for
  polarization-aware components.
- **`FourierTransform`** (`src/core/dsp`): `FftPlan1D(n)` handles any n by mixed radix (2, 3, 4,
  5) with Bluestein's chirp-z for other factors. `FftPlan2D(nx, ny)` is a row–column transform
  over `ThreadPool` and is deterministic: each row is computed by one thread in a fixed order.
  Forward and inverse are unnormalized and normalized respectively, documented. Plans and
  scratch buffers are cached per size.
- **`Propagation`**:
  - inputs: a request (distance z, method or "recommend", output pitch where the method allows
    it, padding policy, accept-unreliable flag);
  - outputs: a result (the field, the model statement, diagnostics, timing).

  Methods:
  - angular spectrum, band-limited after Matsushima & Shimobaba (2009);
  - Fresnel transfer function;
  - Fresnel single FFT (impulse response, with the output pitch scaled to λz/(N dx));
  - Fraunhofer;
  - lens Fourier transform (a field at a lens's back focal plane).
- **`WaveSource`**:
  - plane and tilted plane waves, Gaussian beams (waist, position, M² as an equivalent embedded
    Gaussian, stated), Laguerre–Gaussian LG_pℓ, vortex phase exp(iℓφ), apertures (rectangle,
    disc, slit, an image mask);
  - spectral samples with weights for broadband light;
  - for partially coherent light, a set of mutually incoherent fields: points of an extended
    source and spectral samples, whose intensities sum.

  `fromOpticalSource` maps an engine source where the mapping is physical: a laser gives a
  Gaussian; a directional source gives a plane wave over its aperture; the sun gives incoherent
  plane waves over its disc with its spectrum. Otherwise it refuses with the reason.

### 4.3 Numerical policy (RES-WOPT-005)

Before a propagation the engine computes:
- the Fresnel number N_F = a²/(λz);
- the sampling conditions of the method:
  - the angular-spectrum transfer function is free of aliasing for z ≤ z_max = N dx² /
    (λ√(1−(λ/(2dx))²)) or else band-limited;
  - the Fresnel transfer function for dx ≥ λz/L;
  - the impulse response for dx ≤ λz/L;
- the phase gradient of the input field against the Nyquist limit (|∇φ| ≤ π/dx);
- the guard band against wrap-around (the field's support plus the spread λz/(2dx));
- the memory of the padded grid.

It recommends the method that satisfies them and refuses an unreliable request with the failed
condition and the change that fixes it. Examples: "pad to 2048 × 2048", "reduce the pitch to
2.1 µm". It computes the request only if the caller accepts a result marked unreliable. The
result reports:
- power before and after, with the fraction lost to the window or the band limit;
- the maximum phase step;
- the guard ratio;
- the precision (double).

### 4.4 Validation references (RES-WOPT-014, prompt §29)

| Test | Reference | Tolerance (stated in the test) |
|---|---|---|
| FFT | Direct DFT for sizes 1–257, primes, 2ᵃ3ᵇ5ᶜ; Parseval | ≤ 1e-12 relative |
| Gaussian beam | w(z) = w₀√(1+(z/z_R)²), Gouy phase, curvature | width ≤ 0.5 %, phase ≤ 0.01 rad |
| Rectangular and circular apertures, far field | sinc² and Airy patterns, first zeros at λz/a and 1.22 λz/D | zero positions ≤ one sample |
| Fresnel diffraction of a slit or edge | Fresnel integrals C, S | ≤ 1 % of the peak |
| Grating orders | d(sin θ_m − sin θ_i) = mλ, several λ, d, θ_i, m | angle ≤ 1e-9 rad (analytic); FFT peak within one sample |
| Grating efficiencies | Binary π-phase: 4/(m²π²); sinusoidal: J_m²(Δφ/2); blazed: sinc²; N-level: sinc²(1/N) | ≤ 1e-3 absolute |
| Zone plate | f = r₁²/λ; orders f/m; axial maximum from propagation | focal position ≤ 1 % or one axial step |
| Vortex | Winding 2πℓ around the core; dark core; LG ring radius w√(ℓ/2) | winding exact; radius ≤ 2 % |
| Beam shaping | Energy accounting (efficiency + spill + losses = 1); target uniformity | closure ≤ 1e-9 |
| Holograms | GS error decreasing over iterations; reproducible bit for bit for a seed; reconstruction NCC above stated floors | stated per test |
| Thin-film colour | `ObliqueLayers` against the Airy formula | ≤ 1e-9 |

### 4.5 Inverse design (RES-WOPT-011, prompt §14)

The pipeline, as an interface `WaveDesignProblem`:
1. Targets: intensity at planes, spots, beam profiles; each with a condition (λ, incidence angle,
   observation plane, polarization).
2. The source per condition.
3. Constraints: phase levels, maximum depth, minimum feature, material.
4. The model: chosen by §4.3.
5. An initial structure: random or analytic phase (a lens, a grating, a ramp).
6. A forward simulation.
7. The error.
8. An algorithm behind `WaveDesignAlgorithm`:
   - Gerchberg–Saxton and the iterative Fourier transform with amplitude freedom;
   - gradient descent or L-BFGS on the phase with the analytic adjoint gradient (one forward
     and one backward propagation per condition);
   - few-parameter problems through the core optimization engine.
9. The fabrication constraints: projection onto levels and feature sizes.
10. A re-simulation.
11. A report (§4.6).

**Independent validation.** The final structure is converted to its relief, back to phase, and
propagated with a finer grid and its own sampling check. The reported metrics come from this
propagation, never from the optimizer's last iterate.

*As delivered for one condition (phase 3):*
- `optics/WaveDesign` has the problem (the incident field, the target on the output grid, the
  signal region, the levels) in the Fourier-lens and Fresnel geometries, and the built-in shapes.
- The algorithms are Gerchberg-Saxton with amplitude freedom and the adjoint-gradient L-BFGS
  behind `WaveDesignAlgorithm`, and both in turn.
- The projection onto levels is refined there, with the continuous result reported beside it.
- The independent validation makes each cell a flat pixel of 3, 5 or 7 samples, pads the window
  an odd number of times, propagates by the engine's own transform with its checks, and keeps
  the energy ledger.
- The few-parameter route through the core optimization engine, maximum depth and minimum
  feature as optimization constraints, and several conditions are not part of phase 3.
  Feasibility judges the finished relief instead (§6.4).

### 4.6 Holograms (RES-WOPT-010)

- **`HologramTarget`**: an image (grayscale, binary, text or logo through the engine's readers),
  spot sets, intensity distributions, profiles, and planes at given distances.
- **`HologramSpec`**: Fourier or Fresnel; phase-only, amplitude or complex encoding; size, pitch,
  λ, distance; quantization.
- **The algorithms.** Gerchberg–Saxton in phase 4, with random phase seeding (a seeded
  generator, reproducible). Phase retrieval and multi-plane optimization follow behind the same
  interface.
- **`ReconstructionReport`**:
  - NMSE, NCC and SSIM (`ImageMetrics`);
  - uniformity in the target region;
  - diffraction efficiency into the signal window and energy outside it;
  - speckle contrast σ/⟨I⟩ in flat regions;
  - sensitivities: the reconstruction at λ ± Δλ, z ± Δz, and a depth error ε of the relief.

*As delivered (phase 4):*
- `optics/Hologram` is the inverse-design problem of `WaveDesign` with a picture as its target.
  `HologramPicture` and `hologramTarget` place the picture on the output grid; the caller reads
  or draws the picture (LumaForge's `model/HologramPictures`, through the shared target
  pipeline). There is no separate `HologramTarget` or `HologramSpec` type: the problem is
  `WaveDesignProblem`, and the encoding and settings are `HologramSettings`.
- The encodings are phase (an algorithm of `WaveDesign`), complex and amplitude (the `direct`
  algorithm: the complex hologram carried back once, scaled to |t| ≤ 1; an amplitude
  hologram's picture off axis, clear of its twin). Hybrid input-output and multi-plane are
  listed in `hologramAlgorithms()` as not available.
- The reconstruction report is `WaveDesignValidation`, from an independent propagation with
  flat pixels and the energy ledger (now with what an absorbing element absorbs): the
  efficiency, RMS error, correlation, uniformity, share outside and speckle contrast. SSIM is
  not reported. `reconstructHologram` takes another wavelength, distance, depth and incidence;
  `hologramSensitivity` sweeps one of them.

### 4.7 Hybrid optics (RES-WOPT-012, prompt §9)

`HybridAssembly` = `OpticalAssembly` (geometric components) + diffractive layers attached to a
component face. Each layer has a `DiffractiveStructure`, its material and its model. Two
couplings come first:

1. **Grating on a surface met by rays (incoherent).**
   - The tracer brings rays to the face.
   - Each ray is replaced by one ray per propagating order. The order's direction comes from the
     local grating vector (k_t' = k_t + m K) and its scalar efficiency from the local profile.
   - Tracing continues.
   - Valid for a slowly varying period (many periods across a ray's footprint), with no
     coherence between rays.
2. **Coherent beam on a diffractive element.**
   - A laser source's field reaches the element (a Gaussian through any refractive optics by
     ABCD where paraxial; otherwise refused).
   - It is multiplied by the element's transmission and propagated by the wave engine.
   - The result is either a field at an observation plane, or rays drawn from its local
     spatial frequencies (the local plane-wave decomposition, stated).

Phase and coherence are never invented for incoherent rays. A coupling outside its validity
refuses with the reason.

*As built (phase 5, REQ-CHAT-20261206-026):* `optics/HybridOptics`.
- Coupling 1 does not replace rays inside the tracer: the engine's tracer cannot start from
  given rays. Instead, collimated light meeting a flat diffractive face becomes, order by order
  and wavelength by wavelength, new collimated engine sources (`OpticalSource`). The tracer
  carries them through the scene beyond the face (`traceBeyondFace`). This is exact for
  collimated light on a uniform grating, and it is refused for a point source or light that has
  already crossed a lens.
- Coupling 2 carries the Gaussian by ABCD through thin lenses before the element, and propagates
  through ideal thin lenses after it (their paraxial phase and aperture, refused when the grid
  cannot sample the lens).

LumaForge's `HybridBench` holds one plate and the engine's real lens elements on one axis. It
compares each order's spot with the paraxial prediction and, for a laser, the two routes with
each other.

### 4.8 Colour from structure (RES-WOPT-013)

The colour of a surface patch under an illuminant comes from summing, over the spectrum,
the power each wavelength sends towards the observer:
- the grating's orders, with their efficiencies, within the viewing solid angle;
- or a thin film's reflectance (`ObliqueLayers`).

The CIE 1931 functions of `SpectralColour` turn that sum into XYZ and sRGB. Pigment
(absorption colour from a material's k) is reported separately, so that structural colour is
distinguishable.

*As built (phase 5, REQ-CHAT-20261206-026):* `optics/StructuralColour`. It sums the grating's
orders over the source's and viewer's cones (discs in direction cosines), with the scalar
efficiencies and the coating's Fresnel reflectance. The pigment beside it is a Lambertian
reflector with the structure's response at the design angles, the same from every angle. The
thin film is LumaForge's `ColourDesign`, built on the engine's layered-media solution: free-standing
only, since that solution takes no substrate half-space. Broadband and extended light in the wave
engine is `optics/BroadbandWave` (mutually incoherent plane waves over the spectrum and the
disc, with the coherence length and width). Several conditions are `optics/WaveConditions`.

### 4.9 Performance

- **CPU.** CPU first and threaded: 2D FFTs parallel over rows; propagation kernels cached per
  (size, pitch, λ, z).
- **Progressive results.** The Playground computes a preview grid (256²) then the full grid,
  on a job with cancellation. Memory is checked before allocation (16 bytes per sample, times
  2–3 buffers).
- **GPU.** A GPU path (cuFFT via `compute/CudaRuntime`) is optional. When added, it is tested
  against the CPU reference within a stated tolerance (ADR to be written then).
- **Timings.** Each phase records the timings of its demos in its work record.

## 5. Diffractive structures (prompt §7)

`DiffractiveStructure` is a tree of parameterized primitives. Each primitive evaluates a local
**phase** (or relief depth) and **amplitude** at a point and reports its local period and
orientation (for hybrid coupling and feasibility). Combinators: sum of phases (modulo 2π),
product of transmissions, masked regions. The primitives:

| # | Primitive | Parameters |
|---|---|---|
| 1–3 | Linear, radial, concentric grating | period, orientation or centre, duty cycle, depth |
| 4–5 | Crossed and 2D periodic grating | two grating vectors, unit-cell profile |
| 6–7 | Variable-period and variable-orientation grating | period(x, y), angle(x, y) as fields or expressions |
| 8 | Blazed grating | period, blaze order, depth for the design λ |
| 9–11 | Binary, multilevel and continuous phase relief | levels, depth per level, profile |
| 12–13 | Fresnel zone plate (phase or amplitude, binary or multilevel) | λ, f, aperture, zone count, levels |
| 14 | Spatially varying phase map | a phase grid with pitch (from a design) |
| 15 | Composite | children and combinators |
| 16 | Computer-generated hologram | a `Hologram` result |

**Conversions.** Phase to relief and back by Δφ = (2π/λ)(n_s − n_e) h for transmission and
Δφ = (4π/λ) n_e h cos θ_i for reflection. With levels, quantization is to L levels with the
quantization's efficiency reported.

**Thin-element validity.** The structure is checked for period ≫ λ (a warning below 5 λ, unreliable
below 2 λ) and aspect ratio. A structure below these limits is still computed and marked, and the
guide explains why.

## 6. Fabrication, materials and characterization

### 6.1 Process and device profiles (RES-OFAB-002)

A `ProcessProfile` holds:
- id, version, technology family (one of the nine families of prompt §11.1), type;
- supported material ids;
- limits: minimum feature width, spacing and depth; maximum depth; positioning accuracy;
  depth repeatability; roughness Ra; working area;
- output formats, calibration status, limitations, and measured performance.

Every numeric limit is a `ProfileValue {value, unit, basis: nominal | demonstrated | unknown,
source, date}`.

A `DeviceProfile` holds:
- a process id;
- a coordinate system (origin, axes, units);
- the working area, motion and command capabilities;
- parameter ranges (for lasers: wavelength, average power, pulse duration, repetition rate,
  pulse energy, spot size, scan speed, hatch, focus, passes, strategy);
- output formats;
- a calibration reference;
- safety requirements as text.

Built-in profiles are generic family templates, with values marked nominal and taken from
cited typical ranges, or unknown. The 20 W 1064 nm fiber laser is one user-editable device
profile with its unknowns unknown. Profiles are JSON, versioned, stored in the user library and
copied into a project that uses them, so the project stays reproducible.

### 6.2 Microstructure geometry and export (RES-OFAB-006, -007)

These live in `src/core/fabrication` and are domain-free.
- **`MicroRelief`**:
  - a height grid with pitch and extent, and its levels (binary, L-level, continuous);
  - optionally placed on a macroscopic height function (hybrid geometry: the relief added
    along the macroscopic surface's normal);
  - inspection: the smallest feature (connected-component widths per level), maximum depth,
    slope and continuity, and the export resolution against the smallest feature.
- **`ReliefExport`**:
  - 16-bit PNG height maps with a JSON sidecar (pitch, depth scale, units, levels), CSV grids,
    and one bitmap per level (lithography masks, layered laser passes);
  - meshes through `MeshExport` (STL, 3MF, OBJ, PLY) using the existing solids.

  Nothing is quantized beyond the requested levels and pitch, and any resampling is reported
  with its maximum height error.
- **`Replication`**:
  - the direct negative mold, and master → secondary mold → replica;
  - each with linear shrinkage per material, corner rounding (a radius by the mold material's
    resolvable feature), a draft and undercut check, and a high-frequency fidelity limit;
  - warnings with locations.

### 6.3 Material profiles (RES-OFAB-003)

`optics/MaterialProfile`:
- id, version, provenance class (generic, manufacturer, measured) with source, date and
  conditions;
- optical data: a catalogue reference or a dispersion model (constant, Cauchy, Sellmeier, n-k
  table) with its validity range;
- absorption, reflectivity, transmission, density, thermal properties (conductivity,
  expansion, maximum service temperature), surface properties (roughness, coatings) and
  fabrication compatibility (by process family).

Built-ins cover:
- air, water, optical glass, borosilicate, fused silica, PMMA and polycarbonate (the
  catalogue);
- aluminium, silver, gold and stainless steel (the catalogue where present);
- generic optical resins, photoresists and replication silicones and polyurethanes, marked
  generic with their sources.

A generic resin is labelled "not an optical-grade specification" wherever it is used.

### 6.4 Feasibility (RES-OFAB-004, -005)

The analysis is split in two:
- `fabrication/ProcessFeasibility` checks geometry against a process: each check, the three
  resolutions, the classification and its reasons, and alternative processes from the library;
- the LumaForge model's `FabricationAssessment` adds the optical side.

The optical side:
1. Build the as-made relief: the minimum feature filtered, depth errors and rounding applied,
   levels quantized, shrinkage applied.
2. Simulate it with the same wave model.
3. Report the ideal against the as-made performance (efficiency, NCC, focal spot) as the
   expected optical degradation.

Classifications:

| Classification | When |
|---|---|
| Feasible | Every check passes on demonstrated or nominal values. |
| Feasible with reduced performance | Every check passes, with a stated optical loss. |
| Experimental | It depends on values beyond the demonstrated ones. |
| Not supported | A hard limit fails. |
| Insufficient characterization data | A needed value is unknown. |

Fabrication-aware design re-runs the inverse design with the process's constraints and shows both.

### 6.5 Jobs (RES-OFAB-008)

`fabrication/FabricationJob`:
- a job from a relief and a device profile: layers or passes, hatching per level within the
  working area, parameters from the profile or a calibration;
- a preview (paths, time estimate);
- a preflight: unknown parameters, out-of-range values, area, format;
- export to the device's validated format.

The initial formats are generic: a JSON job description and per-level bitmaps or vector
hatches as SVG/DXF-like polylines. There is no execute function. A future driver would live in
`src/hardware` behind an authorization like `OutputAuthorization`, with interlocks.

### 6.6 Calibration and measurement (RES-OFAB-009, -010)

- **`fabrication/ProcessCalibration`**: test artifacts as reliefs (linear and crossed gratings
  of known periods, depth steps, position crosses, repeated features, roughness patches,
  reference elements). A calibration run records the actual parameters and the measured
  deviations (period error, depth, position, feature width). Fitting updates the profile's
  `demonstrated` values, with a new revision; the previous revision is kept.
- **`optics/OpticalMeasurement`**:
  - image analysis: registration by phase correlation via the FFT, background subtraction,
    normalization, contrast, the 2D power spectrum, peak finding with sub-pixel centroids,
    diffraction-order assignment from the grating equation and the camera geometry, D4σ beam
    widths, focal position from a z-stack, and the reconstruction's NCC and SSIM against the
    prediction, with error maps;
  - inputs: images (`ImageFile`), CSV grids (the laboratory's import with its report) and
    manual values.

  Synthetic test measurements are labelled synthetic.

### 6.7 As built (phase 6, REQ-CHAT-20261206-027)

The shared libraries (Qt-free; `src/core/fabrication` includes no physics domain):
- **`fabrication/DeviceProfile`**: device profiles as above, each parameter a value and a
  maximum with its basis and source; `reviseDevice` makes the next version with the previous
  one in the history (an unchanged profile makes none); `effectiveProcess` replaces the
  device-determined limits of a process (the spot → smallest feature and gap, positioning,
  working area) by the device's own values, **unknown** when it states none, with a statement
  each. Templates: the 20 W 1064 nm fiber laser (wavelength and maximum power stated, nothing
  else) and empty UV-laser, photolithography and two-photon profiles.
- **`fabrication/ProcessFeasibility`** extended: the ten family templates (resin printing and
  replication casting added); minimum depth, positioning, depth repeatability, roughness, the
  heat-affected zone, type, output formats, calibration status and the device and material it
  was characterized on. The secondary checks (minimum depth; repeatability against a tenth of
  the depth; positioning against a fifth of the narrowest feature; the heat-affected zone against
  half the narrowest gap; roughness against what the caller tolerates; the material) are judged
  only where the profile states them and listed in `unstated` otherwise, so an incomplete custom
  profile is not made insufficient by limits nobody asked about.
- **`optics/MaterialProfile`**: a catalogue reference or an own dispersion (never both), the
  physical values, the processes and roles it suits, its cure shrinkage; `materialForDevice`
  sets aside the values measured on another device. A constant medium at the wavelength serves
  an own dispersion (an `OpticalMedium` from a dispersion model is a need of the engine, §10.2).
- **`fabrication/Replication`**: as §6.2 without hybrid geometry; the copy is a relief on a
  scaled grid; `precompensate` scales the part by the inverse shrinkage. Undercuts cannot exist
  in a height map and are stated so.
- **`fabrication/FabricationJob`**: subtractive, additive or lithographic layers; the raster
  hatch aligned with the relief's cells (alternating direction per layer); the preflight with
  pass, fail, unknown, warning and info; exports `lumaforge-job-json`, `svg-hatch`,
  `png-layers`, `png-height-map`, `csv-height-grid`, `stl`, `3mf`, each with the job's JSON.
  There is no execute function.
- **`fabrication/ProcessCalibration`**: six artifacts (line-width, gap and depth-per-pass
  ladders, a level staircase, a period ladder, a slope wedge) sized for the process and device;
  calibration profiles of one device, process and material with revisions; `applyCalibration`
  sets the demonstrated values from the measurements combined conservatively and refuses another
  device, process or material. Image import and the deviation analysis are phase 7 (§6.8).

LumaForge's model consumes them and adds no physics of its own:
- `FabricationEngineering`: the library assembled from the built-ins, the user's library
  folder and the project's copies (later replaces earlier by id, each with its origin); a
  process resolved on a device with its calibration; the replication route (the master made by
  the process, copied, its heights simulated on the master's grid by the design's own forward
  model); the fabrication-aware variants (fewer levels; a larger period for a grating or a
  splitter; each simulated as designed and as made, never substituted); jobs for the design or
  an artifact; calibration records.
- `FabricationOperations`: the `fabrication.*`, `replication.*`, `jobs.*` and `calibration.*`
  operations on a `FabricationContext` (the project's design, section and calibrations, the user
  folder), returning the project's new section when it changes; the service applies it.
- The project's `fabricationEngineering` section and `calibrations` (§7.1).
- `FabricationWorkspace` (app): the window, its heavy calculations in the background on a copy
  of the context through the same operations.

Fabrication-aware design does not re-run the inverse design with the process's constraints: an
inverse-designed element's variants with larger cells are designed again by the user.

### 6.8 As built (phase 7, REQ-CHAT-20261206-028)

The shared libraries (Qt-free; `optics` includes `laboratory`, never `electromagnetics`):
- **`optics/OpticalMeasurement`** (new): `MeasuredImage` imported from 8 and 16-bit PNG, PNM,
  JPEG, BMP and Radiance HDR (one channel, optional sRGB decoding, saturation counted) or a
  CSV/TSV grid with `# key: value` metadata, with its SHA-256 and provenance (`measured` or
  `synthetic`, `laboratory` conventions); `MeasuredSpectrum`, its summary and its comparison;
  `correctBackground` (border, plane, percentile, dark frame), `normalizedImage`,
  `contrastStatistics`; `registerImages` (phase correlation: median-subtracted, Tukey-windowed,
  regularized cross-power, log-parabola sub-pixel peak) and `translated`;
  `spatialFrequencies`; `findPeaks`; `analyzeOrders` (the predicted orders placed on a screen
  normal to the axis; the axis from the given zeroth order, or the placement whose detected
  shares best match the predicted efficiencies, so a blazed grating is assigned correctly; the
  period mλ/(s_x(m) − s_x(0)) and the detected shares); `beamProfile` (ISO 11146 second
  moments in an iterated 3×D4σ window); `focusFromStack` (a parabola of the squared widths);
  `compareReconstruction` (resampled to the prediction, registered, `compareImages` and
  `differenceMap`). Conventions: y up, cell i centred at i + 0.5.
- **`fabrication/ProcessCalibration`** extended: eleven artifacts (a crossed grating, a
  positioning grid, repeated posts, roughness pads and a zone plate added), each with step labels,
  what to measure and the measured unit; `CalibrationRun` (the parameters as made, each step
  measured, not measured or not come out) and its validation against the artifact;
  `analyzeDeviations` (each step's error, bias, RMS, worst, a fitted scale and offset, and the
  measurements the run supports by the artifact's rule), feeding `addMeasurements` for the
  calibration's next revision.

LumaForge's model consumes them:
- `LumaLaboratory`: experiments (`design` and `calibration` kinds) as JSON kept in the project's
  `experiments`, every change a revision with the previous state in `history`; a design
  experiment's prediction is the design's own forward simulation (`simulateDiffractive`; a
  freeform design's newest current forward simulation), its pictures kept as project files;
  measurement files kept unchanged with their SHA-256; analyses by `OpticalMeasurement`
  compared with the prediction; side-by-side comparison; Markdown and HTML reports.
- `LaboratoryOperations`: the `experiment.*`, `measurement.*` and `calibration.run|analyze|apply`
  operations on a `LaboratoryContext` (the project, read-only; the user library folder),
  returning a `LaboratoryUpdate` (the experiments, the new project files, a calibration record
  through `FabricationOperations`); the service applies it, and `recordLaboratory` applies one
  computed in the background on a copy if the project has not changed since.
- `LaboratoryWindow` (app): the Laboratory, opened from the home screen's Optical Experiment,
  Design > Laboratory and the designer's step 9; the long operations in the background on a copy
  of the project, the calibration's job steps in the Fabrication Engineering window.

## 7. The application

### 7.1 Project schema 2 (RES-LUMA-036)

    lumaforge.json  { schemaVersion: 2, kind: freeform|diffractive|hologram|hybrid,
                      design: {...kind-specific...}, sources: [...], materials: [...refs],
                      simulation: {...}, fabrication: {process, device, feasibility[], jobs[]},
                      experiments: [...], calibrations: [...refs], demo: {...}?,
                      revisions: [{id, time, summary, fingerprint}] }
    files/          phase maps (.npy-like raw float with JSON header), reliefs, exports,
                    measurements, photographs

The migration from 1 to 2 adds `kind: "freeform"`, keeps the version-1 fields where they are,
and adds empty sections. It is tested on every shipped example and on a stored version-1
project.

*As built (phase 6, REQ-CHAT-20261206-027):* the fabrication choice and the project's copies of
profiles are one section, `fabricationEngineering {devices, processes, materials, chains,
selection}`, beside `calibrations` (full calibration records, not references, so a project
reruns its assessment elsewhere). The version-1 `fabrication` section (the mold workflow) is
unchanged. Both are optional, so no schema version is added (`docs/lumaforge/PROJECT_FORMAT.md`).

### 7.2 Creation choices, workflow and windows (RES-LUMA-026)

The home screen offers six choices.
- **Refractive / Reflective Optic.** The existing six stages, unchanged.
- **Diffractive Surface, Computer-Generated Hologram and Hybrid Optical Assembly.** The
  nine-step guided workflow:
  1. Goal: grating, focus, split, image, hologram, beam shape, angle-dependent effect,
     structural colour, custom.
  2. Light source.
  3. Optical conditions (advanced controls folded).
  4. Structure, with the recommended one and why.
  5. Calculate and simulate.
  6. Fabrication process.
  7. Feasibility.
  8. Fabrication geometry.
  9. Experiment.
- **Optical Experiment.** Opens the Laboratory window.
- **Explore Optical Playground.** Opens the Playground.

*As built (phase 5, REQ-CHAT-20261206-026):* the angle-dependent goal is the two-images goal (two
angles, two wavelengths or two planes). The Hybrid Optical Assembly has its own page
(`HybridWorkspace`: the light, the components along the axis, the screen and the route) rather
than the nine steps, because an assembly is configured, not designed from a goal; its plate's
fabrication requirements come from the designer's relief.

Separate windows: the **Advanced workspace** (propagation controls, phase and frequency views,
materials, constraints, optimization, measurement analysis), the **Fabrication workspace**
(processes, devices, feasibility, geometry inspection, jobs) and the **Laboratory** (experiments,
calibration, measurements, comparisons). All forms are `.ui` files. The theme and progressive
disclosure are LumaForge's existing ones.

*As built (phase 8, REQ-CHAT-20261206-029):* the Advanced Workspace is `AdvancedWorkspace`
(Design > Advanced Workspace, Ctrl+Shift+W, and the designer's Advanced button), with nine tabs:
parameters, element, frequencies, propagation, focal region, material, fabrication limits,
optimization and measurements. Each analysis is an operation of
`lumaforge/model/DiffractiveAnalysis`, run in the background on a copy of the design. The window
computes no optics ([ADVANCED_WORKSPACE.md](../lumaforge/ADVANCED_WORKSPACE.md)).

### 7.3 Visualizations (RES-LUMA-038)

The twelve required views:
- the 3D surface and the microscopic relief: the existing `OpticalSceneView` and a relief view
  with exaggeration stated;
- incident light, the propagated wavefront, phase and intensity maps;
- diffraction orders and the focal region;
- the reconstruction;
- the fabrication geometry and its feasibility overlay;
- measured against predicted.

Every view states:
- its method;
- its units;
- normalization for intensity: relative to the peak, or W/m² when the source power is known;
- the phase range (−π..π, `phase-circle`) and the wavelength for phase.

### 7.4 Automation (RES-LUMA-037)

New `LumaForgeService` operations, each with structured results and the existing error codes,
are documented in `docs/lumaforge/API.md` and tested.

| Group | Operations | Phase |
|---|---|---|
| Wave | `wave.propagate`, `wave.recommend`, `wave.sources` | 1 |
| Diffractive | `diffractive.create`, `diffractive.grating`, `diffractive.zonePlate`, `diffractive.orders`, `diffractive.relief` | 1–2 |
| Holography | `hologram.generate`, `hologram.reconstruct` | 4 |
| Design | `inverse.design`, `inverse.validate` | 3–5 |
| Assemblies | `assembly.create`, `hybrid.simulate` | 5 |
| Sources and materials | `sources.configure`, `materials.profiles` | 1, 6 |
| Fabrication | `fabrication.processes`, `fabrication.feasibility`, `fabrication.geometry`, `fabrication.job` | 2, 6 |
| Laboratory | `measurement.import`, `measurement.analyze`, `experiment.create`, `experiment.compare`, `calibration.*` | 7 |
| Demos and reports | `demos.list`, `demos.run`, `report.export` | 1, 8 |

The GUI calls the same operations. No optical calculation exists only in the GUI.

### 7.5 The Demo Studio and the nine demonstrations (RES-LUMA-034)

Each demo lives in `examples/lumaforge/demos/<id>/` and is installed to `share/lumaforge/demos`.
It is a project with a `demo.json`, which holds:
- the explanation and objective;
- the source, structure and model;
- the views to show and the measurements to compute;
- feasibility, exports and limitations;
- acceptance criteria as `core/demo` `VerificationCriterion` entries.

`lumaforge --run-demo <id>` and `demos.run` compute the demo and write a run manifest: the
measured values, the verdicts, the model statement and the timings. Tests run every demo.

| Demo | Model | Acceptance (computed) | Phase |
|---|---|---|---|
| A Rainbow Signature | Grating orders and efficiencies over a white spectrum; reflective; colour by §4.8 | Order angles against the grating equation | 1 (feasibility 2, 6) |
| B Light Splitter | Binary or multilevel Dammann-type phase grating, optimized; Fraunhofer propagation | Spot positions and relative energies from the propagated field | 1 |
| C Flat Lens | Zone plate; angular spectrum through the focal region | Axial maximum at f within tolerance | 1 |
| F Vortex Beam | Spiral phase on a Gaussian; propagation | Winding ℓ, dark core, ring radius | 3 |
| H Sculpted Light | Inverse-designed phase for ring, rectangle, line, spots, top hat, custom | Efficiency, uniformity, NMSE against the target | 3 |
| D Hidden Message | Fourier hologram of a message under its condition; other angle or λ shown | Message NCC under its condition and lower under the other | 4 |
| E Holographic Portrait | GS phase-only hologram; Fresnel or Fourier reconstruction | Reconstruction from the phase only; NCC, efficiency | 4 |
| G Two Images, One Surface | One phase structure optimized for two incidence angles or wavelengths | Both conditions simulated on the same structure and measured | 5 |
| I Structural Color | Grating colour (orders × spectrum × CIE) and thin film; several angles | Colour follows the computed spectral response | 5 |

Each demo states whether its manufacturing route is simulated only. None is marked as
fabricated until an experiment record shows it was.

### 7.6 Documentation (RES-LUMA-039)

These are added to `docs/lumaforge` and `docs/optics`:
- the optical architecture (this document, with its user version);
- geometric versus wave optics;
- the wave propagation methods (`docs/optics/WAVE_OPTICS.md`);
- diffractive structures;
- holography;
- hybrid systems;
- inverse design;
- the fabrication process architecture, feasibility, material characterization and calibration;
- the experimental workflow;
- the automation API;
- one page per demonstration.

Each separates analytical theory, numerical approximation, simulated results, manufacturer
specifications and measured results, and gives references:
- Goodman, *Introduction to Fourier Optics*;
- Born & Wolf;
- Saleh & Teich;
- Voelz, *Computational Fourier Optics*;
- Matsushima & Shimobaba 2009;
- Gerchberg & Saxton 1972;
- Fienup 1982;
- O'Shea et al., *Diffractive Optics*;
- Dammann & Görtler 1971;
- Allen et al. 1992 (orbital angular momentum).

*As built (phase 8, REQ-CHAT-20261206-029):* the documents cite the references their methods
rest on. Saleh & Teich and Dammann & Görtler are not cited. Demonstration B's splitter is a
binary phase grating with closed-form efficiencies, not an optimized Dammann design (arbitrary
spot arrangements are the inverse design of demonstration H). The Gaussian and Laguerre-Gaussian
beams follow Siegman and Allen et al. The audit maps §30 of the prompt to the documents
(`docs/audits/lumaforge-optical-engineering-acceptance.md` §5).

## 8. Testing (prompt §29)

| Prompt | Tests | Suite |
|---|---|---|
| 29.1 gratings | `tests/core/test_wave_gratings.cpp` | core unit |
| 29.2 zone plates | `tests/core/test_wave_zone_plates.cpp` | core unit |
| 29.3 propagation | `tests/core/test_fourier_transform.cpp`, `test_wave_propagation.cpp` | core unit |
| 29.4 holograms | `tests/core/test_wave_holograms.cpp`; `tests/lumaforge/test_lumaforge_diffractive.cpp`, `test_lumaforge_diffractive_gui.cpp`; the demo D and E runs | core unit, LumaForge |
| 29.5 vortex | `tests/core/test_wave_vortex.cpp`; the demo F run | core unit, LumaForge |
| 29.6 beam shaping | `tests/core/test_wave_design.cpp`; the demo H run | core unit, LumaForge |
| 29.7 multi-condition | `tests/core/test_wave_design.cpp`, the demo G run | core unit, LumaForge |
| Diffractive structures | `tests/core/test_diffractive_structures.cpp`; `tests/lumaforge/test_lumaforge_diffractive.cpp` (designs, playground, service) | core unit, LumaForge |
| 29.8 fabrication | `tests/core/test_process_feasibility.cpp`, `test_micro_relief.cpp` (phase 2), `test_process_calibration.cpp` | core unit |
| Measurement and experiments | `tests/core/test_optical_measurement.cpp` (synthetic measurements from the wave engine, labelled synthetic), `test_process_calibration.cpp` (runs and deviations); `tests/lumaforge/test_lumaforge_laboratory.cpp`, `test_lumaforge_laboratory_gui.cpp` | core unit, LumaForge |
| Demos | `tests/lumaforge/test_lumaforge_demos.cpp` (every demo's run manifest) | LumaForge |
| GUI | `tests/lumaforge/test_lumaforge_*_gui.cpp` under xvfb | LumaForge GUI |
| 29.9 regression | The existing LumaForge, optics, fabrication and automation suites; `examples.check`; the package lane in phase 8 | t2, package |

The test files are registered in `scripts/test_manifest.json`. Tolerances are stated in each
test with their reason.

## 9. The plan

| Request | Prompt phase | Delivers | Requirements | Depends on |
|---|---|---|---|---|
| REQ-CHAT-20261206-022 | 1 Wave foundation | `dsp/FourierTransform`, `WaveField`, `WavePropagation` (angular spectrum, Fresnel, Fraunhofer, lens transform, direction spectrum, axial scan, recommendation, diagnostics), `WaveSources` (plane, Gaussian, apertures, spectra from the engine's `Spectrum`), `GratingOptics` (orders, efficiencies, crossed gratings), `ZonePlate`; LumaForge's Demo Studio (window, `--run-demo`, run manifests) with demos A, B, C; `wave.*`, `diffractive.grating`/`zonePlate`, `demos.*`; `PropagationModels` and the capability matrix updated; `docs/optics/WAVE_OPTICS.md` | RES-WOPT-001..005, -007, -008, -009 (part), -014; RES-LUMA-025, -034 (A–C), -037 (part), -038 (part) | this request |
| REQ-CHAT-20261206-023 | 2 Diffractive design | `DiffractiveStructure` primitives 1–15 and composition; phase ↔ relief; project schema 2 with its migration; the six creation choices and the Diffractive Surface workflow (steps 1–5); `fabrication/MicroRelief`, `ReliefExport`, `ProcessFeasibility` (foundation with generic family profiles); microstructure and relief views; the Optical Playground (geometric and wave); feasibility for A–C | RES-WOPT-006, -007; RES-OFAB-004 (foundation), -006; RES-LUMA-026 (part), -027, -031 (part), -035, -036 | 022 |
| REQ-CHAT-20261206-024 | 3 Phase engineering | Laguerre–Gaussian and vortex sources; `WaveDesign` (problem, algorithms, analytic gradient, constraints, independent validation); beam shaping; demos F, H | RES-WOPT-009, -011 (single condition); RES-LUMA-034 (F, H) | 023 |
| REQ-CHAT-20261206-025 | 4 Holography | `Hologram` interface, Gerchberg–Saxton (Fourier and Fresnel), reconstruction report with sensitivities; the Hologram creation choice and designer; demos D, E | RES-WOPT-010; RES-LUMA-028, -034 (D, E) | 024 |
| REQ-CHAT-20261206-026 | 5 Multi-condition and broadband | Multi-condition `WaveDesign`; broadband and partially coherent sums; `StructuralColour` (gratings and thin films); `HybridOptics` (both couplings) and the Hybrid choice; demos G, I; Playground hybrid mode | RES-WOPT-011, -012, -013; RES-LUMA-029, -034 (G, I) | 025 |
| REQ-CHAT-20261206-027 | 6 Fabrication architecture | `FabricationProcess` device and process profiles (all families; the fiber-laser profile), `optics/MaterialProfile`, `Replication`, `FabricationJob` with preflight and export, fabrication-aware design, the Fabrication workspace, source profiles with provenance; feasibility of every demo against the profiles | RES-OFAB-001..008; RES-LUMA-030, -031 | 026 |
| REQ-CHAT-20261206-028 | 7 Experimental validation | `ProcessCalibration`, `OpticalMeasurement`, experiment records and history, comparisons side by side, reports; the Laboratory window; the numerical-experiments relabel | RES-OFAB-009, -010; RES-LUMA-032, -033 | 027 |
| REQ-CHAT-20261206-029 | 8 Integration and release | Full regression, performance review, documentation (§7.6), all nine demos verified with every part, the bundle (`share/lumaforge/demos`), the package lane, the final acceptance audit against prompt §34 | RES-LUMA-039 and the acceptance of all | 028 |

The prompt allows phases to be reorganized when the repository's dependencies require it. The
project schema 2 and the creation choices move from phase 1 to phase 2: they carry the
diffractive designs that phase 2 introduces. Phase 1 reaches its demonstrations through the
Demo Studio window.

Each phase follows the request procedure in `AGENTS.md`:
- a work record;
- the t2 tier with its run linked;
- evidence;
- the drift, documentation and layering audits;
- the completion gate.

A phase that cannot complete something says precisely what and why, in its work record and in
`IMPLEMENTATION_STATUS.md`.

### 9.1 As delivered

- **Phase 1 (REQ-CHAT-20261206-022).** As planned: `dsp/FourierTransform` and the wave optics of
  the engine (`WaveField`, `WavePropagation` with `axialScan` and `crossSection`, `WaveSources`,
  `GratingOptics`, `ZonePlate`, `docs/optics/WAVE_OPTICS.md`); LumaForge's Demo Studio
  (`model/DemoStudio`, `app/DemoStudioWindow`, `app/DemoViewWidget`, the demonstrations in
  `examples/lumaforge-demos`, installed as `share/lumaforge/demos`), `lumaforge --run-demo`, the
  operations `wave.recommend`, `wave.propagate`, `diffractive.grating`, `diffractive.zonePlate`,
  `demos.list`, `demos.run` (`model/WaveOperations`). The propagation models keep the scalar wave
  model unavailable for a freeform design's picture (it is not used there yet) and say where it
  is used; the capability matrix states diffraction and interference as modelled for diffractive
  elements. The shortcut clashes of the main window (Ctrl+E, Ctrl+3) are resolved: the
  experiment workspace is Ctrl+Shift+E and the 3D setup Ctrl+Shift+D.
- **Phase 2 (REQ-CHAT-20261206-023).** `optics/DiffractiveStructure` with fourteen primitives
  (§5's 1–15 with the two zone plates as one primitive of four kinds; the hologram, 16, is a
  phase map from phase 4). The variable-period and variable-orientation gratings take a linear
  chirp and a bend rather than arbitrary fields or expressions; a spatially varying design is a
  phase map. `fabrication/MicroRelief`, `ReliefExport` and `ProcessFeasibility` with the eight
  generic family templates (nominal values only) and the as-made relief. LumaForge:
  `model/DiffractiveDesign` (goals, recommendation, simulation, relief, feasibility with the
  ideal and the as-made relief simulated by the same model), `model/Playground`, project schema
  2 and its migration, the operations `diffractive.*`, `fabrication.processes`,
  `fabrication.feasibility`, `playground.*`; the six creation choices on the home screen, the
  Diffractive Surface workspace (`app/DiffractiveWorkspace`) with steps 1 to 8 rather than the
  planned 1 to 5 (the process, feasibility and geometry steps use the generic templates; the
  machines' own profiles arrive with phase 6), the Optical Playground window (wave and
  geometric), and the feasibility of demonstrations A–C against every template. The tests are
  `tests/core/test_diffractive_structures.cpp`, `test_micro_relief.cpp`,
  `test_process_feasibility.cpp` (rather than `test_fabrication_processes.cpp`),
  `tests/lumaforge/test_lumaforge_diffractive.cpp` and `test_lumaforge_diffractive_gui.cpp`.
  Decisions recorded in WORK-000301: the propagation padding is sized from the field's own
  direction spectrum (the light that leaves the window within the propagated distance) rather
  than fixed; a focus is sampled at eight samples a finest zone and each sample is the mean of
  the transmission over its area; scalar theory's zone-plate efficiency is quoted as the
  reference only for plates of five zones or more (fewer zones are not in its regime, and the
  statement says so); the as-made relief is compared under the same sampling, with the
  engine's sampling checks relaxed (and said to be) only for previews and comparisons.
- **Phase 3 (REQ-CHAT-20261206-024).** As planned, for one condition.
  - In the engine:
    - Laguerre-Gaussian beams in `WaveSources`;
    - the spiral phase plate as the existing radial-grating primitive (l blazed 2π sectors, a
      negative l allowed) rather than a new primitive;
    - `optics/WaveFieldAnalysis` (named so because `visualization/WaveAnalysis.cpp` exists and
      qmake needs unique basenames in one library): winding, radial profile with empty rings
      interpolated, azimuthal spectrum, centroid;
    - `optics/WaveDesign` (§4.5);
    - `lensFourierTransform` and `validateTransmitted` with `acceptUnreliable`, to mark rather
      than refuse an as-made relief whose steps reach the grid's limit.
  - In LumaForge:
    - the vortex and beam-shape goals (charge, shape, algorithm and cells in the conditions);
    - the beam shaper designed when the design is calculated and kept as a `phase-map` with
      `designKey`, the fingerprint of its problem;
    - demonstrations F and H;
    - `diffractive.algorithms`, `diffractive.design`;
    - signed `difference` views.
  - Decisions recorded in WORK-000303:
    - A spiral plate of 2 levels is refused: it sends equal light into l and −l.
    - The vortex's reference profile is the sum over the staircase's charges l(1 + qL), weighted
      sinc²(q + 1/L), not the ideal plate's Hankel transform alone.
    - The focal plane is padded until the focused beam spans enough samples.
    - The beam shaper's cells are flat pixels of 7 × 7 samples, or 5 × 5 above 160 cells. Its
      feasibility tries 7, 5 then 3 when the engine's sampling check refuses one: the light near
      the Nyquist angle does not fall steadily with the samples.
- **Phase 4 (REQ-CHAT-20261206-025).** As planned, with one plane a design.
  - In the engine: `optics/Hologram` (§4.6), `amplitudeMap` on the `phase-map` primitive for
    complex and amplitude holograms (refused as a relief), and `absorbed` in the energy ledger.
  - In LumaForge:
    - `model/HologramPictures`: six built-in pictures drawn from fixed numbers, a portrait
      among them, and image files read into the design as `values`;
    - the image and hologram goals in the diffractive workspace: picture, size, centre, type,
      plane, distance and starting phase in the conditions;
    - the Computer-Generated Hologram creation choice and `File > New Computer-Generated
      Hologram`, opening the workspace at the picture (project kind `hologram`);
    - the reconstruction, error map, convergence, energy and the sensitivities to the
      wavelength, distance and depth;
    - demonstrations D (Hidden Message) and E (Holographic Portrait), with text and file
      parameters in the Demo Studio;
    - `hologram.algorithms`, `hologram.picture`, and `diffractive.design` for holograms.
  - Decisions recorded in WORK-000305:
    - A hologram starts from a smooth quadratic phase rather than a random one: less speckle,
      no phase vortices, and pixels the engine's sampling check accepts. A random start is a
      choice.
    - The picture's size and place are shares of the reconstruction window. They stay valid
      when the light, lens or distance changes.
    - The built-in portrait is drawn procedurally, so nothing third-party is shipped.
    - Complex and amplitude holograms are masks. Their relief and feasibility are refused until
      the fabrication phase (REQ-CHAT-20261206-027).
    - A Fresnel hologram of more than 128 cells over 6 mm fails the paraxial check at every
      distance. The design says so and names the lens plane.
    - The Fresnel geometry (`WaveDesign`) refuses a distance at which the element's cells cannot
      carry the light's local spatial frequencies (the chirp and the target's reach together):
      z ≥ 2 dx ξ / (λ (1 − 2x/W)) per axis. Below it the design aliased: an off-axis message at
      1.2 m on 64 cells was designed and reconstructed with a correlation of −0.16.
    - The independent validation tries 9 samples a pixel after 3, 5 and 7: light near the
      cells' own Nyquist frequency leaves a sidelobe of about sinc²(U/2) at the grid's.
- **Phase 6 (REQ-CHAT-20261206-027).** As §6.7.
  - In the shared libraries: `fabrication/DeviceProfile`, `Replication`, `FabricationJob`,
    `ProcessCalibration`, `optics/MaterialProfile`; `ProcessFeasibility` extended.
  - In LumaForge: `model/FabricationEngineering`, `model/FabricationOperations` (the
    fabrication operations moved there from `DiffractiveOperations`), the project's
    `fabricationEngineering` section and `calibrations`, the Fabrication Engineering window
    (Design menu and the designer's step 6), `docs/lumaforge/FABRICATION_ENGINEERING.md`.
  - Decisions recorded in WORK-000308:
    - A device's undeclared parameters are unknown, and the process limits it decides (spot,
      positioning, working area) become unknown with it rather than the family's: the 20 W
      fiber laser's smallest feature is unknown until stated or measured.
    - Secondary limits are judged only where stated (otherwise listed), so the classification
      of a profile is not lowered by limits it never claimed.
    - A calibration applies only to its device, process and material; another material's is
      named and set aside.
    - The replica's heights are simulated on the master's grid and its lateral scale is reported
      as the angles it changes: a thin element's scalar efficiencies do not depend on its scale.
    - Variants never replace the design; the recommended one is the best figure as made among
      those the process makes.
    - Masks (amplitude structures, complex and amplitude holograms) remain unjudged: the
      refusal now states that LumaForge judges reliefs only, without promising a phase.
    - The library is layered built-in < user folder < project, a later profile replacing an
      earlier one by id; unreadable user files are reported, never used.
- **Phase 7 (REQ-CHAT-20261206-028).** As §6.8.
  - In the shared libraries: `optics/OpticalMeasurement` (new); `fabrication/ProcessCalibration`
    extended (five artifacts, runs, deviations).
  - In LumaForge: `model/LumaLaboratory`, `model/LaboratoryOperations`, the eleven operations, the
    project's `experiments` and their files, `LumaProjectController::recordLaboratory`, the
    Laboratory window (the home screen's Optical Experiment, Design > Laboratory, the designer's
    step 9), `FabricationWorkspace::showArtifactJob`, `docs/lumaforge/LABORATORY.md`.
  - Decisions recorded in WORK-000309:
    - "Experiment Workspace" keeps its name (the shipped example notes name it): its window and
      tooltip say *numerical* experiments; the physical ones are the Laboratory's. The home
      screen's Optical Experiment opens the Laboratory, with or without a project.
    - Experiments are JSON in the project rather than a typed model, so that a revision is the
      whole previous state and a report or a comparison reads every field; the files they cite
      are project files.
    - Nothing is displayed as predicted unless it comes from the design's forward simulation at
      the experiment's creation; a Hybrid Optical Assembly's experiment has no prediction yet and
      says so.
    - A measurement needs its provenance (`measured` or `synthetic`); every analysis of a
      synthetic file says it is not evidence of a made part. The tests' measurements are
      synthetic, computed by the engine's wave optics from the prediction.
    - Registration is a translation only; rotation and magnification are not estimated.
    - The order analysis places the axis by the predicted efficiencies when the zeroth order is
      not given: taking the strongest spot misplaced a blazed grating's axis by one order.
    - A calibration run keeps its own artifact: once a value is demonstrated the artifacts
      offered are centred on it, and a run is revised against the artifact it was made from.
- **Phase 8 (REQ-CHAT-20261206-029).** Integration and release.
  - In LumaForge:
    - `model/DiffractiveAnalysis`: the five operations `diffractive.element`, `.spectrum`,
      `.propagate`, `.focalRegion` and `materials.dispersion`;
    - `diffractiveElement`, `directionSpectrumView`, `reliefChangeView` and `reliefFromView`
      (`model/DiffractiveDesign`);
    - `demoViewFromJson` (`model/DemoStudio`);
    - the design's `target.iterations`;
    - `app/AdvancedWorkspace` with its `.ui` form;
    - `reliefDrawing` (`app/OpticalSceneView`), the 3D relief in the Advanced Workspace and the
      Playground;
    - the feasibility overlay in the designer and in Fabrication Engineering;
    - `docs/lumaforge/ADVANCED_WORKSPACE.md`;
    - the acceptance audit, `docs/audits/lumaforge-optical-engineering-acceptance.md`.
  - Decisions recorded in WORK-000310:
    - The Advanced Workspace is one window of tabs that open on demand. A tab computes when it
      is first shown, and its button recomputes.
    - Its analyses are model operations, so a script gets the same numbers. The window keeps no
      optics of its own.
    - The propagation tab passes the engine's own controls through unchanged. The engine refuses
      a request that fails a check with the remedy, unless the user accepts an unreliable result,
      which is then marked.
    - The propagated pictures show the centred part of the window beyond which the irradiance
      stays below 10⁻⁴ of the peak, and say so. The numbers are always the whole window's.
    - The inverse design's iterations are a design field, part of the design's fingerprint and
      written only when set, so that every earlier design and example keeps its text and key.
    - The 3D relief is the fabrication library's own solid of the relief (`reliefSolid`), the
      triangles an export writes, drawn from at most 200 samples a side with its height
      exaggeration stated.
    - The feasibility overlay keeps, in each shown cell, the largest change of its block with
      its sign, so that a narrow closed gap is not averaged away.
    - Found in the performance review:
      - The full calculation of the designer's default eight-level lens was refused: the angular
        spectrum's band limit at the focus removed 0.13 % of the light (the staircase's higher
        orders) at the axial scan's padding. The focal plane is now computed as the engine
        recommends, and the statements say so.
      - `lumaforge --run-demo` computed on one core and now uses the thread pool (all nine:
        115 s → 50 s).

## 10. Left for later, and risks

### 10.1 Deliberately left as interfaces

- **GPU FFT and propagation.** The CPU reference comes first.
- **Hologram algorithms.** Phase retrieval with support constraints (hybrid input-output) and
  multi-plane or 3D targets follow after Gerchberg–Saxton and the gradient method. Both are
  listed by `hologramAlgorithms()` as not available.
- **Vector electromagnetics (RCWA, full-wave).** Rigorous checks of selected cases go through
  the existing FDTD where useful.
- **Partially coherent propagation of extended sources at large grids.** Phase 5 provides it
  by incoherent sums at the sizes the demos need.
- **Machine drivers and execution, and direct camera or instrument integration.** The
  interfaces are there and nothing is executed.
- **Full-colour holography.** It is not claimed.
- **Characterized source profiles (RES-LUMA-030).** Sources are the engine's presets and a
  project's own; a source profile characterized from measurements (a measured spectrum or beam
  profile kept as a reusable source) is not made. The Laboratory imports and analyses such
  measurements but does not turn them into sources.
- **Rotation and magnification in registration.** The Laboratory registers a measured picture to
  the predicted one by translation only.

### 10.2 Needs from the shared engine (path requests to its owner)

- `OpticalMedium` built from a dispersion model, so that the tracer can trace custom resins
  with dispersion. The wave engine takes n(λ) directly.
- The tracer starting from given rays and reporting rays arriving on a face, for the hybrid
  coupling of §4.7. Without it, phase 5 couples through the engine's existing scene objects
  (each order a collimated source) and says so: a point source, a lens before the plate and a
  second plate are refused.
- A thin film on a substrate in the layered-media solution (a substrate half-space), for
  structural colour of coated films.
- A link to `docs/optics/WAVE_OPTICS.md` from `docs/optics/OPTICAL_ENGINE.md`.

### 10.3 Risks

- **Grid sizes.** A 2048² double complex field is 64 MB, and gradient design needs several.
  Memory is checked before allocation, and the demos stay at 512²–1024².
- **Scalar model limits.** Fine gratings (period < 5λ) are where scalar efficiencies err by
  tens of percent. They are marked and explained, never hidden.
- **Hologram quality.** Phase-only holograms of photographs carry speckle. It is measured and
  shown, and demo E starts at 256²–512² targets.
- **Unknown machine values.** Feasibility for the fiber-laser profile is "insufficient
  characterization data" until a calibration exists. That is the correct answer.
- **Scope.** Eight phases with a large UI surface. Each phase is a complete increment with its
  own tests and demos, so the work can stop between phases without leaving anything half-made.
