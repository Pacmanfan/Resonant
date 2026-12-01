# Field-programmable constitutive materials (RES-FPCM)

**Owner of:** `RES-FPCM-001..026`

**Requests:** REQ-CHAT-20261128-153 (Prompt 36, the field-programmable constitutive
materials: the audit, the architecture and the material-state foundation). The
stages REQ-CHAT-20261128-154..162 extend this requirement file.
**Decision:** ADR-000279. **Architecture:** `docs/architecture/FPCM_ARCHITECTURE.md`.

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
