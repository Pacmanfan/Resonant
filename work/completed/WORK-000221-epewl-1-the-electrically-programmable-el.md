# WORK-000221: EPEWL-1, the electrically programmable elastic-wave lens (Prompt 36 stage 9)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-17-reference-application-elect-req-chat-20261128-161.md
**Requirements:** RES-FPCM-033, RES-FPCM-034, RES-FPCM-035, RES-FPCM-036
**Decision:** ADR-000312
**Evidence:** VER-000221
**Test-Suites:** core, app, audits
**Test-Run:** 20261204T042159-687837

## Scope

Stage 9 of 10 of the second Prompt 36 (REQ-CHAT-20261128-161): the reference application EPEWL-1, an
electrically programmable elastic-wave lens, on the stage 1 to 8 core (the shunt mechanism, the plate's
laminates, the solved control field, the studio and its service). The mechanism chosen is the one the
solvers carry for flexural waves: each cell's programmable passive shunt (short, capacitance, open) sets
its patch's effective stiffness. The voltage-driven mechanism (induced strain and prestress) is
investigated in closed form and stated as roughly a hundred times weaker; no intrinsic stiffness change
is claimed. Every number is calculated by the application.

Audit of the request's ten items against what existed:

- Existed (stages 1-8): the baseline and arbitrary shunt configurations (`configurationFromJson`), their
  property maps (`evaluateConfiguration`), commanded state snapshots (`snapshotFromConfiguration`), the
  plate's wave field and comparison with a baseline (`solvePlateWave`, `compareWaveFields`), the solved
  control field and its energy (`solveControlField`), the induced prestress at a cell
  (`evaluateMechanism`), the cycle cost (`FpcmSwitching`), jobs in `FieldProgrammableMaterialService`.
- Added: the lens law (a profile to each cell's capacitance on the solver's own laminate), the plate laid
  out around a region, the focus measures (peak, gain over the baseline at the same node, window
  energy, centroid, width, cuts), the second configuration's focal shift and field difference, the
  shunts' own loss (zero: no holding power), the prestress assessment (free and restrained resultant,
  the tensioned-plate dispersion, the solved field's charge energy and cycle cost), the study with its
  computed conclusions and stated limitations, the `lens` configuration kind, the evaluations `lens` and
  `lensStudy` (a job), the studio's **Lens study EPEWL-1 (job)**, the example project.

## Implementation

- `src/core/coupling/FpcmLens.{h,cpp}` (new): `programLens`, `focusOf`, `assessPrestressControl`,
  `FpcmLensDesign` with `epewl1Design` and `lensDesignFromJson`, `lensPlate`, `runLensStudy` (cancellable,
  with progress).
- `src/core/coupling/FpcmOperations.{h,cpp}`: the configuration kind `lens`, the evaluations `lens` and
  `lensStudy`, the catalog's `referenceApplications` (EPEWL-1 with its design), `lensStudy` among the jobs.
- `src/core/services/FpcmServices.cpp`: `lensStudy` runs as a job.
- `src/app/FpcmPanel.{h,cpp}`, `src/app/forms/FpcmPanel.ui`: **Lens study EPEWL-1 (job)** in the Simulation
  section; its conclusions, limitations and the transverse energy cut through each focus against the
  baseline's.
- `examples/fpcm/epewl-1.resonant` (new): the lens region (14 x 12 shunted PZT-5A patches), the
  voltage-driven cell on channel `bias`, the plate drawn as scene objects; illustrative values.
- Requirements RES-FPCM-033..036 (`docs/requirements/fpcm.md`, the fpcm row of `requirements.txt`),
  `docs/fpcm/EPEWL_1_REFERENCE_APPLICATION.md` (new), `docs/fpcm/STUDIO_AND_AUTOMATION.md`,
  `docs/architecture/FPCM_ARCHITECTURE.md`, the help page, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `examples/README.md`. No ADR: the study is one more evaluation of the studio's existing architecture
  (ADR-000312).

## Tests

- `tests/core/test_fpcm_lens.cpp` (3 cases): the lens law against an independently written
  classical-lamination laminate for every cell (capacitance to wavenumber within 1e-6), symmetry,
  monotonicity, the end states, refusals, the configuration kind, the evaluation and a saved lens state;
  the reference study (power balance in every field, commanded states at the material's revision,
  property maps varying across and not along, zero shunt loss, the symmetric configuration focusing on
  its axis with a symmetric transverse cut, the shifted configuration's focus moving the axis's way, the
  prestress resultant against T t and -d31 E / (s11 + s12), the wavenumber change against the small-N
  limit, the solved energy closing, the envelope class); mirrored configurations mirroring their foci
  through the studio's evaluation, the design's JSON round trip, the catalog, refusals.
- `tests/app/test_fpcm_panel.cpp`: `TheLensStudyRunsAsAJob` (the job, the conclusions, the plot of the
  baseline and both configurations).

## Regression impact and documentation

New module and new operations; no existing function's behaviour changed (the catalog gains entries,
the job list one operation, the panel one button). Limitations stated in the requirement, the study
document, every study result and `IMPLEMENTATION_STATUS.md`: a weak lens (about 4 % contrast), coarse
cells, ideal shunts, the prestress effect estimated in closed form, illustrative values. Open item: the
MCP tool rows of RES-FPCM-032 (`python/resonant_api/mcp.py` is held by an unpublished request).

## Traceability

REQ-CHAT-20261128-161 -> RES-FPCM-033, RES-FPCM-034, RES-FPCM-035, RES-FPCM-036 -> WORK-000221 -> evidence (pending)

## Transitions

- 2026-12-04T08:53:03.359205+00:00 created in active by agent-dev-20261204032950-359f9e
- 2026-12-04T09:45:31.574088+00:00 active -> completed by agent-dev-20261204032950-359f9e
