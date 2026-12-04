# WORK-000238: Scientific validation of architected matter (Part XV): every item mapped to its test and independent reference

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-xv-scientific-validation--req-chat-20261128-113.md
**Requirements:** RES-FAM-020
**Evidence:** VER-000240
**Test-Suites:** core

## Scope

PART XV - Scientific validation of the architected-matter work (15.1 geometry, 15.2 materials, 15.3
multiscale, 15.4 interfaces, 15.5 manufacturing, 15.6 experiments, 15.7 visualization, 15.8 regression),
and the governance items of PART XVII.

Audit (read-only, of every architected-matter, multiscale, laboratory and visualization test): most items
already had a test against an independent reference (listed per item in
docs/materials/ARCHITECTED_MATTER_VALIDATION.md, "Scientific validation (Part XV)"). Missing or weak were:
the 6 x 6 stiffness rotation (only isotropic invariance and a round trip), off-axis plies (only a "greater
than"), the Hashin-Shtrikman shear bound, the thermal expansion estimate (untested), the lamina's G12, a
detailed-against-homogenized acoustic comparison and the meaning of the scale-separation thresholds, the
electrical contact resistance (only "greater than"), and several structural checks.

## Implementation

- `tests/core/test_matter_validation.cpp` (new, `MatterValidation.*`), each against an independent reference
  written in the test: the 6 x 6 stiffness rotation against the fourth-order definition, the Voigt bulk and
  shear invariants, the C_ijkk contraction turning like the second-order rotation and the closed-form
  off-axis modulus; an off-axis ply's transformed reduced stiffness (Jones), the sign of Q16, a balanced
  symmetric laminate; the two-phase Hashin-Shtrikman bulk and shear bounds; Levin's exact range for the
  thermal expansion; Hashin's composite cylinders for the lamina's G12; the exact Bloch wave of a
  steel-epoxy layered cell against the quasi-static medium (error as (a/lambda)^2: 1.2 % at lambda/a = 10,
  3.7 % at 6, 10 % at 4, 38 % at 3) and the scale-separation statuses; contact resistances in series; an
  interface model without its parameter refused.
- `tests/core/test_matter_calibration.cpp`: the calibration's least-squares estimate and the validation's
  residual RMS (calibrated and original) in closed form from the synthetic runs' known offsets.
- Found and fixed (the model, not the tolerance):
  - `src/core/matter/Mixing.cpp/.h`: the thermal expansion estimate was described as "every phase under the
    same hydrostatic stress"; Turner's estimate is the uniform-strain one. For two phases its bounds are now
    Levin's exact range (the volume average and Turner); the value is unchanged.
  - `src/core/matter/MatterArchitecture.h/.cpp` (`missingInterfaceParameters`), `SolverCapability.cpp`
    (checkStack refuses "missing-parameter"), `src/core/coupling/MatterAnalyses.cpp` (the interfaces
    analysis), `MatterSystems.cpp` (the coupled engine's set-up): an interface model without a parameter it
    declares was read through a null pointer when validation was skipped; it is now refused with the
    parameter named.
- Requirement RES-FAM-020 extended (`docs/requirements/architected_matter.md`, row in `requirements.txt`).
  No ADR: no architectural change.
- Documentation: `docs/materials/ARCHITECTED_MATTER_VALIDATION.md` ("Scientific validation (Part XV)": every
  item of 15.1-15.8 with its reference, tolerance, test and kind - benchmark, structural or stated limit;
  what the validation found; what remains stated; the assumptions and limitations of Part XVII),
  `ARCHITECTED_MATTER.md`, `INTERFACE_ENGINEERING.md`, `MULTISCALE_ARCHITECTURE.md`,
  `MANUFACTURING_AWARENESS.md`, `docs/experiments/LABORATORY_VALIDATION.md`, the help page
  `help/src/core-concepts/architected-matter.md`, `IMPLEMENTATION_STATUS.md`.
- DEMO_CATALOG.md and the demonstration coverage report: unchanged; there is no architected-matter
  demonstration (the catalog and the coverage report are generated from the demonstrations).

## Tests

- `MatterValidation.*` (8 tests, `tests/core/test_matter_validation.cpp`) and
  `MatterCalibration.AnAcceptedCalibrationBecomesARevisionAndTheSourceStays` (extended).
- The existing matter, multiscale, laboratory and visualization tests re-run in the core suite: t2 PASS
  (core 1904 cases, GUI 270, demos 39).

- t2 on the tree merged with master (programmable structures stage 10): PASS (core 1911, GUI 271, demos 39).

**Test-Run:** 20261204T111752-2988566, 20261204T120542-3255937

## Regression impact and documentation

- The expansion estimate's value is unchanged; its bounds narrow for two phases. checkStack and the
  interfaces analysis refuse an interface whose model lacks a declared parameter (every example declares
  them; validation already reported it as missing-parameter).
- Stated, not benchmarked: transient homogenized conduction, a process residual stress against the
  thin-film closed form, the tensor display of a turned region, the stack views beyond their extremes.

## Traceability

REQ-CHAT-20261128-113 -> RES-FAM-020 -> WORK-000238 -> evidence (pending)

## Transitions

- 2026-12-04T15:57:41.727159+00:00 created in active by agent-dev-20261204063400-32c6a6
- 2026-12-04T16:45:10.961605+00:00 active -> completed by agent-dev-20261204063400-32c6a6
