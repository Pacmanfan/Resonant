# ADR-000338: Wave optics in the shared engine, optical fabrication and characterization as shared libraries, and LumaForge as a computational optical engineering studio

**Status:** ACCEPTED
**Date:** 2026-12-07
**Requirements:**
- `docs/requirements/wave_optics.md` RES-WOPT-001..014;
- `docs/requirements/optical_fabrication.md` RES-OFAB-001..010;
- `docs/requirements/lumaforge.md` RES-LUMA-024..039.

**Request:** REQ-CHAT-20261206-021 (LumaForge Prompt 2, section 31 Phase 0). Its phases 1–8 are REQ-CHAT-20261206-022..029 and build on this decision.
**Builds on:**
- ADR-000205 (layers and domains);
- ADR-000336 (computational optics as a physics domain, one tracer);
- ADR-000337 (LumaForge, a standalone application consuming the shared engine).

## Context

The owner's second LumaForge prompt asks LumaForge to grow from freeform caustic optics into a
computational optical design and microfabrication studio covering the cycle
*design → simulate → optimize → validate manufacturability → fabricate → measure → refine*.
It asks for:
- diffraction gratings, zone plates, computer-generated holograms, beam shaping and vortex
  beams, angle- and wavelength-dependent structures and structural colour, all simulated by
  wave optics;
- hybrid assemblies of macroscopic optics and microstructures;
- fabrication processes and devices as profiles, a feasibility analyzer, microstructure geometry
  and replication, and machine jobs that are prepared but never executed;
- calibration, measurement import and analysis, and experiment records;
- nine demonstrations (A–I), an Optical Playground, a nine-step guided workflow, automation
  operations and a versioned project format.

The audit (`docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` §2) found:
- The shared optical engine is geometric only: rays, Fresnel power fractions, dispersion,
  irradiance, inverse caustic and multi-condition design, colour from spectra. There is no
  complex field, no propagation and no diffraction anywhere in it.
- The core's only Fourier transform is the radix-2 1D `dsp::fft`. No FFT library is vendored,
  and FFTW is GPL.
- The electromagnetic domain has rigorous solvers that fit other scales: Yee FDTD, exact layered
  media at oblique incidence and paraxial Hermite-Gaussian resonator modes. It has no scalar
  diffraction.
- `src/core/fabrication` derives solids and molds from plain height functions and writes meshes.
  It has no notion of a process, a device, a material's manufacturability, a microstructure or
  a job.
- Two existing frameworks do not fit optical fabrication: the experiment framework
  (`src/core/experiments`) is built on sensors, instrument channels and channel calibration;
  the laboratory (`src/core/laboratory`) imports measurement files and compares observations
  with predictions.
- The core optimization engine works through finite-difference gradients in the unit cube of
  a few variables. It suits a grating's period and depth, not the hundreds of thousands of
  phase pixels of a hologram.
- LumaForge has a single-design project of schema version 1, a six-stage workflow, the
  JSON-by-name `LumaForgeService` with its gRPC transport, an example library verified by
  `examples.check`, and a propagation-model registry that declares wave optics unavailable.
- RESONANT's Demo Studio runs in `src/app` (DemoController), which LumaForge must not include
  (ADR-000337).

## Decision

1. **Wave optics is part of the shared optical engine.** New, separately named components in
   `src/core/optics` sit beside the tracer, under the domain rules of ADR-000336:
   - `WaveField`: a complex field with its sampling, wavelength, medium and plane;
   - `WavePropagation`: angular spectrum, Fresnel and Fraunhofer, method recommendation and
     numerical diagnostics;
   - `WaveSources`;
   - `DiffractiveStructure` (primitives, composition, relief and phase);
   - `GratingOptics`;
   - `ZonePlate`;
   - `Hologram` (the CGH interface, Gerchberg–Saxton first);
   - `WaveDesign` (inverse and multi-condition design);
   - `HybridOptics` (ray–wave couplings);
   - `StructuralColour`;
   - `OpticalMeasurement`.

   LumaForge implements no wave optics of its own, exactly as it implements no tracer. Existing
   engine files are not changed by this work. Anything the tracer must gain, for example
   starting from given rays for a hybrid coupling, is requested from the engine's owner.

2. **Fourier transforms of any size in the core, without a new dependency.** A new
   `src/core/dsp/FourierTransform` adds a mixed-radix (2, 3, 4, 5) FFT with Bluestein's
   algorithm for other sizes and a two-dimensional row–column transform. It uses cached plans
   and buffers, parallelizes over `compute::ThreadPool`, and gives deterministic results on any
   number of threads. It is the CPU reference that a later GPU (cuFFT) implementation is checked
   against. Rejected alternatives:
   - FFTW is GPL;
   - a vendored pocketfft would be a new third-party component with its licence in the
     bundle, for a transform we can test fully against the direct DFT.

3. **Scalar wave optics with the thin-element approximation, stated.** Structures act as
   complex transmission or reflection functions derived from their relief. Every result names
   its model, the propagation method and the approximations, and reports where the thin-element
   or paraxial condition fails. Full vector electromagnetic simulation is out of scope (the
   prompt's section 33). The existing exact solvers (layered media at oblique incidence; Yee
   FDTD in 2D TM) are used where they are the right model: thin-film colour, and a rigorous
   reference for selected grating cases. Polarization is carried by an extensible two-component
   (Jones) field; components that are not polarization-aware say so.

4. **Inverse design with analytic gradients in the wave engine.** Hologram and phase-structure
   design iterate through the FFT (Gerchberg–Saxton, then gradient methods with the analytic
   adjoint of the propagation) behind one algorithm interface. Few-parameter problems (a
   grating's period, depth and duty cycle; a zone plate's levels) use the core optimization
   engine. Every result is validated by an independent forward propagation with its own
   sampling check, never by the optimizer's own estimate.

5. **Fabrication and characterization are shared, domain-free libraries.**
   - New files in `src/core/fabrication`:
     - `FabricationProcess`: process and device profiles; values nominal, demonstrated or
       unknown, with their source; versions;
     - `MicroRelief`: binary, multilevel and continuous reliefs on plain height grids; hybrid
       macro–micro surfaces; inspection;
     - `ReliefExport`: height maps and per-level bitmaps, with meshes through `MeshExport`;
     - `Replication`: the negative mold and the master → secondary mold chain, with shrinkage,
       rounding and demolding warnings;
     - `ProcessFeasibility`: geometry against a process, the three resolutions and the five
       classifications;
     - `FabricationJob`: preparation, preview, preflight and export; no execution path;
     - `ProcessCalibration`: artifacts, measured deviations, revisions.
   - They include no physics domain (the rule of ADR-000337). Optical consequences, such as
     the expected degradation of an as-made relief, are computed where optics and fabrication
     meet: LumaForge's model. That code moves to `src/core/coupling` if a second user appears.
   - Material profiles with provenance and versions are `optics/MaterialProfile`. They refer
     to the engine's reference catalogue or carry their own dispersion (constant, Cauchy,
     Sellmeier, tabulated n and k). Process profiles name compatible materials by id.
   - The experiment framework and its channel calibration are not reused for optical
     fabrication. They model instrument channels, which this is not.
   - The laboratory's conventions are reused: provenance labels (measured, synthetic), content
     fingerprints of linked revisions, import reports that list every issue, and the scalar
     comparison with uncertainties (E_n).

6. **No machine is driven.** Jobs are generated, previewed, preflighted and exported only. Direct
   execution would need a validated device integration in `src/hardware` with interlocks,
   enclosure and emergency stop, authorized as RESONANT's physical-output safety does
   (`experiments/Safety`). This milestone provides none, and nothing in LumaForge includes
   `src/hardware` (ADR-000337).

7. **The LumaForge project format version 2.** A project gains a `kind`, which selects its
   design section:
   - `freeform` (the existing refractive or reflective design, unchanged);
   - `diffractive`;
   - `hologram`;
   - `hybrid`.

   Kind-independent sections are added beside it: source profiles, material profile
   references, simulation settings, generated phase maps and geometry as package files,
   fabrication (process choice, feasibility reports, jobs), experiments with measurements and
   photographs, calibration references, demo configuration and a revision history. The
   migration from version 1 sets `kind: freeform` and adds empty sections, so every existing
   project and example opens unchanged. Experiments and revisions are appended, never
   overwritten.

8. **The application.** These parts are added to the existing application:
   - the home screen offers six creation choices: Refractive / Reflective Optic, Diffractive
     Surface, Computer-Generated Hologram, Hybrid Optical Assembly, Optical Experiment and
     Explore Optical Playground;
   - the diffractive kinds get a nine-step guided workflow with progressive disclosure;
   - three separate windows: an Advanced workspace, a Fabrication workspace and a Laboratory
     (physical experiments and calibration);
   - the Optical Playground, running the engine live with a preview grid first and then the
     full grid.

   The existing "Experiment workspace" of numerical studies is labelled "Numerical
   experiments" so that the two meanings of experiment are never confused. The GUI calls the
   same `LumaForgeService` operations as automation. The new operations (`wave.*`,
   `diffractive.*`, `hologram.*`, `assembly.*`, `sources.*`, `fabrication.*`, `measurement.*`,
   `experiment.*`, `calibration.*`, `demos.*`, `report.*`) travel over the existing gRPC
   transport without a contract change.

9. **LumaForge's own Demo Studio.** The nine demonstrations A–I are LumaForge projects with a
   `demo.json`, installed with the application (`share/lumaforge/demos`). That file gives the
   explanation, objective, source, structure, model, views, computed measurements, feasibility,
   exports, limitations and acceptance criteria.
   - They open from the application's Demo Studio gallery.
   - They run headless with `lumaforge --run-demo <id>` and `demos.run`, which write a run
     manifest of measured values against the acceptance criteria.
   - They follow RESONANT's demonstration conventions and use `core/demo`'s verification
     criterion and result types. RESONANT's DemoController is not used (ADR-000337).
   - A demo states whether its manufacturing route is simulated only or demonstrated by a
     recorded experiment.

10. **Phases as requests.** The work follows the prompt's phase order, one request each:
    - REQ-CHAT-20261206-022: the wave foundation and demos A, B and C;
    - REQ-CHAT-20261206-023: diffractive design and the feasibility foundation;
    - REQ-CHAT-20261206-024: phase engineering, demos F and H;
    - REQ-CHAT-20261206-025: holography, demos D and E;
    - REQ-CHAT-20261206-026: multi-condition, broadband and hybrid design, demos G and I;
    - REQ-CHAT-20261206-027: fabrication architecture;
    - REQ-CHAT-20261206-028: experimental validation;
    - REQ-CHAT-20261206-029: integration and release.

    Each demo's feasibility section starts with the phase 2 foundation and is refined by the
    phase 6 profiles. Phase 8 verifies all nine demos with every part.

## Alternatives considered

- **Wave optics inside LumaForge.** This would give a private physics engine and break
  ADR-000337 ("consume, never duplicate"). The rest of RESONANT could not use it.
- **One combined ray–wave engine.** This would change the tracer, which is shared and owned
  elsewhere, and blur the boundary the prompt asks for. A coordinator keeps both engines intact.
- **Vector electromagnetics (RCWA or FDTD) as the default model.** It is accurate at
  sub-wavelength periods, but it would be large, slow, and need its own validation (section 33).
  The scalar model with its validity stated covers the demonstrations. The existing exact
  solvers check selected cases.
- **Fabrication inside the optics domain.** It would bind processes to physics, while the
  prompt asks for the design to be independent of the machine. The domain-free library with
  the coupling in the application keeps both sides reusable.
- **Reusing the experiment framework for optical experiments.** Its sensors, channels and
  channel calibrations do not describe a fabricated coupon, a process recipe and a camera
  image. A thin adapter would hide that mismatch.
- **One "experiment" window for both meanings.** Numerical studies and physical experiments
  have different records and evidence. Separate, labelled windows keep them apart.
- **New protobuf messages for every operation.** The transport already carries
  `LumaForgeService` operations by name with structured payloads. New messages would duplicate
  the operation catalogue that is already documented and tested.
- **Running the demos through RESONANT's DemoController.** That would make LumaForge include
  `src/app`, which ADR-000337 forbids.

## Consequences

- The engine gains a wave-optics part that any RESONANT tool can use; `docs/optics/WAVE_OPTICS.md`
  documents it. The engine's owner is asked to link it from `docs/optics/OPTICAL_ENGINE.md`.
- `tools/check_layering.py` keeps `src/core/fabrication` domain-free. The new optics files fall
  under the domain rule. The name-uniqueness rule covers the new files.
- The project schema moves to version 2 with a tested migration. Version 1 files remain
  readable, and the example library is verified unchanged by `examples.check`.
- Every claim of manufacturing capability is tied to evidence: a profile value is nominal,
  demonstrated or unknown, and a demo's manufacturing route is simulated or demonstrated.
- The milestone is large. The plan
  (`docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` §9) names what is deliberately left
  as an interface:
  - GPU FFT;
  - the multi-plane and three-dimensional hologram targets beyond the first;
  - device drivers;
  - direct camera integration;
  - vector electromagnetics.
