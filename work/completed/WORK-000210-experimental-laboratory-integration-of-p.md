# WORK-000210: Experimental laboratory integration of programmable computing: programmed networks measured, calibrated into new revisions and validated; Demo T

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-17-experimental-laboratory-int-req-chat-20261128-172.md
**Requirements:** RES-PHC-078, RES-PHC-079, RES-PHC-080, RES-PHC-081
**Decision:** ADR-000307
**Evidence:** VER-000211
**Test-Run:** 20261204T000812-3428157

## Scope

Prompt 37 stage 10 (sections 17 Experimental Laboratory integration, 19 Demo T, 22 testing, 23
documentation, 25 completion), extending the laboratory integration of Prompt 36 (RES-PHC-043..047)
to programmed networks instead of building another. The audit found the laboratory model, the
synthetic acquisition and the workflow refused programmed configurations (no materials), a
programmed stiffness would have been a laboratory parameter, and applying a computing calibration
was refused. PAPN-1 (REQ-CHAT-20261128-171) and stages 166 and 169 do not exist (unassigned), so Demo
T is built on a small programmable network of its own and the milestone's status is stated, not
claimed (the lead was told at the start).

## Implementation

- `src/core/coupling/ComputingExperiment.{h,cpp}`: `parameterizedNetwork` (network and
  `material:<material>.<name>` parameters; a programmed parameter refused); the laboratory model's
  parameters and prediction through the project's materials (`programmedTransfer`); the synthetic
  acquisition and the workflow on the network the material state programs; `calibratedComputingRevision`
  (calibrated material copies, regions, device and configuration, or a calibrated configuration, the
  design a new revision).
- `src/core/services/LaboratoryServices.cpp`: applying a `computing.network-transfer` calibration stores
  the revised design and materials; `PhysicalComputingServices.cpp`: the acquisition passes the materials.
- `src/core/coupling/ComputingViews.cpp`: a filter's signal test as the `tones` view; comparisons as
  `configurations` and `precision` views (a comparison result's views threw before: fixed);
  `src/app/PhysicalComputingPanel.cpp`: a result whose views cannot be built is still shown.
- `examples/computing/programmable-cavities.resonant` (new, Demo T's network, generated once from the
  test fixture's material) and the tunable resonator's measurement chain in
  `examples/computing/programmable-resonator.resonant`.
- Demo T: `demos/sequences|profiles|presenter_notes/demo-t-programmable-physical-computer.*`, the manifest.

## Tests

- `tests/core/test_computing_experiment.cpp`:
  `AProgrammedNetworkIsCalibratedIntoNewRevisionsAndValidatedOnHeldOutData` - the material's modulus
  (8 % low in the "built" device) estimated through the material state within 1 %, validation refused on
  the consumed run and passed on the held-out one, the calibration applied as new revisions whose
  stiffness is the built device's, the original material and configuration unchanged, the data
  unchanged, the workflow's identification on the programmed network.
- `tests/core/test_computing_studio.cpp`: `TheMaterialStateOfAPistonsSuspensionChoosesTheBandTwoCavitiesSelect`
  (the stiffness of each state, the mixed state their mean, the band at the requested centre to 0.5 %
  when open and five bandwidths lower when shorted, the signal test's tones, only the open state realizing
  the filter, the views).
- Demo T runs unattended in `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` (also
  run directly: 34 steps completed, its comparison and benchmark written beside the manifest) and its
  narration follows `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly` (one sentence was
  shortened to the 240-character limit after the first t2 run reported it).
- t2 run 20261204T000812-3428157 PASS (core 1771 cases; GUI 234 and demos 18 reused from run
  20261203T235149-3258154, whose GUI groups passed).

## Regression impact and documentation

- Unprogrammed networks are predicted, acquired and identified as before (their tests unchanged).
- Documentation: physical_computing.md (RES-PHC-078..081), ADR-000307, EXPERIMENTAL_VALIDATION.md,
  DEMO_T.md (new), FIDELITY_AND_LIMITATIONS.md (operations by kind of computation, section 25's
  criteria), VALIDATION_PROCEDURES.md, API_AND_MCP.md, PHYSICAL_COMPUTING_STUDIO.md, the programmable
  architecture doc, help concepts.physical-computing, DEMO_CATALOG.md, IMPLEMENTATION_STATUS.md,
  DOCUMENTATION_COVERAGE.md, examples/README.md, docs/README.md, the requirement and decision indexes.
- Stated limitations: no hardware, and no measurement of a programmed network in the repository, so
  nothing is experimentally validated; PAPN-1 and stages 166 and 169 are not delivered (Prompt 37 is not
  complete); Demo T shows no wave field (no full-wave piston layout) and no control field (shunts); the
  Studio's three new methods are not MCP tools (the MCP adapter's file is held by another request).

## Traceability

REQ-CHAT-20261128-172 -> RES-PHC-078, RES-PHC-079, RES-PHC-080, RES-PHC-081 -> WORK-000210 -> evidence (pending)

## Transitions

- 2026-12-04T04:43:05.155519+00:00 created in active by agent-dev-20261203222642-0d44cd
- 2026-12-04T05:17:38.375776+00:00 active -> completed by agent-dev-20261203222642-0d44cd
