# Demonstration Readiness

**Status:** the audit of REQ-CHAT-20261128-001 (RES-REL-004, ADR-000229), 2026-11-28,
updated by REQ-CHAT-20261128-011 (ADR-000240). The flagship scenarios are now
machine-checked files (`DEMO_SCENARIOS.md`, `demos/scenarios/*.json`). The
demonstrations themselves are built once the physics they depend on exists, and
never before.

## What the demonstration system provides

| Need | Status | Where |
|---|---|---|
| Reproducible setup | yes | profiles and sequences start from a clean state; the run manifest records the project's SHA-256 and the versions |
| Deterministic configuration | yes | solver settings recorded; seeded randomness; the tests run every demonstration |
| Controlled excitation | yes for the existing domains | sequence steps set sources, drives and arrays through application commands |
| Observable quantities | yes | `run` steps record results; explain steps read them |
| Synchronized visualization | partly | fixed cameras and layouts; no time-synchronized playback of a transient with plots |
| Simulation against measurement | partly | demonstration G (labelled synthetic data); the laboratory (REQ-CHAT-20261126-023) is not yet used by a demonstration |
| Energy accounting | not in a demonstration yet | the accounting panel exists (REQ-CHAT-20261126-022) |
| Exported numbers | yes (REQ-CHAT-20261128-011) | `export` steps write read-only automation calls into the run folder; the manifest lists each with its SHA-256 |
| Screenshots | yes | `capture` steps with annotated copies |
| Interaction traces | partly | the manifest records every step with its time, outcome, caption and provenance; no input-event trace |
| Video recording | frames (REQ-CHAT-20261128-011) | `--demo-frames` captures the window at a fixed rate, each frame tied to its time and step; the video is assembled outside the application (`VIDEO_PRODUCTION_GUIDE.md`) |
| Application output distinguished from post-production | yes | the manifest states that the run folder holds only application output; each step's caption states its provenance (computed, idealized, synthetic, measured, explanatory) |

To support 60–90 second flagship videos, the audit asked for four things.
REQ-CHAT-20261128-011 provided three of them:
- a fixed-rate frame capture tied to the manifest;
- a run folder that gathers every export;
- captions with their provenance, shown in the status bar.

**Still open:** a timeline that plays transients with their plots in step. It
needs scene animation from a transient (Prompts 28 and 29).

## The flagship scenarios

### 1. Electric bell

*Bell excitation → acoustic field → Helmholtz resonance → piezoelectric cantilever → electrical output.*

| Stage | Exists | Needed |
|---|---|---|
| A bell's modes, with its geometry | yes since REQ-CHAT-20261128-004: a layered solid of revolution on the bell's meridian (ADR-000232) | the bell's profile and material (Prompt 30) |
| The sound the bell radiates | for baffled plates (Rayleigh, one-way) | radiation from a curved vibrating body (REQ-CHAT-20261128-004, -005) |
| Helmholtz resonance | yes: lumped resonators (REQ-CHAT-20261126-018) | the resonator driven by the computed field |
| Pressure loading the cantilever | a plane wave's pressure on a piezoelectric plate in a duct (REQ-CHAT-20261128-005); the full-wave load on a structure is still planned | a resonator-coupled load path (Prompt 30) |
| Piezoelectric conversion | the lumped cantilever and the 3D piezoelectric continuum (REQ-CHAT-20261128-005, ADR-000233) | - |
| An energy ledger across the chain | yes: conversion chains with every stage and join checked (REQ-CHAT-20261128-005) | the bell's own stages (Prompt 30) |

**Not ready.** Every stage after the excitation needs physics from phases 3 and 4.

### 2. Energy-focusing metamaterial

*Geometry-driven wave interaction, focusing and energy redistribution.*

| Stage | Exists | Needed |
|---|---|---|
| A structure that focuses waves | phased arrays and reflectors (A–C); 1D metamaterial analyses; acoustic FDTD with objects (validated in 2D) | a periodic or graded structure in the full-wave solver, validated where it is shown (REQ-CHAT-20261128-004 or -006) |
| The field and its focus | yes: FDTD planes and probes | 3D views (REQ-CHAT-20261128-008) |
| Energy redistribution | no ledger for full-wave fields | an accounting adapter for the full-wave solvers (REQ-CHAT-20261128-005) |

**Partly ready** when this audit was written. **Ready since Demonstration J**
(REQ-CHAT-20261128-049, `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`): a
graded rod lens resolved cell by cell in the full-wave solver, in two
dimensions (steady fields with and without it) and three (a burst through the
lens and through a uniform slab of the same rods); the energy redistribution
from the time-averaged power through a box around the structure, which
balances (RES-META-033).

### 3. Resonant pendulum

*Coupled dynamic behaviour, resonance, energy transfer, dissipation.*

| Stage | Exists | Needed |
|---|---|---|
| Coupled oscillators with transient integration and element energy flows | yes: lumped networks (REQ-CHAT-20261126-018, -022), coupled resonators and torsional flywheel examples | - (the pendulum element with its full gravity torque exists since REQ-CHAT-20261128-123: `AdaptiveSystemsService.RunAdaptiveStudy`, model `pendulum` or a network with `pendulum` elements) |
| Resonance and energy transfer | yes: driven response, beating between coupled modes, ledgers with element flows | - |
| Dissipation | yes: dampers in the ledger | - |
| Synchronized motion and plots | yes: Demonstration N plays the calculated motion of two pendulums on a torsion rod in the viewport with its plots (REQ-CHAT-20261128-053) | - |

**Ready.** Demonstration N (`demo-n-resonant-pendulum`,
`docs/demos/RESONANT_PENDULUM_DEMO.md`) shows the chain with the pendulum's
nonlinear gravity torque, the rod's twist as the only coupling, and every
motion's ledger.

### 4. Architected matter

*Internal organization → effective properties → structural and thermal response → interfaces → manufacturing → alternatives.*

| Stage | Exists | Needed |
|---|---|---|
| An architecture with regions, layers, interfaces and graded fields | yes: architected matter (RES-FAM-*), the 3D material view (REQ-CHAT-20261128-110) | - |
| The internal lattice, resolved | yes: the voxel model of a feature's cell and its representative block in the visualization workspace | - |
| Structural and thermal response of the whole component | yes: the three-dimensional layered solid (hex20), static, modal and steady conduction | the deformed shape drawn in the viewport |
| Interface behaviour | yes: interface models with strengths (failure index) and thermal contact resistance | damage evolution |
| Manufacturing | yes: the full manufacturability report (feature size, support, orientation, access, deviation, layers) | a process simulation |
| Alternatives compared | yes: architectures side by side at the same load, mass included, no single score | - |
| Experimental correlation | no measured architected panel | measured data (REQ-CHAT-20261128-112) |

**Ready, without experiment.** Demonstration K (`demo-k-architected-matter`,
`docs/demos/ARCHITECTED_MATTER_DEMO.md`, REQ-CHAT-20261128-050) shows AP-1, a
sandwich panel with a graded printed lattice core, from its regions to the
comparison of three architectures.

## Rules the scenarios keep

- **Computed and measured:** every number shown is computed in the run. A
  measurement appears only from a measured file or a live acquisition, never
  synthesized to look like one. Synthetic data is labelled synthetic on screen
  and in the manifest.
- **Model limits:** each scenario's profile states the models' limits: 2D,
  lumped, small angle, idealized interfaces.
- **No missing physics:** a stage that has no model is not shown as if it had
  one.
