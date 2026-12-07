# The LumaForge service interface

Every window of LumaForge works through one service, `LumaForgeService`
(`src/lumaforge/model/LumaForgeService.h`). Its operations take and return JSON by name, so a
script or an automation client can do everything the windows do. The automation transport
(a local endpoint and a Python client) comes with a later version; the operations are the
contract.

A call returns `{"ok": true, "result": ...}` or
`{"ok": false, "error": {"code": ..., "message": ...}}`. The codes are `invalid-argument`,
`not-found`, `failed-precondition`, `unavailable` and `io`.

| Operation | Arguments | Result |
|---|---|---|
| `service.describe` | | name, version, API version and the operations |
| `choices.list` | | the workflow's choices (light, projection, architecture, goal, quality, pattern, fabrication, material, target kind) |
| `capabilities.get` | | the physics capability matrix and what this version can calculate |
| `project.new` | `name?` | a new design from the preferences' defaults |
| `project.open` | `path` | open a `.lumaforge` file or a project folder (one inside the example library opens as an untitled copy) |
| `project.save` | `path?`, `folder?` | save (without a path: where it was saved) |
| `project.duplicate` | `name?` | an unsaved copy with a new id |
| `project.close` | | close the project |
| `project.get` | | the project document, notes, path and modified state |
| `project.rename` | `name` | rename |
| `project.setNotes` | `text` | replace the notes |
| `target.importImage` | `path` | import a PNG, JPEG, BMP or SVG as the target: read by the optical engine (a file it cannot read is refused), kept in the project; the target takes the picture's proportions and starts without adjustments |
| `target.operations` | | the processing steps and their parameters |
| `target.preview` | `resolution?` (16 to 1024), `path?` | the processed target: what the engine read or drew, the steps, its grid, its lit fraction and mean, or why it is dark; with `path`, a grey PNG of it |
| `target.distribution` | `nx?`, `ny?` (at most 65 536 cells) | the optical engine's target distribution of the processed target: relative irradiance, peak 1, row `j * nx + i` from the bottom |
| `target.assess` | `resolution?` | the achievable-target assessment: `verdict` (`achievable`, `limited`, `unrealistic`), the light's angular size, the blur, the finest detail, the concentration bound, the findings and the adjustments (each a `workflow.update`) |
| `workflow.status` | | each step's state, the current step, the next step, the recommendation and the notes |
| `workflow.update` | `stage`, `settings` | change a step's settings (`stage` is 1 to 6 or a step id) |
| `workflow.confirm` | `stage` | confirm steps 1 to 4 |
| `examples.list` | | the example catalogue, with each finished example's expected metrics |
| `examples.open` | `id` | an untitled copy of an example |
| `revisions.list` | | the revisions |
| `revisions.create` | `summary?` | record the design as a revision |
| `revisions.revert` | `id` | restore a revision's design |
| `revisions.compare` | `from`, `to?` | the differences, field by field |
| `light.presets` | | each light preset: the engine source kind it becomes, its parameters (SI units, ranges, help) and its assumptions |
| `scene.get` | `quality?`, `rays?`, `seed?`, `resolution?` | the optical scene the engine traces (`resonant.optical-scene`), the assembly, the aperture, the projection surface, the configuration hash and notes |
| `assembly.get` | | the optical assembly: the project's, or the unshaped blank until a design exists |
| `assembly.set` | `assembly` | replace the project's assembly (components: plate, lens, mirror, absorber) |
| `assembly.reset` | | return to the blank |
| `simulation.run` | `quality?`, `rays?`, `seed?`, `resolution?` | trace the scene with the optical engine and keep the result in the project |
| `simulation.list` | | the forward simulations, each with whether it is current |
| `simulation.get` | `id?` | a simulation's record (the engine's summary and energy ledger), whether it is current, and a plain summary |
| `simulation.irradiance` | `id?` | the newest simulation's irradiance grid in W/m² (row `j * nx + i`; `i` to the viewer's right, `j` up) |
| `design.feasibility` | | whether the design can be calculated, before the calculation: `verdict` (`ready`, `limited`, `impossible`), `canCalculate`, the issues (`blocker` or `warning`, each with its reason and the changes that help, as `workflow.update` arguments), the refractive index, the typical and the largest bend and the limit (radians), the steepest slope, the method and the target assessment |
| `design.methods` | | the inverse-design methods and the goal's objectives (weights, smoothing, slope and relief limits) |
| `design.run` | `quality?`, `method?`, `corrections?` (0 to 10), `sensitivity?`, `refine?` | calculate the design (refused with the reason when `design.feasibility` finds a blocker): the inverse solver, an independent forward simulation of the designed optic, the analysis and the tolerance traces; the designed optic becomes the project's assembly and the design is recorded |
| `design.list` | | the designs, each with its verdict and whether it is current |
| `design.get` | `id?` | a design's record, whether it is current, and a plain summary |
| `design.images` | `id?`, `condition?`, `path?`, `values?` | the newest design's grids: the target, the solver's prediction, the validated projection, the difference and the surface heights (with `values` their numbers; with `path` PNGs: `target`, `validated`, `predicted`, `difference`, `surface`); `condition` (a multi-condition design's light, 0 the project's own) gives that light's target and picture |
| `design.report` | `id?`, `path?` | the newest design's report from the inverse solver (with `path`, written as JSON) |
| `conditions.get` | | the light conditions one optic is designed for: the project's own light and target first, then the further ones |
| `conditions.set` | `conditions` | the further light conditions (at most 3, `[]` for none): `{id, name?, light: {preset parameters, SI}, target: {kind: text, pattern or custom, ...}, weight?}`; each light checked against the preset |
| `study.parameters` | | what a sweep can change for this project: id, label, unit, scale, suggested range and the project's value |
| `study.sweep` | `parameter`, `from?`, `to?`, `steps?` (1 to 24), `values?`, `materials?`, `quality?`, `path?`, `record?` | the designed optic traced with one parameter changed (`distance`, `light-angle`, `wavelength`, `material`), each point compared with the design's target; `path` writes `target.png` and `point-<k>.png`; `record` keeps the numbers in the project |
| `study.robustness` | `quality?`, `record?` | the designed optic traced with its light, placement, manufacture and material a little off, each against the unchanged optic |
| `study.colour` | `quality?`, `path?`, `record?` | the engine's chromatic analysis of the current design: each colour's index, similarity and size, the lateral colour, the Abbe number, the white-light similarity; `path` writes `colours.png` and `white-light.png` |
| `study.list` | | the studies kept in the project |
| `propagation.models` | | the light propagation models (geometric available; wave optics declared with the reason) and the diffraction estimate |
| `fabrication.options` | | the workflows, the project's effective options, the defaults (SI units) and the export formats |
| `fabrication.generate` | `workflow?`, `options?`, `component?` | derive the physical geometry from the optic and check it: the solids (size, triangles, validity, traced optical faces), the steps, the geometric and the optical surface warnings, the intended changes and the figures (no mesh) |
| `fabrication.export` | `directory`, `formats?`, `baseName?`, `workflow?`, `options?`, `component?` | generate, write every solid in every format (`stl-binary` by default; `stl-ascii`, `obj`, `ply`, `3mf`, `step`) with the fabrication report, read each file back, and record the export in the project |
| `fabrication.exports` | | the project's recorded exports |
| `fabrication.report` | `id?` | an export's fabrication report (the newest by default) |

The target's settings (`workflow.update` stage 1) are those of the [project format](PROJECT_FORMAT.md):
for example `{"stage": "target", "settings": {"processing": [{"op": "rotate", "degrees": 90},
{"op": "invert"}]}}` records two steps, and `{"settings": {"kind": "custom", "definition":
{"kind": "shapes", "shapes": [...]}}}` a custom target, which the optical engine must be able
to draw. A step with a missing or out-of-range parameter is refused with its place and the
problem.

Light parameters are given in SI units by id, for example
`{"stage": "light", "settings": {"preset": "laser", "parameters": {"wavelength": 6.5e-7}}}`;
changing the preset without parameters starts from the new preset's defaults. A custom source
is the engine's own description: `{"parameters": {"source": {"kind": "point", ...}}}`.

`fabrication.generate` and `fabrication.export` start from the project's fabrication settings
(`workflow.update` stage 6: `workflow`, `advanced`); `workflow` and `options` override them for
the call. A lens or a mirror is refused with the reason; so is the direct mold for an optic
shaped on both faces (use `positive-master`).

Example:

```json
{"operation": "workflow.update", "arguments": {"stage": "target", "settings": {"kind": "text", "text": "LUMA"}}}
```
