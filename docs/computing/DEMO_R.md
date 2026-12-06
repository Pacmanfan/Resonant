# Demo R: Computing With Waves

**Status:** current (REQ-CHAT-20261128-152, REQ-AUTO-20261206-005, RES-PHC-051, ADR-000259). Sequence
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
| 3. The input information | `inputs`, `weights` | two numbers encoded as tone amplitudes at the two mouths; the requested weights (1, -1) and those the network realizes at the design's 200 Hz, where b arrives with a |
| 4. Wave excitation | `hide`, `hide-mouth-1`, `hide-mouth-4`, `excite`, `side`, `pulse` | RAPN-1's own geometry in the FDTD solver: a pulse from a source above mouth 1, on the plane through the mouths seen side-on |
| 5. Propagation and interference | `propagate` | the frames played: the wave and its reflection from the face, the wave entering mouth 1 |
| 6. Resonant interaction | `down`, `resonate`, `sync` | the plane through the necks: the cavities exchanging air; cavity 2 from the full wave and the lumped network with a marker at the frame shown |
| 7. Physical transformation | `filter`, `filter-view`, `sleeve`, `sleeve-view`, `sleeve-field`, `sleeve-sync` | the band filter; configuration C (the sleeve) moves the band, in the lumped filter and in the full-wave grid |
| 8. Output measurement | `measure`, `repeats` | the cancellation through the modelled microphones, every repeat decoded: they lie together near 0.7, far from the digital 0 |
| 9. Decoding | `decode` | the measured amplitude becomes a - b |
| 10. Digital reference comparison | `decoded` | the decoded tone (amplitude 0.73) against the digital a - b (0): at 200 Hz the two paths add |
| 11. Accuracy and uncertainty | `error`, `study`, `compare`, `compare-precision` | the error with its uncertainty; the RAPN-1 study across the task; the cancellation on configurations A, B and C, each one's error against the tolerance (dashed): every one far above it |
| 12. Physical interpretation | `interpret` | over that comparison: resonances store and exchange energy; the study's answer (no configuration realizes the operations within their precision; configuration A's paths come closest to cancelling at 379.5 Hz, -14 dB); simulated, not measured |

The run ends by writing the RAPN-1 study and the full-wave run of configuration A into the run
folder, next to its artifact manifest.

## The wave field

The field is the full-wave solver's (`RAPN_1_FULL_WAVE.md`), computed in the run on 2 mm cells
with a CUDA device (a few seconds on the reference machine). On a machine without one, the
request names the recorded run of the same configuration (`examples/computing/data/rapn-1-full-wave-*.json`,
written by `tools/computing/record_full_wave.py`): the Studio says "a recorded run" with the date
and the device it was computed on. Frames are the solver's snapshots on two planes, shown one at a
time (never blended), on one colour scale per plane for the run: the 99.9th percentile of |p| over its
frames, so that the source's own cells (132 Pa on the plane through the mouths, against 24 Pa for
the percentile) saturate instead of washing the waves out. The scene's cylinders are hidden while
the field is shown (`computing.network-visibility` for the cavities and necks, `scene.set` for the
two mouths, which stand in front of the plane through them) and shown again at the end; the views
of the field are drawn without the grid and the axes.

## What the panel shows

Every run's views are plotted on the Studio's Run page, which comes to the front when a run has views
or a view is chosen (a step that shows a view shows it). A plot of points widens its range by a
twentieth on each side, so that points at the ends - the weights at inputs 1 and 2 - are not cut by
the frame.

## How well it computes

The narration says what the views show. The cancellation runs at the design's carrier, 200 Hz, where
configuration A's two paths to cavity 2 add (+3.3 dB): the decoded result is 0.73 against the digital
0. The reference study answers that no configuration realizes the filter or the cancellation within
the precision the operations ask, and finds where the cancellation is deepest (379.5 Hz in
configuration A, -14.1 dB); the interpretation and the conclusion say so. A study run has no view of
its own, so the interpretation is said over a comparison: the cancellation on the three
configurations, each one's error (0.7 to 1.0) against the tolerance of 0.05 (REQ-AUTO-20261206-009).

## Simulation and measurement

Nothing in Demo R is measured. The microphones are models; the measurement step is a simulated
measurement through them. The captions say so, and the interpretation says that RAPN-1 is a
design, not a manufactured computer.

## Limits

- The full-wave solver is inviscid and staircases the walls; the demonstration's 2 mm cells are
  coarse for the narrowest neck (four cells across); the stated comparison uses the 1 mm reference.
- The lumped network omits the cavities' own inertia and higher modes and the mouths' mutual radiation.
- The Studio's plots are the application's line plot.
