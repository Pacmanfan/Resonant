# WORK-000226: Demonstrations A-H on the presentation system, and Demo G's calibration and independent validation

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-x-expand-the-demonstratio-req-chat-20261128-047.md
**Requirements:** RES-DEMO-009, RES-DEMO-022
**Evidence:** VER-000227
**Test-Suites:** core, app

## Scope

Prompt 29 step 15 (Part X, Expand the demonstration catalog): preserve demonstrations A-H, audit
them against the new visualization and presentation system, update them where appropriate without
changing their scientific objectives, and give Demo G a laboratory calibration and an independent
validation where the laboratory's capabilities support it, never validating on the calibration's
own data. The request lists no new demonstrations (J, L, M, N, T exist; K is REQ-CHAT-20261128-050,
held for the owner).

### Audit: what existed and what was added

| Item | Before | Now |
|---|---|---|
| A-H preserved | eight profiles and sequences, run in DemoStudioTest | kept: ids, projects, objectives and the steps tests read |
| Definition (RES-DEMO-022) | D only | A-H: objective, learning objectives, capabilities, simulation, geometry, materials, time budget, export defaults |
| Numerical checks | D's first mode | every one of A-H checks numbers it computes against independent references |
| Numbers in step results | mechanics modal frequencies, laboratory estimates | acoustic field: maximum, its position, grid spacing, frequency; antenna analysis: input impedance, directivity, frequency |
| Cinematic camera (036) | cuts; D's orbit | eased moves; orbits round C's reflector and E's dipole |
| Presentation sequences (037) | narration and captions | scene dissolves, world annotations (boxes, labels, markers), computed values on screen |
| Visualization choreography (038) | not used | B: both fields kept as named layers (`layers import` `as`), wavefront contours, a wipe comparison |
| Scientific animation (039) | - | not used: not on master yet |
| Demo G calibration and validation | Touchstone comparison only | the laboratory's dielectric reflection example: calibrated on the first synthetic run, validated on the repeat run |

## Limitations

- G stays partial: the laboratory imports no Touchstone file and has no antenna or RLC model, so the
  dipole's own data are compared, not calibrated.
- The laboratory's comparison of S11 data fails ("cannot compare strain with s-parameter"): its
  import does not recognize the files' "ScatteringParameter" quantity header (reported to the lead);
  G uses calibration and validation only.
- Scientific animation (039) is not used; only B uses the visualization choreography.

## Implementation

- `demos/profiles/demo-[a-h]-*.json`: the whole definition (objective, learning objectives, capabilities, simulation, geometry, materials, time budget, export), checks against independent references, `profileVersion` 2; G's datasets with origin and source, its expected results, limitations and what remains.
- `demos/sequences/demo-[a-h]-*.json`: eased camera moves instead of cuts (D's pose that repeats its initial view kept), orbits round C's reflector and E's dipole, scene dissolves, world and screen annotations with computed numbers; B: both fields kept as layers, wavefront contours, a wipe comparison; G: the laboratory's calibration on the first run and validation on the repeat run; each sequence's revision raised.
- `src/app/DemoController.cpp`: an acoustic field step records `maxPressurePa`, `maxPointM`, the maximum beyond one wavelength from every source (`farPeakPa`, `farPeakPointM`, `nearFieldM`), the pressure at every probe and target (`pointsPa`), `gridSpacingM`, `frequencyHz`; an antenna analysis records `inputOhm`, `directivity`, `frequencyHz`.
- The checks: A, B, F and H the pressure at their targets against the coherent sum of their elements (607.2, 299.1, 96.45 Pa from the arrays' geometry; the runs give 607.213, 299.114, 96.452), C the maximum on its axis, D its first mode, E the dipole's directivity and resistance, F the optimizer's best against the analytical optimum, G the calibrated values against the generating ones and the validation's coverage. The first draft checked that the field maxima lie at the targets; the runs showed the focal shift (B 41 mm for 50, A 83.5 mm for 100) and C's 56 mm for 50, so the profiles' expected results were corrected to say where the maxima lie.
- `src/app/VisualizationWorkspace.cpp`: a `layers` import may keep the results under a name (`as`): `acoustics/<as>/pressure`.
- `src/core/demo/Demo.cpp`: the laboratory's operations are physics capabilities a profile can declare.

## Tests

- `tests/core/test_demo_catalog_upgrade.cpp` (`DemoCatalogUpgrade.*`): the eight give their whole definition with checks stated against references, no instant cuts, B's comparison, G's validation on a dataset the calibration did not use.
- `tests/app/test_demo_catalog_upgrade.cpp` (`DemoCatalogUpgradeTest.*`): G's run validates on the repeat run's dataset and its three checks pass; B keeps both fields and compares them, the focus at the target; the antenna step's numbers.
- Every bundled demonstration runs to completion with its checks in `DemoStudioTest` (one case per demonstration). No test reads the wall clock.

**Test-Run:** 20261204T054423-1208254 (t2 PASS: core 1842 cases, app/gui 263, app/gui-demos 37 - every bundled demonstration with its checks -, audits, layering)

## Regression impact and documentation

- The demonstrations' tests read their step ids and results: kept. Wall-clock time of A-H grows by the short shots and dissolves (about 25 s in all).
- Documentation: `docs/demos/DEMOS_A_TO_H_UPGRADE.md` (new: the audit), RES-DEMO-009 and RES-DEMO-022/024 in `docs/requirements/automation.md`, `CAMERA_CHOREOGRAPHY.md`, `DEMO_PROFILE_FORMAT.md`, `DEMO_STUDIO_GAP_REPORT.md`, `docs/visualization/DEMOS.md`, `DEMO_CATALOG.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`.

## Traceability

REQ-CHAT-20261128-047 -> RES-DEMO-009, RES-DEMO-022 -> WORK-000226 -> evidence (pending)

## Transitions

- 2026-12-04T09:51:48.633644+00:00 created in active by agent-dev-20261204004408-103135
- 2026-12-04T11:03:43.407456+00:00 active -> completed by agent-dev-20261204004408-103135
