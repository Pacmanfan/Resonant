# WORK-000197: Demo J, the energy-focusing metamaterial: EFM-1 in 2D and 3D

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-10-2-new-demonstration-j-energ-req-chat-20261128-049.md
**Requirements:** RES-META-032, RES-META-033, RES-META-034
**Decision:** ADR-000298
**Evidence:** VER-000200
**Test-Suites:** core, app
**Test-Run:** 20261203T203949-1786520

## Scope

Prompt 29 step 17, "New demonstration J - Energy-Focusing Metamaterial": demonstrate geometry-driven wave
interaction and energy redistribution in ten steps (the structure, its internal geometry, its material
architecture, an incoming wave, propagation, focusing and interference, a reference geometry, the energy
distribution, parameter changes, comparison results) with volumes, isosurfaces, wavefronts, tracers,
streamlines, cross-sections, density maps and energy density, without calling ordinary geometric focusing
metamaterial behaviour.

Audit (in the code): a 2D focusing experiment with a run without the structure and a graded rod lens design
existed (RES-META-024/026), with visualization datasets never connected to the application (RES-META-030); the
wave experiment (Living Wave Engine) presents 3D transient runs of two configurations, but its lens is a stack of
effective fluids; volumes and isosurfaces need 3D grids. Chosen (ADR-000298): one resolved structure, EFM-1, in
2D steady experiments and a 3D wave experiment, through the existing solvers; no new solver.

## Implementation

- `examples/metamaterials/f-energy-focusing-lens.resonant` (EFM-1): 168 graded rods (radii from
  `designSechRodLens(0.01, 21, 8, 3.5 mm, 1.5 mm)`), 168 uniform rods of 2.90 mm (the same total cross-section),
  rods 130 mm tall in 3D, a plane of 91 emitters, a six-cycle 5 kHz burst on 1.25 mm cells; functional structures
  `efm-cell` (bands), `efm-lens` and `efm-uniform` (2D focusing experiments, frequency `f` free).
- `src/core/coupling/EngineeredStructureAnalyses.{h,cpp}`: the focusing set-up shared by the analysis and
  `runStructureFocusing` (whole result kept); the analysis's curve `designIndex` (the design index row by row).
- `src/core/fdtd/FocusExperiment.{h,cpp}`: `powerBox`, the time-averaged power through a rectangle's sides from
  Im(p_a conj(p_b)) / (2 omega rho dx), the discrete intensity a steady lossless field conserves.
- `src/core/coupling/EngineeredStructureVisualization.{h,cpp}`: `focusFlowDataset`, the intensity downstream of a
  given x, so streamlines start where the wave enters (traced backwards on the whole region they end in the source
  line and crawl along it to the step limit: 850 000 points for 48 seeds, which hung the line layer).
- `src/app/VisualizationWorkspace.{h,cpp}`: `registerFocusing` (the datasets of a focusing run under a name);
  `importResults` also imports each current wave experiment configuration's peak, exposure, snapshots, materials.
- `src/app/DemoController.{h,cpp}`: run steps `structure.analyze`, `structure.sweep` (the Functional Structures
  panel), `metamaterial.focus` (a background job; datasets, power balance, design figures), `metamaterial.compare`
  (ratios, the 3D comparison, `efm-1-comparison.json` with its SHA-256); `show` of the functional panel (structure,
  curve); docks `functional`, `visualization`. `src/core/demo/Demo.cpp`: the run kinds in the capability vocabulary.
- Demo J: `demos/profiles|sequences|presenter_notes/demo-j-energy-focusing-metamaterial.*` (79 steps, full
  definition with six numerical criteria; isosurfaces of the 3D snapshots, since the per-cell statistics are
  not interpolable and the engine refuses their level sets), `demos/manifest.json`, the standard tour, the scenario marked ready.

## Tests

- `tests/core/test_energy_focusing_metamaterial.cpp`: `FocusPowerBox.*` (a plane wave's flux through a box against
  its closed form, balance, direction, refusals); `EnergyFocusingMetamaterial.*` (the example's rods against the
  design, the same total cross-section, the wave experiment on one grid with rigid rods; the lens's gain above 2.5,
  the uniform slab's below 1.6, the power around both balanced within 1e-4, overrides).
- `tests/app/test_energy_focusing_demo.cpp`: `EnergyFocusingDemo.*` (Demo J from a clean state to completion,
  every criterion met, no number in captions or narration, the datasets in the workspace, the two files in the run
  folder; failures for a missing structure, a comparison without its runs, a volume of a plane's field).
- `tests/core/test_demo_scenarios.cpp`: the energy-focusing scenario may now be ready.
- `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`, `DemoNarration.*`, `Examples.*` cover the
  new demonstration and example.
- `StructureFocusingAnalysis.MeasuresWithDefinitionsAndRegionsAndSensitivityToTheGeometry`: the designed lens's fourth
  curve, `designIndex`, equal to the design's row heights and indices.
- t2 run 20261203T203949-1786520: PASS (core/unit 1720 cases, app/gui 214, app/gui-demos 18, scripts, audits,
  structure, layering). Full-resolution runs of Demo J on the development machine (`resonant --run-demo
  demo-j-energy-focusing-metamaterial`, the 3D runs on CUDA, 17 to 19 s each): every step done, all eleven
  verifications met (lens gain 3.19, uniform 1.34, ratio 2.39, power balance 1.1e-6, first gap 11.30 kHz,
  a / lambda 0.146, sweep best 6.5 kHz); the numbers are in `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`.

## Regression impact and documentation

- The focusing analysis's metrics are unchanged (the set-up moved into a shared function); it gains one curve.
- The workspace's import registers more datasets when a wave experiment has results (Demo V's project too).
- Documentation: `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`, `docs/demos/DEMO_CATALOG.md`,
  `docs/demos/DEMO_SCENARIOS.md`, `DEMONSTRATION_READINESS.md`, `DEMO_STUDIO_GAP_REPORT.md`,
  `docs/visualization/DEMOS.md`, help `ui.energy-focusing-demo`, `docs/help/DOCUMENTATION_COVERAGE.md`,
  `examples/metamaterials/README.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`, RES-META-032..034, ADR-000298.

## Traceability

REQ-CHAT-20261128-049 -> RES-META-032, RES-META-033, RES-META-034 -> WORK-000197 -> evidence (pending)

## Transitions

- 2026-12-04T00:50:06.885013+00:00 created in active by agent-dev-20261203192643-8f08a3
- 2026-12-04T01:58:01.851180+00:00 active -> completed by agent-dev-20261203192643-8f08a3
