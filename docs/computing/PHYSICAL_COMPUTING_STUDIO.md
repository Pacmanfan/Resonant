# The Physical Computing Studio, Its Views and Its Automation

**Status:** current (REQ-CHAT-20261128-149, RES-PHC-036..039, ADR-000259; extended by REQ-CHAT-20261128-170, RES-PHC-072..077,
ADR-000304; REQ-CHAT-20261128-166, RES-PHC-082..087, ADR-000314: four request kinds; REQ-CHAT-20261128-169, ADR-000318: nonlinear-response). Prompt 36, sections 12, 13 and 14; Prompt 37, sections 15, 16 and 20.
Code: `src/core/coupling/ComputingRequests.h`, `ComputingViews.h`, `ComputingStudio.h`, `PhysicalComputingService`
(`src/core/services/Services.h`), `src/app/PhysicalComputingPanel`. Help: `concepts.physical-computing`.

## Requests

Every computation is a request: `{"kind", "design" | "designId", ...fields}` with the kinds

| Kind | Fields | Runs |
|---|---|---|
| operation | operation, configuration, inputs, frequencies, sampleRate, duration, output, sensitivity, backend, cellSize | `runComputingOperation` |
| benchmark | benchmark, inputs, sampleRate, monteCarloSamples, targetErrorProbability | `runBenchmark` |
| compare | operation, configurations, inputs, frequencies, output, sampleRate | `compareConfigurations` |
| topology | configuration | `computingTopology` |
| transition | from, to, rateLimit, timeConstant, holdingPower, powerPerUnitRate, idealized, channel, amplitude, frequency, tolerance, output, before, after | `simulateTransition` |
| characterize | configuration, noiseRms, noiseTrials, basinGrid, driveAmplitude, driveFrequency, lyapunovPeriods, seed | `characterizeNonlinear` |
| field | configuration, frequency, inputs (channel: [re, im]), samples, margin | `interferenceField` |
| integrity, study, full-wave | see `API_AND_MCP.md` | `checkNumericalIntegrity`, `runRapnStudy`, `runHelmholtzFullWave` |
| program | configuration, frequency | `programConfiguration` (the material stage, then the element parameters) and `networkResponseStage` (the network's response) |
| transfer | configuration, input, output, frequencies or from/to/points, backend, cellSize | `programmedTransfer`, or the backend's `computingTransfer` |
| encode | encoding and values, or excitation; sampleRate, duration | `computing::encode`, `excitationSignals` |
| material-encoding | encoding, values, samples, seed, coverage | `materialStateRoundTrip` |
| reference | operation, inputs, frequencies | `computing::References` (second-order band-pass, weighted sum, stated phase or delay) |
| decode | encoding, measured, label, analysisStart, delay, noiseRms, quantizationStep | `computing::decode` |
| nonlinear-response | configuration, input, output, levels, from, to, points, transferFrequency, amplitudes, linearTolerance, noiseRms, noiseTrials, seed, sensitivity, lyapunovPeriods | `nonlinearResponse` (module E; `NONLINEAR_COMPUTING.md`) |
| programmability | device, frequency | `programmableChanges` (module C; `FIELD_PROGRAMMABLE_NETWORKS.md`) |
| operation-profile | operation, device | `operationProfile` (module A) |
| switching | sequence, frequencies, switchEnergyPerCell, transient, amplitude, frequency, input, output, tolerance | `switchConfigurations` (module C) |
| adaptive | configurations, schedule, controller, sensing, and the sensor, tracker and controller settings | `runAdaptiveComputing` (module C; `ADAPTIVE_COMPUTING.md`) |

A design with programmable elements runs with the project's field-programmable materials, which the
service passes (RES-PHC-073): operations through `runProgrammedOperation`, benchmarks and integrity
with the materials, the other network kinds on the network the materials resolve, each result with the
material states of the configurations it rests on.

Unknown kinds and fields are refused. A result has the format
`resonant.physical-computing-result` and repeats its request and the design's content key.

## Views

`computingViews(result)` turns a result into plot data of the application's line plot, from the
result's own numbers only; `computingPipeline` lists the operation's stages with their views:

| Stage | Views |
|---|---|
| input | the request's input values |
| field | the combined output with each input's part; the wave field of a free-field device (`field` request) |
| network | transfer magnitude and phase, states after pulses, a transition's envelope, a nonlinear loop |
| measured | the output as read |
| decoded | the decoded value against the digital reference |
| reference | the reference curves |
| error | the errors, the requested against the realized weights, a filter's error across the band |

A programmed result adds three stages before the network (RES-PHC-075):

| Stage | Views |
|---|---|
| control | each cell's electrical control: its shunt (a passive shunt applies no field), or its channel voltage |
| material | the material state of each cell (`material-state`: a capacitive shunt's capacitance, other shunts as labelled markers) |
| constitutive | each cell's effective modulus (`constitutive`), its loss factor where a resistive shunt makes one (`loss-factor`), and the element parameters (`elements`) |

The Studio's stage selector shows a stage's views, so that a computation is followed from the input
through the material state and the network to the decoded output, the reference and the error. The
encode, material-encoding, reference and decode kinds have their own views (`waveforms`, `phasors`,
`round-trip`, `encoded-property`, `reference`, `reference-phase`, `decoded-values`).

The wave field is the complex pressure of all sources together on a plane through the device's
nodes, computed by the acoustic field evaluator (free-field model) for the encoded inputs and
wrapped as a dataset of the visualization engine (`coupling::acousticFieldDataset`). A lumped
network has no field in space and shows none.

## The service and the API

| Method | What it does |
|---|---|
| DescribePhysicalComputing | the catalog, the request kinds, the example design |
| ValidatePhysicalComputingDesign | issues with their places, normalized design, keys, layers, realizability |
| ListPhysicalComputingDesigns / SetPhysicalComputingDesign / DeletePhysicalComputingDesign | designs kept in the project extension `physical-computing`; set and delete are single undoable steps; a stored design is valid |
| RunPhysicalComputing | runs a request and returns its result |
| StartPhysicalComputingJob / GetPhysicalComputingResult | the same as a job (progress and cancellation like every job); its result is kept in the session |
| GetPhysicalComputingViews | the views and the pipeline of a result |
| EditPhysicalComputingDesign | a section's object set or removed, or a configuration's material state, as one undoable step with chained revisions |
| ExportPhysicalComputingResult | a result as JSON with its provenance, or its views as CSV |
| CreatePhysicalComputingExperiment | a laboratory study with its measurement plan for a kept design's configuration |

The MCP tools have the same names in lower case with underscores (`run_physical_computing`, ...).
No method substitutes a digital computation for a physical simulation: a request a backend does not
execute is refused with the reason.

## The studio

**Panels > Physical Computing Studio**: the design (JSON, from the catalog's example or a kept one),
validation with each issue's place (and the stale material references and values outside the
validated range), keeping it in the project, requests of every kind with a template that fits the
design, the views by stage, the computation records of the physical and digital parts, and the
provenance of every run of the session with its export.

### The modules (RES-PHC-072)

The module list on the left holds the Studio's eleven modules (`coupling::computingStudioModules`).
Each is a view of the one design, never data of its own:

| Module | Edits | Runs | Opens | Actions |
|---|---|---|---|---|
| A Computational Task Designer | task | reference | | |
| B Physical Architecture Designer | devices | topology | geometry, material library, resonators (Acoustics), metamaterial cells (Mechanics), Programmable Structures | import a network from a design or project file |
| C Material Programming | configurations | program, transition | Material State, Programmable Structures | a configuration from a programmable structure's saved configuration |
| D Input Encoding | encodings, excitations | encode, material-encoding | | |
| E Physical Simulation | | operation, transfer, field, full-wave, characterize, study | | |
| F Readout and Decoding | readouts, calibrations, noiseModels | decode, material-encoding | | |
| G Digital Reference | references | reference, operation | | |
| H Benchmarking | benchmarks, uncertaintyModels | benchmark, integrity | | |
| I Configuration Comparison | configurations | compare, transfer | | |
| J Experimental Validation | validations | | Laboratory | plan a laboratory experiment, a synthetic acquisition, the experimental workflow |
| K Provenance | | | | export the selected run |

A module page shows its objects as a table, its part of the design as JSON (**Apply to design**
writes it into the design, which is then validated whole), its request kinds (**Prepare request**
selects the kind with a template for the design on the Run page), the existing editors it works
with (**Open** raises that panel of the main window) and its other actions (**Do**, with their fields
as JSON). The modules' design parts are the design's own sections, so two modules can never disagree.

### Provenance (RES-PHC-077)

Each run is kept in the session's history (**Provenance**): the request with its inputs and solver
settings, the design key, revision and parent key, each device's revision, key, backend and model
fidelity, each configuration's revision and key, the material revisions, the calibration profiles,
a programmed configuration's material state and every computation record in the result. **Export
JSON** writes the result with this provenance; **Export CSV** writes its views' curves.

### Limitations

- The design's parts are edited as JSON in their modules, with tables to read them; there is no
  graphical network editor.
- The field-programmable materials, regions, electrodes and channels are read from the project and
  referred to by id and revision, not edited here (their workspace is REQ-CHAT-20261128-160). The
  example `examples/computing/programmable-resonator.resonant` keeps a shunted layer and its strips.
- No implemented mechanism programs an element by a voltage (RES-PHC-068): every programmed element is
  shunt-controlled, so the control stage shows each cell's shunt and no solved field.
- Wave propagation through a programmed material is not a computing backend; a region's cells are
  plotted by index, not mapped in the 3D view; a material-state transition is shown as the response
  envelope through the stiffness change, not animated.
- Experimental sensors are the readout's sensor models; acquisition hardware is reached through the
  laboratory, and without hardware a synthetic acquisition stands in, labelled synthetic. A
  programmed network is measured, calibrated (into new revisions) and validated there
  (`EXPERIMENTAL_VALIDATION.md`, REQ-CHAT-20261128-172).
