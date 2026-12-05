# WORK-000220: Scientific validation of engineered wave structures: benchmark catalogue, numerical convergence, failure reporting and the milestone's acceptance

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-xi-scientific-validation--req-chat-20261128-093.md
**Requirements:** RES-META-035
**Evidence:** VER-000220

## Scope

REQ-CHAT-20261128-093, Prompt 31 step 20 ("PART XI - Scientific validation", with PART XII future-proof
domain architecture, PART XIII testing and the milestone's final acceptance criteria). Most of the
benchmarks were already implemented by steps 1-19 of the milestone (RES-META-013..034); this step maps
every listed item to its test and independent reference, adds what was missing (numerical convergence
of the full-wave experiment on finite structures, boundary-refusal checks, the record's frequency
resolution) and classifies the twenty-four acceptance criteria.

Audit, item by item (existing = already implemented and tested before this request; added = this request):

- 11.1 analytical benchmarks: existing (homogeneous and plane-wave propagation, impedance interface,
  layered media, 1D periodic systems, lumped resonant inclusions, analytical band structures:
  `test_fdtd.cpp`, `test_structure_acoustics.cpp`, `test_acoustic_bloch.cpp`, `test_structure_resonators.cpp`,
  `test_structure_propagation.cpp`, `test_structure_energy.cpp`).
- 11.2 numerical convergence: eigenvalue convergence existing (`AcousticBloch.*`); mesh refinement,
  spatial resolution, time-step refinement, boundary-condition sensitivity and frequency sampling of the
  structure experiments added (`StructureConvergence.*`), with the option `timeStepFraction` and the
  convergence study of `acoustic.structure-transmission`.
- 11.3 energy, 11.4 dispersion, 11.5 focusing, 11.6 independent verification: existing (RES-META-019..027).
- 11.7 failure reporting: refusals existing; added a test of invalid boundary conditions
  (`ValidationFailures.*`), the convergence study's failure report and the record's bound.
- XII shared interfaces: existing (ADR-000241, `src/core/metastructure`, layering rule); documented.
- XIII testing: existing except the convergence tests; design revision preservation by the optimization
  framework's tests; interactive band-diagram view, target placement and linked comparison views are
  stated as not implemented.
- Final acceptance: classified in `docs/physics/ENGINEERED_WAVE_STRUCTURE_VALIDATION.md`.

Found by the validation and fixed (the model, not a tolerance): the plane-wave experiment returned the
spectra of a twelve-cell stack with R = 1.05 at 1850 Hz and an error of 0.13 near its band edge without a
warning; its band-edge resonances rang beyond the automatic duration while the energy left in the grid
(1.2e-4) stayed below the 1e-3 warning level. The experiment now bounds what the record misses
(`recordLengthChange`), doubles an automatic duration (twice at most) while the bound exceeds 0.01, and
warns when a set duration falls short. No existing test's tolerance was changed; the existing structure
tests did not need a longer record (their run times are unchanged).

## Implementation

- `src/core/fdtd/StructureExperiment.h/.cpp`: `PlaneWaveOptions::timeStepFraction` (time-step
  refinement, validated in (0, 1]); `PlaneWaveSpectrum::timeStepFraction`, `absorbingCells`,
  `recordLengthChange`, `recordLengthChangeHz`; the record's frequency-resolution bound from the
  geometric tail of the last two quarters of the record; an automatic duration doubled while the bound
  exceeds 0.01; warnings.
- `src/core/coupling/EngineeredStructureAnalyses.cpp`: `acoustic.structure-transmission` (full-wave model)
  takes `timeStepFraction`, `absorbingCells` and `convergence` {refine cellSize | timeStep, levels 2..4,
  tolerance}; the study reuses `dynamics::stepConvergence`; metrics `convergence.converged`,
  `convergence.largestChange`, `convergence.observedOrder`; details `convergence`; a warning when the
  spectra do not converge or the study cannot complete.

## Tests

- `tests/core/test_structure_convergence.cpp` (new): `StructureConvergence.MeshRefinementBringsAPeriodicStackToItsTransferMatricesAtSecondOrder`,
  `StructureConvergence.TimeStepRefinementAtAFixedCellConvergesAtSecondOrderToTheSemiDiscreteSolution`,
  `StructureConvergence.TheAbsorbingEndsDoNotSetTheResult`,
  `StructureConvergence.TheRecordResolvesTheBandEdgesOfALongStackOrSaysThatItDoesNot`,
  `StructureConvergence.TheTransmissionAnalysisReportsItsConvergenceAndAFailureToConverge`,
  `ValidationFailures.InvalidBoundaryConditionsAreRefusedWithTheirReasonNotRepaired`. References: the
  transfer matrices of the layered stack, a lossless stack's zero remainder, the scheme's second order.
- Existing structure tests rerun unchanged against the new code (StructurePropagation, StructureEnergy,
  StructureTransmissionAnalysis, MetamaterialWorkflow): all pass with the same run times.

**Test-Run:** 20261204T040132-565467 (t2, PASS: core/unit 1814 cases, app/gui 253, app/gui-demos 37, audits, layering)

## Regression impact and documentation

- The plane-wave experiment's results are unchanged where the record already resolved the spectra; an
  automatic record is longer only where it did not (the run then costs up to four times as much).
- Documentation: `docs/physics/ENGINEERED_WAVE_STRUCTURE_VALIDATION.md` (new: catalogue and acceptance),
  `docs/requirements/metamaterials.md` (RES-META-035), `docs/requirements/requirements.txt`,
  `docs/materials/ENGINEERED_WAVE_STRUCTURES.md`, `docs/physics/METAMATERIAL_VALIDATION.md`,
  `docs/advanced_acoustics/ACOUSTIC_VALIDATION.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `help/src/optimization/engineered-wave-structures.md`.
- Stated limitations: the convergence study covers the duct experiment, not the focusing experiment; the
  record's bound assumes one decaying ring-down dominates the tail; no comparison with measurements.

## Traceability

REQ-CHAT-20261128-093 -> RES-META-035 -> WORK-000220 -> evidence (pending)

## Transitions

- 2026-12-04T08:35:53.947499+00:00 created in active by agent-dev-20261204031431-68f802
- 2026-12-04T09:22:21.473622+00:00 active -> completed by agent-dev-20261204031431-68f802
