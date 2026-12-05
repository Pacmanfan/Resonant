# The Demo Studio and the visualization engine

**Requirements:** RES-VIS-084..086 (`docs/requirements/visualization.md`).
**Decision:** ADR-000273. **Code:** `src/app/VisualizationWorkspace` (the workspace),
the Demo Studio's `layers` action (`src/app/DemoController`, `src/core/demo/Demo.cpp`).
**Tests:** `tests/app/test_visualization_demo.cpp`; the existing demonstrations keep
running unchanged in `tests/app/test_demo_studio.cpp`.

The Demo Studio is not rebuilt. One action is added, `layers`, which drives the
application's visualization workspace - the same workspace the visualization dock
edits - so a demonstration can do everything a user can:

| Operation | Parameters | What it does |
|---|---|---|
| `import` | - | registers the datasets of the results the application holds (`acoustics/pressure`, `full-wave/snapshots`, `full-wave/peak`, `full-wave/harmonic`, `full-wave/material`, `electromagnetics/E`, `electromagnetics/H`), wrapping their memory |
| `add` | `layer` (a `resonant.vis-layers` layer) | adds a layer after checking its technique against its data |
| `update` | `layer` (id), `set` (fields of the layer) | changes a layer (colour map, range, quantity, opacity, ...) |
| `technique` | `layer`, `technique` | changes the rendering technique (refused, with the reason, when it does not fit the data) |
| `visible`, `move`, `remove`, `clear` | `layer`, `visible` / `index` | the stack's order and visibility |
| `preset` | `preset`, `datasets` | an engineering, cinematic, analytical or material-science personality |
| `time` | `seconds` | the scene's time: every layer that follows it shows the frame at or before it |
| `probe` | `at` ([x, y, z], m) | reads every dataset shown there; the readings (values, units, source) are the step's result |
| `save-state`, `restore-state` | `name` | presentation states: layers, camera, time and probes |
| `transition` | `name`, `seconds` | the target state's layers at once, the camera along an eased path (the Living Wave Engine's camera paths) |
| `screenshot` | - | the viewport's frame and the SHA-256 of its pixels: the same state gives the same digest |
| `animate` | `layer`, `set`, `seconds`, `easing` | a layer's display over time: continuous settings eased, discrete ones switched at the end, never its data (RES-DEMO-026, `docs/demos/VISUALIZATION_CHOREOGRAPHY.md`) |
| `ensemble` | `layers`, `replace` | several layers checked and added together, or none |
| `sync` | `time`, `source`, `allShared`, `readouts` | one simulation time for every view, checked: each layer's frame and data source; probes recorded |
| `spotlight` | `layers`, `dim`, `seconds` (or `off`) | the phenomenon's layers kept, the others dimmed or faded out; switched off, restored |
| `compare` | `from`, `to`, `mode` (dissolve, wipe, cut), `seconds`, `labels` | from one saved state to another, the pictures blended with their names |

Fields are animated through `time` (series) or by the existing `animate` action (the
wave experiment); camera movements use the existing `camera` action or `transition`;
plots and the 3D view stay in step through the workspace's single time; screenshots to
files remain the `capture` action (`target: viewport`), and `screenshot` adds the
digest that makes them checkable.

## The eight existing demonstrations, audited

Each keeps its sequence and its checks unchanged (they run in
`tests/app/test_demo_studio.cpp`). What the new techniques would add, using only results
the demonstration already calculates:

| Demo | Shows today | What would materially improve it | Techniques |
|---|---|---|---|
| A, Overview | the scene, a calculated acoustic field in decibels, where mechanics and electromagnetics live | the field's phase and magnitude together, and a probe that reads the field with its unit at a point the narration names | phase and magnitude (RES-VIS-042), probe (RES-VIS-065) |
| B, Acoustic focusing | a linear array in phase, then focused: the field in decibels | wavefronts (zero crossings of the instantaneous field) that visibly bend towards the focus; the difference of the two runs as one diverging map; an intensity glyph field | wavefronts (RES-VIS-043), comparison (RES-VIS-069), intensity glyphs (RES-VIS-061, RES-VIS-019) |
| C, Passive focusing | a parabolic reflector's field | intensity streamlines converging on the focus; contours of equal level | streamlines (RES-VIS-030), contours (RES-VIS-016) |
| D, Mechanical resonance | a cantilever's modes and forced response | the mode shapes with the exaggeration stated and the true amplitude; von Mises stress on the deformed surface from the element values; the MAC of two mode sets | deformation (RES-VIS-048), stress on structures (RES-VIS-049), MAC (RES-VIS-055) |
| E, RF antennas | a dipole's impedance and 3D pattern, a steered array | the near-field E and H as glyphs and the Poynting vector as streamlines (from the electromagnetic result's phasors) | glyphs (RES-VIS-019), Poynting vector (RES-VIS-061), streamlines (RES-VIS-030) |
| F, Inverse design | the optimizer's candidates and the promoted best | the best and the baseline field compared as one difference map; the candidates' fields as presentation states with transitions | comparison (RES-VIS-069), states and transitions (RES-VIS-085) |
| G, Experimental correlation | a synthetic Touchstone measurement against a simulated reflection | residuals at the measured samples, normalized by the stated uncertainties, and the measurement's uncertainty band | residuals (RES-VIS-060), bands (RES-VIS-058) |
| H, Python automation | the console changing the project, a simulation by the API, an export | the visualization driven from the same automation: a layer added and a deterministic screenshot digest checked | the `layers` action (RES-VIS-084) |

None of these changes is made to the existing sequences by this request: their
narration and checks stay as they were recorded. Since REQ-CHAT-20261128-047,
B shows its wavefronts and compares its two fields as layers
(`docs/demos/DEMOS_A_TO_H_UPGRADE.md`); the others keep their domain panels'
own field views.

## Foundations for the new demonstrations

What exists for each planned demonstration, and what is still missing. Nothing missing
is drawn as if it were there.

| Demonstration | The visualization has | Missing physics or results (not fabricated) |
|---|---|---|
| Electric Bell | the bell's chain as one energy pathway from its accounting (RES-VIS-063); every domain of the electric bell and of the struck hand bell as data-model datasets in the world frame (`coupling/ElectricBellVisualization`: `bellScene`, `handBellScene` - the shell's mesh, ringing, partials, the sound around it, the resonator, the chain), ready for the layer stack: deformation, phase and magnitude, volumes and isosurfaces of the radiated field, glyphs | registering those scenes in the workspace from the bell's presentation (the bell track's) |
| Energy-Focusing Metamaterial | built as Demonstration J (REQ-CHAT-20261128-049): the wave experiment's 3D peak pressure, exposure, snapshots and materials imported per configuration (`wave/<configuration>/...`) for volumes, and isosurfaces of the snapshots (the per-cell statistics are not interpolated, so not level sets); a focusing experiment's datasets registered under `metamaterial/<name>/...` (pressure, energy density, intensity and its flow downstream of the source for streamlines, materials, propagation frames for wavefronts, gain, tracers) | - |
| Architected Matter | region maps with kinds, interfaces with their states, the matter view's fields and features, tensor glyphs and directional stiffness surfaces | a three-dimensional field of a solved architected part beyond the matter view's surface fields |
| Experimental Calibration and Validation | uncertainty by source, bands, residuals, sensitivities and influence rankings | the calibration studies' results are not yet mapped to datasets (an adapter is needed) |
| Energy Accounting | pathways with stages, roles, stored and dissipated energy, residual and status from any accounting report | - |
| Resonant Pendulum | phase portraits, Poincare sections and spectrograms of recorded series; particles for a bob | a pendulum model and its recorded series |
