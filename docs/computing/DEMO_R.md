# Demo R: Computing With Waves

**Status:** current (REQ-CHAT-20261128-152, RES-PHC-051, ADR-000259). Sequence
`demos/sequences/demo-r-computing-with-waves.json`, profile `demos/profiles/demo-r-computing-with-waves.json`,
presenter notes `demos/presenter_notes/demo-r-computing-with-waves.md`, project
`examples/computing/rapn-1.resonant`.

The flagship demonstration of physical information processing. It follows RAPN-1 - four coupled
Helmholtz resonators, a design with illustrative dimensions that has not been built - through
the twelve stages of a physical computation, in the Physical Computing Studio and the 3D view.
Every number and every field frame is computed during the run; the texts carry none.

## The stages

| Stage | Steps | Shown |
|---|---|---|
| 1. The computational problem | `problem` | the design's task: band selection, cancellation, features |
| 2. The physical network | `network`, `face`, `topology` | the cavities, necks and mouths in the 3D view (an orbit, then the face); the network as the model sees it |
| 3. The input information | `inputs`, `weights` | two numbers encoded as tone amplitudes at the two mouths; the requested and realized weights |
| 4. Wave excitation | `hide`, `excite`, `pulse` | RAPN-1's own geometry in the FDTD solver: a pulse from a source above mouth 1, on the plane through the mouths |
| 5. Propagation and interference | `side`, `propagate` | the frames played: the wave and its reflection from the face, the wave entering mouth 1 |
| 6. Resonant interaction | `down`, `resonate`, `sync` | the plane through the necks: the cavities exchanging air; cavity 2 from the full wave and the lumped network with a marker at the frame shown |
| 7. Physical transformation | `filter`, `filter-view`, `sleeve`, `sleeve-view`, `sleeve-field`, `sleeve-sync` | the band filter; configuration C (the sleeve) moves the band, in the lumped filter and in the full-wave grid |
| 8. Output measurement | `measure`, `repeats` | the cancellation through the modelled microphones, every repeat decoded |
| 9. Decoding | `decode` | the measured amplitude becomes a - b |
| 10. Digital reference comparison | `decoded` | the decoded value against the digital a - b |
| 11. Accuracy and uncertainty | `error`, `study` | the error with its uncertainty; the RAPN-1 study across the task |
| 12. Physical interpretation | `interpret` | resonances store and exchange energy; simulated, not measured |

The run ends by writing the RAPN-1 study and the full-wave run of configuration A into the run
folder, next to its artifact manifest.

## The wave field

The field is the full-wave solver's (`RAPN_1_FULL_WAVE.md`), computed in the run on 2 mm cells
with a CUDA device (a few seconds on the reference machine). On a machine without one, the
request names the recorded run of the same configuration (`examples/computing/data/rapn-1-full-wave-*.json`,
written by `tools/computing/record_full_wave.py`): the Studio says "a recorded run" with the date
and the device it was computed on. Frames are the solver's snapshots on two planes, shown one at a
time (never blended), on one colour scale per plane for the run. The scene's cylinders are hidden
while the field is shown (`computing.network-visibility`) and shown again at the end.

## Simulation and measurement

Nothing in Demo R is measured. The microphones are models; the measurement step is a simulated
measurement through them. The captions say so, and the interpretation says that RAPN-1 is a
design, not a manufactured computer.

## Limits

- The full-wave solver is inviscid and staircases the walls; the demonstration's 2 mm cells are
  coarse for the narrowest neck (four cells across); the stated comparison uses the 1 mm reference.
- The lumped network omits the cavities' own inertia and higher modes and the mouths' mutual radiation.
- The Studio's plots are the application's line plot.
