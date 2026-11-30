# The Resonant Energy Harvester: Audit, Architecture Map and Capability Matrix

**Status:** current (REQ-CHAT-20261128-114, RES-REH-001, ADR-000276). Milestone 33.
Requirements: `docs/requirements/energy_harvester.md`. Physics: `docs/physics/ENERGY_HARVESTER.md`.

The audit was made by reading the sources and the tests that exercise them before
the device was written. Each row names the code and a test; nothing is taken from a
class name or a document alone. Later stages correct this report when they find it
wrong.

## 1. Architecture map: what the device reuses

| Stage of the device | Existing code it is computed by | Tests that verify that code |
|---|---|---|
| 1 source and medium | `acoustics/SourceExcitation` (monopole, dipole, plane wave; harmonic, burst, sweep; pressure, velocity, active intensity); `coupling/ElectricBell` `BellSource`, `BellMedium` | `ElectricBell.TheReferenceSourceLoadsTheFaceAsCalculatedByHand`, `AcousticLoading.*` |
| 2 collection (baffle, housing) | `coupling/AcousticLoading` (`faceLoad`: the blocked pressure over the face with the mode's shape; `faceRadiation`: the simple source's resistance) | `AcousticLoading.AMatchedResonatorAbsorbsTheLargestCrossSectionOfASimpleSource` |
| 2 collection (Helmholtz) | `manipulators/Helmholtz` (lumped: end corrections, radiation and viscous resistances; stepped-duct check); `coupling/HandBell` `solveCavityChain` (two-way cavity and cantilever in time), `cavityChainHarmonic` (steady) | `HelmholtzResonator.*`, `HandBell.TheResonatorAndTheCantileverInTimeMatchTheSteadySolution`, `HandBell.WithoutTheHelmholtzResonatorTheLoadReceivesLess` |
| 3 structure | none yet (see the matrix) | |
| 4 resonator | `mechanics/PiezoelectricBeam` (lumped first mode), `mechanics/ModalHarvester` and `mechanics/BeamModes` (Rayleigh-Ritz modes, tip mass, root spring), `coupling/ElectricBellSpatial` (20-node piezoelectric finite elements) | `BeamModes.*`, `ElectricBellSpatial.*` |
| 5 material | `mechanics/Laminate` (`beamSection`: neutral axis, bending stiffness, mass per length of plies); `matter/` architectures with `coupling/MatterAnalyses` (graded layers split into plies through the thickness) | `MatterMechanics.PowerLawGradedPlateAgainstItsIntegrals` |
| 6 transducer | `mechanics/PiezoelectricMaterials` (catalog, bending-layer reduction), `mechanics/PiezoelectricSolid` (stress-charge continuum) | `PiezoelectricMaterials.*`, `PiezoelectricSolid.*` |
| 7 load, 8 conditioning | `conversion/LoadCircuit` (open, short, R, C, RC; the rectifier into a storage capacitor in time) | `LoadCircuit.ARectifierSettlesAtTheClassicalVoltage` |
| coupled solution | `conversion/Transduction` (M q'' + D q' + K q + G e = f, E e' + A e = Gᵀ q'), `coupling/ElectricBellResponse` (harmonic and transient, reduced-order and modal) | `ElectricBellResponse.TheReferenceMatchesTheChainWrittenOutByHand` |
| 9 boundary and ledger | `accounting/` (ledger, conservation with tolerances), `conversion/ConversionStage` (stages, joins), `bellLedger`, `bellEnergyDiagnostics` | `ElectricBellAccounting.*` |
| studies and revisions | `coupling/ElectricBellStudies` (metrics, frequency response with half-power bandwidth, sweeps, material sweep, revisions and comparison) | `ElectricBellStudies.*` |
| optimization | `optimization/` (sweeps, simplex, gradients, differential evolution, NSGA-II, robust, sensitivity), adapter `conversion.electric-bell` in `coupling/ElectricBellOptimization` | `ElectricBellOptimization.*` |
| uncertainty | `laboratory/ErrorBudget` (linear and Monte Carlo propagation), `optimization/Robust` | `LaboratoryUncertainty.LinearAndMonteCarloPropagation` |
| laboratory | `laboratory/` (import with SHA-256, comparisons, calibration and independent validation kept apart), `coupling/LaboratoryModels` | `LaboratoryCalibration.AResonatorIsCalibratedAndValidatedOnAnotherRun` |
| visualization | `visualization/` data model; `coupling/ElectricBellVisualization` (`bellScene`, one dataset per quantity by domain) | `ElectricBellVisualization.*` |
| demonstration | Demo Studio (`demos/`, `src/core/demo`, `src/app/DemoController`); Demonstration I as the pattern | `Demo.EveryBundledDemonstrationLoadsAndTellsItsStory` |
| interface | `services/` `ElectricBellService`, automation RPCs, MCP tools, the Electric Bell panel | `ElectricBellServices.*` |

The device (`coupling/EnergyHarvester`) holds stages 1, 4, 6, 7 and 8 as one
`ElectricBellSystem`, so every bell solver applies unchanged; stage 2 chooses the
bell's mounting or the Helmholtz chain; stages 3, 5 and 9 are its own definitions.

## 2. Capability matrix

### Existing and reusable

- The prescribed source with its pressure, particle velocity and active
  intensity; the plane-wave relation p_rms² / (ρc) holds for the plane wave.
- The blocked pressure on a baffled or housed face and the face's radiation
  resistance; their reciprocity (the absorption limit I λ²/2π, I λ²/4π) is
  tested.
- The layered cantilever, lumped and modal, with tip mass and root compliance;
  the 3D piezoelectric finite-element model of it.
- The piezoelectric catalog and the bending-layer reduction.
- The two-way transduction system: harmonic, partitioned and transient solves.
- Linear loads, and the rectifier into storage in time.
- The ledger with stage balances and joins.
- Frequency response with half-power bandwidth and Q, sweeps, revisions.
- The optimization engines and the bell adapter.
- Linear and Monte Carlo uncertainty propagation.
- Laboratory import, calibration and validation kept apart.
- The visualization data model; Demo Studio.
- The Helmholtz resonator and the two-way cavity-cantilever chain in time.

### Existing but needing extension

- **The cavity chain's steady solution** (`cavityChainHarmonic`) returns the
  load's power, the cavity's gain and the tip's deflection only. It has no
  ledger, no voltage or current, and no efficiency. Its resistances are taken at
  the resonator's own resonance.
- **The bell's resonator kinds.** Only `cantilever` is accepted
  (`ElectricBellSystem::validate`). Plates and membranes are not driven by sound
  in this framework.
- **Arrays.** Only the adaptive plant's lumped, base-excited array of resonators
  exists, with optional coupling springs. No array is driven by sound, interacts
  through the air, or combines its outputs electrically.
- **Architected layers.** A graded layer reaches a cantilever only through the
  matter `harvester` analysis, which is base-excited. There is no route from a
  matter architecture into the bell's `BellLayer`.
- **Uncertainty applied to the bell.** Only indirectly, through the optimization
  adapter's robust settings.
- **REH-1A** (the adaptive harvester) is base-excited: its acoustic stage is not
  modelled (RES-ADS-023).

### Missing and required for this milestone

- A metamaterial or focusing structure that delivers energy to an electrical
  load. The metamaterial analyses give dispersion, gaps and transmission only.
- A device-level ledger from the aperture to the load. It needs capture,
  conversion and overall efficiencies referred to a stated incident power, and
  bandwidth with a stated threshold.
- A laboratory model for an acoustic piezoelectric harvester.
- A harvester workspace, panel, visualization scene, study kinds and
  optimization adapter.
- Demonstration O.

### Optional future capability

- Dielectric and piezoelectric loss, depolarization.
- Diffraction at a finite wall.
- The air solved around the structure, and the fully coupled spatial fidelity.
- Power management beyond a capacitor: DC-DC conversion, batteries,
  synchronized switching.

### Names that suggest more than is implemented

- `BellFidelity::FullyCoupledSpatial` is a label only; no result uses it.
- `em.piezoelectric` in the coupled engine's catalog is planned; piezoelectricity
  is implemented in `mechanics/` and `conversion/` outside the engine.
- The multi-resonator modes of REH-1A are N resonators on a common base. They are
  coupled only when coupling springs are given.

## 3. The stages of the milestone

| Request | Stage | What it adds on the device |
|---|---|---|
| REQ-CHAT-20261128-114 | 1 | the audit, the device and its nine stages, REH-1, the basis of every value, fidelity labels, the control volume, devices and revisions in the project |
| REQ-CHAT-20261128-115 | 2 | the coupled solution: the incident field through the collector into the cantilever, transducer and load, single tones and spectra, load matching, coupled resonators |
| REQ-CHAT-20261128-116 | 3 | acoustic structures and architected layers on the same solution; conventional against engineered designs |
| REQ-CHAT-20261128-117 | 4 | the device ledger, efficiencies with their denominators, conservation diagnostics, bandwidth, arrays |
| REQ-CHAT-20261128-118 | 5 | design variables, objectives and constraints on the existing optimization engines; robustness and uncertainty |
| REQ-CHAT-20261128-119 | 6 | the workspace and the visualization scene on the existing data model |
| REQ-CHAT-20261128-120 | 7 | measurement import, calibration and independent validation in the existing laboratory |
| REQ-CHAT-20261128-121 | 8 | the reference study REH-1, Demonstration O, the engineering report |
| REQ-CHAT-20261128-122 | 9 | the verification of the whole and its documentation |
