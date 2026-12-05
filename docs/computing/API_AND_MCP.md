# Physical computing: automation API and MCP

**Status:** current (REQ-CHAT-20261128-143, -149, -151, -152, -170, -166, -169; ADR-000259, ADR-000304, ADR-000314, ADR-000318). The contract is
`proto/resonant/v1/computing/physical_computing_service.proto`; the generated reference is
`docs/reference/PROTOBUF_API.md` (never edited by hand). The Python client is `resonant_api`; the
MCP tools are in `python/resonant_api/mcp.py`. Every method goes through
`PhysicalComputingService` (or, for the workflow, `LaboratoryService`) of the session, exactly as
the Physical Computing Studio does.

## Methods

| Method | Permission | What it does |
|---|---|---|
| `DescribePhysicalComputing` | read | the catalog (computation classes, data labels, layers, every kind with its parameters, status and stage) and its example design |
| `ValidatePhysicalComputingDesign` | read | validates a design against the catalog and itself: issues, the normalized design, content keys, layers, realizability |
| `ListPhysicalComputingDesigns` | read | the designs kept in the project (extension `physical-computing`) |
| `SetPhysicalComputingDesign` | modify | keeps a valid design (one undoable step), replacing the one with its id |
| `DeletePhysicalComputingDesign` | modify | removes a kept design (one undoable step) |
| `RunPhysicalComputing` | read | runs a request (below) and returns its result; changes nothing |
| `StartPhysicalComputingJob` | execute | runs a request as a job (progress, cancellation); the result is kept in the session |
| `GetPhysicalComputingResult` | read | the result of a finished job |
| `GetPhysicalComputingViews` | read | the views of a result: curves from its own numbers and the operation's pipeline |
| `AcquirePhysicalComputingMeasurement` | modify | a synthetic acquisition imported into the laboratory, labelled synthetic (no hardware); a programmed design is acquired through the project's materials, and its `truth` may state material parameters (`material:<material>.<name>`) |
| `GetPhysicalComputingExperiment` | read | the experimental workflow of a laboratory study that links a design |
| `EditPhysicalComputingDesign` | modify | edits a kept design (one undoable step): `{"op": "set", "section", "item"}`, `{"op": "remove", "section", "id"}` or `{"op": "material-state", "configuration", "setting"}`; validated and checked against the project's materials before it is kept; a changed device, configuration and design become new revisions chained to the previous keys |
| `ExportPhysicalComputingResult` | read | a result (`result`, or `resultId` of a job) as `json` with its provenance or as `csv` of its views |
| `CreatePhysicalComputingExperiment` | modify | a laboratory study with its measurement plan for a kept design's configuration (`designId`, `configuration`, `excitation`, `readout`, `input`, `output`, `id`, `name`, `objective`); nothing is measured |

## Requests (`RunPhysicalComputing`, `StartPhysicalComputingJob`)

A request names its `kind`, the design (`design` inline or `designId` stored) and the kind's
fields; an unknown field is refused. The result has the format
`resonant.physical-computing-result`: the request, the design's content key and the result,
whose parts carry their computation records (`coupling/ComputingRequests.h`).

| Kind | Fields | Result |
|---|---|---|
| `operation` | operation, configuration, inputs, frequencies, sampleRate, duration, output, sensitivity, backend, cellSize | encode, solve, read, decode, the digital reference, the comparison |
| `benchmark` | benchmark, inputs, sampleRate, monteCarloSamples, targetErrorProbability, integrity | references with their provenance, accuracy, noise (each repeat measured), robustness, capacity with the dynamic range, cost inside the boundary (a digital system only inside an equivalent boundary); with `integrity`, each configuration's checks |
| `integrity` | configuration, frequency, frequencies, sampleRate, settlingTolerance, maximumDuration, backend, cellSize | the numerical integrity of the configuration's model and the claims its record permits (`NUMERICAL_INTEGRITY.md`) |
| `compare` | operation, configurations, inputs, frequencies, output, sampleRate | one operation on several configurations |
| `topology` | configuration | the physical graph with the model's coefficients |
| `transition` | from, to, rateLimit, timeConstant, holdingPower, powerPerUnitRate, idealized, channel, amplitude, frequency, tolerance, output, before, after | a reconfiguration by an actuator: ledger, settling, cost |
| `characterize` | configuration, noiseRms, noiseTrials, basinGrid, driveAmplitude, driveFrequency, lyapunovPeriods, seed | a nonlinear configuration's states, loop, threshold, basins, chaos |
| `field` | configuration, frequency, inputs, samples, margin | the free-field interference pressure on a plane (a visualization dataset) |
| `study` | study (`rapn-1`, `papn-1`) | the RAPN-1 reference study; the PAPN-1 study of the programmed network (computed with the project's materials, `PAPN_1.md`) |
| `full-wave` | configuration, drive, cellSize, duration, sourceHeight, waveform, frequency, cycles, backend, frames, frameStride, viscous, recorded, useRecorded | a Helmholtz network's own geometry in the FDTD solver against the lumped network, with frames of the field; its pistons' traces and ledgers (`pistons`) when it has pistons (`RAPN_1_FULL_WAVE.md`, `PAPN_1_FULL_WAVE.md`) |
| `program` | configuration, frequency | the material programming of a configuration stage by stage: each cell's setting, state and constitutive response, each element's parameter, the electrical control (a shunt applies no field), the operating limits; reduced-order record |
| `transfer` | configuration, input, output, frequencies (or from, to, points), backend, cellSize | H(omega; q, c), a transfer relationship computed by the configuration's model (through its material state when programmed) |
| `encode` | encoding and values, or excitation; sampleRate, duration | the waveforms on the channels (labelled synthetic: a drive, not a measurement) |
| `material-encoding` | encoding, values, samples, seed, coverage | a material-state encoding's round trip: control, state, property, decoded value, error, uncertainty, resolution |
| `reference` | operation, inputs, frequencies | the conventional digital reference from the operation's own parameters (digital, labelled reference); refused where the reference is the network's own response |
| `decode` | encoding, measured `{sampleRate, startTime, channels}`, label, analysisStart, delay, noiseRms, quantizationStep | recorded samples decoded with their uncertainty; the caller states the samples' label and the result carries it |
| `nonlinear-response` | configuration, input, output, levels, from, to, points, transferFrequency, amplitudes, linearTolerance, noiseRms, noiseTrials, seed, sensitivity, lyapunovPeriods | a nonlinear configuration as a processing system: sweeps up and down with jumps and hysteresis (the Duffing harmonic balance as reference), the nonlinear transfer and its linear operating range, coupled modes, coexisting responses, noise, sensitivity, deterministic or chaotic, and the register of nonlinear operations (`NONLINEAR_COMPUTING.md`) |
| `programmability` | device, frequency | what the device's field-programmable materials can change, each of the ten changes of Prompt 37 section 5 with its computed range or the reason it is not supported (`FIELD_PROGRAMMABLE_NETWORKS.md`) |
| `operation-profile` | operation, device | the operation's profile on the device (task, mechanism, material family, structure, encodings, controls, operating range, measurement, decoder, reference, fidelity, limitations), what each configuration performs (calculated) and the feasibility verdict before optimization |
| `switching` | sequence, frequencies, switchEnergyPerCell, transient, amplitude, frequency, input, output, tolerance | a sequence of configurations: keys and responses checked for reproducibility, each switch's cells, control energy and transient |
| `adaptive` | configurations, schedule, controller, sensing, input, output, amplitude, duration, sampleRate, noiseRms, seed, window, controlPeriod, hysteresis, dwell, requireLock, switchEnergyPerCell, settlingTolerance | an adaptive run in time: sensing, tracking, selection among material states, lock, settling, switching overhead, stability; hybrid with a controller (`ADAPTIVE_COMPUTING.md`) |

A design with programmable elements runs with the project's field-programmable materials (the
service passes them; a job copies them when it starts); every kind that runs on a network then
reports the material state of the configurations it rests on. Without the materials, nothing
programmed is computed.

### Section 20's operations

| Operation | How |
|---|---|
| create a physical computing system | `SetPhysicalComputingDesign` |
| define computational tasks | `EditPhysicalComputingDesign` (`set` the `task`, or an object of `representations`, `operations`, `sequences`) |
| configure input encoding | `EditPhysicalComputingDesign` (`encodings`, `excitations`); `encode` shows the waveforms |
| build physical networks | `EditPhysicalComputingDesign` (`devices`) |
| configure material states, electrical control | `EditPhysicalComputingDesign` (`material-state`: shunts, channel controls, snapshots; or `configurations`); `program` computes them |
| run physical simulations | `operation`, `field`, `full-wave`, `characterize`, `study` (run or job) |
| calculate transfer functions | `transfer` |
| decode outputs | an `operation` decodes its output; `decode` decodes recorded samples; `material-encoding` decodes a material state |
| run digital references | `reference` (and every `operation` carries its reference) |
| benchmark results | `benchmark`, `integrity` |
| compare configurations | `compare`; `switching` (a sequence, reproducibility); `operation-profile` (what each configuration performs) |
| perform robustness analysis | the `benchmark`'s robustness (Monte Carlo over the uncertainty model against the linear estimate); an `operation` with `sensitivity` |
| export results | `ExportPhysicalComputingResult` |
| create laboratory experiments | `CreatePhysicalComputingExperiment`, then `AcquirePhysicalComputingMeasurement` (synthetic) and `GetPhysicalComputingExperiment` |

A `full-wave` request may name `recorded` (a path relative to the project's folder): a recorded
result of the same design revision and configuration, used when the machine has no usable CUDA
device or when `useRecorded` is true; the result then says it is a recorded run and where it came
from. A recorded run of another revision of the design is refused.

## MCP tools

`describe_physical_computing`, `validate_physical_computing_design`,
`list_physical_computing_designs`, `set_physical_computing_design`,
`delete_physical_computing_design`, `run_physical_computing`, `start_physical_computing_job`,
`get_physical_computing_result`, `get_physical_computing_views`,
`acquire_physical_computing_measurement`, `get_physical_computing_experiment` - one per method,
with the method's permission level. They are tested by `python/tests/test_physical_computing_api.py`.
Every request kind, the Studio's and those of field-programmable networks and adaptation
(`programmability`, `operation-profile`, `switching`, `adaptive`, REQ-CHAT-20261128-166) and `nonlinear-response`
(REQ-CHAT-20261128-169) included, is
reached through `run_physical_computing` and `start_physical_computing_job`. `EditPhysicalComputingDesign`, `ExportPhysicalComputingResult` and
`CreatePhysicalComputingExperiment` are methods of the API and the Python client and not yet MCP tools:
the MCP adapter (`python/resonant_api/mcp.py`) was held by another request when REQ-CHAT-20261128-170
and -172 were made (RES-PHC-081).

## Workflow and Demo Studio actions

`computing.network-visibility {design, device, visible}` shows or hides the scene objects a
design's network refers to (`coupling/ComputingActions.h`). Demo Studio runs a stored design's
request with `run {"what": "computing.request", "design", "request"}` and shows the Studio's views,
field planes, frames and playback with `show {"panel": "computing", "view", "plane", "frame", "play"}`.
