---
id: ui.energy-harvester-demo
title: Demonstration O: The Resonant Energy Harvester
category: User Interface Reference
order: 128
status: available
summary: Follow incident sound into electrical power in ten scenes on the Energy Harvester workspace - the available power, a Helmholtz resonator with its cantilever, an engineered channel, an architected substrate, the coupled modes, the piezoelectric conversion at one instant, the load, the energy ledger, an optimization and the reference study's report. Simulation-based.
keywords: [demonstration, energy harvester, Demo Studio, Helmholtz resonator, piezoelectric, quarter-wave channel, graded substrate, optimization, reference study, report]
related: [ui.energy-harvester-panel, ui.demo-studio]
---

**Demo Studio > O. The Resonant Energy Harvester** runs the demonstration on
the example `examples/conversion/energy-harvester.resonant`. From the command
line, run `resonant --run-demo demo-o-energy-harvester`; add `--demo-video` to
record it.

The demonstration is **simulation-based**. Every number on the screen is
calculated in the run by the Energy Harvester workspace. The captions and the
narration state no numbers: they say what is shown and where it comes from.
Nothing is measured, and the device is reported as unvalidated against
experiment.

The scenes:
1. **The energy source:** the incident wave and the power a small opening can
   draw from it.
2. **The conventional resonator:** a Helmholtz resonator and its cantilever,
   ringing together; the sound in front of the wall; the cutaway.
3. **Engineered propagation:** the same cantilever closing a quarter-wave
   channel, compared with the resonator and the bare face.
4. **Architected matter:** a graded substrate and its changed response.
5. **Mechanical resonance:** the coupled modes; the beam's deflection,
   magnified on screen by a stated factor.
6. **Electromechanical conversion:** every domain at one instant of the
   cycle.
7. **The load:** power against the resistor.
8. **Follow the energy:** the chain's balances and the conservation checks.
9. **Optimization:** the baseline kept as a revision, the optimizer's best
   design applied, and the two compared.
10. **The conclusion:** the reference study's engineering report in the run
    folder, and the status against experiment.

The run folder holds the run's manifest, the screenshots and the reference
study's report (markdown and HTML), its CSV exports and its JSON. Each names
the device's revision and the study run, and the manifest records its
SHA-256.
