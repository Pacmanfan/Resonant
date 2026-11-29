# ADR-000248: The unified scientific visualization data model: one core module, wrapped solver memory, stated facts, adapters in coupling

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-012 (Prompt 28, Parts I and II)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-001..012.

**Builds on:**
- ADR-000205 (the layering: a Qt- and OpenGL-free core, the render library apart);
- ADR-000210 (physics domains do not include each other; cross-domain code in coupling);
- ADR-000226 (dimensional analysis of unit expressions);
- ADR-000237 (the material view of a stack);
- ADR-000245 (the volume layer and camera paths of the Living Wave Engine).

## Context

Prompt 28 asks for a visualization engine that serves every physics engine and
future ones, with a data model that is independent of the rendering technique
and that never invents missing physical information. The audit
(`docs/visualization/VISUALIZATION_AUDIT.md`) found:

- five render layers, each with its own input struct (`ComplexFieldGrid`,
  `ScalarFieldGrid`, `ScalarMesh`, `DrawItem`, `LineItem`), none carrying a
  unit, a frame, a time description or provenance; the meaning of what is
  drawn lives in the application controllers;
- every solver with its own result layout: complex single-precision grids
  (acoustics, electromagnetics with one array per component), float snapshot
  series and double phasors (full wave), interleaved double dofs and arrays of
  element structures (mechanics), per-face duplicated vertices (the material
  view), measurement records on axes with uncertainty budgets, and no recorded
  atom trajectory at all;
- copies on the display paths (full-wave snapshots converted to complex
  fields, electromagnetic components copied per display change) and a
  smoothing the solver never computed (element stresses averaged to nodes);
- two different Voigt orders in the mechanics module.

## Decision

1. **One core module, no physics.** `src/core/visualization` holds the data
   model: `Metadata`, `Geometry` (point sets, structured grids in the solvers'
   index convention, cell meshes with typed cells and regions, sampled axes,
   features), `FieldDataset`, `ParticleDataset`, `ValueView`, the derived
   quantities, frame transforms, sampling and the JSON form. It includes no
   physics domain, no coupling, no experiments, laboratory, matter, materials
   or multiphysics module; `tools/check_layering.py` enforces it.

2. **Wrapped memory.** Values are typed, strided views with a shared owner, so
   a dataset reads a solver's arrays in place whatever their layout; the stored
   precision is kept; a copy is marked as one. Rendering layers will take their
   uploads from views (Part XVI), not from per-layer copies.

3. **Stated facts, declared unknowns.** Every dataset states quantity, unit
   (parsed by `foundation/Dimensions`), frame, time (static, series, harmonic
   with frequency, convention and amplitude meaning), interpolation and
   provenance; source solver, source result, uncertainty, resolution and
   computed precision are stated or declared unknown with a reason. Validation
   refuses anything else. Uncertainty is kept by source (measurement, model,
   parameter, numerical) and never merged.

4. **Interpolation is data.** How values between samples may be read (none,
   nearest, linear, cell-constant, element shape functions) is part of the
   metadata and is checked against the association: cell values cannot be
   declared interpolable; quadratic elements use their own shape functions.
   Probes honour it and never blend a masked sample in.

5. **Derived quantities are named derivations.** Magnitude, parts, phase
   (wrapped to (-pi, pi]), the instantaneous value under the stated convention,
   components, von Mises, principal values and directions, trace and levels
   are functions producing new datasets with provenance `derived` and the
   operation recorded; nothing reduces a tensor implicitly; uncertainty is
   declared not propagated rather than carried silently.

6. **Adapters in coupling.** `coupling/VisualizationAdapters` maps every
   existing result (acoustic field, full-wave snapshots, statistics, harmonic
   field and materials, electromagnetic fields, layered-solid displacement and
   stress, the material view, measurement records, structures and
   molecular-dynamics trajectories) onto the model, wrapping memory where the
   layout allows. The molecular-dynamics run records a trajectory only on
   request (`MdSettings::trajectoryEvery`, default off; the calculation is
   unchanged).

7. **No renderer change yet.** The render layers and panels keep working on
   their own inputs. Each later part of the prompt (REQ-CHAT-20261128-013..032)
   consumes the model and states its own status; nobody but this track's owner
   changes the model's interfaces.

## Consequences

- A visualization of a new solver needs one adapter and no change to any
  technique.
- Tests can check what a picture shows against the solver's own numbers
  through the model (pointer identity, derived quantities against the solver's
  own von Mises and |E|, closed forms).
- Point location on meshes is brute force (fine for probes; a spatial index
  is Part XVI's).
- The renderer still narrows to single precision and keeps a GPU copy per
  layer until Part XVI.
