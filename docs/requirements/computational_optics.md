# Computational optics — Sculpting Light

**Owner of:** `RES-COPT-001..010`
**Source:** REQ-CHAT-20261206-001 (the "Sculpting Light" prompt: eight computational optics demonstrations). Its phases, REQ-CHAT-20261206-002..010, extend this document.
**Decisions:** ADR-000336
**Documents:** `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` (audit, architecture, plan)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

Resonant traces light from stated sources through refracting and reflecting surfaces
onto targets. It designs the surfaces that put the light where it is wanted, measures
the result and draws what it calculated. Eight demonstrations, Sculpting Light A–H,
show the capability.

### RES-COPT-001 — The audit before the engine

Before the engine is implemented, a report states, from the code and its tests:
- what the application has that the optics reuse;
- what must be extended;
- what is missing;
- the names that suggest more than is implemented.

The report gives the architecture and the plan by phase. A later phase that finds it
wrong corrects it.
*Verification:* review of `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md`.

### RES-COPT-002 — A physics domain of its own

Computational optics is the domain `src/core/optics`. It has no Qt, no OpenGL and no
other physics domain. Its mappings onto visualization, optimization and accounting
are in `src/core/coupling`. The application, Demo Studio and the automation interface
reach it only through `OpticsService`. There is no demonstration-only computation path.
*Verification:* review; `tools/check_layering.py` from the phase that adds the module (REQ-CHAT-20261206-002).

### RES-COPT-003 — Geometric optics, stated

The engine models geometric optics of incoherent light with stated wavelengths:
- refraction and reflection;
- Fresnel coefficients averaged over s and p polarization;
- total internal reflection;
- absorption by Beer–Lambert;
- complex indices for metals.

Nothing presents a result as diffraction, interference, coherent colour mixing or
polarization transport. The energy density of a ray concentration in a volume is not
presented as a three-dimensional image. Every result carries the statement of its
model.
*Verification:* review; the results' model statements are tested from REQ-CHAT-20261206-002.

### RES-COPT-004 — Forward simulation, inverse design, analysis, visualization

These are four separate capabilities, each reusable outside the demonstrations:
- **Forward simulation** takes a scene and gives rays, irradiance, fluence and the
  energy ledger. It never reads a desired distribution.
- **Inverse design** takes a scene, a target distribution and an objective, and gives
  a surface. Its last step is a forward simulation by the same tracer, and its report
  compares the two.
- **Analysis** computes metrics from forward results.
- **Visualization** draws only what a result holds.

*Verification:* review; tests from REQ-CHAT-20261206-003.

### RES-COPT-005 — Calculated, never drawn

Every projected pattern, image, focal point and intensity distribution shown by the
application, a demonstration or a video comes from the tracer. A target is shown only
labelled as the target, beside the calculated result. A capability that cannot be
implemented to the physical standard is reported as a limitation, never approximated
by a picture.
*Verification:* review; the demonstrations' tests (REQ-CHAT-20261206-007) and the video's check (REQ-CHAT-20261206-009).

### RES-COPT-006 — Every result states how it was obtained

A forward result or a design report states:
- the source, the materials with their provenance, and the wavelengths;
- the fidelity: ray count, grid resolution and design iterations;
- the seed;
- the sampling uncertainty of its irradiance;
- its energy ledger: incident, reflected, transmitted, absorbed, on target, off target
  and escaped, closed to the incident power within the stated sampling error.

The same configuration and seed give the same result for any number of threads.
*Verification:* tests from REQ-CHAT-20261206-002.

### RES-COPT-007 — Optical materials in the library

The material library has an optical property set: refractive index and extinction
coefficient as tables over frequency, each with provenance and the wavelength range it
holds for. The reference catalogue gives published dispersion data for:
- air, water, fused silica, borosilicate glass, an optical glass;
- PMMA, polycarbonate, sapphire;
- aluminium, polished stainless steel, gold.

The catalogue cites each source. A project material's optical values can be edited
like any other property.
*Verification:* tests from REQ-CHAT-20261206-002.

### RES-COPT-008 — The eight demonstrations as a series

The prompt's demonstrations A–H are Demo Studio's "Sculpting Light A–H":
- `demo-optics-a-refractive-typography`
- `demo-optics-b-grayscale-caustics`
- `demo-optics-c-reflective-caustics`
- `demo-optics-d-angular-multiplexing`
- `demo-optics-e-chromatic-caustics`
- `demo-optics-f-focal-patterns`
- `demo-optics-g-volumetric-caustics`
- `demo-optics-h-beam-shaping`

The existing demonstrations A–W keep their letters. Each optics demonstration:
- runs on its own;
- can be restored to its original configuration;
- can be run again, including its inverse design;
- runs through the GUI and the automation interface by the same service.

*Verification:* tests from REQ-CHAT-20261206-007.

### RES-COPT-009 — Manufacturing is out of scope

Fabrication planning, suppliers, procurement and the construction of devices are not
part of this capability. Designed geometry exports through the existing STL, OBJ and
STEP writers. A design's objective may bound slope, sag, curvature and deformation:
this is the interface for manufacturing constraints, and it is all there is.
*Verification:* review; tests from REQ-CHAT-20261206-003.

### RES-COPT-010 — Phases as requests, earlier results kept

The work is done in the prompt's phases, each its own request
(REQ-CHAT-20261206-002..010), in the order of the plan. A phase:
- keeps every earlier demonstration and test passing;
- corrects the architecture document where it was wrong;
- states its limitations.

The last phase checks the prompt's definition of done criterion by criterion. Each
criterion gets its evidence, or its limitation is stated.
*Verification:* review; REQ-CHAT-20261206-010.
