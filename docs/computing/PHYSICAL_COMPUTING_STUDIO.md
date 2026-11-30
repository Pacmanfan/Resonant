# The Physical Computing Studio, Its Views and Its Automation

**Status:** current (REQ-CHAT-20261128-149, RES-PHC-036..039, ADR-000259). Prompt 36, sections 12, 13 and 14.
Code: `src/core/coupling/ComputingRequests.h`, `ComputingViews.h`, `PhysicalComputingService`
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
| error | the errors, the requested against the realized weights |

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

The MCP tools have the same names in lower case with underscores (`run_physical_computing`, ...).
No method substitutes a digital computation for a physical simulation: a request a backend does not
execute is refused with the reason.

## The studio

**Panels > Physical Computing Studio**: the design (JSON, from the catalog's example), validation
with each issue's place, keeping it in the project, requests of every kind with a template each,
the views in the order of the operation, the computation records of the physical and digital parts,
and the provenance. The design is edited as text; there is no graphical network editor yet.
