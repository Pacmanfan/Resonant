# WORK-000259: Fabrication record and stability after field removal

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-fabrication-record-and-stabili-req-chat-20261130-016.md
**Requirements:** RES-VMF-007, RES-VMF-043, RES-VMF-045, RES-VMF-046
**Decision:** ADR-000293
**Evidence:** VER-000264
**Test-Suites:** core
**Test-Run:** 20261205T065936-3260320 (t2, affected suites, PASS)

## Scope

Prompt 40 stage 6, into the fabrication frame of field-programmable matter engineering (RES-FPM-007/011/013,
ADR-000287):
- the fabrication record (feedstock, field program, consolidation, final structure), with an evidence origin
  for every value;
- field-held arrangements labelled temporary;
- the arrangement's decay after the field is removed (a fall in air, sedimentation in a liquid), calculated
  against the one-dimensional reference;
- no consolidation mechanism without its model.

The record lives in `src/core/coupling`, with the milestone that computes its program; no process kind is
added to `matter/Manufacturing` (architecture section 6, FPM section 10).

## Implementation

- `src/core/coupling/FabricationRecord.h/.cpp` (new):
  - the four parts, each value with its evidence origin and source;
  - `consolidationFor` ("none" gives "none modelled"; research-only and unknown mechanisms are refused);
  - the record's validation (a claimed consolidation, a permanent/consolidated/bonded label, a mislabelled
    temporary arrangement, steps O7-O10, operations outside the frame and steps without a model are refused);
  - JSON `resonant.fabrication-record` v1, read and written;
  - `processStateRecord`: a `materialstate` record of kind "process", positions reversible, nothing committable.
- `src/core/coupling/FieldRemoval.h/.cpp` (new):
  - `stokesSettlingSpeed`, `terminalSettlingSpeed`, `oneDimensionalFallTime` (inertial or overdamped);
  - `arrangementDecay`, from a run's trajectories: per particle, the reference, the shape deviation, the label;
  - `fieldRemovalDecay`: an arrangement released where the field leaves it, with walls;
  - `alignedDeviation`, moved here from AcousticAssembly.
- `src/core/coupling/AcousticAssembly.h/.cpp`:
  - the energy per phase;
  - the stability after removal from `arrangementDecay` (`AssemblyRun::removal`);
  - `fabricationRecord(const AssemblyRun&)`, the adapter;
  - VMA-1 carries its record (`record`), with step 10 from the record's consolidation and step 9 the decay;
  - step 2's statement now says the drive is designed: it still described stage 5's earlier superposition.

## Tests

- `tests/core/test_fabrication_record.cpp` (new, 5 tests):
  - the single bead's record in four parts: the steps' energy summing to the control energy, the contrast
    factors, the round trip, the process state;
  - every refusal;
  - a fall in air against an independent one-dimensional integration, shape kept;
  - sedimentation in water at the settling speed (Stokes, Schiller-Naumann), with the inertial lag of the
    response time;
  - beads resting on a floor: they stay, labelled not bonded.
- `tests/core/test_acoustic_assembly.cpp`: VMA-1's record reads back, with consolidation none modelled and the
  cube temporary.
- `tests/core/test_reference_results.cpp`: `coupling.field-removal` registered (closed form, RES-REL-006).

## Regression impact and documentation

- AcousticAssembly:
  - the stability statement now carries the one-dimensional reference and the shape deviation;
  - an arrangement that stays is labelled "stable for the computed time after the field is off (not bonded: no
    consolidation is modelled)";
  - the run's JSON adds `removal` and the energy per phase;
  - the 015 tests pass unchanged.
- Documentation:
  - `docs/physics/FABRICATION_RECORD.md` (new) and `docs/physics/ACOUSTIC_ASSEMBLY.md` (sections 5, 6);
  - `docs/requirements/matter_fabricator.md` (RES-VMF-043 extended, RES-VMF-045, RES-VMF-046) and
    `docs/requirements/requirements.txt`;
  - `docs/README.md`;
  - `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` (section 6, status);
  - `docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md` (section 10, status);
  - `IMPLEMENTATION_STATUS.md`;
  - `docs/verification/REFERENCE_RESULTS.md`.

## Traceability

REQ-CHAT-20261130-016 -> RES-VMF-007, RES-VMF-043, RES-VMF-045, RES-VMF-046 -> WORK-000259 -> evidence (pending)

## Transitions

- 2026-12-05T11:55:57.561147+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T12:09:23.531854+00:00 active -> completed by agent-dev-20261204224355-fd84e4
