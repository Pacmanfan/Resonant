# ADR-000245: The Living Wave Engine: an animated wave experiment on the existing solver, viewport and Demo Studio

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-182 (Prompt 39)
**Requirements:** `docs/requirements/living_wave_engine.md` RES-LWE-001..013;
`docs/requirements/full_wave_acoustics.md` RES-FULLWAVE-019.

**Builds on:**
- ADR-000209 (the acoustic FDTD solver as a scene-independent core);
- ADR-000215 (Demo Studio: profiles, sequences, run manifests);
- ADR-000240 (independent references; captions, exports and frames).

## Context

Prompt 39 asks for a flagship demonstration in which a wave is seen entering
an engineered material and being transformed by it, in three dimensions,
animated from simulation data, with a comparison against a conventional
material, measurements, camera choreography and interactive control. It
forbids invented physics, a second demonstration framework and results that
are drawn rather than calculated, and it asks for an audit first.

The audit (`docs/demos/LIVING_WAVE_ENGINE.md`) found:

- the acoustic FDTD solver is the only time-domain field solver with material
  maps that runs in three dimensions and records snapshots, probes and
  energy; it was referenced in two dimensions only (the Hankel line source)
  and by box modes;
- there is no transient elastic-wave field solver (the mechanical finite
  elements are structural), so "elastic" would have been invented physics;
- graded and tensor material fields exist in `matter` and `materials`, but
  the FDTD grid takes one of at most 255 materials per cell from scene
  objects: a graded structure has to be built from uniform bodies;
- the viewport draws slices of a complex field and has no volume display;
  snapshots are shown one at a time with no playback; there are no camera
  paths (Demo Studio sets a pose per step);
- a snapshot is stored for every cell, which at animation rates and in three
  dimensions is gigabytes, and nothing is measured from a transient run
  beyond its probes.

## Decision

1. **Acoustic, three-dimensional, layered.** LWE-1 is an acoustic experiment
   solved by the existing FDTD solver: a monopole, a sphere of ten concentric
   layers that sample a Luneburg index profile, and a uniform sphere of the
   same mass as the reference. The layers are idealized lossless effective
   fluids and are labelled so in the project, the captions and the documents.
   The scenario is ordinary project data: scene objects, materials and one
   extension.

2. **The experiment is data, the comparison is a rule.** A project extension
   (`waveExperiment`, `src/core/fdtd/WaveExperiment`) names the region, the
   source, the target region and the configurations as lists of objects to
   show and hide. Configurations are run on copies of the project; the cell
   size and the duration are derived once for all of them, so their runs can
   be compared cell by cell. The target is the paraxial geometric image; the
   focus is searched in the calculated field and its distance from the target
   is reported.

3. **Three additions to the solver's recording, none to its equations**
   (RES-FULLWAVE-019): a snapshot stride (display data at a fraction of the
   memory), per-cell statistics over every time step (the largest |p| and the
   integral of p² dt), and a fixed cell size. Defaults are unchanged.

4. **Measurements in the core** (`src/core/fdtd/TransientMetrics`): read from
   those records, with estimates named as estimates and with what the solver
   cannot separate (reflected and transmitted energy) stated instead of
   approximated.

5. **One new render layer and no new framework.** `render::VolumeLayer`
   draws a real scalar field as a ray-marched volume and as slices, with a
   second texture for the material map; the renderer holds two, for the
   side-by-side comparison. `render::CameraPath` is pure mathematics. Existing
   layers, their order and their interfaces are unchanged.

6. **One controller in the application** (`WaveAnimationController`) runs the
   configurations as ordinary jobs, owns the playback clock and the
   presentation state, paints the overlay and marks stale results. While a
   presentation is shown the scene's own meshes and markers are not drawn;
   the scene is not changed.

7. **Demo Studio gets one action**, `animate` (prepare, present, play,
   export, expect, close), which delegates to that controller. The
   demonstration is a profile and a sequence like every other. A captured
   frame advances the presentation by exactly one frame's playback time.
   *Amended by ADR-000250: a captured frame advances it by the time since the
   previous frame, the time the video holds it, so a recording plays at the
   rate the overlay states.*

8. **The solver gets its three-dimensional reference**: the exact series of
   a monopole outside a layered fluid sphere, implemented in the test.

9. **The frequency of the experiment can be scaled** (a run option, recorded
   with the run). The test suites run at a fifth or an eighth of the frequency; the
   full-resolution run is recorded as evidence.

10. **The backend is requested explicitly.** The demonstration asks for the
    fastest available backend (a CUDA device when one can hold the problem,
    the CPU otherwise); which one ran is shown and recorded. Nothing is
    switched silently.

## Consequences

- A user-built structure can be animated and measured the same way: the
  mechanism is not specific to LWE-1.
- The volume is blended over the frame and is not hidden by scene objects in
  front of it; isosurfaces, instancing and video encoding are not provided.
- The statistics cost one pass over the field per time step (and, on CUDA,
  one transfer of the field per step).
- A graded structure is a set of nested uniform bodies; a continuous material
  field on the FDTD grid would need a different material representation in
  the solver and is not part of this decision.

## Alternatives rejected

- **A transient elastic solver for the demonstration**: no validated one
  exists; writing one inside a demonstration ticket would be invented physics.
- **Animating a harmonic field's phase**: available today, but it is a
  reconstructed steady state, not a wave entering a material.
- **A dedicated demonstration window or engine**: forbidden by the request
  and unnecessary.
- **Interpolating between snapshots in time**: a linear blend of two
  oscillating fields is not a field the solver calculated.
