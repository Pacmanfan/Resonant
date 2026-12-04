# Field-Programmable Materials Studio, Visualization and Automation

**Requirements:** `docs/requirements/fpcm.md` RES-FPCM-027..032
**Decision:** ADR-000312
**Code:**

- `src/core/coupling/FpcmOperations.h` (the catalog, edits, configurations, evaluations)
- `src/core/coupling/FpcmVisualization.h` (the datasets)
- `src/core/services/FpcmServices.cpp`
- `proto/resonant/v1/fpcm/fpcm_service.proto`
- `src/app/FpcmPanel.h`, `FpcmController.h`, `src/app/forms/FpcmPanel.ui`

**Tests:** `tests/core/test_fpcm_studio.cpp`, `tests/app/test_fpcm_panel.cpp`, `python/tests/test_fpcm_api.py`
**Example:** `examples/fpcm/programmable-plate.resonant`
**Status:** current (stage 8 of the second Prompt 36)

The field-programmable materials of stages 1 to 7 reach the user through the existing
architecture: the core's named operations, one application service with jobs, the protobuf
automation interface with its Python client (the MCP tool rows follow, see below), the visualization data model, and a
dockable panel of focused sections. Nothing here computes physics of its own.

## The chain the studio shows

```
channel voltages --(coupled static piezoelectric solid, monolithic)--> potential, field, strain, stress
      field per cell --(the mechanism, one way)--> material state and property maps
shunt configuration --(laminates in the Kirchhoff plate, one way)--> wave field, energy, scattering
```

The voltage-driven chain and the shunted chain are separate: the plate model has no geometric
stiffness and refuses mechanisms acting through prestress (RES-FPCM-020).

## Sections of the panel (RES-FPCM-027)

| Section | Request part |
|---|---|
| Mechanism | A. Material Mechanism Designer |
| States | B. Material State Editor |
| Electrodes | C. Electrode and Control Designer |
| Field and properties | D. Field Visualization, E. Constitutive Property Visualization |
| Simulation | F. Multiphysics Simulation, G. Wave-Field Evaluation |
| Inverse design | H. Inverse Design (the Optimization Studio's adapter `fpcm.programmable-wave`) |
| Transitions | I. State Transition Designer |
| Validation | J. Validation and Provenance |

## Configurations

`{"snapshot": id}`, `{"uniform": command}`, `{"cells": [command, ...]}`,
`{"base": command, "areas": [{"x0", "y0", "x1", "y1", "command"}]}`,
`{"graded": {"control", "field", "base"}}`, `{"fromField": {"voltages"}}`,
`{"lens": {"plate", "axisOffset", "halfAperture", "contrast"}}` (the lens law of EPEWL-1, stage 9), each
with `"region"` and `"frequency"`. A command is `{"controls": {...}, "shunt": ...}`.

## The reference application EPEWL-1 (stage 9)

The Simulation section's **Lens study EPEWL-1 (job)** and the evaluations `lens` and `lensStudy` (a job
too) run the electrically programmable elastic-wave lens on the selected region of shunted patches:
`docs/fpcm/EPEWL_1_REFERENCE_APPLICATION.md` (RES-FPCM-033..036).

## Datasets (RES-FPCM-031)

| Domain | Dataset | Unit | Presentation |
|---|---|---|---|
| control | electrodes by channel | categories | surface |
| control | potential at the mesh nodes | V | points |
| control | field at the layer's element centres | V/m | vectors |
| control | each cell's mean solved field; the reduced-order V / t | V/m | cells |
| state | a stored state's values per cell | as stated | cells |
| properties | each property map; its change from a baseline; the spread as uncertainty | as the map | cells |
| properties | induced strain tensor per cell (anisotropy, poling frame) | 1 | tensors |
| mechanics | the layer's strain and stress | 1, Pa | tensors |
| wave | displacement (harmonic, peak, e^{+j omega t}); energy density; scattered field | m, J/m^2, m | plane |
| transition | commanded and actual voltage; cumulative supplied, dissipated, stored energy | V, J | plot |

## The service, the API and MCP (RES-FPCM-032)

| RPC | MCP tool (not yet offered) | Level |
|---|---|---|
| GetFpcmCatalog | `get_fpcm_catalog` | read |
| GetFpcmWorkspace | `get_fpcm_workspace` | read |
| EvaluateFpcm | `evaluate_fpcm` | read |
| EditFpcm | `edit_fpcm` | modify |
| StartFpcmJob | `start_fpcm_job` | execute |
| GetFpcmResult | `get_fpcm_result` | read |

Long evaluations (simulate, sweep, compare, wave, sensitivity, inverseDesign, scene, export, lensStudy) run as
jobs on a copy of the workspace as it was when they started; JobService reports their progress and
cancels them.

## Limitations

- No MCP tools yet: `python/resonant_api/mcp.py` was held by another request when this stage was
  published; the six rows above follow with the next stage that can change it.

- Two mechanisms are implemented; the other families are interfaces that name what they miss.
- The voltage-driven and the shunted chains are separate (the plate refuses prestress mechanisms);
  EPEWL-1 estimates the prestress mechanism's effect on the wavenumber in closed form (RES-FPCM-035).
- No structural intensity: the plate solver gives displacement and energy density.
- No anisotropy glyph for a shunted 31-mode layer (uniaxial).
- Laboratory experiments for field-responsive materials: `docs/fpcm/EXPERIMENTAL_VALIDATION.md` (stage 10);
  the calibration status is set by the laboratory (a calibrated copy), never edited here. The evaluations
  `synthetic` and `characterize`, the Demo Studio actions and the method list: `docs/fpcm/API_AND_MCP.md`.
