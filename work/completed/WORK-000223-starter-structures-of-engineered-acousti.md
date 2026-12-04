# WORK-000223: Starter structures of engineered acoustic waves: an example library with its catalogue

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-9-2-example-library-provide-a--req-chat-20261128-090.md
**Requirements:** RES-META-012, RES-META-024, RES-META-026
**Evidence:** VER-000223
**Test-Suites:** core
**Test-Run:** 20261204T044543-824884

## Scope

Prompt 31, 9.2: a set of scientifically meaningful starter structures, each identifying its physical principle, model fidelity, applicable frequency range, assumptions, expected behaviour and validation reference; none labelled a metamaterial without a defensible engineered-wave phenomenon.

Audit of the eight listed structures against the existing examples:
- Simple periodic acoustic medium: only the axis cell inside EFM-1 (efm-cell, tuned for Demo J) - added a-sonic-crystal.
- Layered acoustic structure: none (mechanics/g-phononic-rod is an elastic rod, not acoustic) - added b-layered-stack.
- Helmholtz-resonator array: exists (metamaterials/b-resonator-duct) - catalogued, not duplicated.
- Membrane-resonator array: none - added c-membrane-duct (wall membranes as shunts: the model the code holds).
- Graded acoustic structure: only the EFM-1 lens, whose grading serves focusing - added d-graded-stack (a chirped Bragg stack with its uniform reference).
- Defect-containing periodic structure: core code and tests only (acoustics/Localization), no example and no analysis setting - added e-point-defect and the `defect` setting of acoustic.periodic-bands.
- Acoustic focusing structure: exists (metamaterials/f-energy-focusing-lens, EFM-1) - catalogued, not duplicated.
- Waveguide structure: core code and tests only (acoustics/Waveguides) - added f-line-defect-guide through the same setting.

## Implementation

- `examples/wave_structures/`: six new projects, `catalog.json` (for all eight: project, structure, analysis, model, classification with its grounds and whether it is a metamaterial, physical principle, model fidelity class and statement, frequency range and its basis, assumptions, expected behaviour, validation references, verifying tests) and `README.md`.
- `src/core/coupling/EngineeredStructureAnalyses.cpp/.h`: acoustic.periodic-bands takes `defect` (kind point: `acoustics::defectStates`; kind line: `acoustics::guidedModes`), with metrics (defect.* and guide.*), modes, guided-band curves and the analysis in details.defect; refused for a layered model or a non-2D cell, and for an unknown kind.
- Not added, stated as limitations: in-line membranes (negative density; the shunt model holds wall membranes only), leakage of guides and defects through a finite crystal, elastic waves, 3D crystals.
- Found while building the layered example: the layered band search finds roots by a sign change, so bands that touch at a closed gap (an exact quarter-wave stack at the zone centre) are missed and the analysis fails. The example is therefore not quarter-wave (4 mm water, 6 mm acrylic); the limitation is in IMPLEMENTATION_STATUS.md. Not fixed here (core code outside the request's scope).

## Tests

`WaveStructureLibrary.*` (`tests/core/test_wave_structure_library.cpp`), each closed form written in the test:
- the catalogue states the six items for all eight and every project loads, holds the named structure, analysis and model, and every verifying test exists; only the two resonator arrays and the lens are metamaterials;
- sonic crystal: complete gap 8.6-11.0 kHz; long-wave speed against Rayleigh's multipole formula for a square array (276.3 against 276.1 m/s; the dilute mixing rule gives 279.8); a thinner rod narrows the gap;
- layered: gap edges against Rytov's relation (1e-6), long waves against Wood's rule, the 8-cell transmission at every frequency against transfer matrices (1e-9), under 2e-5 inside the band;
- resonator arrays: Helmholtz f0 against Ingard's end corrections and the negative-modulus edge; membrane array's negative retrieved bulk modulus against the exact Bloch stop band of the shunted duct (390.9-615.0 Hz) and the long-wave limit; both far below the Bragg frequency with sub-wavelength cells;
- graded stack: both spectra against transfer matrices; a -10 dB band of 69-159 kHz covering its end cells' Bragg bands, 1.8 times the uniform reference's;
- point defect: one state at 9.97 kHz in the gap, a fifth of |p|^2 in the emptied cell, 5 % at the edge; line defect: guided bands inside the gap, 72 % in the channel, even; an unknown defect kind refused.

## Regression impact and documentation

- The `defect` setting is new and optional: a band structure without it is unchanged; the existing examples are untouched (the Helmholtz duct and EFM-1 are catalogued in place).
- Documentation: RES-META-012, -024, -026 (`docs/requirements/metamaterials.md`), the requirement index, `IMPLEMENTATION_STATUS.md` (a row and two notes), `examples/README.md`, `examples/wave_structures/README.md`, the help page *Engineered Wave Structures*, the analysis header.

## Traceability

REQ-CHAT-20261128-090 -> RES-META-012, RES-META-024, RES-META-026 -> WORK-000223 -> evidence (pending)

## Transitions

- 2026-12-04T09:24:04.467482+00:00 created in active by agent-dev-20261204030947-684d5f
- 2026-12-04T10:04:55.646060+00:00 active -> completed by agent-dev-20261204030947-684d5f
