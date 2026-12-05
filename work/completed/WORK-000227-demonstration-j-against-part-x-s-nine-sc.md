# WORK-000227: Demonstration J against Part X's nine scenes: the focus in numbers, the difference from the reference, a geometry change and a conclusion

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-x-flagship-demonstration--req-chat-20261128-091.md
**Requirements:** RES-META-034, RES-META-033
**Evidence:** VER-000228, VER-000239
**Test-Suites:** core, app
**Test-Run:** 20261204T054456-1215991 20261204T063512-1495283 20261204T105659-2872961 20261204T115151-3176313 20261204T224039-445356

## Scope

Part X of Prompt 31: Demonstration J, the Energy-Focusing Metamaterial, in nine scenes through Demo Studio, driven by solver results. Demo J exists (REQ-CHAT-20261128-049, 87daa40; verified through Demo Studio by REQ-CHAT-20261128-092, a1add18; RES-META-032..034). Audit of every item against it:

- Identity (name, category, objective): exists.
- Scene 1 (source, reference structure, target): exists (the plane of sources, both slabs and the target marker in the scene); the field appears with the wave in scene 3.
- Scene 2 (geometry, unit cell, material regions; resonant inclusions): exists; there are none - now said in the narration.
- Scene 3 (excitation, propagation, volumes and wavefronts): exists.
- Scene 4 (reflection, transmission, scattering, interference; local resonances where modelled): exists (power sent back, interference lobes); none is modelled - now said.
- Scene 5 (camera to the target; focal position, peak and mean energy density in the target, concentration ratio): the camera move and the field existed; the four numbers were not shown - added as values computed in the run.
- Scene 6 (synchronized views, difference maps, numbers): side-by-side 3D on one scale and the gain over the empty run existed; no map of the lens against its reference geometry - added (the energy-density difference) with both gains and concentration ratios.
- Scene 7 (frequency, operating range, sensitivity): exists (the sweep, its best frequency, a higher frequency).
- Scene 8 (a geometry parameter changed, its effect on performance): missing (only the frequency changed) - added: the axis rods' radius as a design parameter, the experiment repeated with it 1 mm smaller, gain and focus before and after, a verification.
- Scene 9 (geometry, frequency, focal position, concentration, operating range, energy accounting, validation, limitations): the conclusion said it in words; added as computed values and labels.
- Known open points of 049 not asked for here and left as stated: the 3D focusing is weaker than 2D (finite rod height); no optimization runs in the demonstration (scene 8 is a parameter change, as the request asks).

## Implementation

- `coupling::focusEnergyDifferenceDataset` (EngineeredStructureVisualization): one focusing experiment's energy density minus another's on the same grid and frequency, signed, J/m^3.
- Demo Studio: the focus summary carries the target's peak and mean energy density; the run `metamaterial.difference` registers the difference map of two of the run's focusing experiments and returns their comparison (target means, gain and concentration differences); its name in the run vocabulary and the validation, and Demo J's profile declares it among its capabilities.
- `examples/metamaterials/f-energy-focusing-lens.resonant`: `efm-lens`'s largest radius is the design parameter `rmax` (3.5 mm, unchanged geometry).
- Demo J's sequence: annotations of computed values on the energy density (scene 5) and the conclusion (scene 9); the steps `difference`, `difference-clear`, `difference-map`, `difference-shot` (scene 6) and `geometry`, `geometry-energy`, `geometry-effect`, `geometry-shot` (scene 8); narration on what is not modelled (scenes 2 and 4). Numbers come from the run, never typed.

## Tests

- `StructureVisualization.TheDifferenceOfTwoExperimentsIsCellByCellOnOneGrid`: half the amplitude, a quarter of the energy: three quarters left, signed; other grids or frequencies refused.
- `EnergyFocusingDemo.DemoJRunsFromACleanStateAndShowsEveryStepItsRequestLists`: the target's energy densities; the difference map registered, the lens above the uniform slab in the target; the geometry change run with rmax 2.5 mm and its gain below 0.8 of the design's (1.79 against 3.19 at 5 kHz in a scratch run of the analysis).
- `EnergyFocusingDemo.DemoJThroughDemoStudioRecordsItsStepsCameraResultsComparisonScreenshotsVideoAndManifest`: twelve verifications, seventeen captures, the picture changes at the two new transitions.

- Re-tested after the lead session stopped (2026-12-05): the branch was merged with master on 2026-12-05 (REQ-CHAT-20261128-122 and -180 had landed), and t2 20261204T224039-445356 passed on the merged tree (app/gui 294 cases, gui-demos 39; core unchanged since its last passing run).

## Regression impact and documentation

- The EFM-1 geometry is unchanged (the parameter's value is the former number); the other demonstrations are untouched; the 2D runs added are full resolution (about 10 to 20 s each).
- Documentation: RES-META-034 (and the source line), `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md` (the nine scenes mapped to steps, scene 9 of the table, limitations), the presenter notes, the demonstration catalogue's step count, `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CHAT-20261128-091 -> RES-META-034, RES-META-033 -> WORK-000227 -> evidence (pending)

## Transitions

- 2026-12-04T10:05:53.610708+00:00 created in active by agent-dev-20261204030947-684d5f
- 2026-12-04T11:05:09.812112+00:00 active -> completed by agent-dev-20261204030947-684d5f
