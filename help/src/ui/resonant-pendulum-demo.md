---
id: ui.resonant-pendulum-demo
title: Demonstration N: The Resonant Pendulum
category: User Interface Reference
order: 133
status: available
summary: Two pendulums clamped on one twisting steel rod, animated in the viewport from their calculated motion - the apparatus, the release, the motion with the spheres' paths, the two modes and the beat, the energy passing through the rod, resonance under a drive, phase-space trajectories, damping and the dissipation ledger. Simulation-based.
keywords: [demonstration, pendulum, coupled pendulums, torsion, normal modes, beat, energy transfer, resonance, phase space, damping, dissipation, energy ledger, Demo Studio]
related: [ui.demo-studio, concepts.adaptive-systems]
---

**Demo Studio > N. The Resonant Pendulum** runs the demonstration on the
example `examples/mechanics/i-resonant-pendulum.resonant`. From the command
line, run `resonant --run-demo demo-n-resonant-pendulum`; add `--demo-video` to
record it.

![The two pendulums swinging as calculated, with their angles over time](../images/screenshots/resonant-pendulum-motion.png)

The demonstration is **simulation-based**. Opening the project starts the
calculation in the background (about five seconds): the two modes, six
motions of the pair and a resonance sweep, each with its energy ledger. Every
number on the screen is read from that calculation; the narration states no
numbers. Nothing is measured.

**What couples the pendulums.** Both are clamped on one thin steel rod; the
piece of rod between the clamps twists when their angles differ. That twist is
the only coupling in the model, and the only one the demonstration claims.

The scenes:
1. **The apparatus:** the frame, the rod, the arms and the spheres, at their
   true size; the masses, the rod's twist stiffness and the air's drag follow
   from the geometry and the project's steel and air.
2. **The initial state:** pendulum 1 held aside, pendulum 2 held hanging; the
   energy in the raised sphere and in the twisted rod.
3. **The excitation:** both are let go; no force acts afterwards.
4. **The motion:** the swing, with markers along each sphere's path.
5. **The coupled response:** the two modes on their own - together, and
   opposite with the rod twisting - and the release as both at once.
6. **Energy transfer:** each pendulum's energy and the rod's, from the
   model's ledger; how much arrives on pendulum 2, and when.
7. **Resonance:** a torque on pendulum 1's pivot with the dampers on: the
   resonance curve drawn as the sweep advances, then the swing building up at
   each peak.
8. **Phase space:** each pendulum's angle against its angular velocity.
9. **Damping:** a damper at each pivot and the air's drag on each sphere.
10. **Energy dissipation:** the energy still swinging, taken by the dampers and
    taken by the air, adding up to the energy of the release.

The run folder holds the run's manifest and `resonant-pendulum-report.json`:
the apparatus, the model with the source of each value, every quantity shown
and each motion's ledger. The manifest records its SHA-256 and the result of
each of the profile's checks (the modes against their closed forms, the
transfer, the steady power balance, the ledgers).

To try another apparatus, change the project's `resonantPendulum` extension
(lengths, materials, release angle, damping, drive) and run the demonstration
again; it recalculates.
