# Physical computing: automation API and MCP

**Status:** current (REQ-CHAT-20261128-143, -149, -151, -152; ADR-000259). The contract is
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
| `AcquirePhysicalComputingMeasurement` | modify | a synthetic acquisition imported into the laboratory, labelled synthetic (no hardware) |
| `GetPhysicalComputingExperiment` | read | the experimental workflow of a laboratory study that links a design |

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
| `study` | study (`rapn-1`) | the RAPN-1 reference study |
| `full-wave` | configuration, drive, cellSize, duration, sourceHeight, waveform, frequency, cycles, backend, frames, frameStride, viscous, recorded, useRecorded | a Helmholtz network's own geometry in the FDTD solver against the lumped network, with frames of the field (`RAPN_1_FULL_WAVE.md`) |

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

## Workflow and Demo Studio actions

`computing.network-visibility {design, device, visible}` shows or hides the scene objects a
design's network refers to (`coupling/ComputingActions.h`). Demo Studio runs a stored design's
request with `run {"what": "computing.request", "design", "request"}` and shows the Studio's views,
field planes, frames and playback with `show {"panel": "computing", "view", "plane", "frame", "play"}`.
