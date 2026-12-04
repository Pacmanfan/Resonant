# WORK-000207: Physical Computing Studio: modules A-K over one design, programmed designs through the project's materials, synchronized views and the automation operations

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-15-physical-computing-studio-c-req-chat-20261128-170.md
**Requirements:** RES-PHC-072, RES-PHC-073, RES-PHC-074, RES-PHC-075, RES-PHC-076, RES-PHC-077
**Decision:** ADR-000304
**Evidence:** VER-000208
**Test-Run:** 20261203T230216-2712558, 20261203T231815-2856664

## Scope

Prompt 37 stage 8 (sections 15 Physical Computing Studio, 16 scientific visualization, 20 automation
and MCP), extending the Studio of Prompt 36 (RES-PHC-036..039) instead of building another. The
audit found: the Studio was one JSON editor and run page; the service's requests carried no
field-programmable materials, so every programmed configuration was refused there (ADR-000302's
stated limitation); the material stage's core functions had no request kind; designs could only be
replaced whole; there was no export, no laboratory planning and no run history.

## Implementation

- `src/core/coupling/ComputingStudio.{h,cpp}` (new): the modules A..K (sections, request kinds,
  existing editors, actions), module tables and section editing, network import, a configuration
  from a programmable structure (`configurationFromProgrammable`), design edits that chain
  revisions (`reviseDevice`, `reviseConfiguration`, the design key), the laboratory study with its
  measurement plan, provenance and export (JSON, CSV).
- `src/core/coupling/ComputingRequests.{h,cpp}`: the project's materials as a parameter; programmed
  operations, benchmarks and integrity through their programmed paths, the other network kinds on the
  resolved network with their material states; kinds program, transfer, encode, material-encoding,
  reference, decode, each on an existing function.
- `src/core/coupling/ComputingViews.cpp`: material-state, control-voltage, constitutive, loss-factor,
  element, transfer, waveform, phasor, round-trip, reference and decoded views; a filter's error
  across the band; the control, material and constitutive stages.
- `src/core/services/{Services.h,PhysicalComputingServices.cpp}`: the materials passed to runs and
  jobs; edit, exportResult, createExperiment. `proto/.../physical_computing_service.proto`,
  `src/automation_api/Handlers.cpp`: EditPhysicalComputingDesign, ExportPhysicalComputingResult,
  CreatePhysicalComputingExperiment; `docs/reference/PROTOBUF_API.md` regenerated.
- `src/app/forms/PhysicalComputingPanel.ui`, `PhysicalComputingPanel.{h,cpp}`,
  `PhysicalComputingController.{h,cpp}`: the module list and pages, design-aware templates, the stage
  selector, run history with provenance and export; `MainWindow.cpp` raises the existing editors.
- `examples/computing/programmable-resonator.resonant` (new): a resonator on two shunted strips with
  the project's field-programmable materials (generated once from the test fixture's materials).

## Tests

- `tests/core/test_computing_studio.cpp` (new, 9 cases): the modules cover every section and kind;
  programmed program/transfer/topology requests equal the core functions and are refused without the
  materials; encode, decode (round trip), reference (the band-pass is 1 at the centre and its closed
  form at 95 Hz; sum w_i v_i); the material-state round trip as a request; edits chain revisions and
  refuse invalid results; a network and its configurations imported, a clash refused; a study planned
  and a result exported with its provenance; the example from its file (peak at the open-circuit
  resonance to 1 %, the short shunt lower); the service's edits, exports, experiments and programmed
  runs.
- `tests/core/test_computing_requests.cpp`: sixteen request kinds.
- `tests/app/test_physical_computing_panel.cpp` (2 new cases): modules, section editing, prepared
  requests, stages, history, export, an editor raised; the programmed example followed from its
  material state to its output, two configurations compared, a laboratory study planned.
- `python/tests/test_physical_computing_api.py`: the reference and transfer kinds, export as CSV and
  JSON, edits and experiments refused for a read-only session.
- t2 run 20261203T230216-2712558 PASS (core 1757 cases, GUI 227, demos 18, audits), and the static
  re-run 20261203T231815-2856664 PASS after the documentation's MCP statement.

## Regression impact and documentation

- The Studio's public test and Demo Studio interface is kept (Demo R's steps run unchanged); filter
  results gain an error view; request kinds grow from ten to sixteen.
- Documentation: physical_computing.md (RES-PHC-072..077), ADR-000304, PHYSICAL_COMPUTING_STUDIO.md,
  API_AND_MCP.md, PROGRAMMABLE_PHYSICAL_COMPUTING_ARCHITECTURE.md, help concepts.physical-computing,
  IMPLEMENTATION_STATUS.md, examples/README.md, requirements.txt, decisions.txt, DECISIONS.md.
- Limitations (stated in the requirement and the docs): design parts edited as JSON in their modules,
  no graphical network editor; the materials read, not edited (REQ-CHAT-20261128-160); every programmed
  element shunt-controlled, so no control field is solved; no wave propagation through a programmed
  material in a computing backend; cells plotted by index; sensors are the readout's models. The MCP
  tools of the three new methods follow with REQ-CHAT-20261128-172 (the MCP adapter's file was held by
  another request); every request kind is already reached through run_physical_computing.

## Traceability

REQ-CHAT-20261128-170 -> RES-PHC-072, RES-PHC-073, RES-PHC-074, RES-PHC-075, RES-PHC-076, RES-PHC-077 -> WORK-000207 -> evidence (pending)

## Transitions

- 2026-12-04T03:53:41.971195+00:00 created in active by agent-dev-20261203222642-0d44cd
- 2026-12-04T04:18:55.691758+00:00 active -> completed by agent-dev-20261203222642-0d44cd
