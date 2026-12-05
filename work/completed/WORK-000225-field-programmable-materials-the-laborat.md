# WORK-000225: Field-programmable materials: the laboratory, Demo S, verification and completion (Prompt 36 stage 10)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-16-experimental-laboratory-int-req-chat-20261128-162.md
**Requirements:** RES-FPCM-037, RES-FPCM-038, RES-FPCM-039, RES-FPCM-040, RES-FPCM-041
**Decision:** ADR-000316
**Evidence:** VER-000226
**Test-Suites:** core, app, audits
**Test-Run:** 20261204T052202-1032403

## Scope

Stage 10 of 10 of the second Prompt 36 (REQ-CHAT-20261128-162): sections 16 (Experimental Laboratory
integration), 18 (Demo S), 20 (tests), 21 (documentation) and 23 (completion criteria), on the stage 1-9
core. The laboratory is extended, not duplicated; synthetic files are labelled synthetic and nothing is
claimed as experimentally validated (the repository holds no physical measurement of a field-responsive
material).

Audit of the request's items against what existed:

- Existed: the laboratory's import (CSV/TSV/JSON/WAV, the original bytes kept under their digest),
  comparisons, calibration with identifiability, validation refused on the calibration's data,
  uncertainty budgets (`docs/experiments/LABORATORY_ARCHITECTURE.md`); calibrated material copies for
  programmed networks (ADR-000307); the FPCM switching law, cycling cost, envelope classes and Monte Carlo
  spread (RES-FPCM-014..016); the Demo Studio and its run manifest; most of section 20's tests (mapped in
  `docs/fpcm/FIDELITY_AND_LIMITATIONS.md`); the FPCM architecture, studio and EPEWL-1 documents.
- Missing and added: laboratory models of field-responsive materials (`fpcm.induced-strain`,
  `fpcm.shunt-response`, `fpcm.switching`) with the material's constants as their only parameters; the
  model link kind `field-responsive-material`; synthetic measurement files; characterization of loops,
  cycling, temperature and switching time against the models; a calibration applied as a calibrated
  material copy whose status is derived from the laboratory's validations (validated only on independent
  measured data); the studio refusing a hand-edited calibration profile; Demo S with two Demo Studio actions
  for the studio; four verification tests (a resonance's mesh convergence, a slab's reflection and
  transmission without energy created, the shunts moving resonances by their kind of curvature, a seeded
  inverse design reproduced); the documents of section 21 and the completion statement of section 23.

## Implementation

- `src/core/coupling/FpcmLaboratory.{h,cpp}` (new): the three laboratory models, their parameters and
  predictions; `fpcmSyntheticMeasurement`; `characterizeFpcm`; `calibratedFpcmRevision`.
- `src/core/coupling/LaboratoryModels.cpp`, `LaboratoryStudies.cpp`, `src/core/laboratory/Laboratory.cpp`,
  `src/core/services/LaboratoryServices.cpp`: the models registered, the link kind and its revision, the
  calibration applied as a calibrated material copy.
- `src/core/coupling/FpcmOperations.cpp`: the evaluations `synthetic` and `characterize`, the catalog's
  laboratory models and characterizations, `setMaterial` refusing a changed calibration profile.
- `src/app/FpcmPanel.{h,cpp}`, `src/app/DemoController.cpp`, `src/core/demo/Demo.cpp`, `DemoValidation.cpp`:
  `runRequest`, `showSection`, `showDataset`; the dock `fpcm`, `show` with a section or a dataset, the run
  kind `fpcm.evaluate`.
- `demos/` (new sequence, profile and presenter notes of Demo S; the manifest entry).
- Requirements RES-FPCM-037..041, ADR-000316, `docs/fpcm/EXPERIMENTAL_VALIDATION.md`, `DEMO_S.md`,
  `FIDELITY_AND_LIMITATIONS.md`, `API_AND_MCP.md` (new); `STUDIO_AND_AUTOMATION.md`, `FPCM_ARCHITECTURE.md`,
  the help page, `DEMO_CATALOG.md`, `tools/help/coverage.py` and `docs/help/DOCUMENTATION_COVERAGE.md`,
  `docs/verification/REFERENCE_RESULTS.md`, `IMPLEMENTATION_STATUS.md`, `DECISIONS.md`, `decisions.txt`,
  `requirements.txt`, `docs/README.md`.

## Tests

- `tests/core/test_fpcm_laboratory.cpp` (3 cases): the models against their closed forms and their
  refusals; a d31 calibrated within 1 % from a synthetic run of a stronger layer, validation refused on the
  same run and passed on the other, the calibrated copy beside the unchanged original with the status
  `calibrated` (synthetic data), the studio unable to set the status, the change undone; the loop's
  relative area pi sin(phi) / 4 and slope cos(phi), a drift and a temperature coefficient recovered, the
  rise time tau ln 9.
- `tests/core/test_fpcm_verification.cpp` (4 cases): see Scope.
- `tests/core/test_laboratory_services.cpp` (23 models), `tests/core/test_reference_results.cpp` (three
  closed-form rows); Demo S runs in `tests/app/test_demo_studio.cpp`.

## Regression impact and documentation

Additive: three laboratory models, one link kind, one calibration branch, two evaluations, two Demo
Studio actions; `setMaterial` now refuses a changed calibration profile (it was documented as not
editable). Open, stated: the MCP tool rows of the studio (`python/resonant_api/mcp.py` held by another
request); no physical measurement, so nothing is experimentally validated; the views of Demo S are layers
of one viewport, not linked side-by-side views.

## Traceability

REQ-CHAT-20261128-162 -> RES-FPCM-037, RES-FPCM-038, RES-FPCM-039, RES-FPCM-040, RES-FPCM-041 -> WORK-000225 -> evidence (pending)

## Transitions

- 2026-12-04T09:47:15.971709+00:00 created in active by agent-dev-20261204032950-359f9e
- 2026-12-04T10:45:09.248508+00:00 active -> completed by agent-dev-20261204032950-359f9e
