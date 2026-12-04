# Field-programmable materials: automation API and MCP

**Status:** current (REQ-CHAT-20261128-160, -161, -162; RES-FPCM-032, -036, -037..040).
**Proto:** `proto/resonant/v1/fpcm/fpcm_service.proto` (`FieldProgrammableMaterialService`); the
laboratory's in `LaboratoryService`.

## Methods

| Method | Permission | What |
|---|---|---|
| GetFpcmCatalog | read | families, mechanisms, controls, laws, envelope classes, edits, evaluations, jobs, configurations, laboratory models, characterizations, the reference application EPEWL-1 with its design, limitations |
| GetFpcmWorkspace | read | the project's workspace |
| EvaluateFpcm | read | every evaluation (below); nothing changes |
| EditFpcm | modify | one edit as one undoable change; a calibration profile is not editable |
| StartFpcmJob | execute | simulate, sweep, compare, wave, sensitivity, inverseDesign, scene, export, lensStudy as cancellable jobs |
| GetFpcmResult | read | a finished job's result |
| LaboratoryService.GetLaboratoryModelParameters, ImportDataset, CompareWithPrediction, StartCalibration, AcceptCalibration, ValidateCalibration, ApplyCalibration | read, modify, execute | the laboratory's, with the models `fpcm.induced-strain`, `fpcm.shunt-response`, `fpcm.switching`; ApplyCalibration of an fpcm model makes a calibrated material copy |

## Evaluations

`describe`, `mechanism`, `respond`, `field`, `properties`, `wave`, `compare`, `sweep`, `simulate`,
`inverseDesign`, `sensitivity`, `transition`, `cycle`, `uncertainty`, `validation`, `scene`, `export`
(stage 8); `lens`, `lensStudy` (stage 9); `synthetic` (a labelled synthetic measurement file, `{"spec":
{"model" | "kind", ...}}`) and `characterize` (`{"kind": hysteresis | cycling | temperature | switching,
"material", data arrays}`) (stage 10).

## MCP

The six tool rows `get_fpcm_catalog`, `get_fpcm_workspace`, `evaluate_fpcm`, `edit_fpcm`,
`start_fpcm_job`, `get_fpcm_result` are **not offered yet**: `python/resonant_api/mcp.py` is held by
another request. The Python client (`resonant_api`) and every protobuf client reach all of the above;
the laboratory's MCP tools reach the fpcm models through their model ids.

## Demo Studio actions

| Action | Parameters |
|---|---|
| `run` with `what: fpcm.evaluate` | `request`: an evaluation (run through the studio, its result shown in its section) or an edit (one undoable step) |
| `show` with `panel: fpcm` | `section` (mechanism, states, electrodes, field, simulation, design, transition, validation); `dataset` (a dataset of the last computed scene, added to the viewport as a layer) |
| `export` | `method: FieldProgrammableMaterialService/EvaluateFpcm`, `request: {"evaluation": {...}}`, `file` |
