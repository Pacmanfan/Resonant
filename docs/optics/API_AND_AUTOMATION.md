# The optical engine through the automation interface

REQ-CHAT-20261206-006 (Sculpting Light, PART VIII), RES-COPT-031 and RES-COPT-032.

Everything the optical engine does is reachable through one application service, `OpticsService`.
The protobuf contract, the Python client and the MCP tools expose that service. The Optical
Engineering workspace and Demo Studio (phase 5) call the same service. Below the service is one
funnel, `src/core/coupling/OpticsOperations`, which takes the engine's own JSON documents and runs
the engine's own functions. There is no other path, and none for the demonstrations: the eight
Sculpting Light configurations are documents in `examples/optics`, run by the same operations.

## Layers

| Layer | Where | What it does |
|---|---|---|
| Funnel | `src/core/coupling/OpticsOperations.{h,cpp}` | resolves a document, runs an operation, builds the result document, exports |
| Service | `src/core/services/OpticsServices.cpp` (`OpticsService` in `Services.h`) | permissions, the scenes the project keeps (undoable), jobs, the results the session keeps |
| Contract | `proto/resonant/v1/optics/optics_service.proto` | ten RPCs with `Struct` payloads |
| Adapter | `src/automation_api/Handlers.cpp` | the RPCs onto the service |
| Clients | `python/resonant_api` (client, MCP tools) | `api.OpticsService.<Rpc>(...)`, `TOOLS` |

## Documents

| Kind | Format | Runs as |
|---|---|---|
| `scene` | `resonant.optical-scene` | forward |
| `caustic-design` | `resonant.caustic-design` | design, forward (element unmodified), analysis, sensitivity |
| `chromatic-study` | `resonant.caustic-design` with `chromatic` | design (the base case and its variants), analysis and sensitivity of the base case |
| `multi-condition-design` | `resonant.multi-condition-design` | design, forward (each condition, element unmodified) |
| `spatial-design` | `resonant.spatial-design` | design (traced in three dimensions as part of it) |

The formats are documented in `OPTICAL_ENGINE.md`, `INVERSE_DESIGN.md`,
`MULTI_CONDITION_AND_SPECTRAL.md` and `SPATIAL_AND_BEAM_SHAPING.md`.

A request names its document in one of four ways:

| Key | What it names |
|---|---|
| `"document": {...}` | the document inline; `"baseDirectory"` is where its relative files (pictures, SVG) are read from |
| `"example": "<id>"` | one of the eight configurations; `"selected"` picks one of its named targets |
| `"scene": "<name>"` | a scene or design the project keeps |
| `"file": "<path>"` | a file; needs the files permission |

`"fidelity"` (`preview`, `standard` or `high`) and `"rays"` override the document's settings.

## Operations

| Operation | Needs | Returns |
|---|---|---|
| `validate` | a document | `{"valid", "error", "kind"}`; nothing runs |
| `forward` | a document | the trace summary (fidelity, seed, rays, ledger, probes), the irradiance maps, the volumes' peaks |
| `design` | a design document | the design report, the maps (`target`, `initial`, `final`, or one pair per condition or plane), the geometry, the designed scene, the beam and spot analysis |
| `analysis` | `"result"` or a document; `"map"` (`final`, `initial`), `"inset"`, `"spots"`, `"radius"` | beam-shaping metrics (uniformity, deviation, efficiency, noise bound) and spot metrics |
| `sensitivity` | `"result"` or a document; `"parameter"`, `"values"`, `"sweepRays"` | the sweep: per value, the picture's metrics, the beam metrics and the efficiency |
| `compare` | `"results"` (ids), `"map"`, `"target"` (a result id) | the maps on one scale and against the target |

`EvaluateOptics` runs an operation now. It blocks the caller, and in the GUI the user interface,
until the operation ends, so it is meant for validation, forward simulations and preview designs.
`StartOpticsJob` runs the same operation as a job. Progress, the current phase and cancellation
go through `JobService`, and the job works on the project as it was when it started. Either way,
the session keeps the result; its id is in the answer (`resultId`) or in the job's results.

## Results

A result document (`resonant.optics-result`, version 1) has:

- `report`: the engine's own report. For a design this is the design report (`resonant.design-report`, ...).
- `maps`: each map has `id`, `nx`, `ny`, `width`, `height`, `quantity`, `unit`, `cellArea` and
  `values`. The values are power per cell in W (a design's `target` is relative), row-major with
  row 0 at y = -height/2.
- `geometry`: the designed face's heights in metres on its node grid (`nx` x `ny` over
  `width` x `height`), with the element's type and thickness and the sag.
- `scene`: the designed scene, a scene document that traces the designed element (`scenes`: one
  per condition).
- `analysis`, `sensitivity`, `comparison`, depending on the operation.

`GetOpticsResult` returns the summary: without the maps' values, the heights and the scene,
unless `include` asks for `maps`, `geometry`, `scene` or `all`.

The session keeps the latest six runs in full: traces, ray paths and the design objects. It also
keeps the latest design of each kept scene in full, however many runs followed it, so that each
scene's design can still be viewed and analysed (the flagship presentation shows all eight again at
its end; REQ-CHAT-20261206-009). Analysis and sensitivity of a kept result, the views, and the
engine's own outputs at export need a run that is still kept. An older result keeps its document
only.

## Views

`GetOpticsView(result_id, view, options, datasets)` returns one of the Optical Engineering
workspace's six views of a result whose run is still kept (REQ-CHAT-20261206-007, RES-COPT-033).
`coupling/OpticsVisualization` builds it from the run's own scene, trace and design, so the GUI
and the automation interface show the same numbers.

| `view` | Shows |
|---|---|
| `engineering` | the layout to scale (elements, targets, sources, volumes), the targets coloured by irradiance, the ledger |
| `rays` | a sample of the traced rays, coloured by wavelength (several) or power (one) |
| `surface` | the designed face's heights, exaggerated by a stated factor (`exaggeration`, 0 = automatic) |
| `irradiance` | the irradiance on each target, and on one (`target`) as a two-dimensional heat map in the target's own frame (mm) |
| `volume` | the energy density in the run's volumes; refused when the run traced none |
| `presentation` | the light on the screen in the colour of the source's spectrum, exposed (`exposure`, `bloom`) and tone-mapped: a display, not a measurement |

`options`:

- `case`: `final` (default) or `initial`, for a design;
- `condition`: one condition of a multi-condition design;
- `variant`: one case of a chromatic study.

The answer is the view's summary:

- `view`, `title`, `notes` and `quantities`.
- `case`: a label; `shows`: what is shown, by id (`case`, `condition`, `variant`).
- `camera` and `bounds`. An irradiance view faces its target from the side the light arrives
  from (`cameraFrom`), with the target's up as the picture's up, so a picture designed on the
  target reads as designed.
- `items`: each layer's dataset with its quantity, unit and frame.
- `picture`: for the presentation, its `width`, `height` and pixels (`data`: 8-bit RGB, rows from
  the top, base64).

With `datasets`, each dataset also travels in the visualization engine's JSON form.

## Export

`ExportOpticsResult(result_id, folder, formats)` needs the files permission. `formats` selects
among the following; empty means all:

| Format | Files |
|---|---|
| `json` | `result.json` |
| `csv` | `map-<id>.csv` (W per cell), `geometry-heights.csv` (m) |
| `stl`, `obj` | `element.stl`, `element.obj` |
| `engine` | the engine's own outputs, while the run is kept: pictures (`target.png`, `final.png`, ...), `report.json`, VTK volumes, ray paths |

The element files are closed solids built by `fabrication::buildRelief`:

- a plate's designed face on top of its thickness, with its flat back at z = 0;
- a mirror's surface on a 2 mm backing.

## Scenes the project keeps

| RPC | What it does |
|---|---|
| `SetOpticsScene(name, source)` | keeps a document under a name; `source` names it like a request |
| `SetOpticsScenePart(name, part, value)` | sets one member (`source`, `sources`, `element`, `elements`, `media`, `ambient`, `target`, `targets`, `distribution`, `selected`, `settings`, `volumes`, `probes`, `parts`, `conditions`, `chromatic`, ...); a null value removes it |
| `DeleteOpticsScene(name)` | removes it |
| `ListOpticsScenes`, `GetOpticsScene` | read them back |

Each change is validated by the engine first; a document the engine refuses is not kept. Changes
are undoable (`ProjectService.Undo`) and saved with the project in the extension `optics`.

Materials come from two places:

- the reference materials in the catalog, used as `{"reference": "pmma"}`;
- the project's materials with an optical model, used as `{"material": id}`. They are edited
  through `MaterialService`, like every material.

## Python

```python
from resonant_api import connect
api = connect(socket_path=..., token=..., permissions=["read", "modify", "execute", "files"])
catalog = api.OpticsService.GetOpticsCatalog().catalog            # the eight configurations, materials, ...
api.OpticsService.SetOpticsScene(name="beam", source={"example": "h-beam-shaping", "selected": "uniform-disc"})
job = api.OpticsService.StartOpticsJob(evaluation={"operation": "design", "scene": "beam", "fidelity": "preview"}).job
done = api.wait_for_job(job.job_id)                                # progress through JobService
rid = done.results[-1].id
result = api.OpticsService.GetOpticsResult(result_id=rid, include=["geometry"]).result
api.OpticsService.ExportOpticsResult(result_id=rid, folder="/tmp/beam", formats=["stl", "csv"])
```

## MCP tools

| Tool | Level |
|---|---|
| `get_optics_catalog`, `list_optics_scenes`, `get_optics_scene`, `evaluate_optics`, `get_optics_result`, `get_optics_view` | read |
| `set_optics_scene`, `set_optics_scene_part`, `delete_optics_scene` | modify |
| `start_optics_job` | execute (with `wait_for_job`, `cancel_job`) |
| `export_optics_result` | files |

## Where the examples are found

The examples folder (`examples/optics`) is found, in order:

1. under `RESONANT_RESOURCE_ROOT`;
2. in an installation's `share/resonant`;
3. upwards from the executable's folder (a build tree, the bundle);
4. upwards from the working folder.

The catalog names the folder it found (`examplesDirectory`), or none.

## Verification

- `tests/core/test_optics_service.cpp`:
  - `OpticsOperations.*`:
    - the catalog;
    - the eight configurations validated by kind and designed through the funnel at preview
      fidelity;
    - refused requests.
  - `OpticsService.*`:
    - scenes kept, edited member by member, refused when invalid, undone;
    - a forward simulation's maps against its ledger;
    - a design job with progress, then analysis, a sensitivity sweep, a comparison and an export
      (STL and OBJ solids, CSV, the engine's outputs);
    - a cancelled job;
    - a read-only caller refused every change, job and file.
- `tests/core/test_optics_visualization.cpp` (`OpticsVisualization.*`): the six views of each
  kind of run against the run's own numbers.
- `python/tests/test_optics_api.py`: the same against the headless host over the automation
  socket, including the views of a design (`GetOpticsView`), and the MCP tools' levels.
- `AutomationApi.TheDispatcherImplementsExactlyTheContractsMethods`: every RPC has a handler.
