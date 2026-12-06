# Field-programmable constitutive materials (RES-FPCM)

**Owner of:** `RES-FPCM-001..041`

**Requests:** REQ-CHAT-20261128-153 (Prompt 36, the field-programmable constitutive
materials: the audit, the architecture and the material-state foundation). The
stages REQ-CHAT-20261128-154..162 extend this requirement file; REQ-CHAT-20261128-160 (stage 8)
adds the studio, its visualization and its automation (RES-FPCM-027..032); REQ-CHAT-20261128-161
(stage 9) adds the reference application EPEWL-1 (RES-FPCM-033..036); REQ-CHAT-20261128-162 (stage 10) the
laboratory, Demo S, the verification and the completion (RES-FPCM-037..041).
**Decisions:** ADR-000279, ADR-000312 (stage 8; stage 9 adds no architecture), ADR-000316 (stage 10). **Architecture:** `docs/architecture/FPCM_ARCHITECTURE.md`.
**Studio and automation:** `docs/fpcm/STUDIO_AND_AUTOMATION.md` (stage 8). **EPEWL-1:** `docs/fpcm/EPEWL_1_REFERENCE_APPLICATION.md` (stage 9).

**Builds on:** `architected_matter.md` (regions, sourced values, property fields,
RES-FAM), `material_state.md` (state variables and point states, RES-DMS),
`electric_bell.md` (the piezoelectric solid, RES-BELL-018), `adaptive_systems.md`
(tuning mechanisms, RES-ADS-021), `programmable_structures.md` (configurations,
RES-PGM).

The rule behind every requirement here: **no property changes with a field unless a
stated physical mechanism relates them**, and the kind of change - intrinsic,
effective, geometric or configuration - is never conflated.

### RES-FPCM-001 — The audit before the model

Before the model, the existing infrastructure is audited and the result kept current
in `docs/architecture/FPCM_ARCHITECTURE.md`: what is reused for what (matter,
material state, the piezoelectric solid, the tuning mechanisms, the structural
solvers, the coupled engine, optimization, the laboratory, visualization, the
automation API, Demo Studio), what was not found and is not claimed, the dependency
map, and which mechanisms the current solvers can carry and which need physics that
does not exist yet. No competing material architecture, multiphysics engine or
visualization is created: `src/core/fpcm` is a data module that includes no physics
domain and no coupling.
*Verification:* `layering/rules`; this page.

### RES-FPCM-002 — A field-responsive material

A field-responsive material references the material it is - a library material, a
matter-architecture region or a tabulated piezoelectric material, with the revision it
was taken at - and never copies it.
It names its mechanism (RES-FPCM-004), its internal state variables (reversible,
irreversible or history), the control inputs it responds to (each of a kind the
mechanism has a relation for), the mechanism's parameters with their unit,
provenance and uncertainty, its transition law (instantaneous - quasi-static,
labelled so - first-order with a time constant, threshold, or hysteresis naming the
model of its loop), its operating envelope (RES-FPCM-006) and its calibration (the
laboratory calibration and datasets it rests on). Its content revision is a digest
of its definition; the calibration's status is a record about it, not part of it.
What does not fit is refused with the reason.
*Verification:* `FpcmArchitecture.AMaterialIsAReferenceWithAMechanismAndItsStateIsSpatialAndRevisioned`, `-WhatDoesNotFitIsRefusedWithItsReason`.

### RES-FPCM-003 — Kinds of change

Every change a mechanism makes to a property is one of: intrinsic (the material's
own constitutive response), effective (the apparent response through coupling,
constraint, prestress or a circuit), geometric (the shape) or configuration
(connectivity, `src/core/programmable`). A piezoelectric actuator's induced prestress
and a shunted patch's stiffness are effective; free converse strain is geometric.
*Verification:* `FpcmArchitecture.TheMechanismsCatalogueClaimsNoChangeWithoutAPhysicalRelation`.

### RES-FPCM-004 — The mechanisms catalogue

The catalogue lists, for every material family of Prompt 36 (piezoelectric,
ferroelectric, electroactive polymer, liquid crystal, electrorheological,
magnetostrictive, magnetic, thermal, phase change, electrochemical), the mechanism,
the control inputs it responds to, its state variables, each property change with
its kind and its physical relation, the solvers it needs, the infrastructure it
builds on and what is missing. A mechanism is "implemented" only when its equations
and its adapter exist and are tested; otherwise it is an "interface" and names what
is missing. An interface is never presented as an implemented mechanism.
*Verification:* `FpcmArchitecture.TheMechanismsCatalogueClaimsNoChangeWithoutAPhysicalRelation`.

### RES-FPCM-005 — Programmable regions and their state

A programmable region places a field-responsive material on a scene object or an
architecture region, with its extent, a regular grid of addressable cells and its
electrodes (rectangles on a face, each connected to a control channel or to the
ground). A control channel names the control input it drives and its limits, which
may not reach beyond the material's hard limits. The state of a region is kept as
snapshots: one point state per cell, commanded, actual or measured (never mixed),
each for one material revision and one model configuration, with the channel values
that commanded it. A snapshot of another revision than the material's current one
is stale and is reported, never reinterpreted. The workspace is stored in the
project (extension `fpcm`) and survives saving and loading.
*Verification:* `FpcmArchitecture.AMaterialIsAReferenceWithAMechanismAndItsStateIsSpatialAndRevisioned`, `-WhatDoesNotFitIsRefusedWithItsReason`.

### RES-FPCM-006 — The operating envelope

For each controlled or resulting quantity a material states its validated range, its
documented (unvalidated) range and its hard limits (breakdown, depolarization,
yield), each nested in the next. A value is classified as within the validated
operating range, within a documented but unvalidated range, outside the known
operating limits, or physically unsupported - beyond a hard limit, or a quantity the
material states no range for: nothing is extrapolated silently.
*Verification:* `FpcmArchitecture.TheEnvelopeClassifiesEveryValueAndExtrapolatesNothing`.

### RES-FPCM-007 — The mechanism framework

The physics of a mechanism lives in `coupling/FpcmMechanisms` and is evaluated for one
addressable cell from its control values: the result names the mechanism, the
material and its revision, the fidelity, every property it changes with the kind of
the change, its unit, values and relation, the assumptions, where each control value
lies in the material's envelope, and a warning for every value outside the
validated range. The catalogue's implemented mechanisms are exactly those with an
evaluator; an interface is refused with what it misses. The constants come from the
referenced tabulated piezoelectric material, each replaced by the material's own
parameter of the same name when it states one (with its provenance).
*Verification:* `FpcmMechanisms.OnlyMechanismsWithPhysicsAreImplemented`.

### RES-FPCM-008 — Converse piezoelectric strain and prestress

A thin poled layer between face electrodes with the potential difference V: the
reduced-order field E3 = V / t (uniform, no fringing; the solved potential replaces
it, RES-FPCM-010), the free strain S1 = S2 = d31 E3, S3 = d33 E3 (a geometric
change), and, restrained in plane, the induced stress T1 = T2 = -d31 E3 / (s11 + s12)
(biaxial) or -d31 E3 / s11 (a strip) - an effective change: the material's c^E does
not change. Linear about the poled state.
*Verification:* `FpcmMechanisms.TheConversePiezoelectricStrainAndPrestressAreTheClosedForms`.

### RES-FPCM-009 — A shunt sets a layer's effective stiffness and damping

A layer in uniaxial in-plane stress (the 31 mode) whose electrodes are closed by a
passive shunt (open, short, a capacitance, a resistance, or both in parallel) has the
effective modulus Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)), C^T = eps33^T A / t the
free capacitance and C_s = Y_s / (j omega) the shunt's: from Y^E (short) to
Y^E / (1 - k31^2) (open), complex with a resistance (loss factor
k31^2 x / (1 + (1 - k31^2) x^2), x = omega R C^T, at most k31^2 / (2 sqrt(1 - k31^2))).
An effective change: c^E does not change. A negative capacitance (an active circuit) is
refused.
*Verification:* `FpcmMechanisms.AShuntSetsTheLayersEffectiveStiffnessAndDamping`.

### RES-FPCM-010 — The control field is solved, not assumed

The potential and the electric field of a programmable region are solved from its
electrodes' boundary conditions: the region of a piezoelectric material is a flat
layered body (an optional elastic substrate, the piezoelectric layer of the region's
thickness), its electrodes equipotential rectangles of the layer's top and bottom
faces, each channel a driven terminal at its commanded voltage and the ground at
0 V, and the coupled static problem of the piezoelectric solid (div (eps^S grad phi)
= div (e S), E = -grad phi, with the elastic equilibrium) gives the potential at
every node and the field in every element - the fringing at electrode edges, the
decay beyond them and the coupling to the strain included. Each addressable cell
reports the mean, minimum and maximum of its elements' field across the layer beside
the reduced-order V / t of the electrodes over it (zero where no electrode pair
makes one). A uniform field is never assumed between arbitrary electrodes.
*Verification:* `FpcmElectrostatics.FullElectrodesGiveTheUniformFieldAndTheEnergyCloses`, `-ASegmentedElectrodeConcentratesTheFieldAndItDecaysBeyond`.

### RES-FPCM-011 — The control energy and the limits of the field

The channels' supplied work, 1/2 sum(V Q) charging from zero, is reported and checked
against the body's stored elastic and dielectric energy (they agree to 1e-6 or the
result says by how much they differ). Every channel's voltage is classified against the
material's electric-potential range, because what the solve applies is a voltage
whatever the channel otherwise commands (a shunt, for example), and against the
channel's own limits. Channels outside the validated range are reported together,
grouped by class. The largest field of any element, found at an electrode edge, is
classified against the material's electric-field range, or reported as not stated.
The result also carries the mesh nodes and the layer's element samples (field, strain
and stress) for the visualization.
*Verification:* as RES-FPCM-010.

### RES-FPCM-012 — The solved field as the region's actual state

A solved field becomes an "actual" state snapshot of the region (the state variable
`electricField`, one value per cell), bound to the material's revision and naming the
solver configuration that produced it.
*Verification:* `FpcmElectrostatics.FullElectrodesGiveTheUniformFieldAndTheEnergyCloses`.

### RES-FPCM-013 — Coupling strategies stated

Every result states how its physics is coupled. The electrical and mechanical
fields of a piezoelectric region are solved together (monolithically, the coupled
static piezoelectric finite elements); a cell's response evaluated from its field
is one-way (the response does not act back on the field); couplings that are
sequential or iterative say so where they are used.
*Verification:* `FpcmElectrostatics.*`, `FpcmPropertyFields.*`.

### RES-FPCM-014 — Switching: commanded, actual and the drive

A commanded state is not the actual one. The actual voltage of a piezoelectric
channel of capacitance C follows the command through its drive's output resistance
R (tau = R C, or R = tau / C from the material's first-order law):
V(t) = V2 + (V1 - V2) exp(-t / tau), with the settling time to 1 % (tau ln 100).
An instantaneous law is labelled quasi-static; threshold and hysteresis laws need a
switching mechanism with a model and are refused.
*Verification:* `FpcmSwitching.TheStateFollowsTheCommandThroughTheDriveAndTheEnergyCloses`.

### RES-FPCM-015 — The energy of control

The energy used to control the material is kept apart from the energy the material
manipulates. For a step, the supply's work, the drive's dissipation and the layer's
stored change are integrated from the samples and checked against their closed forms
(C V2 (V2 - V1), 1/2 C (V2 - V1)^2, 1/2 C (V2^2 - V1^2) over a full transition), and
as a chain of two stages - the drive and the layer - whose join closes. A full cycle
0 -> V -> 0 costs C V^2, all dissipated (an energy-recovering drive could return up
to 1/2 C V^2; not modelled); at a switching frequency f the average power is
f C V^2 and, with a stated thermal resistance, the temperature rise P R_th.
*Verification:* `FpcmSwitching.TheStateFollowsTheCommandThroughTheDriveAndTheEnergyCloses`, `-ACycleCostsCVSquaredAndItsLimitsAreChecked`.

### RES-FPCM-016 — Limits and uncertainty

The switching frequency, the number of cycles and the temperature rise are
classified in the material's envelope (unsupported where no range is stated). A
property of a mechanism's response is propagated from the parameters' stated
uncertainties by Monte Carlo (normal distributions, a fixed seed, reproducible):
its mean, standard deviation and 95 % interval; samples outside the model's
validity are not counted, and a parameter set without uncertainties is refused.
*Verification:* `FpcmSwitching.ACycleCostsCVSquaredAndItsLimitsAreChecked`, `-APropertysSpreadFollowsItsParametersUncertainty`.

### RES-FPCM-017 — Property maps from per-cell commands

A configuration commands every addressable cell of a region (its control values, its
shunt); the material's mechanism turns it into maps of the properties it changes -
one map per property and component, one value per cell, cell-constant - each with
the kind of the change, the material revision, the fidelity, the resolution and
every cell's worst envelope class. A configuration that does not command every cell
is refused.
*Verification:* `FpcmPropertyFields.PerCellShuntsMakeAStiffnessAndDampingMap`.

### RES-FPCM-018 — Graded and solved configurations

A control can follow a one-dimensional field across the region (along x or y), each
cell taking its value at its centre, with the discretization's relative error
stated. The cells' mean solved field gives each cell its equivalent potential
difference across the layer, so the response follows the solved field (one-way).
*Verification:* `FpcmPropertyFields.AGradedCommandFollowsItsFieldAndTheSolvedFieldDrivesTheResponse`.

### RES-FPCM-019 — Resolution without silent interpolation

A map reads its cell's value at any point of the region and refuses points outside
it. It is refined by an integer factor (each sub-cell keeps its cell's value) or
coarsened by one (the mean of the merged cells, labelled so); any other resampling
is refused rather than interpolated beyond the cells the mechanism was evaluated at.
*Verification:* `FpcmPropertyFields.MapsAreResampledByIntegerFactorsOnly`, `-PerCellShuntsMakeAStiffnessAndDampingMap`.

### RES-FPCM-020 — The plate and its programmed patches

The flexural wave field of a substrate plate carrying a programmable region of
shunted piezoelectric patches is solved for a configuration (one shunt per cell) by
the existing Kirchhoff-plate finite elements (direct harmonic solution, complex
stiffness). Each patch cell is a two-layer laminate: the patch in plane stress, its
field across the thickness and its electrodes closed by the cell's shunt, adds
Delta = e31p^2 / (eps33p + C_s t / A) to its dilatational stiffness (an effective
change: c^E and the shear stiffness unchanged); the laminate's D11 and D12 about its
neutral axis give the cell's element an equivalent isotropic plate with the mass per
area kept and the loss factor Im(D11) / Re(D11). The mechanisms that act through
in-plane prestress are refused: the plate has no geometric stiffness.
*Verification:* `FpcmWaves.TheShuntSetsThePatchesStiffnessAndAResistiveBandSuppressesWhatPassesIt`, `-ASecondConfigurationBendsTheWave`.

### RES-FPCM-021 — Resolution, border and power balance

A field states its elements per flexural wavelength (a warning under 8) and its
fidelity; an absorbing border of graded loss factor takes up most of the outgoing
waves and is stated with its residual reflection (configurations are compared on the
same plate). The source's input power 1/2 Re(F* v) equals the dissipated power
1/2 omega u^H K_eta u. On a bare plate the solved phase advances at the substrate's
flexural wavenumber.
*Verification:* `FpcmWaves.TheFieldIsResolvedAndItsPowerBalances`.

### RES-FPCM-022 — Energies and their comparison

Energies are the time-averaged kinetic energy 1/4 m'' omega^2 |w|^2, by element, over
the plate and over target regions. Two fields on the same plate and frequency are
compared per target: the configured energy over the baseline's, the suppression
S = 1 - E_cfg / E_base, each target's share of the plate's energy, and where the
largest energy density lies in a search region. Fields on different plates or
frequencies are not compared.
*Verification:* `FpcmWaves.TheShuntSetsThePatchesStiffnessAndAResistiveBandSuppressesWhatPassesIt`.

### RES-FPCM-023 — Electrically controlled wave transformations

The transformations are computed, never assigned. On the reference plate (1 mm
aluminium, 8 x 8 cells of 10 mm PZT-5A patches 0.5 mm thick, 5 kHz, all values
illustrative): open patches are 17 % stiffer in bending than shorted ones; a band of
resistively shunted patches at their optimal resistance (loss factor 0.079) removes
about 40 % of the energy behind it; opening the upper half while the lower stays
shorted bends the wave towards the slower half (the lower target's energy 1.45 times
the upper's, against 1.00 in the baseline).
*Verification:* `FpcmWaves.TheShuntSetsThePatchesStiffnessAndAResistiveBandSuppressesWhatPassesIt`, `-ASecondConfigurationBendsTheWave`.

### RES-FPCM-024 — An optimization adapter for the cells

The optimization framework's adapter `fpcm.programmable-wave` offers each cell of a
programmable region of shunted patches as a categorical variable whose choices are
only shunts the mechanism has (short, open, a resistance - by default the cell's
optimal resistance at the frequency); a choice it cannot produce is refused at
binding. Its quantities are the targets' energies, their ratio to the baseline's
(every cell in the baseline state), their suppression and share, the plate's energy,
the input and dissipated power, the number of switched cells (the control's
complexity) and the peak's location. Each candidate's field is solved by the
programmable plate model (RES-FPCM-020); nothing is assigned.
*Verification:* `FpcmOptimization.TheAdapterOffersTheCellsAchievableStatesAndSolvesEachCandidate`.

### RES-FPCM-025 — Optimized configurations as commanded states

The framework's engines search the configuration; the best found is the best of the
evaluated candidates (an exhaustive sweep agrees with solving every combination
directly). A promoted design is written into the project as a commanded state
snapshot of the region (the state variables `shunt` and `shuntValue`), bound to the
material's revision, from which the configuration is rebuilt exactly.
*Verification:* `FpcmOptimization.TheEngineFindsTheBestConfigurationAndPromotesItAsACommandedState`.

### RES-FPCM-026 — Sensitivity and robustness

The sensitivity of a target's energy to each cell is the relative change when that
cell alone takes each other choice (its robustness to one cell failing or being
mis-set). Every optimized configuration is labelled a prediction of the model, not a
validated device.
*Verification:* `FpcmOptimization.TheEngineFindsTheBestConfigurationAndPromotesItAsACommandedState`.

## Stage 8: the studio, visualization and automation (REQ-CHAT-20261128-160, ADR-000312)

### RES-FPCM-027 — The studio: one workspace in focused sections

**Panels > Field-Programmable Materials** works on the project's workspace in eight sections, each
a focused view that reuses the application's widgets (plots, trees) and the visualization workspace:

| Section | What it does |
|---|---|
| Mechanism (A) | the families and their mechanisms, implemented or naming what they miss; the material's constitutive model (its property changes with their kinds and relations), state variables, controls, parameters with provenance and uncertainty, transition law, operating envelope and fidelity; one cell's response with each control's envelope class |
| States (B) | configurations that command every cell, uniform, cell by cell, by areas (local and spatially varying), graded along a field, or from the solved field; their property maps; commanded states saved and removed |
| Electrodes (C) | the region's electrodes and the channels they drive with the voltages applied; electrodes added and removed; segmentation into one electrode and channel per cell with a ground |
| Field and properties (D, E) | the solved control field with its energy check and envelope classes; the datasets of RES-FPCM-031 in the viewport or plotted |
| Simulation (F, G) | the coupled chain into the wave field; the comparison with a baseline; a frequency sweep as a job |
| Inverse design (H) | the optimization framework's adapter on the region; the best design saved as a commanded state; each cell's sensitivity |
| Transitions (I) | the change between two commanded states, a channel's step through its drive, the cost of cycling |
| Validation (J) | calibration, parameters with and without uncertainty, the envelope, the validation status, stale states; a Monte Carlo spread |

Every action goes through the service (RES-FPCM-032): every change is one undoable step, and the
studio computes nothing of its own.

### RES-FPCM-028 — Edits through the workspace's rules

`coupling::editFpcm` sets or removes materials, channels and regions, adds or removes electrodes,
segments a region, and saves or removes commanded states. The result must validate
(`fpcm::Workspace::validate`) or the edit is refused:

- a material used by a region, or a channel driven by an electrode, is not removed;
- a channel beyond its material's hard limits is refused;
- electrodes of different channels that touch (two terminals shorted) are refused; segmentation
  leaves a gap of 5 % of the smaller cell size between segments unless another is given;
- a commanded state is bound to the material's current revision; shunt states keep the state
  variables `shunt` and `shuntValue`, voltage states the channels' values.

The calibration status is not edited here: the laboratory sets it (RES-LAB), and the
laboratory-integration stage (REQ-CHAT-20261128-162) adds the experiments of field-responsive
materials.

### RES-FPCM-029 — Configurations, the coupled chain and the wave evaluation

- **Configurations** (`configurationFromJson`): a stored state, every cell alike, every cell given,
  a base with rectangular areas (the cells whose centres lie in an area take its command), a graded
  field (RES-FPCM-018) or the solved field's equivalent voltages.
- **The coupled chain** (`simulate`): the channel voltages give the control field (electrical and
  mechanical solved together, monolithic), the cells' responses follow it (one way), and a shunt
  configuration gives the property maps and the plate's wave field (one way). Each step states its
  coupling. The voltage-driven and the shunted chains are separate: the plate model refuses a
  mechanism acting through prestress (RES-FPCM-020), and the chain says so.
- **Wave evaluation:** propagation (the field), focusing and routing (the targets' energies and the
  peak in a search region), scattering (configured minus baseline), resonance (a sweep of the
  targets' energies over frequency) and energy (the energy density, input and dissipated power).
  Comparisons are only on the same plate and frequency (RES-FPCM-022).

### RES-FPCM-030 — Inverse design, transitions and validation in the studio

- **Inverse design** (`inverseDesign`): a problem on the adapter `fpcm.programmable-wave`
  (RES-FPCM-024) with the objective quantity, its sense, the algorithm, the budget and the seed;
  the result is the best evaluated candidate with its quantities and history, labelled a prediction
  of the model. The best design is saved as a commanded state (RES-FPCM-025).
- **Transitions:** between two commanded voltage states, each changed channel steps through its
  drive with its capacitance from the solved field (Q at 1 V), and the settling time and energies
  are reported; between two shunt states, the cells that switch and the material's law (threshold
  and hysteresis laws refused). A channel's step and the cost of cycling are RES-FPCM-014..016.
- **Validation and provenance:** the calibration profile and status, each parameter with its
  provenance and uncertainty (and which have none), the envelope, the stale states, and where the
  mechanisms' references are registered.

### RES-FPCM-031 — Visualization by the visualization engine

`coupling::fpcmScene` builds datasets of the visualization data model (RES-VIS) from the core's
results:

- **Control:** the electrodes as quads by channel; the potential at the mesh nodes; the field at
  the layer's element centres (vectors); each cell's mean solved field and the reduced-order V / t.
- **State:** a stored state's values per cell (commanded, actual or measured as it says).
- **Properties:** every property map of a configuration, cell-constant; the induced strain as a
  tensor per cell where the mechanism has three normal components (the anisotropy glyph in the
  poling frame); the change from a baseline configuration; a Monte Carlo spread attached as the
  maps' parameter uncertainty.
- **Mechanics:** the layer's strain and stress tensors from the same coupled solve.
- **Wave:** the plate's harmonic displacement, its kinetic energy density and the scattered field.
- **Transition:** a step's commanded and actual voltage and its cumulative energies on one time axis.

Region datasets are in the region's frame, plate datasets in the plate's. A user sees the chain from
the control input (potential, field) through the material (state, properties) to the wave.

**In the viewport** the datasets lie where the region is in the project's scene: the region's frame
has its origin at its scene object's lower corner, the plate's frame at the region's place on the
plate (its `regionX`, `regionY`), and both are lifted just above the object's top (a hundredth of its
footprint's diagonal or a fifth of its height, whichever is larger, at least 0.05 mm), so the object
does not hide them, also seen at a slant: the viewport draws a field layer a little behind its depth.
A colour map shown hides the studio's earlier layers it covers (they stay in the layer stack), since
the region's datasets lie on one surface; vectors and tensors are drawn over what is shown. Each dataset's frame says which object it
was placed on. A region without a scene object shows its datasets in its own frame. Drawn in their own
frames, Demonstration S's wave lay inside its 1 mm plate and its cells under the patches: the viewport
showed only the grey plate (REQ-AUTO-20261206-001).
*Verification:* `FpcmStudio.TheSceneShowsTheChainFromControlToWave`; `FpcmPanelTest.ElectrodesTheFieldAndTheViewport`,
`TheDatasetsLieOnTheirRegionInTheSceneAndAreSeen`.

**Not shown, stated:** the structural intensity (the plate solver gives displacement and energy
density, not the power flow); anisotropy of a shunted 31-mode layer (uniaxial).

### RES-FPCM-032 — Automation (and MCP, open)

`FieldProgrammableMaterialService` (`proto/resonant/v1/fpcm/fpcm_service.proto`):

| RPC | What it does |
|---|---|
| GetFpcmCatalog | the families and mechanisms with their status, controls, laws, envelope classes, edits, evaluations, jobs and limitations |
| GetFpcmWorkspace | the project's workspace |
| EvaluateFpcm | every evaluation; nothing changes |
| EditFpcm | one edit, as an undoable change |
| StartFpcmJob | a long evaluation (simulate, sweep, compare, wave, sensitivity, inverseDesign, scene, export) as a job, cancellable through JobService |
| GetFpcmResult | a finished job's result |

- The service and the studio call the same core functions, so automation cannot bypass an
  operating limit or a model's restriction.
- A job works on the workspace as it was when it started, reports progress and stops when
  cancelled; its result is kept by the session with the project revision it ran on.
- Reports (`export`): the workspace, its content key and the results of the evaluations asked for
  (a refused one says why).
- **Stated gap:** the six MCP tool rows (`get_fpcm_catalog`, `get_fpcm_workspace`, `evaluate_fpcm`,
  `edit_fpcm`, `start_fpcm_job`, `get_fpcm_result`) are not yet in `python/resonant_api/mcp.py`: the
  file was held by another request while this stage was published (as for RES-DPS-037). The Python
  client and every protobuf client reach all six RPCs.

**Verification (RES-FPCM-027..032):** `tests/core/test_fpcm_studio.cpp` (`FpcmStudio`),
`tests/app/test_fpcm_panel.cpp` (`FpcmPanelTest`), `python/tests/test_fpcm_api.py`.

## Stage 9: EPEWL-1, the electrically programmable elastic-wave lens (REQ-CHAT-20261128-161)

The reference application of the field-programmable materials: a plate carrying a spatial array of
electrically addressable piezoelectric patches whose shunts make a gradient-index lens for flexural
waves. Code: `src/core/coupling/FpcmLens.{h,cpp}`; example: `examples/fpcm/epewl-1.resonant`; the
study and its numbers: `docs/fpcm/EPEWL_1_REFERENCE_APPLICATION.md`.

### RES-FPCM-033 — The mechanism chosen and the lens law

The lens uses the most defensible mechanism the solvers carry: each cell's electrodes closed by a
programmable passive shunt (short, capacitance, open) set the patch's effective dilatational stiffness
(RES-FPCM-009, -020: an effective change; c^E, the mass and the shear stiffness unchanged), so the
cells' laminates carry a map of flexural wavenumbers. No intrinsic stiffness changes. A profile across
the region - its axis (an offset from the region's centre line), its half-aperture `a` and the share
`c` of the achievable range - gives every cell the target
`k(y) = k_short - c (k_short - k_open) min(1, ((y - axis) / a)^2)` (slowest on the axis, short; fastest at
the half-aperture, open), and each cell's capacitance is found by bisection on the plate solver's own
laminate (`cellLaminate`) so that `(m'' omega^2 / Re D11)^(1/4)` meets the target to 1e-6. A target at
either end is a short or an open circuit. The cells' capacitances, targets, wavenumbers, laminate
stiffness and loss and the share of the open-circuit stiffening are reported; a region that is not
of shunted patches, a contrast outside (0, 1] or no frequency is refused. The law is a design rule:
no focus is assigned - the field is solved and the focus found in it. A lens configuration is a
configuration kind (`{"lens": {...}}`, RES-FPCM-017) and is saved as a commanded state like any other
(capacitance code 3, its value in farads).
*Verification:* `FpcmLens.TheLensLawMeetsEachCellsTargetOnTheSolversOwnLaminate` (each capacitance
against an independently written classical-lamination laminate).

### RES-FPCM-034 — The study: baseline, configurations, fields and their comparison

`runLensStudy` lays the plate out around the region (absorbing border, the line source in a gap in
front of the region, a focal zone behind it, all on the element grid) and calculates, in order:

1. the baseline material configuration: every patch short (the material's c^E), its property maps and
   field;
2. for each electrical configuration (the reference design has two: the axis on the centre line, and
   moved 30 mm across): its cells' shunts (the applied electrical control), the commanded state
   snapshot at the material's revision (the material-state distribution), the property maps (the
   constitutive-property distribution) and the laminates, the solved wave field;
3. the comparison against the baseline on the same plate and frequency (RES-FPCM-022) and the focus:
   the largest energy density in the focal zone, its gain over the baseline at the same node, the
   energy in a window of a quarter substrate wavelength around it against the baseline's, the
   transverse centroid and full width at half maximum, the transverse and axial cuts;
4. between the first two configurations: how far the focus moved across and along the plate against
   the axis's move, and the relative RMS difference of the two fields over the focal zone.

Every field's input power equals its dissipated power to 1e-6. A symmetric configuration focuses on
its axis and mirrored configurations mirror their foci (the test's independent check that nothing is
assigned). The conclusions are sentences formed from these numbers; "the focus follows the
electrical configuration" is written only when the focus moved the axis's way by at least one element.
*Verification:* `FpcmLens.TheStudyFocusesTheWaveAndTheSecondConfigurationMovesTheFocus`,
`-MirroredConfigurationsMirrorTheirFocusAndTheStudioRunsTheStudy`.

### RES-FPCM-035 — Control energy and the voltage-driven alternative

- **The shunts:** the loss factor each shunt gives its patch layer (Im / Re of its dilatational
  stiffness) is reported per cell; for shorts, capacitances and opens it is zero, so the configuration
  takes no time-averaged power from the wave and none from a supply to hold. The energy to switch a
  shunt belongs to the switch and is not modelled (stated).
- **Induced strain and prestress, investigated:** for a voltage-driven region of the same material
  (the design's `drivenRegion` and channel voltages) the control field is solved (RES-FPCM-010), each
  cell's restrained prestress follows from it (RES-FPCM-008, one way), and its effect on the flexural
  wave is estimated in closed form: free in plane, the layers' forces balance and the resultant is
  zero; restrained in plane at the edges, the resultant `N = T t` changes the wavenumber through
  `D k^4 + N k^2 = m'' omega^2` (the patch short-circuited for the wave by the ideal source). The
  estimate is compared with the shunts' range at the same frequency. Its control energy is the solved
  field's `1/2 sum V Q` (checked against the stored energy), per area, and a full cycle through a
  resistive drive costs twice that (RES-FPCM-015). The estimate is labelled an estimate: the plate
  solver has no geometric stiffness (RES-FPCM-020).
*Verification:* `FpcmLens.TheStudyFocusesTheWaveAndTheSecondConfigurationMovesTheFocus` (the resultant
against `T t`, `T` against `-d31 E / (s11 + s12)`, the wavenumber change against the small-N limit
`-N / (4 D k^2)`, the energy closing).

### RES-FPCM-036 — The reference application in the studio and automation; its limitations

- `evaluateFpcm` offers `lens` (one profile's cells) and `lensStudy` (the reference design, or a
  request's changes to it: `{"design": {...}}`); `lensStudy` also runs as a cancellable job through
  `FieldProgrammableMaterialService` (StartFpcmJob, GetFpcmResult). The catalog lists the configuration
  kind `lens` and the reference application EPEWL-1 with its design.
- The Simulation section of the studio runs **Lens study EPEWL-1 (job)** on the selected region and
  shows the conclusions, the limitations and the transverse energy cut through each focus against the
  baseline's.
- **Limitations, stated in every study:** the contrast is bounded by the mechanism (about 4 % in the
  flexural wavenumber between short and open one-sided PZT-5A patches), so the lens is weak - a modest
  focal gain, a long focal zone; the profile is sampled by cells (2.4 per laminate wavelength in the
  reference design); ideal shunts (exact, lossless; a capacitor bank's steps, losses and switching
  energy not modelled; negative capacitances refused); no geometric stiffness in the plate model (the
  prestress mechanism estimated in closed form only); Kirchhoff plate elements, perfect bonding; the
  absorbing border reflects a little (comparisons on the same plate only); illustrative values,
  nothing measured (the material's calibration status is shown).
- The MCP tool rows of RES-FPCM-032 remain open (`python/resonant_api/mcp.py` is held by another
  request); the Python client reaches `lensStudy` through EvaluateFpcm and StartFpcmJob.
*Verification:* `-MirroredConfigurationsMirrorTheirFocusAndTheStudioRunsTheStudy`,
`FpcmPanelTest.TheLensStudyRunsAsAJob`.

**Verification (RES-FPCM-033..036):** `tests/core/test_fpcm_lens.cpp` (`FpcmLens`),
`tests/app/test_fpcm_panel.cpp` (`FpcmPanelTest.TheLensStudyRunsAsAJob`).

## Stage 10: the laboratory, Demo S, verification and completion (REQ-CHAT-20261128-162, ADR-000316)

The last stage of the second Prompt 36: sections 16 (Experimental Laboratory integration), 18 (Demo
S), 20 (tests), 21 (documentation) and 23 (completion criteria). Code: `src/core/coupling/FpcmLaboratory.{h,cpp}`,
the laboratory's hooks (`coupling/LaboratoryModels`, `coupling/LaboratoryStudies`, `laboratory/Laboratory`,
`services/LaboratoryServices`), the studio's Demo Studio actions. Documents: `docs/fpcm/EXPERIMENTAL_VALIDATION.md`,
`docs/fpcm/DEMO_S.md`, `docs/fpcm/FIDELITY_AND_LIMITATIONS.md`, `docs/fpcm/API_AND_MCP.md`.

### RES-FPCM-037 — Laboratory models of field-responsive materials

The Experimental Laboratory compares, calibrates and validates field-responsive materials with its
own records - there is no second laboratory. Three laboratory models predict from the mechanisms and
the switching law, as functions of the material's own constants:

| Model | Prediction | Axis | Parameters |
|---|---|---|---|
| `fpcm.induced-strain` | a cell's free strain S1 (`strain`), thickness strain S3 (`thickness-strain`) or restrained biaxial prestress (`prestress`) | voltage (V) | `material:<id>.d31` (S1, prestress) or `.d33` (S3) |
| `fpcm.shunt-response` | the stress amplitude at a stated strain amplitude (`stress`) or the loss factor (`loss-factor`) of a shunted layer | frequency (Hz) | `material:<id>.youngsModulus`, `.d31`, `.eps33T` (relative) |
| `fpcm.switching` | the actual voltage after a commanded step through the first-order law | time (s) | `material:<id>.tau` |

Each states its quantity and axis, so a dataset of another quantity or axis is refused. The
parameters start from the material's own values (else the referenced catalog's) within half and one
and a half times them. The stiffness a shunt state determines is never a laboratory parameter: a
value given for anything but the material's constants, for another material, or for a model whose
mechanism the material does not have, is refused. A model link of kind `field-responsive-material`
records the material's definition, so a study against a changed material is reported stale.
*Verification:* `FpcmLaboratory.TheModelsPredictTheMechanismsClosedForms` (S1 = d31 V / t, S3 = d33 V / t,
T = -d31 (V / t) / (s11 + s12), Y^E / (1 - k31^2) open, the loss peak k31^2 / (2 sqrt(1 - k31^2)), the
first-order step).

### RES-FPCM-038 — Measurements, synthetic files and characterization

- **Imports** are the laboratory's (CSV, TSV, JSON, WAV, Touchstone): the original bytes kept read-only under their
  SHA-256, raw records never changed, processing into new records. A strain or stress sweep over
  voltage or frequency is a sweep file; a switching record a time series.
- **Synthetic files** (`fpcmSyntheticMeasurement`, the studio's evaluation `synthetic`): without a
  material sample or test equipment, a file from a stated "built" material (`truth`), relative noise
  and seed, for each model and for the characterizations; its header says `provenance: synthetic` and
  "not a physical measurement", and the laboratory labels every dataset from it synthetic.
- **Characterization** (`characterizeFpcm`, the evaluation `characterize`) of what the mechanisms do not
  model, against them, changing nothing:
  - hysteresis: a strain-voltage loop's least-squares slope against the material's d31 / t, the loop's
    area relative to its span, the widest separation of its branches; the mechanism is linear (a
    threshold or hysteresis law is refused), and the finding says whether the loop exceeds 1 % of the span;
  - repeated cycling: the drift per cycle against the model's none, the cycle count in the envelope;
  - temperature: the relative temperature coefficient about a reference, the model's error at each
    temperature (its constants are temperature-independent), each temperature in the envelope;
  - switching time: the 10-90 % rise and the settling time of a step, the fitted time constant against
    the first-order law's.
*Verification:* `FpcmLaboratory.CharacterizationReportsWhatTheMechanismsDoNotModel` (a phase lag phi draws
a loop of relative area pi sin(phi) / 4 and slope cos(phi); a stated drift and temperature coefficient
recovered; the rise time tau ln 9).

### RES-FPCM-039 — Calibration into new material revisions; validation on independent data

Applying a kept calibration of an fpcm model (LaboratoryService.ApplyCalibration) creates, for each
material it estimated, a calibrated copy `<material>-cal-<id>` beside the original - its fitted
parameters (provenance fitted, the standard error as the uncertainty, the calibration as the source),
its calibration profile (the calibration, its datasets, the revision it produced) - as one undoable
change; the original material, its regions and states are not changed. The copy's status is
`validated` only when the laboratory holds a validation of that calibration that passed ("validated
within uncertainty") on datasets the calibration did not use and when no dataset of either is
synthetic; otherwise `calibrated`, with a note that says why (synthetic data verify the method, not the
material). The laboratory refuses a validation on the calibration's own datasets. The studio does not
write a calibration profile: `setMaterial` refuses any change to it. The applied result's `from` gives
each original's revision as it was before any copy was added; every original is read before the
copies are appended to the materials, so applying never reads a material through storage the append
has grown and freed (REQ-CRASH-20261204-001: the core suite crashed with signal 11 when it did).
*Verification:* `FpcmLaboratory.AMaterialIsCalibratedIntoACopyAndValidatedOnHeldOutSyntheticData` (d31
recovered within 1 % from a run of a layer 10 % stronger than stated; validation refused on the same
run and passed on the other; the copy beside the unchanged original, `calibrated` because synthetic;
`from` the original's revision; undone);
`FpcmLaboratory.ApplyingACalibrationNeverReadsAMaterialThroughStorageItGrew` (two materials of eight
calibrated under a perturbed heap: `from` and every original's revision unchanged, the copies appended;
a read of the freed storage fails it every time).

### RES-FPCM-040 — Demo S, A Material That Changes Its Mind

`demos/sequences/demo-s-material-that-changes-its-mind.json` (33 steps, unattended) on
`examples/fpcm/epewl-1.resonant`: a fixed-property material (every patch short) and its wave field; the
field-responsive regions and their mechanism; one cell's electrodes and its solved potential and field
(the applied electrical control); the lens configuration saved as a commanded state and its state map
(the internal material state); the shunted modulus map (the constitutive properties); the programmed
plate's displacement, energy density and scattered field (propagation and the changed energy
distribution); EPEWL-1's second configuration and quantitative comparison with the baseline; the second
configuration's state and energy; the driven cell's supplied energy and envelope classes and the
materials' validation status (energy and operating limits). The Demo Studio drives the studio through
`run` with `what: fpcm.evaluate` (an evaluation, or an edit as one undoable step) and `show` with
`panel: fpcm` (`section`, `dataset` shown in the viewport as a layer); the study and the workspace report
are exported beside the run manifest. Every caption is computed or explanatory; the demonstration says
it is a numerical simulation. **What it shows** (REQ-AUTO-20261206-001): each dataset it names is seen,
on its region (RES-FPCM-031). The driven cell is a centimetre square beside the plate: the camera cuts
to it for its electrodes, and for its field hides the cell's solid (the field is inside it) and looks
low across it, between the two electrodes; then the solid is shown again and the camera cuts back to
the plate.
*Verification:* `DemoStudio/EveryDemonstrationRunsFromACleanStateWithRealResults/demo_s_material_that_changes_its_mind`.

### RES-FPCM-041 — Verification, documentation and the completion criteria

The tests of section 20 are mapped item by item in `docs/fpcm/FIDELITY_AND_LIMITATIONS.md`; the items
the earlier stages did not test are added: a plate's resonance converging with the mesh; a slab of
patches reflecting and transmitting a plane wave without creating energy; the shunts moving a plate's
resonances by the curvature of each mode (the twisting mode by sqrt of the D66 ratio, every mode within
the twisting and dilatational ratios); an inverse design reproduced from its seed. Section 21's
documents and section 23's criteria are stated there with their status - what is implemented,
simulated, experimentally validated (nothing) and future work. Open, stated: the MCP tool rows
(RES-FPCM-032), no physical measurement, the CMake build and CTest run by the lead's periodic
verification rather than by t2 (ADR-000277).
*Verification:* `FpcmVerification.APlatesResonanceConvergesWithTheMesh`,
`-ARegionOfPatchesReflectsAndTransmitsAndCreatesNoEnergy`, `-OpeningThePatchesRaisesAPlatesResonancesByTheirKindOfCurvature`,
`-AnInverseDesignIsReproducibleFromItsSeed`.

**Verification (RES-FPCM-037..041):** `tests/core/test_fpcm_laboratory.cpp` (`FpcmLaboratory`),
`tests/core/test_fpcm_verification.cpp` (`FpcmVerification`), `tests/app/test_demo_studio.cpp` (Demo S).
