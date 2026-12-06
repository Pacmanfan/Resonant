# ADR-000337: LumaForge, a standalone computational optics application of the RESONANT ecosystem, consuming the shared optical engine

**Status:** ACCEPTED
**Date:** 2026-12-06
**Requirements:** `docs/requirements/lumaforge.md` RES-LUMA-001..023
**Request:** REQ-CHAT-20261206-012 (the LumaForge prompt, section 23 Phase 0); its phases 1–8, REQ-CHAT-20261206-013..020, build on this decision
**Builds on:**
- ADR-000205 (layers and domains);
- ADR-000216 (the application services);
- ADR-000336 (computational optics as a physics domain, one tracer).

## Context

The owner asked for LumaForge — *Computational Optical Design by RESONANT*, "Shape Light.
Create Form." It is a standalone application in which a user describes a desired optical
result (an image, a word, a pattern), chooses the light and where it should go, and the
application calculates, simulates, validates and prepares for fabrication the optical
object that produces it. The prompt asks for its own executable, window, lifecycle,
preferences, projects, guided workflow, examples, documentation and branding. It must
launch without the RESONANT application, yet reuse RESONANT's libraries instead of
competing with them.

The audit (`docs/architecture/LUMAFORGE_ARCHITECTURE.md` §2) found:
- the shared optical engine of ADR-000336 (scene, sources, surfaces, materials with
  provenance, the one tracer, irradiance with uncertainty, the energy ledger, fidelity,
  jobs), with inverse design following in REQ-CHAT-20261206-003..005;
- a renderer, colour maps, jobs, optimization, serialization with migrations, logging and
  a release bundle that are reusable;
- nothing that derives a solid or a mold from an optical surface, no self-intersection
  check, no binary STL, PLY or 3MF writer, and no ZIP container in C++;
- RESONANT's GUI components and its automation dispatcher, which are bound to the RESONANT
  application's document and `Session`.

## Decision

1. **Its own targets.**
   - `src/lumaforge/model`: the static library `resonant_lumaforge_model`, without Qt.
   - `src/lumaforge/app`: the static library `resonant_lumaforge_app`, Qt Widgets with
     `.ui` forms.
   - `src/lumaforge/main`: the executable `lumaforge`.

   They are built by qmake (`project.pro`) and CMake alike. The settings identity is the
   organization "Resonant" with the application "LumaForge".
2. **Dependencies in one direction.**
   - LumaForge uses `resonant_core` and `resonant_render`, never `src/app` or
     `src/hardware`.
   - Nothing in RESONANT includes `src/lumaforge`.
   - The model library includes no Qt.

   `tools/check_layering.py` checks these rules from phase 1.
3. **The engine is consumed, not duplicated.**
   - Every forward result, every design and every validation comes from
     `src/core/optics`: `compile`, `trace`, the design and analysis functions of
     REQ-CHAT-20261206-003..005.
   - LumaForge has no tracer, material catalogue, source model, target rasterizer or
     caustic solver of its own.
   - Text, SVG and raster targets are read by the engine's readers (ADR-000336 decision 6),
     so LumaForge's GUI and every automation path read a file the same way. Qt only
     displays.
4. **Its own service over its own projects.**
   - `LumaForgeService`, in the model library, implements every LumaForge operation as
     JSON by name, the convention of ADR-000216. The GUI's controllers call it.
   - It calls the engine's functions directly, not `services::OpticsService`, which serves
     a RESONANT project in a RESONANT `Session`. Both services are adapters of the same
     engine, so ADR-000336's single tracer holds.
   - RES-COPT-002 ("the application ... reach[es] it only through `OpticsService`") is read
     as the RESONANT application. Its owner is asked to state that in the requirement.
   - Phase 8 exposes the service through `proto/resonant/v1/lumaforge` with `Struct`
     payloads, served by the LumaForge process (also headless).
5. **Reusable additions go to shared libraries.**
   - `src/core/archive`: a ZIP container with stored entries and CRC-32, and no new
     dependency.
   - `src/core/fabrication`: solids and molds from optical surfaces, traceability, mesh
     validation, and STL, OBJ, PLY and 3MF writers. STEP and ASCII STL come through
     `geometry/StepWriter`. It includes no physics domain.
   - New files in `src/core/optics` for concepts the engine lacks: `OpticalAssembly`
     (components, surfaces, materials, poses, compiled into an `OpticalScene`) and, if
     needed, image-similarity metrics.

   Existing engine files are changed only by their owner, on request.
6. **The project is a package.**
   - `<name>.lumaforge` is a ZIP of stored entries. It holds `lumaforge.json` (format
     `lumaforge-project`, `schemaVersion`, migrated by `project/ProjectSerializer`'s
     `migrateDocument`), the original and processed target, results, geometry revisions,
     exports and notes, each blob with its SHA-256.
   - The same layout as a folder is accepted.
   - The examples ship as folders under `examples/lumaforge/`, with a catalogue, and open
     as untitled copies.
7. **The guided workflow is the application.**
   - Home, the six-stage workspace and a hidden experiment workspace.
   - Progressive disclosure: advanced sections closed by default; Advanced Mode is a
     preference, off by default.
   - Every automatic decision carries an explanation; every result carries its model
     statement and the capability matrix.
8. **Quality levels are the engine's fidelities.** Preview, Design and Validation are
   Preview, Standard and High. Every computation is a `Job` with progress and cancellation.
9. **Manufacturing process engineering and wave optics stay out of scope**, as in
   ADR-000336. LumaForge generates and validates geometry, and states what it does not
   model.

## Alternatives considered

- **An Optical Design workspace inside the RESONANT application.** The prompt requires a
  standalone product with its own identity and launch (its §2.1–2.2). The RESONANT
  workspace of ADR-000336 remains for RESONANT users.
- **A separate repository.** LumaForge would lose the shared core and the shared release,
  and the engine would drift into two copies.
- **LumaForge's own ray tracer or caustic solver**, to avoid waiting for the shared
  engine's phases. That is the competing implementation ADR-000336 and the prompt (§2.3)
  forbid. LumaForge orders its phases so that the work which does not need the engine's
  later requests goes first.
- **Linking `resonant_app` to reuse its widgets.** Its viewport needs the RESONANT
  `DocumentController`, and the library carries the whole RESONANT application. LumaForge
  hosts `src/render` itself. A shared widget library can be extracted later, when both
  applications need the same widget.
- **Qt's private `QZipWriter`, or zlib and minizip.** The first is a private API. The
  second adds a dependency to the core for a container whose entries (PNG, binary grids)
  hardly compress. Stored entries are valid ZIP and valid 3MF packages.
- **A project as one JSON file**, like a RESONANT project. A LumaForge project carries
  images, grids and meshes, and the prompt's §13 asks for a self-contained package.
- **QML for the interface.** The RESONANT standing convention is Qt Widgets with Designer
  forms, so the toolchain, the tests and the bundle stay the same.

## Consequences

- A second executable, `lumaforge`, joins the build and, from phase 8, the Linux bundle.
- `tools/check_layering.py` gains LumaForge's rules. The test manifest gains the suite
  `lumaforge` with a launch test of the real executable.
- `src/core` gains two shared subsystems, `archive` and `fabrication`, which any
  application of the ecosystem can use.
- LumaForge's optical phases follow the shared engine's requests:
  - forward simulation needs REQ-002;
  - text and SVG targets and inverse design need REQ-003;
  - the multi-condition, spectral and multi-focus examples need REQ-004 and REQ-005.

  A phase blocked on them says so rather than substituting a private model.
- The RESONANT application is unchanged. LumaForge adds no dependency to it.
