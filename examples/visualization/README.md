# Visualization examples

Visualization states (`resonant.vis-configuration` documents) written by the application
itself, for the example projects. Open the project, calculate its result, open
**Panels > Visualization**, and in **Presets** use **Import state...** and **Restore state**:
the layers, camera, time and probes come back. The result is a new run of the same
simulation, so the dock says that the layers are shown from it rather than from the run the
state was saved with (`docs/visualization/DEMOS.md`, RES-VIS-081..083).

| State | Project | Shows |
|---|---|---|
| `linear-array-layers.vis.json` | `examples/acoustics/b-linear-array.resonant` (run the field simulation) | the pressure magnitude as a colour map, level contours at 100, 110, 120 and 130 dB re 20 uPa over it, a probe on the axis at 0.25 m, the camera facing the field plane |

The same steps as a demonstration are the Demo Studio's `layers` action
(`docs/demos/DEMO_SEQUENCE_FORMAT.md`).
