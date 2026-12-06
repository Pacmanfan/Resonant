# ADR-000336: Computational optics as a physics domain of its own, with one tracer for forward simulation, design validation and every view

**Status:** ACCEPTED
**Date:** 2026-12-06
**Requirements:** `docs/requirements/computational_optics.md` RES-COPT-001..010
**Request:** REQ-CHAT-20261206-001 (the "Sculpting Light" prompt, PART I and XIII); its phases REQ-CHAT-20261206-002..010 build on this decision
**Builds on:**
- ADR-000205 (layers and domains);
- ADR-000214 (the optimization framework and its adapters);
- ADR-000216 (the application services);
- ADR-000240 (demonstrations as data);
- ADR-000248 (the scientific visualization data model).

## Context

The owner asked for eight computational optics demonstrations. They cover refractive
and reflective caustics, grayscale images, angular multiplexing, chromatic effects,
focal patterns, volumetric concentration and beam shaping. Everything must come from a
reusable engine, not from images composited onto a screen.

The audit (`docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` §2) found:
- no tracer for light;
- a picking-only ray–mesh intersection;
- an acoustic specular-reflection model;
- a paraxial resonator model in electromagnetics.

The material library, jobs, the deterministic thread pool, the optimization framework,
the visualization data model, the service and automation pattern and Demo Studio are
all reusable. The core cannot read a font, an image or an SVG file, because it has no
Qt.

## Decision

1. **A domain `src/core/optics`.** It holds materials' dispersion, spectra, sources,
   rays, surfaces, elements, targets, scenes, the tracer, irradiance and fluence, the
   energy ledger, target distributions, inverse design, analysis and the workspace. It
   includes no other physics domain. Its links to visualization, optimization and
   accounting are in `src/core/coupling`. `tools/check_layering.py` gains the rule.
2. **One tracer.** The same `optics/Tracer` produces:
   - forward results;
   - the validation that ends every inverse design;
   - every drawn ray, irradiance map and volume.

   A designer's internal models (the transport map, the normals) are reported as
   intermediate quantities, never as the result.
3. **Geometric optics, stated.**
   - The light is incoherent, with stated wavelengths.
   - Fresnel coefficients are averaged over polarization.
   - Metals are described by their complex index.
   - Absorption follows Beer–Lambert.

   No result claims diffraction, interference or coherent mixing.
4. **Materials in the library.** `PhysicsDomain::Optical` adds `refractiveIndex` and
   `extinctionCoefficient` as tables over frequency. The published dispersion models
   are a reference catalogue in `optics/OpticalMaterialData`: they generate the
   tables and cite their sources.
5. **Inverse design by stages**, each a tested unit:
   - a transport map: a Poisson-based continuous map, or a semi-discrete assignment for
     point targets;
   - normals from Snell's law or the law of reflection;
   - least-squares height integration, alternated with the normals;
   - regularization and bounds (the manufacturing interface);
   - forward validation.

   Multi-condition and spectral designs refine the height field with the optimization
   framework's L-BFGS-B over a smooth forward model of the same tracer.
6. **Files the core reads.** Fonts, images and SVG files are read in the core by
   vendored single-file libraries:
   - `stb_truetype` (public domain / MIT);
   - `stb_image` (public domain / MIT);
   - `nanosvg` (zlib).

   Their licences go into the bundle. A font for text targets is vendored with its
   licence. The GUI and the automation interface reach the same readers.
7. **One service.** `OpticsService` is the only entry: the GUI, Demo Studio, the
   protobuf adapter, Python and MCP all call it. Designs and forward runs are jobs with
   progress and cancellation.
8. **The demonstrations are a series of their own.** They are "Sculpting Light A–H"
   (`demo-optics-a-…` to `demo-optics-h-…`), so the existing A–W keep their letters.
   The flagship video is a ninth sequence recorded by the existing recorder.
9. **Manufacturing is out of scope.** Geometry exports through the existing writers,
   and slope, sag and curvature bounds are the only manufacturing interface.

## Alternatives considered

- **Extending the acoustic reflector model.** It traces one specular bounce of sound on
  four geometries. Light needs refraction, multiple interfaces, losses, spectra and
  millions of rays. Extending it would mix two physics in one module.
- **Optics inside `electromagnetics`.** That domain owns Maxwell solvers and antennas.
  Geometric optics has its own approximations and validity, and putting it there would
  blur which results are full-wave.
- **A ray-tracing library** (Embree, OptiX, OSPRay). These are rendering-oriented, with
  no Fresnel energy accounting or dispersion, and they would add a large dependency.
  The scenes here hold a few surfaces, so a BVH for mesh targets suffices.
  GPU acceleration stays an option behind the same interface (`compute`).
- **Rasterizing text and images in the GUI only.** The automation host has no Qt, so
  text targets would not be available through the API.
- **Semi-discrete optimal transport with exact power diagrams for every target**
  (Schwartzburg et al. 2014; Meyron et al. 2018). This is exact and parameter-free,
  but complex to implement robustly. The Poisson-based map is used for continuous
  targets, and the discrete assignment for point targets. Their limits are documented,
  and the forward validation measures what they achieve.

## Consequences

- A fifth material domain appears in the material editor, the JSON form and the
  automation API's material operations. Projects without it load unchanged.
- Three small libraries and a font are vendored under `third_party/`, with their
  licences.
- Every optics result names its fidelity, ray count, resolution and sampling error.
  A demonstration cannot be shown without them.
- D, E and G carry stated physical limits (étendue, single-material dispersion, ray
  concentration is not an image). These are reported, not hidden.
