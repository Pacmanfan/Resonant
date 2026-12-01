# WORK-000156: Experiments in the laboratory: excitations, synthetic acquisition, the network as a laboratory model, the workflow and its labels

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-17-experimental-validation-ext-req-chat-20261128-151.md
**Requirements:** RES-PHC-043, RES-PHC-044, RES-PHC-045, RES-PHC-046, RES-PHC-047
**Decision:** ADR-000259
**Evidence:** VER-000156
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T190053-4040212

## Scope

Prompt 36, stage 9 of 10: section 17 (experimental validation in the laboratory).

## Implementation

- **`src/core/coupling/ComputingExperiment.{h,cpp}`** (new): excitation signals, synthetic
  acquisition, the laboratory model, dataset labels, the workflow.
- **Laboratory** (`laboratory/Laboratory`, `coupling/LaboratoryModels`, `coupling/LaboratoryStudies`,
  `laboratory/LabImport`, `services/LaboratoryServices`): the link kind, the model, the step's
  reference, one run per imported file, the workflow service.
- **`experiments/Processing`**: `frequency-range`.
- **Services, API, MCP**: `PhysicalComputingService::acquire`, two RPCs, two tools.
- **Catalog**: the excitations implemented; RAPN-1's identification excitation.

## Tests

- `ComputingExperiment.ExcitationsAreTheirFormulas`, `.ASyntheticAcquisitionSaysWhatMadeIt`,
  `.TheLaboratoryModelIsTheBackendsTransfer`, `.ANetworkIsMeasuredCalibratedAndValidatedInTheLaboratory`;
  the Python API test; the registry rows.

## Regression impact and documentation

- **Regression impact.** Imported datasets now carry a run id (the import's); the laboratory's
  processing passes a step's reference. One more laboratory model and processing step.
- **Limitations:** no acquisition hardware is driven here; the synthetic data come from the
  same model family that is calibrated.
- **Documentation.** `docs/computing/EXPERIMENTAL_VALIDATION.md` (new); RES-PHC-043..047;
  `docs/experiments/LABORATORY_ARCHITECTURE.md`, `docs/experiments/SIGNAL_PROCESSING_PIPELINE.md`,
  the help page on measurements; the manifests.

## Traceability

REQ-CHAT-20261128-151 -> RES-PHC-043, RES-PHC-044, RES-PHC-045, RES-PHC-046, RES-PHC-047 -> WORK-000156 -> evidence (pending)

## Transitions

- 2026-11-30T09:14:29.969042+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-12-01T00:02:54.561768+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
