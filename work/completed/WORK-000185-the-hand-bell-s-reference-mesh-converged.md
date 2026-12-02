# WORK-000185: The hand bell's reference mesh converged, and every number quoted from it recomputed

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-11-30-the-hand-bell-reference-mesh-i-req-chat-20261130-020.md
**Requirements:** RES-BELL-024
**Evidence:** VER-000191
**Test-Suites:** core, gui, audits
**Test-Run:** 20261202T135943-684421

## Scope

REQ-CHAT-20261130-020 (BUG): the hand bell's reference mesh (24 around, 1 through, 10
uniform along) was not converged. Its prime read 793.24 Hz against 772.51 Hz at 64
around (+2.7 %), the (3, 0) pair +3.6 %, the (4, 0) pair +4.8 %. The rocking pair
(n = 1) and the axial mode depend on the wall's bending next to the crown's rigid clamp,
which a uniform meridian resolves slowly. The fix: a graded meridian and a refined
reference mesh, a convergence test at 0.5 %, and every number quoted from the bell
recomputed from the solver.

## Implementation

- **`src/core/mechanics/LayeredSolid.{h,cpp}`**: `LayeredBody::gradingU` (the ratio of
  consecutive element lengths along u; 1, uniform, by default, so no other body
  changes) and `uAt(x)`, used for the nodes, the element centres, the faces' and
  interfaces' Gauss points and the node parameters; validated between 0.05 and 20.
- **`src/core/coupling/HandBell.{h,cpp}`**: the reference mesh is 48 around, 2 through,
  20 along, graded at 0.85 towards the crown (`gradingAlong`, `mesh.grading` in its
  JSON; validated between 0.5 and 1). The wall's patches use each element's own
  length in u. `ringHandBell` also takes the bell's modes already computed
  (`handBellRingingModeCount`), refusing modes that are not the ones it would compute.
- **`src/core/coupling/BellDemonstration.cpp`**: the demonstration's ringing reuses the
  preview's modes instead of solving them again (the solve is about ten times longer
  on the converged mesh).
- Every number quoted from the bell recomputed on the new mesh by the solver (a scratch
  run of `computeStruckBellDemonstration` as the application runs it, four seconds of
  ringing): `demos/sequences/demo-i-electric-bell.json` (narration and its checked
  values), `demos/manifest.json`, `demos/profiles/demo-i-electric-bell.json`,
  `docs/demos/ELECTRIC_BELL_DEMO.md`, `docs/demos/DEMO_CATALOG.md`,
  `docs/physics/ELECTRIC_BELL.md` (with the convergence table), `help/src/ui/electric-bell.md`.

## Tests

- `tests/core/test_hand_bell_mesh.cpp` (new): the shipped mesh against 60 around by 26
  along; the rocking pair, the prime, the torsional and axial modes and the (3, 0) pair
  within 0.5 %, every degenerate pair complete.
- `tests/core/test_layered_solid.cpp`: a graded cantilever strip - the ratio of
  consecutive elements, the ends, a node at the first graded boundary, Timoshenko's tip
  deflection within 1 %, ratios outside the range refused.
- `tests/core/test_hand_bell.cpp`: the ringing refuses given modes that are not its own.
- `test_hand_bell`, `test_bell_demonstration`, `test_bell_visualization` and
  `test_bell_operations`: the checks that quote no number from the mesh use the first,
  coarse mesh (`tests/core/HandBellFixture.h`) for speed.
- `ElectricBellDemo.TheDemonstrationRunsToCompletionAndEveryNarratedNumberAgrees` checks
  every recomputed narrated number against the run on the shipped mesh;
  `-ANarrationThatStatesAnotherNumberFailsItsStep` (`tests/app/test_electric_bell_demo.cpp`)
  states the recomputed strike force (454 N, was 446 N).
- `EigensolverClusters.TheHandBellsModesComeInPairs` (REQ-CHAT-20261130-021's test) back on the
  coarse bell it was written against; the shipped mesh's pairs are asserted by `HandBellMesh`.
- The numbers were derived twice by a scratch run of the demonstration as the application
  runs it: before and after merging master's eigensolver change (deflated restarts); all
  32 365 numeric values of the two reports agree within 1e-6, and all 31 narrated numbers
  agree with them under the narration check's own rule.
- t2 20261202T135943-684421 PASS (14 groups; core 4 shards, gui 3 shards, gui-demos 14 cases with
  `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` in 443 s at load ~50-60).
  The first t2, 20261202T130202-256935, failed on time limits only: core shard 3 at 900 s (all shards
  780-840 s at load ~40), `EveryDemonstration...` at the 600 s case watchdog, and one GUI case still
  stating the old 446 N (fixed). Lead's ruling (Cody, 2026-12-02): the watchdog stays and the shipped
  bell stays converged; had the case still exceeded 600 s, it was to be split per demonstration (a
  path-request to its owner was sent, then withdrawn when the re-run passed).

## Regression impact and documentation

- Layered bodies keep a uniform mesh unless they set a grading.
- The bell's numbers changed: the prime 793 -> 772 Hz, the rocking pair 325 -> 278 Hz,
  the axial mode 2125 -> 1861 Hz, (3, 0) 2179 -> 2105 Hz; the retuned cantilever, the
  resonator, the strike's share, the chain's energies with them.
- Requirement RES-BELL-024 extended; documents listed above; `IMPLEMENTATION_STATUS.md`.

## Limitations

- The rocking pair and the axial mode are set by the crown's clamp, idealized as rigid.
- The converged mesh's 24 modes take tens of seconds (about ten times the first mesh; 38 s
  in a run on a loaded machine with master's deflated restarts). The demonstration's first
  part waits for them, and its whole calculation is about 40 s longer (155 s for the second
  part in the same run).
- The (4, 0) pair and higher are not in the convergence test; the documents quote none of them.

## Traceability

REQ-CHAT-20261130-020 -> RES-BELL-024 -> WORK-000185 -> evidence (pending)

## Transitions

- 2026-12-02T16:35:08.890626+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-12-02T19:10:06.404873+00:00 active -> completed by agent-dev-20261128212938-380e63
