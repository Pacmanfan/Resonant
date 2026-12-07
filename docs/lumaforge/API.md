# The LumaForge service interface

Every window of LumaForge works through one service, `LumaForgeService`
(`src/lumaforge/model/LumaForgeService.h`). Its operations take and return JSON by name, so a
script or an automation client can do everything the windows do, through the same code. The
operations are the contract; [the automation transport](#the-automation-transport) below serves
them to other programs (Python, agents, other RESONANT tools) over RESONANT's automation server.

`service.describe` gives the service's version (`apiVersion` 1: operations and arguments are
only added within a version) and, for every operation, whether it changes the project and the
permission it needs (`access`: `read`, `modify`, `execute` or `files`).

A call returns `{"ok": true, "result": ...}` or
`{"ok": false, "error": {"code": ..., "message": ...}}`. The codes are `invalid-argument`,
`not-found`, `failed-precondition`, `unavailable` and `io`.

| Operation | Arguments | Result |
|---|---|---|
| `service.describe` | | name, version, API version and the operations |
| `choices.list` | | the workflow's choices (light, projection, architecture, goal, quality, pattern, fabrication, material, target kind) |
| `capabilities.get` | | the physics capability matrix and what this version can calculate |
| `project.new` | `name?`, `kind?` (`freeform`, `diffractive`, `hologram`, `hybrid`) | a new design from the preferences' defaults; a diffractive one starts from the recommended grating, a hologram from the built-in portrait as a phase hologram (`image` goal, 128 cells, Gerchberg-Saxton), its phase computed by `diffractive.design` or `diffractive.simulate`; a hybrid one from a laser, a grating plate and a lens ([Hybrid optical assemblies](HYBRID.md)) |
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
| `examples.check` | `id`, `rebuild?` | check a finished example against its versioned expectation: its stored metrics within their tolerances, and with `rebuild` the example made again from its recipe by the optical engine in a scratch folder (minutes at design quality) and checked the same way: `ok`, `problems`, `stored`, `expected`, `rebuilt` |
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
| `propagation.models` | | how a project's light is calculated (geometric for a freeform design; the scalar wave model with the reason it is not used for its picture) and the diffraction estimate |
| `wave.recommend` | `source`, `grid`, `aperture?`, `distance` | the propagation method the physics and the sampling call for, with the Fresnel number, the paraxial error and every check (no field computed) |
| `wave.propagate` | `source` (`{kind: plane \| gaussian, wavelength}`; a plane wave's `irradiance?`, `alpha?`, `beta?` (direction cosines); a Gaussian beam's `power?`, `waist`, `waistDistance?`, `beamQuality?`, `centreX?`, `centreY?`), `grid` (`{n \| nx, ny, pitch}`), `aperture?` (`{shape: disc \| rectangle \| slit, width, height?}`), `distance`, `method?` (`recommended`, `angular-spectrum`, `fresnel-transfer-function`, `fresnel-single-transform`, `fraunhofer`), `padding?`, `acceptUnreliable?`, `values?` | the field carried by the engine's wave optics: the method and why, the model statement, every check with its numbers, the input and output power, the peak and the beam radius; refused with the reason when a check fails (unless `acceptUnreliable`, then marked); `values` adds the irradiance on at most 256 x 256 cells |
| `diffractive.grating` | `period`, `profile?` (`binary-phase`, `binary-amplitude`, `sinusoidal-phase`, `sinusoidal-amplitude`, `blazed`, `multilevel`), `depth?` or `phase?`, `dutyCycle?`, `levels?`, `mode?` (`transmission`, `reflection`), `wavelength`, `incidence?`, `nIncident?`, `nExit?`, `material?` or `nStructure?`, `maxOrder?` | each order's direction (grating equation), whether it propagates and its scalar efficiency; the phase from the relief depth (or the depth for a phase); the scalar model's validity at this period |
| `diffractive.zonePlate` | `wavelength`, `focalLength`, `zones?` or `aperture?`, `type?` (`binary-amplitude`, `binary-phase`, `multilevel`, `kinoform`), `levels?`, `material?`, `simulate?` | the zone radii, the outermost zone width, the foci with their efficiencies and the relief depth; with `simulate`, the plate's field propagated along the axis and the focus found in it |
| `demos.list` | | the Demo Studio's demonstrations: objective, explanation, parameters, criteria, limitations, and whether each is computed in this version or the phase that delivers it |
| `demos.run` | `id` (an id or a letter), `parameters?`, `values?`, `directory?` | a demonstration computed: each criterion with the measured value, the verdict, the measurements, the model, limitations, feasibility and manufacturing status; `values` adds the views' grids; `directory` writes `manifest.json`, `views.json` and the pictures |
| `diffractive.get` | | the open project's kind and its diffractive design (`goal`, `source`, `conditions`, `target`, `levels`, `structure`, `process`; SI units, radians) |
| `diffractive.set` | `design` | replace the open project's diffractive design (fields not given keep their values; each checked, the field named when refused); the project becomes diffractive, or a hologram for the `image` and `hologram` goals |
| `diffractive.goals` | | the designer's goals with what each makes, and the phase that brings the later ones |
| `diffractive.structures` | | the engine's diffractive structure primitives with what each is |
| `diffractive.recommend` | `design?` | the structure the goal calls for, its title, the reason with its numbers, scalar theory's expected efficiency and the notes; `design` the design with that structure (the open project's design when none is given) |
| `diffractive.algorithms` | | the beam shaper's inverse-design algorithms (`auto`, `gerchberg-saxton`, `adjoint-gradient`) with what each does, the initial phases, the shapes, the geometry and how the result is validated |
| `hologram.algorithms` | | the hologram's algorithms (`gerchberg-saxton`, `adjoint-gradient`, `auto` for a phase hologram; `direct` for a complex or an amplitude one; `hybrid-input-output` and `multi-plane` listed with `available: false` and the request that brings them), the encodings (`phase`, `complex`, `amplitude`), the planes (`lens`, `fresnel`), the initial phases, the built-in pictures and the picture kinds |
| `hologram.picture` | `path`, `side?` (pixels, default 160), `binary?` | an image file read into a picture a design carries: `picture` (`kind: "values"`, `nx`, `ny`, `values`, `name`) and its `description`; files access |
| `diffractive.design` | `design?` (a `beam-shape`, `image`, `hologram` or `two-images` design; the open project's when none) | two pictures on one surface designed jointly and propagated independently under each condition, the phase kept in the open project's design: `conditions` (each with its `metrics`, `reliable`, `method`, `window`, `upsample`, `padding`), `depth`, `levels`, `analysis`, `compromises` (each condition against a lone design), `history`, `statements`, `seconds`, `designKey`. Or a hologram designed and reconstructed independently, kept in the open project's design: `encoding`, `algorithm`, `metrics`, `energy` (with `absorbed`), `validation`, `history`, `statements`, `seconds`, `designKey`. Or the beam shaper designed by inverse design, its phase kept in the open project's design: `algorithm`, `initial`, `metrics` of the independent propagation (`efficiency`, `windowShare`, `rmsError`, `correlation`, `uniformity`, `speckleContrast`, `outsideShare`), `initialMetrics`, `continuousMetrics` (before the levels), `energy` (`incident`, `window`, `signal`, `outsideWindow`, `unaccounted`), `validation` (`method`, `upsample`, `padding`, `grid`, `reliable`), `history` (each iteration's own error), `statements`, `seconds`, `designKey`; another goal is refused |
| `diffractive.simulate` | `design?`, `preview?`, `values?` | the design calculated by the engine's wave optics: the layout (`periodic`: whole periods and the orders from the Fourier coefficients of the sampled transmission; `aperture`: the element's field propagated to its focus or its far field; `vortex`: the plate's field in the focal plane of an ideal lens; `inverse-design`: the beam shaper or the hologram designed, then propagated independently), the orders with their directions, computed efficiencies and scalar references, the figure of merit and its reference, the uniformity of split beams, the focus and spot against the diffraction limit, `metrics` (a vortex: `charge`, `measuredCharge`, `winding`, `windingError`, `coreRatio`, `ringRadius`, `ringReference`, `ringRadiusError`, `profileError`, `purity`, `purityReference`; a beam shaper: the metrics of `diffractive.design` with `energy`, `improvement` and the validation's grid; a hologram: those metrics with `encoding`, `picture`, `plane`, `distance`, `window`, `energy.absorbed`, `focusDepth` and the sensitivities to the wavelength, the distance and the depth), `results` (the result lines), the statements, limitations and views (`values` adds their grids); `preview` a coarser grid (a beam shaper's preview design is not kept) |
| `diffractive.relief` | `design?`, `preview?`, `directory?`, `formats?` (`png`, `csv`, `masks`, `stl-binary`, `stl-ascii`, `obj`, `ply`, `3mf`, `step`), `base?` (metres, default 0.5 mm) | the relief at the design wavelength and its inspection (depth, levels, narrowest feature and gap, steepest slope, pitch); with `directory` the files written: a 16-bit height-map PNG with its `.png.json` scale, a CSV of heights in metres, one PNG mask per level, a solid on a base |
| `diffractive.element` | `design?`, `preview?`, `values?` | the element plane of a diffractive design (the Advanced Workspace's Element tab, [Advanced Workspace](ADVANCED_WORKSPACE.md)), sampled as `diffractive.simulate` samples it: `layout`, `grid` (`nx`, `ny`, `dx`, `dy`, widths, wavelength, index), `phaseScale`, `mask`, `phaseRange`, `opaqueShare`, `incidentPower`, `leavingPower`, `transmittance`, `relief` (the inspection of `diffractive.relief`, or `refused` with why), the `design` analysed, `statements`, views `incident`, `phase`, `amplitude`, `leaving-phase`, `relief`. An inverse design (`beam-shape`, `image`, `hologram`, `two-images`) not yet calculated is refused ("calculate the design first"); a structural colour has no single element field and is refused |
| `diffractive.spectrum` | `design?`, `padding?` (1..8; a periodic tile 1, an aperture 2), `preview?`, `values?` | the frequency domain of the light leaving the element (the engine's `directionSpectrum`): `resolution` and `nyquist` in direction cosines, `evanescentShare`, `bandEdgeShare` (the power at the grid's band edge), `peaks` (the twelve strongest directions: `alpha`, `beta`, `angleX`, `angleY`, `share` of the power within one sample around them), `model`, views of the far field and its cut along x (logarithmic) |
| `diffractive.propagate` | `design?`, `distance` (m, not 0) or `lens: true` with `focalLength?`; `method?` (`recommended`, `angular-spectrum`, `fresnel-transfer-function`, `fresnel-single-transform`, `fraunhofer`), `padding?` (0: as needed, up to 16), `keepPadding?`, `maxSamples?`, `acceptUnreliable?`, `view?` (`light`: the centred part beyond which the irradiance stays below 10⁻⁴ of the peak, default; `whole`), `preview?`, `values?` | the light leaving the element carried to a plane with the numerical controls chosen, or into a lens's focal plane (the engine's `propagate` and `lensFourierTransform`): `request`, `method`, `methodName`, `choice`, `recommendation` (the engine's method, padding, Fresnel number and reason), `model`, `diagnostics` (`fresnelNumber`, `criticalDistance`, `nyquistPowerFraction`, `bandLimitPowerFraction`, `inputPower`, `outputPower`, `outsideWindowPower`, `grid`, `memoryBytes`, `outputPitch`, every check with `passed` and its numbers, `reliable`), `output` (the grid), `seconds`, views `irradiance`, `irradiance-log`, `phase`. A request the engine finds unreliable is refused with the failed check and its remedy, unless `acceptUnreliable` (then `reliable` is false) |
| `diffractive.focalRegion` | `design?`, `from?`, `to?` (m; a `focus` design: half to one and a half focal lengths, otherwise required), `count?` (8..1001, default 121), `padding?`, `preview?`, `values?` | the irradiance along the axis and in the x-z plane (the engine's `axialScan` and `crossSection`): `axis` (`peakDistance`, `peakIrradiance`, a focus's `designFocalLength`), `grid`, `bandLimitPowerFraction`, `model`, `statements`, views `axis` (a plot) and `x-z` (a map) |
| `materials.dispersion` | `material?` (an id of the engine's reference catalogue; the open design's when none), `from?`, `to?` (m, default 380..780 nm), `count?`, `wavelength?`, `environmentIndex?`, `mode?`, `values?` | a material's refractive index n and extinction k over the range from the engine's catalogue: `material` (`id`, `name`, `category`, `source`, `dataset`, `conditions`, `range`), `wavelengths`, `n`, `k`, `at` (n, k and whether the wavelength lies in the data's range), `oneWaveDepth` (the relief depth of one wave of phase: λ/(n − n₀) in transmission, λ/2n₀ in reflection), `statements`, views `n` and (an absorbing material) `k`; without a material or a design, the catalogue (`materials`) |
| `fabrication.library` | | the fabrication library ([Fabrication engineering](FABRICATION_ENGINEERING.md)): `devices`, `processes`, `materials`, `chains`, `calibrations`, each profile with its `origin` (`builtin`, `user` (the user's library folder), `project`), and `problems` (user files that could not be read, with why) |
| `fabrication.processes` | | the process profiles of the library (the ten family templates: fiber, UV, CO2 and ultrashort-pulse lasers, photolithography, greyscale lithography, two-photon, diamond turning, resin printing, replication casting; then the user's and the project's), every limit with its basis (`nominal`, `demonstrated`, `unknown`) |
| `fabrication.save` | `kind` (`device`, `process`, `material`, `chain`, `calibration`), `profile`, `scope?` (`project` (default) or `user`), `change?` | a profile kept in the open project (a device replacing one of the same id becomes its next `version`, the earlier one in its `history`; a process's or a material's version is raised; unchanged is refused) or written to the user's library folder (`<folder>/<kind>s/<id>.json`; files access) |
| `fabrication.selection` | | the open project's choice: `process`, `device`, `material`, `chain`, `job` (the job settings) |
| `fabrication.select` | `process?`, `device?`, `material?`, `chain?`, `job?` | change the open project's choice (each id checked against the library; a device that runs another process is refused) |
| `fabrication.resolve` | `process?`, `device?`, `material?` (the selection's otherwise) | the process as the device runs it: the device-determined limits (spot → feature and gap, positioning, working area) replaced by the device's own values, `unknown` where it states none; the device's calibration applied only when it was measured on this material; `profile`, `device`, `material`, `depthPerPass`, `statements` |
| `fabrication.feasibility` | `design?`, `process?` (a profile id), `profile?` (a profile of your own), `device?`, `material?`, `roughness?` (the Ra the optics tolerates, metres), `preview?`, `values?` | the relief checked against the process as resolved: every check with what the relief needs, the limit and its basis; the secondary limits (shallowest step, repeatability, positioning, heat-affected zone, roughness, material) judged where stated, listed in `unstated` otherwise; the design, process and demonstrated resolutions; the classification (`feasible`, `feasible-reduced`, `experimental`, `not-supported`, `insufficient-data`) with its reasons and alternatives; the relief as the process would make it simulated against the ideal by the same model (`ideal`, `made`, the changes); `resolved` |
| `fabrication.optimize` | `design?`, `process?`, `device?`, `material?`, `preview?` | fabrication-aware variants: the design as it is first, then fewer levels and (a grating or a beam splitter) a period ×1.5 and ×2, each simulated as designed and as made with its classification and trade-off; `recommended` (the best figure as made among those the process makes); nothing replaces the design |
| `replication.chains` | | the replication chains: start (`master` or `negative-mold`), steps (mold or cast, material, shrinkage across and in depth, rounding, smallest feature, aspect ratio, draft) |
| `replication.assess` | `design?`, `process?`, `device?`, `material?`, `chain?` or `chainProfile?`, `precompensate?` (default true), `preview?`, `values?` | the master the process makes (precompensated for the chain's shrinkage), copied through the chain: `replication` (`stages` with what each changes, `warnings` with their locations, `lateralScale`, `depthScale`, `classification`: `replicable`, `replicable-with-warnings`, `not-replicable`), the copy's figure against the design's by the same model, `statements` |
| `jobs.prepare` | `design?` or `artifact?` (a calibration artifact's id), `process?`, `device?` (required: a job is for a device), `material?`, `settings?` (`format`, `hatchSpacing`, `alongY`, `alternate`, `depthPerPass`, `levels`, `originX`, `originY`, `baseThickness`, `material`; the selection's otherwise), `hatch?`, `values?` | the job: layers (level, thickness, passes, area, hatch lines, length), the raster hatch, the marking time (unknown without a scan speed), `executes: false`; the `preflight` (each item `pass`, `fail`, `unknown`, `warning`, `info`; `ready` only with no fail and no unknown); the relief's inspection and view |
| `jobs.export` | as `jobs.prepare`, `directory`, `stem?` | the job written for review in its format (`lumaforge-job-json`, `svg-hatch`, `png-layers`, `png-height-map`, `csv-height-grid`, `stl`, `3mf`) with `<stem>.job.json`; `executed: false`. LumaForge never sends a job to a machine |
| `calibration.artifacts` | `process?`, `device?`, `material?`, `pitch?`, `wavelength?` (the zone plate's, default 633 nm), `values?` | the eleven test structures for the process and device (line-width ladder, gap ladder, depth-per-pass ladder, level staircase, period ladder, slope wedge, crossed grating, positioning grid, repeated posts, roughness pads, zone plate), what each measures (`measures`, `measuredUnit`), its `steps` with their `stepLabels`, and `measure` (what to measure on each step); `quantities` (what can be recorded) |
| `calibration.record` | `id`, `device?`, `process?`, `material?` (a new calibration names all three), `measurements` (`[{quantity, value (SI), artifact?, method?, by?, note?}]`), `name?`, `note?`, `scope?` | the calibration's next revision (the earlier ones kept in its `history`) in the open project (or the user's library); a calibration is never moved to another device, process or material |
| `experiment.create` | `name?`, `notes?`, `conditions?`, `processSettings?`, `fabricationDate?`, `job?`, `predict?` (default true) | a design experiment of the open project ([The Laboratory](LABORATORY.md)): the design as it is (`design`: project, kind, goal, revision, `fingerprint`, `snapshot`), `source`, `simulation` (configuration and fingerprint), `process`, `device` (id, version, origin), `material`, `calibration` (id, revision), and the `prediction` of the design's forward simulation (`simulation`: figures and orders; `views`: the predicted pictures kept as project files `experiments/<id>/predicted/<view>.f64`); revision 1, status `planned` |
| `experiment.list` | `kind?` (`design`, `calibration`) | the open project's experiments (id, name, kind, status, revision, times, counts of measurements, photographs and analyses) and the design's current `designFingerprint` |
| `experiment.get` | `id`, `revision?` | the experiment, or an earlier revision from its history; `designChanged` when the project's design differs from the one it keeps |
| `experiment.update` | `id`, `changes` (`name`, `notes`, `status` (`planned`, `fabricated`, `measured`, `analyzed`, `abandoned`), `fabricationDate`, `processSettings`, `conditions`, `job`, `material`, `process`, `device`, `calibration`), `summary?` | the next revision, the previous state kept in `history`; measurements, analyses, the design and the prediction are never edited (refused) |
| `experiment.compare` | `a`, `b` | the two side by side: `rows` (`field`, `a`, `b`, `same`) and the number of `differences` |
| `experiment.report` | `id`, `format?` (`markdown` (default), `html`), `directory?` | the report (`report`); with `directory` written there as `<name>.md` or `.html` with the record as `<name>.json` (`files`; files access) |
| `measurement.import` | `experiment`, `path` or `data` (base64) with `fileName`, `kind?` (`image`, `grid`, `spectrum`, `photograph`; from the extension otherwise), `provenance` (`measured` or `synthetic`; required except for a photograph), `pixelPitch?`, `channel?` (`luminance`, `red`, `green`, `blue`), `decodeSrgb?`, `role?` (`measurement`, `zstack`, `dark`), `z?`, `conditions?`, `caption?`, `note?` | the file read (refused when it cannot be analysed) and kept unchanged as `measurements/<experiment>/<id>-<name>` with its `sha256`, `summary` and provenance; the experiment's next revision (status `measured`); a `path` needs files access |
| `measurement.analyze` | `experiment`, `kind` (`image`, `orders`, `beam`, `focus`, `reconstruction`, `spectrum`, `scalar`), `measurement?`, `frames?` (`[{measurement, z}]`), `settings?` (`background`: `border`, `plane`, `percentile`, `dark` (with `dark`, a measurement id), `none`; orders: `distance`, `pixelPitch`, `wavelength`, `periodX`, `periodY`, `zeroX`, `zeroY`, `threshold`, `separation`, `radius`; reconstruction and beam: `view`, `register`; scalar: `quantity`, `value`, `unit`, `standard`, `predicted`, `predictedStandard`, `provenance`), `record?` (default true) | the analysis by the engine's `optics/OpticalMeasurement` (`analysis`: `id`, `kind`, `inputs`, `settings`, `result`, `comparison` with the prediction, `statements`, `files` (a reconstruction's error map `experiments/<id>/analysis/<aid>-error.f64`)), the `measured` figures; recorded as the experiment's next revision (status `analyzed`) unless `record` is false. A synthetic input is stated in the analysis |
| `calibration.run` | `artifact`, `parameters?` (as set on the machine), `steps` (one per artifact step: a measured value (SI), `null` (did not come out) or `{present, measured, note}`), `date?`, `by?`, `method?`, `note?`, `job?`, `files?`, `name?`, `process?`, `device?`, `material?`, `pitch?`, `wavelength?` | a calibration experiment (`cal-...`) of the selected device, process and material (a device and a material are required): the `artifact`, the `run`, its `deviation` analysis (each step's nominal, measured and error; `bias`, `rms`, `worst`, `scale`, `offset`; the `measurements` the run supports by the artifact's rule; statements) and `measured` |
| `calibration.analyze` | `experiment`, `steps?`, `method?`, `note?` | the run's deviations again; with `steps`, the run's next revision with them |
| `calibration.apply` | `experiment`, `id?`, `name?`, `scope?` (`project` (default) or `user`) | the run's supported measurements as the next revision of the calibration of its device, process and material (through `calibration.record`; refused when the run supports none); the run records it in `applied` |
| `playground.presets` | | the Optical Playground's presets with their settings and what to try |
| `playground.compute` | `settings` (`element`: `grating`, `blazed`, `crossed`, `radial`, `zone-plate`; `optics`: `wave`, `geometric`, `hybrid`; `period`, `orientation`, `focalLength`, `wavelength`, `designWavelength`, `incidence`, `observation`, `phaseDepth`, `material`, `distance`, `aperture`, `coherence`: `coherent` or `partial`, `light` (partial: `white-led`, `sunlight`, `halogen-lamp`), `sourceSize` (the source's angular radius, 0 to 0.05 rad)), `preview?`, `values?` | the bench computed: wave optics (the incident light, the screen, the phase, relief, orders or focus, as `diffractive.simulate`; with partial light the incoherent sum over the spectrum and the source's disc, the screen in colour, `coherenceLength`, `coherenceWidth`, `samples`), geometric optics (rays along the local grating equation: directions only) or hybrid optics (a linear or blazed grating's orders traced as the engine's rays, with `spots`; another structure's laser field propagated and returned as rays, with `rays`) |
| `hybrid.get` | | the open project's kind and its hybrid assembly (`light`, `components`, `screen`, `model`; SI units, radians); the default assembly for another kind |
| `hybrid.set` | `assembly` | replace the open project's assembly (checked; the field named when refused); the project becomes a Hybrid Optical Assembly |
| `hybrid.simulate` | `assembly?`, `preview?`, `values?` | the assembly simulated by the engine's hybrid coordinator ([Hybrid optical assemblies](HYBRID.md)): `route` (`rays` or `wave`), the views, `spots` (each order and wavelength: `predicted`, `measured`, `power`), `values` (`spotsFound`, `spotError`; for a laser `rayRoute` and `routesDiffer`), `components` (each with its model and, for the plate, its fabrication requirements), `statements`, `limitations`, `summary`, `seconds`; an assembly a coupling cannot take is refused with the reason |
| `hybrid.requirements` | `assembly?` | the plate's fabrication requirements (`depth`, `smallestFeature`, `aspectRatio`, `levels`, a statement) and the route the assembly takes |
| `colour.structural` | `design?` (a `structural-colour` design; the open project's when none), `lightAngle?`, `viewAngle?`, `tilt?`, `spectrum?` | the structure's colour from its computed spectral response (`xyz`, `rgb`, `luminance`, `whiteLuminance`, `dominantWavelength`, `predictedWavelength`) and the `pigment` matched to it (the same fields); `spectrum` adds the response and the light's spectrum |
| `colour.illuminants` | | the broadband lights of the colour calculations and their models |
| `wave.coherence` | `light` (`laser`, `sunlight`, `white-led`, `halogen-lamp`), `wavelength?`, `angularRadius?` | `meanWavelength`, `bandwidth`, `coherenceLength` (λ̄²/Δλ), `coherenceWidth` (0.16 λ̄/ρ) and a statement; an unknown light is refused |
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

## The automation transport

LumaForge serves `LumaForgeService` through RESONANT's automation server (ADR-000235,
ADR-000337 decision 4): the same local endpoint, token, discovery file, sessions, permissions
and audit trail as Resonant's, and the contract
`proto/resonant/v1/lumaforge/lumaforge_service.proto` (package `resonant.v1`). The server runs in
the LumaForge process, never in Resonant, and the GUI and every client call the same service.

```bash
lumaforge --serve                         # no window: serve until Ctrl+C or SIGTERM
lumaforge --serve --socket ./lf.sock --allow-files ~/LumaForge
lumaforge --automation my-design.lumaforge  # the window, also serving its open project
```

| Option | Meaning |
|---|---|
| `--serve` | no window: serve the API (prints the endpoint as one line of JSON, then waits) |
| `--automation` | with the window: serve the project the window shows; what a client changes appears in the window |
| `--socket <path>` / `--no-socket` | the Unix-domain socket (default: `lumaforge.sock` in the per-user runtime folder, mode 0600) |
| `--tcp <host:port>` | also listen on loopback TCP (`127.0.0.1:0` picks a port) |
| `--token-file <path>` | where the token is written (default: `lumaforge.token` beside the socket, mode 0600; `LUMAFORGE_AUTOMATION_TOKEN` gives the token) |
| `--discovery-dir <dir>` / `--no-discovery` | the discovery file other tools find the server by |
| `--allow-files <folder>` | offer the files permission, confined to this folder |
| `--open <project>` | with `--serve`: open a project first |

A client connects with the token, opens a session with the permissions it asks for (at most the
server's policy: read, modify and execute; files only with `--allow-files`), and calls:

| RPC | Runs | Permission |
|---|---|---|
| `DescribeLumaForge` | the service: version, every operation with its `access` and `method`, the physics statement, the files folder | none (no session needed) |
| `ReadLumaForge` | an operation that only reads (`project.get`, `workflow.status`, `design.get`, `examples.list`, ...) | read |
| `ModifyLumaForge` | an operation that changes the open design (`project.new`, `workflow.update`, `workflow.confirm`, `conditions.set`, `assembly.set`, `revisions.*`, `examples.open`, `fabrication.select`, `fabrication.save`, `calibration.record`, `experiment.create`, `experiment.update`, `measurement.import`, `measurement.analyze`, `calibration.run`, `calibration.analyze`, `calibration.apply`, ...) | modify |
| `ExecuteLumaForge` | a calculation (`simulation.run`, `design.run`, `study.*`, `fabrication.generate`, `fabrication.optimize`, `replication.assess`, `jobs.prepare`, `examples.check`); it runs to its end before the reply | execute |
| `FilesLumaForge` | an operation that reads or writes files (`project.open`, `project.save`, `target.importImage`, `fabrication.export`, `jobs.export`; `fabrication.save`, `calibration.record` and `calibration.apply` with `scope: user`) and any operation given a `path` or a `directory` (`measurement.import {path}`, `experiment.report {directory}`) | files |

Each request is `{operation, arguments}` (arguments as above, a JSON object), each reply
`{result, project}`: the operation's result and the open project's `{id, name, path,
modified}`. An operation sent through another RPC than its own is refused with
`INVALID_ARGUMENT` naming the right one; an unknown operation is `NOT_FOUND`; a missing
permission `PERMISSION_DENIED`; the service's own errors keep their codes (`invalid-argument`,
`not-found`, `failed-precondition`, `unavailable`, `io`). Relative paths are resolved inside the
files folder, and a path outside it is refused. Every operation that changes something is
recorded in the audit trail (`AuditService.QueryAudit`) as `lumaforge.<operation>` with its
session; reads are not. `ApplicationService.GetApplicationInfo` names the application
(`LumaForge`), its version and whether it has a window (`gui`) or not (`headless`).

With the Python client (`python/resonant_api`):

```python
from resonant_api import connect
from google.protobuf.json_format import MessageToDict

api = connect(socket_path="lf.sock", token_file="lumaforge.token", client_name="my script",
              permissions=["read", "modify", "execute"])
lf = api.LumaForgeService
lf.ModifyLumaForge(operation="project.new", arguments={"name": "Hello light"})
lf.ModifyLumaForge(operation="workflow.update",
                   arguments={"stage": "target", "settings": {"kind": "text", "text": "HELLO"}})
for stage in (1, 2, 3, 4):
    lf.ModifyLumaForge(operation="workflow.confirm", arguments={"stage": stage})
lf.ExecuteLumaForge(operation="design.run", arguments={"quality": "preview"})
design = MessageToDict(lf.ReadLumaForge(operation="design.get").result)
print(design["description"], design["design"]["analysis"]["metrics"]["ncc"])
```

The tests (`tests/lumaforge/test_lumaforge_automation.cpp`) exercise the contract, a server in
process (sessions, permissions, routing, audit), the `lumaforge --serve` executable (a design
calculated and validated, files kept inside their folder, a clean exit on SIGTERM) and this
Python client.
