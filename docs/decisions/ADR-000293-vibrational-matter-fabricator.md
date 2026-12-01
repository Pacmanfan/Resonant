# ADR-000293: The Vibrational Matter Fabricator as staged models on the existing solvers

**Status:** ACCEPTED
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261129-004 (Prompt 40, stage 1)
**Requirements:** RES-VMF-001..010 (`docs/requirements/matter_fabricator.md`)
**Builds on:** ADR-000287 (field-programmable matter engineering: the
fabrication and consolidation frame), ADR-000210 (the mechanical domain),
ADR-000232 (layered three-dimensional solids), ADR-000255 (the struck hand
bell), ADR-000207 (the acoustic engine), ADR-000209 (FDTD), ADR-000248 and
ADR-000257 (the visualization data model, particles as views of recorded
frames), ADR-000246 (the demonstration standard), ADR-000214 (optimization),
ADR-000226 (accounting), ADR-000240 (independent references)

## Context

Prompt 40 asks for three demonstrations of vibration organizing matter - grains
on a Chladni plate, water in a spouting singing bowl, particles assembled in
three dimensions by a programmable acoustic field (VMA-1) - with the fabrication
question, inverse design, a studio and Demo W, all calculated from defined
physical models.

The audit (architecture section 2) found: a Kirchhoff plate element for
axis-aligned rectangles only; modal and harmonic analysis with supports and
damping; the hand bell's revolved 20-node solid; free-field pressure and
particle velocity of phased arrays, with no second derivatives; FDTD with
harmonic pressure; particle datasets and a particle render layer that the
application does not use; Demo Studio with calculate-then-play actions; ledgers
and an optimization framework. It found no fluid dynamics of any kind, no
acoustic radiation force, no particle dynamics in a field and no contact
between many bodies. Prompt 41 (ADR-000287) established the frame for
fabrication and consolidation and left the acoustic part to this request.

## Decision

1. **Three fidelity levels, labelled on every result.** Level 1 uses an
   existing validated solver; Level 2 is a new reduced-order model with stated
   assumptions, a run-time validity check, an independent reference and an
   energy balance; Level 3 is deferred (architecture only). Droplet ejection,
   wave breaking, resolved grain impacts, acoustic streaming and every
   consolidation mechanism are Level 3 in this milestone.
2. **Plates of any outline extend the structural model.** A triangular
   Kirchhoff plate element and an outline mesher (discs, convex and star-shaped
   polygons) are added to `mechanics` beside the rectangular element, using the
   same DOF layout, supports, eigensolver and harmonic analysis; they are
   validated against closed forms on several outlines (simply supported
   rectangle and equilateral triangle, clamped and free circle).
3. **Grains by a time-averaged hop-diffusion model.** Grains are individual
   particles that leave the plate where the computed peak acceleration exceeds
   gravity and land a stated random hop away, collecting around the nodal
   lines along the edges of the region where it does not: the Chladni pattern
   emerges from the computed deflection, never from drawn nodal lines. Grain loading of the plate is one-way and its power is
   reported against the drive as the coupling error.
4. **The bowl's water is a reduced model, droplets are deferred.** The wall is
   the revolved solid; the water is a linear gravity-capillary surface-wave
   model with viscous damping, added mass and the model's own onset criteria
   for nonlinear behaviour. No droplet is shown until a nonlinear free-surface
   solver calculates it.
5. **The radiation force is Gor'kov within its validity.** The acoustics domain
   gains the second derivatives of the free-field transfer; the potential and
   force are a coupling adapter with contrast factors and refusal outside small
   particles and gradient-dominated fields; trajectories integrate radiation
   force, drag, gravity, buoyancy, inertia (or the stated overdamped limit) and
   contact, and are written as particle datasets.
6. **One fabrication architecture.** The assembly stages map onto the
   operations of Prompt 41; the fabrication record is that frame's process
   description; arrangements held by the field are temporary; stability after
   field removal is calculated; no process kind or consolidation is added
   without its model.
7. **Reuse.** Cross-domain models live in `coupling`; the studio is a project
   extension with a service, controller and `.ui` panel; the viewport gains the
   existing particle and glyph layers with playback; Demo W calculates when it
   runs. Storing precomputed demonstration results would change the
   demonstration rule and is left to the owner.
8. **Stages as requests.** Stage 1 is this request (documentation); the
   following stages (architecture section 9) are separate requests that add
   their requirements to RES-VMF.

## Consequences

- Every result can be traced to a model and a level; the demonstrations cannot
  show what the models do not calculate.
- The spouting bowl's defining event, droplets, will not appear in Demo W
  until a free-surface solver exists; the bowl act shows the calculated surface
  and the predicted onset instead, and says so.
- Plate geometry becomes a real design variable of the structural solver, of
  use beyond this milestone.
- The particle render layer and playback become part of the application, of
  use for any particle dataset.
- Nothing is consolidated: VMA-1 reports a temporary arrangement and its
  calculated decay after the field is removed.

## Verification

Documentation review against the request (stage 1 of its implementation
sequence), `scripts/doc_integrity.py`, `scripts/drift_detect.py` and the
repository-content tests. No code changed in this stage.
