# ADR-000312: The Field-Programmable Materials Studio is named core operations, one service with jobs and the visualization engine

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-160 (the second Prompt 36, stage 8 of 10)
**Requirements:** RES-FPCM-027..032 (`docs/requirements/fpcm.md`)
**Builds on:** ADR-000279 (the field-programmable materials data module), the stage 2 to 7 physics in
`coupling/Fpcm*` (mechanisms, the solved control field, switching, property maps, plate waves, the
optimization adapter), the visualization data model (RES-VIS), the automation API (ADR-000235),
ADR-000303 (the distributed studio's pattern and its shared studio helpers)
**Documents:** `docs/fpcm/STUDIO_AND_AUTOMATION.md`

## Context

Stage 8 asks for a Field-Programmable Materials Studio with ten parts:

- A, mechanism designer;
- B, state editor;
- C, electrodes and control;
- D, field visualization;
- E, property visualization;
- F, multiphysics simulation;
- G, wave evaluation;
- H, inverse design;
- I, transition designer;
- J, validation and provenance.

It also asks for visualization of the chain from the control input to the material to the wave
(15), and for automation and MCP with jobs, cancellation and provenance (19). Every part must
reuse the existing editors, panels, visualization and simulation, must not be one monolithic
interface, and must not let automation bypass an operating limit or a fidelity restriction.

Stages 1 to 7 left the physics as separate core functions with JSON results:

- `evaluateMechanism`;
- `solveControlField`;
- `evaluateConfiguration`;
- `simulateTransition`, `cycleCost`, `propagateUncertainty`;
- `solvePlateWave`, `compareWaveFields`;
- the optimization adapter `fpcm.programmable-wave`, `cellSensitivity`.

None of them was reachable from the application or the automation interface.

## Decision

1. **Named operations of the core** (`coupling/FpcmOperations`):
   - `editFpcm` changes the workspace only through `fpcm::Workspace::validate`;
   - `evaluateFpcm` runs every evaluation by name;
   - `configurationFromJson` expresses local and spatially varying states as a stored state,
     uniform, cell by cell, a base with areas, a graded field or the solved field.
   - The studio, the service and the automation clients call the same functions, so a limit the
     core enforces cannot be bypassed.
2. **The coupled chain is stated, not merged.** Channel voltages give the control field
   (electrical and mechanical solved together), the cells follow it one way, and a shunt
   configuration gives the properties and the plate's wave field one way. Each step names its
   coupling. The plate refuses mechanisms acting through prestress, so the voltage-driven and the
   shunted chains stay separate, and the result says so.
3. **Long evaluations are jobs of the existing job manager** (`FieldProgrammableMaterialService::start`):
   - they run on a copy of the workspace as it was when they started;
   - they report progress and are cancelled through JobService;
   - their results are kept by the session with the project revision they ran on.
4. **The datasets are the visualization data model** (`coupling/FpcmVisualization`):
   - control: electrodes, potential, field vectors, cell fields;
   - state, properties: the anisotropy glyph for the induced strain, the change from a baseline,
     the Monte Carlo spread as the maps' parameter uncertainty;
   - mechanics: strain and stress tensors;
   - wave: displacement, energy density, scattered field;
   - transitions.

   The studio shows them through the shared `SceneDatasets` helper.
5. **The studio is one dock with eight focused sections** (`FpcmPanel`, a `.ui` form in a scroll
   area): Mechanism, States, Electrodes, Field and properties, Simulation, Inverse design,
   Transitions, Validation.
   - Each section reuses the plot widget, the JSON tree and the visualization workspace.
   - The inverse design uses the optimization framework's adapter, the same one the Optimization
     Studio offers.
6. **One service** (`FieldProgrammableMaterialService`, `proto/resonant/v1/fpcm`) with six RPCs.
   - Its MCP tool rows are an open item: `python/resonant_api/mcp.py` was held by another
     request, as for ADR-000303.
   - Laboratory experiments of field-responsive materials belong to the laboratory-integration
     stage (REQ-CHAT-20261128-162). The calibration status is set by the laboratory and never
     edited here.

## Consequences

- **The voltage-driven and the shunted chains stay separate:** a plate model with geometric
  stiffness would join them.
- **What is not shown, and stated:** no structural intensity (the plate solver gives
  displacement and energy density); no anisotropy glyph for a uniaxial shunted layer.
- **One more service** joins the protobuf reference. Its MCP rows, and those of ADR-000303, follow
  when `mcp.py` can be changed.
