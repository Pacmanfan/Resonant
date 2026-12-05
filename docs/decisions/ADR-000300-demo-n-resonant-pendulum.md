# ADR-000300: Demonstration N - two pendulums on a torsion rod, animated from their calculated motion

**Status:** ACCEPTED
**Date:** 2026-12-03
**Request:** REQ-CHAT-20261128-053 (Prompt 29 step 21, "New demonstration N - Resonant Pendulum")
**Requirements:** RES-ADS-033..036 (`docs/requirements/adaptive_systems.md`)
**Builds on:** ADR-000244 (adaptive resonant systems: nonlinear lumped networks with the pendulum
element), ADR-000251 (the Electric Bell's presentation in the viewport), ADR-000296 (Demo Studio:
demonstrations added through the action interface and their own controllers)

## Context

The owner asked for a demonstration of coupled dynamic systems in ten steps (geometry, initial
state, excitation, motion, coupled response, energy transfer, resonance, phase-space
trajectories, damping, dissipation) with animated geometry, marker trajectories, phase-space and
time-series plots, energy accounting and camera choreography, and said: "Only claim coupled
behavior actually represented by the implemented model."

The physics existed: the nonlinear lumped networks with the `pendulum` element (full gravity
torque), linear springs between coordinates, viscous dampers and quadratic drag, the energy
ledger by element and mechanism, linearized modes, stepped-sine sweeps and steady states. The
scenario file `demos/scenarios/resonant-pendulum.json` listed one stage as missing: the
pendulums moving in the viewport in step with the plots.

## Decision

1. **A coupling that the model represents exactly.** The two pendulums are clamped on one thin
   steel rod running between two bearings; the rod's free piece twists by the difference of their
   angles. Its torque κ (θ₁ − θ₂) with κ = G J / s is the model's linear spring between the two
   angle coordinates - exact for an elastic rod, not a small-angle approximation of something
   else. A spring hung between the bobs was not chosen: its torque is nonlinear in the angles and
   the linear spring would only approximate it. The rod's inertia is neglected and stated.
2. **The apparatus decides the model.** The project extension `resonantPendulum` holds the
   geometry, the materials by id and the scenes' configuration; mass, coupling and drag follow
   from them with their sources in the report. Nothing is fitted.
3. **One calculation, in core.** `coupling::computeResonantPendulum` composes the existing
   oscillators API (`integrate`, `energyTransfer`, `linearized`, `naturalModes`, `frequencySweep`,
   `steadyState`, `drivenResponse`); it adds no solver. Every number is read from its result.
4. **The presentation follows the bell's.** `PendulumPresentationController` (app) runs the
   calculation as a background job when a project with the apparatus opens, takes the viewport
   over while active (scene hidden, presentation solids and lines, painted overlay), draws every
   part at its true size, and plays segments on the wall clock or the recording's frame clock.
   The bell's overlay helpers moved unchanged into `PresentationOverlay` so both use one copy.
5. **One new step action, additive.** `pendulum` (`prepare`, `show`, `play`, `export`, `close`)
   and the capability `resonant-pendulum` join the closed vocabularies; the engine gains one
   `beginPendulum` block and the pendulum beside each place the bell is cancelled, frame-locked or
   advanced. Nothing else of the engine changes (ADR-000296).
6. **Numbers on screen, not in words.** The narration states no numbers; the overlay shows the
   computed ones, and the profile's verification criteria check the modes, the transfer, the
   steady power balance and the ledgers on every run.

## Consequences

- The scenario's "motion" stage is available: lumped-network motion can be shown in the
  viewport with its plots.
- The demonstration shows only the rod's coupling; a shared swinging support, air between the
  bobs or bearing friction are not in the model and are not claimed.
- A different apparatus (other lengths, materials, release, damping or drive) is an edit of the
  project's extension; the demonstration recalculates it.
