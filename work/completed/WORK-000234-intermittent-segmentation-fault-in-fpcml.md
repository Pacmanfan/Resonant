# WORK-000234: Intermittent segmentation fault in FpcmLaboratory: applying a calibration read the original material through freed storage

**Status:** completed
**Type:** crash
**Request:** requests/processing/2026-12-04-intermittent-segmentation-faul-req-crash-20261204-001.md
**Requirements:** RES-FPCM-039
**Evidence:** VER-000235
**Test-Suites:** core
**Investigation-Outcome:** FIX_IMPLEMENTED

## Scope

The core test `FpcmLaboratory.AMaterialIsCalibratedIntoACopyAndValidatedOnHeldOutSyntheticData`
(REQ-CHAT-20261128-162, commit 6530d0a) died with signal 11 in t2 run 20261204T071949-1761746
(track p32-matter, core/unit shard 1/4, case 492 of the shard, right after `FpcmArchitecture.*` and
`FpcmElectrostatics.*`); the case passed alone; no core was written (core limit 0, apport). Track
p34-adaptive hit the same crash in t2 run 20261204T072201-1789913 (Yarrow-2: `FpcmLaboratory.*`
crashed 2 of 3 runs, a gdb backtrace through `calibratedFpcmRevision`). Expected: the root cause found
and fixed, a regression check, no crash in any order.

## Investigation

- OBSERVED FACT: the shard's log ends at the case's RUN line (no output, no core).
- OBSERVED FACT: in `coupling::calibratedFpcmRevision` (src/core/coupling/FpcmLaboratory.cpp)
  `original` is a pointer into `w.materials`; inside the loop `w.materials.push_back(copy)` runs and
  then `from[materialId] = original->revision()` reads through `original`. `w` is a fresh copy of the
  project's workspace, so its capacity equals its size and the first append always reallocates: the
  read is always of freed memory.
- CONFIRMED ROOT CAUSE (valgrind on the unfixed binary, the case alone): 39 invalid reads, every one
  in `FieldResponsiveMaterial::toJson <- revision <- calibratedFpcmRevision`, "840 bytes inside a block
  of size 1,296 free'd" by `std::vector<FieldResponsiveMaterial>::_M_realloc_insert` called from
  `calibratedFpcmRevision` - the second of the two 648-byte materials of `epewl-1`, freed by the append.
  The block is too large for glibc's per-thread cache, so whether the read finds the old bytes, garbage
  (a wrong `from` revision) or an unmapped pointer (signal 11) depends on whether earlier cases left the
  heap so that the block is reused first: hence the order dependence and the pass when run alone.
- CONFIRMED (AddressSanitizer, the unfixed library): heap-use-after-free, READ of size 8 in
  `FieldResponsiveMaterial::toJson` (FieldProgrammableMaterial.cpp:273) <- `revision` <-
  `calibratedFpcmRevision` FpcmLaboratory.cpp:698 (`from[materialId] = original->revision()`), the
  block freed by `vector::push_back` at FpcmLaboratory.cpp:696 and allocated by the copy of the
  workspace at FpcmLaboratory.cpp:628; thread T0.
- CONFIRMED (a real signal 11 and its core): HEAD's test with the unfixed code, `FpcmLaboratory.*` in
  separate processes, segfaulted 7 of 20 runs (core limit raised in the shell; apport wrote the cores).
  gdb on a core: SIGSEGV in `std::string`'s copy in `materialstate::StateVariable::toJson` <-
  `FieldResponsiveMaterial::toJson` <- `revision` <- `calibratedFpcmRevision` <-
  `LaboratoryService::applyCalibration`, on the main thread; the two job-pool threads idle in futex
  waits (no race). The string's data pointer read from the freed material was `0x6f7461757463612d`,
  the ASCII text "-actuato": the block had been reused for new string data.
- Not the cause (checked): shared state between cases (the case passes after FpcmArchitecture.* and
  FpcmElectrostatics.* once fixed), and a race in the calibration job (the read happens in
  ApplyCalibration on the calling thread; the ThreadSanitizer run below).
- The same pattern (a pointer or reference into a container kept across an insertion into it) was
  searched in FpcmLaboratory.cpp, LaboratoryModels.cpp, LaboratoryStudies.cpp, LaboratoryServices.cpp
  and the sibling calibrated-copy code in ComputingExperiment.cpp: no other occurrence (the pointers are
  taken after the insertion, or point into a container that is not grown).

## Implementation

- `src/core/coupling/FpcmLaboratory.cpp` (`calibratedFpcmRevision`): each original's revision is read
  once before its copy is made; the copies are collected and appended to `w.materials` after the loop,
  so no pointer into the materials is held while they grow. `from` and the copy's provenance use the
  revision read first.

## Tests

- `tests/core/test_fpcm_laboratory.cpp`:
  - new `FpcmLaboratory.ApplyingACalibrationNeverReadsAMaterialThroughStorageItGrew`: eight materials
    (more than the per-thread cache's block size), two of them calibrated with
    `calibratedFpcmRevision` while a `PerturbedHeap` guard (glibc `mallopt(M_PERTURB)`) fills freed
    blocks with a pattern, so a read of the freed storage fails every time; checks `from`, every
    original's revision, the two copies, the copy's estimate, status and provenance.
  - `AMaterialIsCalibratedIntoACopyAndValidatedOnHeldOutSyntheticData` also checks `from` against the
    original's revision.
- Fails before, passes after (the unfixed object linked into a binary with the new tests): the new case
  failed 5 of 5 runs (`basic_string::_M_create` from a perturbed length) and both calibration cases failed
  in 10 of 10 runs of `FpcmLaboratory.*` (the wrong `from`: `c4fcc48b22c822ec` against
  `3ce3fab0aac36981`); valgrind: 39 errors, all in `calibratedFpcmRevision`. Fixed: 5 of 5 and 10 of 10
  pass; valgrind on `FpcmLaboratory.*`: 0 errors from 0 contexts. HEAD's own test against the fixed
  library: 20 of 20 runs of `FpcmLaboratory.*` pass (7 of 20 segfaulted before).

**Test-Run:** 20261204T083408-2146538 (t2 PASS: core/unit 1879 cases in 4 shards, app/gui 265, app/gui-demos 38, audits, layering)

- Published at the coordinator's request while three verifications of the fixed code were still
  running at nice 10 (VER-000235 records the state then; the results go to the coordinator): the
  shard's case order (the 492 cases the crashed shard ran, ending with the crashing case), 23 clean
  passes recorded and 27 more running; AddressSanitizer + UndefinedBehaviorSanitizer on `Fpcm*`,
  `Laboratory*` and `Computing*` (173 cases), clean so far; ThreadSanitizer on the same cases, clean so
  far.

## Regression impact and documentation

- Behaviour: `from` now always names the original's revision (before, it could be computed from
  freed memory). Nothing else changes: the copies, their order in the workspace and the refusals are
  as before.
- Documentation: RES-FPCM-039 (`docs/requirements/fpcm.md`) states the contract and the new
  verification; `docs/fpcm/EXPERIMENTAL_VALIDATION.md` the `from` revision and the test.

## Traceability

REQ-CRASH-20261204-001 -> RES-FPCM-039 -> WORK-000234 -> VER-000235 (the gdb backtrace of the core and the ASan report of the unfixed code beside its run record)

## Transitions

- 2026-12-04T12:57:24.887882+00:00 created in active by agent-dev-20261204075326-bc01b6
- 2026-12-04T14:32:21.814875+00:00 active -> completed by agent-dev-20261204075326-bc01b6
