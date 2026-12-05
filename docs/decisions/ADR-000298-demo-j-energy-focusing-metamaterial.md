# ADR-000298: Demonstration J on a resolved rod lens, in two and three dimensions, through the existing experiments

**Status:** ACCEPTED
**Date:** 2026-12-03
**Request:** REQ-CHAT-20261128-049 (Prompt 29 step 17, "New demonstration J - Energy-Focusing Metamaterial")
**Requirements:** `docs/requirements/metamaterials.md` RES-META-032..034.

**Builds on:** the focusing experiment and the graded rod lens (RES-META-024, RES-META-026), the engineered
structures' visualization datasets (RES-META-030), the wave experiment and its animated presentation
(RES-LWE-002..012, ADR-000245), the visualization workspace and the Demo Studio's `layers` action
(RES-VIS-084..086, ADR-000273), the demonstration definition (RES-DEMO-022, ADR-000297).

## Context

The request asks for a demonstration of geometry-driven wave interaction and energy redistribution by
an energy-focusing metamaterial, in ten steps from the structure to comparison results, with volumetric
fields, isosurfaces, wavefronts, particle tracers where appropriate, streamlines where the vector field
supports them, cross-sections, density maps and energy-density displays, and it forbids calling ordinary
geometric focusing metamaterial behaviour unless the structure and physics justify it.

What existed (checked in the code): a two-dimensional focusing experiment of engineered structures with a
run without the structure, steady complex fields and energy densities (RES-META-024, -026); a graded-index
rod lens designed from Rayleigh's long-wave index of rigid rods; datasets of these results for the
visualization engine, never connected to the application (RES-META-030); the Living Wave Engine's
three-dimensional wave experiment with two configurations on one grid and its animated volume
presentation, whose lens is a stack of idealized effective fluids (no microstructure); the visualization
workspace, whose volumes and isosurfaces need three-dimensional grids.

## Decision

1. **One structure, resolved, in both dimensions.** EFM-1 is the graded rod lens of the existing design
   relations (21 x 8 rigid rods, a = 10 mm, 5 kHz) with a uniform slab of the same rods' total
   cross-section as its reference geometry. The rods are resolved cell by cell in the two-dimensional
   steady experiments and in a three-dimensional transient wave experiment of the same rods with a finite
   height. No effective medium is used in any run; the effective index is only the design relation, and
   the cell's band structure shows the long-wave regime it relies on. This is what justifies the
   classification as a (gradient-index, non-resonant) metamaterial.
2. **No new solver.** The two-dimensional fields come from `fdtd::focusingResponse`, the
   three-dimensional ones from the wave experiment; the demonstration adds run steps that operate the
   existing panels and controllers (`structure.analyze`, `structure.sweep`, `metamaterial.focus`,
   `metamaterial.compare`) and reuses the `animate` and `layers` actions.
3. **The focusing experiment's whole result, once.** `coupling::runStructureFocusing` shares the
   analysis's set-up and returns the result with its fields, so the application can register the
   existing datasets of RES-META-030 in the visualization workspace; the analysis's metrics are
   unchanged. It runs as a background job of the application.
4. **Energy distribution from a conserved quantity.** `fdtd::powerBox` takes the time-averaged power
   through a rectangle's sides from the discrete intensity Im(p_a conj(p_b)) / (2 omega rho dx), the form
   the steady discrete wave equation conserves in a lossless fluid, so the balance around the rigid rods
   is a check (it closes to the field's steadiness), not an assumption.
5. **Three-dimensional results in the workspace.** The workspace's import also registers each wave
   experiment configuration's peak pressure, exposure, snapshots and materials. Volumes show all of them;
   isosurfaces only the snapshots (the instantaneous pressure, interpolated linearly), because the per-cell
   statistics are declared not interpolable by their adapters and the engine refuses level sets of them.
   The energy's distribution in three dimensions is shown as the exposure volumes of both configurations
   on one scale.

## Alternatives considered

- **A three-dimensional effective-medium lens** (the Living Wave Engine's approach): cheaper, but it
  models no microstructure; a demonstration of a metamaterial on it would show a graded fluid.
- **Two dimensions only:** the volumes and isosurfaces the request names need three-dimensional data.
- **A three-dimensional steady state** with the rods resolved: about eleven million cells for some
  two thousand four hundred steps per configuration; the transient burst gives the volumes at under
  half the cost and is what the existing wave experiment already presents.
- **A new metamaterial panel:** the Functional Structures panel already runs, plots and sweeps these
  analyses; a second interface would duplicate it.

## Consequences

- The three-dimensional runs are heavy (about 1.2 x 10^10 cell updates each; tens of seconds on the
  development machine's GPU, minutes on its CPU); the demonstration starts them in the background with
  its second step and awaits them only when it shows them. The tests run them at the documented reduced
  frequency (`RESONANT_WAVE_EXPERIMENT_SCALE`), where the rods are not resolved; the full-resolution
  numbers are recorded as evidence and in `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`.
- The concentration in three dimensions is weaker than in two (the rods have a finite height); the
  demonstration says so rather than showing only the plane case.
- Optimization of the lens is supported through the functional structure (RES-META-028) but not run in
  the demonstration; the demonstration presents a frequency sweep and the comparison of the lens, the
  reference slab and the empty run.
