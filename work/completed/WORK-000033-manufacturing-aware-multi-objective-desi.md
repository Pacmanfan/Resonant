# WORK-000033: Manufacturing-aware multi-objective design of architectures: required manufacturing constraints, more process constraints and margins, process tolerances, the 3D piezoelectric harvester of a stack

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-v-manufacturing-and-desig-req-chat-20261128-007.md
**Requirements:** RES-FAM-022, RES-FAM-023, RES-FAM-024, RES-OPT-026
**Decision:** ADR-000236
**Evidence:** VER-000035
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261128T161845-3853745

## Scope

Manufacturing-aware multi-objective design of architectures: required manufacturing constraints, more process constraints and margins, process tolerances, the 3D piezoelectric harvester of a stack

## Implementation

**Audit first.** Already present:
- the manufacturing check: thickness, feature size, material class, temperature against earlier layers, size, residual stress, interface strength;
- the architecture adapter's metrics (efficiency, stiffness, mass, thermal, electrical, failure index) and the NSGA-II feasible front.

The gaps:
- the default mode only reported manufacturing violations, and the documented "ignore" relaxed them silently;
- tolerances were only a note;
- substrates and aspect ratios were not checked;
- the 3D piezoelectric continuum and the material fields were not reachable from an architecture's optimization.

**Changes:**
- `src/core/optimization/Evaluator.h`, `Engine.cpp`:
  - `Capabilities::requiredConstraints` (RES-OPT-026);
  - `runOptimization` adds each one the problem lacks (the same id, or an equivalent or stricter hard constraint on the quantity), states it in the notes, and records it in the problem.
- `src/core/matter/Manufacturing.{h,cpp}` (RES-FAM-022):
  - `substrateClasses`: the layer below, with the class unassessed when missing;
  - `maxAspectRatio`: sub-volume features, pattern lines and gaps;
  - `tolerance-not-achievable`: a violation, replacing the note;
  - the margins `residualStressMargin` and `interfaceMargin`, also in the JSON;
  - `processTolerances()`.
- `src/core/matter/MatterArchitecture.h`: the stated meaning of repeatability (relative standard deviation), `substrateClasses`, `maxAspectRatio`.
- `src/core/coupling/MatterAdapter.{h,cpp}` (RES-FAM-023):
  - modes: `constrain` requires `manufacturing.violations <= 0`; `reject`; `report` adds a warning to every violating evaluation plus a limitation; `ignore` and unknown modes are refused at binding;
  - margin quantities;
  - `matter/field/<id>/exponent` variables;
  - `manufacturingTolerances()` as robust uncertain parameters.
- `src/core/coupling/MatterAnalyses.cpp` (RES-FAM-024):
  - the `piezoelectric-solid` analysis, with its capability and metrics;
  - `bodyOf` reports each body layer's origin;
  - a shared `supportsOf`.
- `src/app/MatterPanel.cpp`: the panel offers the 3D harvester.

## Tests

- `tests/core/test_matter_manufacturing.cpp`:
  - the tolerance is now a violation (and holds at 6 %);
  - new: `SubstrateAspectRatioAndTheMarginsOfTheBuiltInStress` and `TheTolerancesOfAStackAreTheProcessesStatedRepeatability`.
- `tests/core/test_matter_piezoelectric_solid.cpp` (new, 4):
  - the energy balance closes to 1e-5;
  - the first frequency agrees with the lumped beam within 2 % and moves under 1 % on refinement;
  - the coupling has the lumped model's order: the 3D plate is not stress-free across its width and uses the full tensors, so a closer match is not claimed;
  - the default load beats a tenth and ten times itself;
  - a region without fields is refused;
  - the optimizer sees the efficiency.
- `tests/core/test_matter_optimization.cpp` (+4):
  - the required constraint is added and stated, infeasible designs are kept and marked, none is on the front, an equivalent constraint is not duplicated, and the record round-trips;
  - `report` flags every violating design; `ignore` and unknown modes are refused;
  - a graded density's exponent changes the 3D mass;
  - a 0.31 mm substrate is robustly infeasible under 5 % repeatability, while 0.40 mm is feasible.
- `tests/app/test_matter_panel.cpp` (+1): the panel offers the 3D harvester and shows its refusal.
- By hand: Matter*, Optimization*, Layered*, Piezo*, MaterialFields* and EngineAdapters* (155 tests) and MatterPanelTest (5) pass. t2 is linked below as **Test-Run:**.

## Regression impact and documentation

- **Behaviour changes:**
  - a tolerance tighter than the process repeatability is now a violation;
  - architecture problems without their own manufacturing constraint now get it;
  - `ignore` is refused, though no project or test used it.
- **Documentation:**
  - ADR-000236;
  - RES-FAM-022..024 and RES-OPT-026 (the owner headers widened);
  - `MANUFACTURING_AWARENESS.md`, `ARCHITECTED_MATTER.md` and `SOLVER_CAPABILITY_MATRIX.md`;
  - the optimization guides `CONSTRAINT_SYSTEM.md`, `DOMAIN_OPTIMIZATION_ADAPTERS.md` (the architecture adapter) and `OBJECTIVE_FUNCTIONS.md` (the competing objectives mapped to quantities);
  - `IMPLEMENTATION_STATUS.md`, the gap analysis (section 5a) and the indexes.

## Traceability

REQ-CHAT-20261128-007 -> RES-FAM-022, RES-FAM-023, RES-FAM-024, RES-OPT-026 -> WORK-000033 -> evidence (pending)

## Transitions

- 2026-11-28T21:15:12.884358+00:00 created in active by agent-dev-20261126151713-76f632
- 2026-11-28T21:26:21.067253+00:00 active -> completed by agent-dev-20261126151713-76f632
