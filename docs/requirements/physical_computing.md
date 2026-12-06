# Physical Information Processing: Wave-Field Computing

**Owner of:** `RES-PHC-001..093`
**Source:** REQ-CHAT-20261128-143 (Prompt 36, "Wave-Field Computing and Physical Information Processing"); its stages REQ-CHAT-20261128-144..152 extend this document
**Extended by (later):** Prompt 37, programmable wave-field computing (REQ-CHAT-20261128-163..172), which extends this architecture, its catalog, its design format and its studio instead of building another
**Refines:** `resonance.md` RES-RSN-004 (lumped networks), RES-RSN-006 (Helmholtz resonators); `adaptive_systems.md` (nonlinear dynamics, sensors, actuators); `laboratory.md` (datasets, calibration, validation)
**Decisions:** ADR-000259, ADR-000294, ADR-000302, ADR-000304, ADR-000307, ADR-000314, ADR-000318
**Documents:** `docs/architecture/PHYSICAL_COMPUTING_ARCHITECTURE.md` (audit, capability and dependency map, architecture), `docs/computing/INFORMATION_ENCODING.md`, `docs/computing/MEASUREMENT_AND_DECODING.md`, `docs/computing/PHYSICAL_NETWORKS.md`, `docs/computing/OPERATIONS_AND_REFERENCES.md`, `docs/computing/PROGRAMMABLE_TOPOLOGIES.md`, `docs/computing/BENCHMARK_METHODOLOGY.md`, `docs/computing/NONLINEAR_COMPUTING.md`, `docs/computing/PHYSICAL_COMPUTING_STUDIO.md`, `docs/computing/RAPN_1_REFERENCE_STUDY.md`, `docs/computing/EXPERIMENTAL_VALIDATION.md`, `docs/computing/RAPN_1_FULL_WAVE.md`, `docs/computing/DEMO_R.md`, `docs/computing/API_AND_MCP.md`, `docs/computing/FIDELITY_AND_LIMITATIONS.md`, `docs/computing/VALIDATION_PROCEDURES.md`, `docs/architecture/PROGRAMMABLE_PHYSICAL_COMPUTING_ARCHITECTURE.md`, `docs/computing/MATERIAL_STATE_ENCODING.md`, `docs/computing/PROGRAMMED_NETWORKS.md`, `docs/computing/INVERSE_DESIGN.md`, `docs/computing/DEMO_T.md`, `docs/computing/FIELD_PROGRAMMABLE_NETWORKS.md`, `docs/computing/ADAPTIVE_COMPUTING.md`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

### RES-PHC-001 — Audit and reuse

The milestone starts from an audit of what the application computes, made by reading the
sources and their tests: wave propagation and field solvers, lumped and acoustic resonators,
interference, transfer functions, nonlinear dynamics, sensors and actuators, signal
processing, uncertainty, units and provenance, the laboratory, the visualization engine,
optimization, automation and Demo Studio. The capability and dependency map (reusable,
extended, missing, not supportable without a new solver) is kept in
`docs/architecture/PHYSICAL_COMPUTING_ARCHITECTURE.md`. Physical responses are computed by the
existing solvers through backends in `src/core/coupling`; no second physics engine, material
model, geometry model, experimental data model or visualization framework is introduced.
*Verification:* `tools/check_layering.py` (the computing module includes no physics domain, no lumped network, no coupling and nothing of the experiment framework), `PhysicalComputingModel.TheCatalogStatesWhatRunsAndEveryUnitParses` (every backend names the existing solver it uses).

### RES-PHC-002 — Ten layers; the task apart from the device

A physical computing design separates ten layers: information representation, computational
operation, physical network, physical model and simulation, excitation and input encoding,
wave propagation and interaction, readout and decoding, calibration and error
characterization, digital reference, comparative evaluation. A computational task
(representations, operations, operation sequences) names no device. A device names a backend
and a physical network. Whether a device can realize an operation is computed from its
backend's operations, its declared encodings and its channels, with the reasons when it cannot
(or the conditions under which it can); one operation may be realizable by several devices and
one device may realize several operations. The layer map of a design lists the objects of each
layer; wave propagation is always the backend's solver, never the data model.
*Verification:* `PhysicalComputingModel.TheTaskDoesNotDependOnTheDeviceAndADeviceServesSeveralOperations`, `PhysicalComputingModel.TheExampleFillsEveryLayer`.

### RES-PHC-003 — The abstractions, with units and provenance

The design holds: physical computing devices (with their backend, model fidelity, declared
encodings with limits, and stated limitations), physical networks of computational nodes and
couplings, input and output channels (with the physical quantity and its unit), information
encodings, excitation protocols, readouts (sensors, sampling, decoding, calibration), calibration
profiles, noise models, uncertainty models, digital references, benchmark definitions (with
the operating conditions and an explicit system boundary whose figures carry a unit and a
source) and experimental validation records (datasets with their role, label and, for imported
data, the SHA-256 of the original file). Every parameter is checked against its kind in the
catalog: unknown names, missing required parameters, a unit of the wrong dimension and values
outside the range are refused; a value written in another unit of the same dimension is
converted. A coupling is either a physical element of a domain (spring, damper, acoustic neck,
free-field path), which must join nodes of that domain, or abstract connectivity, from which no
backend builds an element: a graph edge is not a wave path unless the physical model makes one.
An encoding must be one its device declares on that channel and lie inside the declared limits.
One measurement cannot both calibrate and validate.
*Verification:* `PhysicalComputingModel.ParametersCarryUnitsAndAreConvertedOrRefused`, `PhysicalComputingModel.EveryReferenceResolvesAndEveryEncodingIsOneTheDeviceDeclares`, `PhysicalComputingModel.AGraphEdgeIsNotAWavePathUnlessThePhysicalModelMakesOne`.

### RES-PHC-004 — Five kinds of computation and the labels of data

Every computed or measured output carries a computation record with one of five classes:
**physical** (an actual physical system performed the operation and was measured; the record
names the measured data and is labelled imported- or live-experimental), **simulated** (a
solver of the application; the solver is named; labelled simulated, or calibrated-model /
independently-validated with the measurements it rests on), **reduced-order** (a reduced-order
or analytical model; it states the physical effects it omits), **digital** (conventional
digital computation of the operation: a reference, labelled reference or synthetic) and
**hybrid** (physical dynamics perform part and digital computation the rest; the split is
stated). The data labels are synthetic, simulated, imported-experimental, live-experimental,
calibrated-model, independently-validated and reference. A record that claims more than its
class allows is refused, so a simulated or digital result can never be presented as a physical
computation.
*Verification:* `PhysicalComputingModel.TheFiveComputationClassesAndTheDataLabelsAreDistinctAndNamed`, `PhysicalComputingModel.AComputationRecordClaimsOnlyWhatItsClassAllows`.

### RES-PHC-005 — Versioned, reproducible configurations

A design is a JSON document with a format (`resonant.physical-computing`) and a version; a
document of a later version is refused with both versions named, and an unversioned one is
refused. Reading is strict: an unknown field is refused with its place in the document, so a
misspelt parameter never passes silently. A design, a device and a configuration carry an id, a
revision and a parent key; their content key is the SHA-256 of the canonical document without
names, descriptions, identity and provenance, so the same physical content gives the same key
whoever wrote it, and any physical change gives another. A configuration's key includes its
device's. A new revision is one higher than the previous and records the previous key; a
revision that changes nothing physical, or another object's id, is refused. A configuration
holds parameter values over its device's, couplings switched off and the channels in use.
*Verification:* `PhysicalComputingModel.ContentKeysIdentifyThePhysicalContentAndRevisionsAreChained`, `PhysicalComputingModel.DocumentsAreVersionedAndReadStrictly`, `PhysicalComputingModel.ADesignRoundTripsThroughJsonAndItsNormalizedFormIsValid`.

### RES-PHC-006 — The catalog and the service

The catalog lists every kind a design may name (representations, operations, nodes,
couplings, channel quantities, encodings, excitations, sensors, decodings, noise sources,
uncertainty methods, reference methods, metrics, system-boundary components, backends) with its
parameters (type, SI unit, range, whether required) and its status: **implemented** (executed,
with its independent reference named) or **specified** (accepted by the data model, executed by
the named later request and refused until then; never given a substitute). The
PhysicalComputingService describes the catalog with an example design and validates a design
(its issues with their places, the normalized design, the content keys, the layer map and the
realizability of each operation); a document that is not a design is refused. Both are read-only
and available through the automation API, the Python client and MCP.
*Verification:* `PhysicalComputingService.DescribesTheCatalogAndValidatesADesign`, `python/tests/test_physical_computing_api.py`, `AutomationApi.TheDispatcherImplementsExactlyTheContractsMethods`.

### RES-PHC-007 — Encodings as explicit transformations within the physical limits

Information is mapped onto a device's input channels by explicit, testable transformations
of the catalog (REQ-CHAT-20261128-144): **amplitude** (unsigned values onto [0, A_ref]; signed
values as |v| / FS A_ref with a phase of 0 or pi; the representation's resolution must stay
above the dynamic range's floor A_ref 10^(-DR/20)), **phase** (phi0 + (v - min) / (max - min) Phi
on a carrier of constant amplitude, Phi below 2 pi so that the extremes stay apart; a phase step
of at least twice the declared phase stability), **frequency** (a symbol is a tone of stated
duration T; tones at least 1/T apart and the declared frequency resolution; inside the declared
band), **time** (pulse-position: a Hann-windowed carrier pulse in slot k of a frame of M slots;
the pulse fits its slot, holds at least one carrier period, and its band, about 2 / pulse
duration either side of the carrier, fits the declared band), **spatial** (a symbol is the
channel excited) and **multi-channel** (component i on channel i through the amplitude or phase
encoding named for it). Waveforms are in the channel's quantity and unit; a steady carrier
also has its harmonic form. A sample rate that does not resolve the carrier or the pulse band is
refused. Each encoding must be declared by the device on its channels (RES-PHC-003).
*Verification:* `ComputingEncoding.AmplitudeEncodingRoundTripsSignedAndUnsignedValues`, `ComputingEncoding.PhaseEncodingRoundTripsThroughADelayAndAReferenceOffset`, `ComputingEncoding.SpatialAndMultichannelEncodingsCarryAChannelAndAVector`.

### RES-PHC-008 — Round trips and refusals

Decoding inverts encoding: decode(encode(v)) recovers v to rounding for every value encoding
and every symbol for every symbol encoding, through a stated propagation delay and a stated
phase-reference offset. A value outside the representation's range, a symbol outside the
alphabet, a negative value for unsigned amplitude encoding, a resolution below the dynamic
range's floor, a phase range of 2 pi, tones closer than their duration resolves, a tone or a
pulse band outside the declared band, a pulse longer than its slot or shorter than one carrier
period, a frequency list that does not match the alphabet, and an encoding the device does not
declare are refused with the reason.
*Verification:* `ComputingEncoding.InvalidEncodingsAreRefusedWithTheReason`, the round trips of RES-PHC-007.

### RES-PHC-009 — Symbol decisions with their margin and error probability

A symbol decoder takes the largest detection statistic (the tone energy |sum x e^{-j w n}|^2 of
each candidate frequency over the tone's duration; the pulse correlation of each slot) and
reports the decision margin (best - second) / (best + second) and the probability of a wrong
decision that the stated noise implies: noncoherent detection of M orthogonal signals at
Es/N0 = sum s^2 / (2 sigma^2) (Proakis, Digital Communications, eq. 4.5-43). The formula
assumes white Gaussian noise and orthogonal candidates (tones whole periods in the duration,
slots that do not overlap); interference between symbols from a network's ringing is outside
it and is stated so.
*Verification:* `ComputingEncoding.FrequencySymbolsRoundTripAndTheErrorRateFollowsTheNoncoherentFormula`, `ComputingEncoding.PulsePositionsRoundTripThroughADelayAndTheErrorRateFollowsTheFormula` (the error rate over 2000 seeded symbols within four binomial deviations of the formula).

### RES-PHC-010 — The readout chain

A readout turns the physical signal of an output channel into a measurement through explicit
stages: the sensor's first-order bandwidth (the exact discrete step of a first-order low-pass),
the readout's sampling instants displaced by the per-reading timing jitter and, as one clock
offset of phi / (2 pi f_ref), by the phase-reference error (f_ref, the readout's reference
frequency, is required when a phase uncertainty is stated), the measurement model of
`control::Sensor` (gain error from the sensitivity, offset, white noise, clipping to the range
with a count, quantization to 2 range / 2^bits, latency) and the calibration profile's gain and
offset; its phase is handed to the decoder. An ideal sensor reads the signal exactly and says
that it is an idealization. A measurement is labelled simulated or synthetic by where its
physical signal came from: a sensor model does not make measured data, which enter through the
laboratory. The random terms come from seeded streams: the same seed gives the same record.
*Verification:* `ComputingReadout.TheChainAppliesNoiseQuantizationClippingAndLatency`, `ComputingReadout.TimingJitterAndThePhaseReferenceAddThePhaseNoiseTheyState`.

### RES-PHC-011 — Calibration from a known reference

A calibration is made from a measurement taken without a calibration of a known signal at one
frequency: per sensor the complex gain (magnitude and phase) and the offset, with standard
uncertainties from the record's residual noise, past a stated settling time. It is a new
profile labelled by the data it came from; neither record is changed. A calibrated readout
reads the physical amplitude and phase, and channels of mismatched sensitivity agree.
*Verification:* `ComputingReadout.ABandLimitedSensorReadsTheFirstOrderResponseAndACalibrationTakesItOut`.

### RES-PHC-012 — The uncertainty of a decoded output

Every decoded value carries a standard uncertainty from the chain: the noise and quantization
(per quadrature sqrt(2 / N) sigma for a tone estimate over N samples), the calibration's gain
uncertainty, the phase-reference and calibration phase uncertainties, and the sampling jitter
((A w sigma_t)^2 / 2N on the amplitude, 1.5 (w sigma_t)^2 / N on the phase). The stated
uncertainty agrees with the deviation of the decoded values over seeded repetitions. A
cross-channel measurement gives the complex ratio of two sensors at a frequency with the
uncertainty of its magnitude and phase.
*Verification:* `ComputingEncoding.TheDecodedUncertaintyIsTheDeviationSeededNoiseGives`, `ComputingReadout.AnEncodedValueIsRecoveredThroughSensorsWithItsUncertainty`, `ComputingReadout.TimingJitterAndThePhaseReferenceAddThePhaseNoiseTheyState`.

### RES-PHC-013 — Backends on the existing solvers

A configuration of a device becomes a model of an existing solver through its backend
(REQ-CHAT-20261128-145): `mechanical.lumped-network` builds an `oscillators::Network` from
mass-spring resonators, masses, springs and dampers (forces in; displacements or velocities
out); `acoustic.helmholtz-network` builds Helmholtz resonators and cavities joined by necks
(RES-PHC-015); `acoustic.free-field` superposes point sources with `acoustics::propagationMatrix`
(a volume velocity Q gives j w rho Q e^{-jkr} / (4 pi r)); `acoustic.fdtd` puts the same sources
and points on a three-dimensional FDTD grid (`fdtd::run`) and reads the harmonic pressure at the
points. A configuration's parameter values, switched-off couplings and channels in use are
applied; an abstract coupling builds nothing. Every result carries a computation record: the
lumped and free-field models are reduced-order or analytical and list what they omit, the FDTD
is a simulation. The free-field and FDTD backends model the same devices, so one can check the
other.
*Verification:* `ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration`, `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition`.

### RES-PHC-014 — The transfer matrix of a lumped network

`oscillators::transferMatrix` solves (K - w^2 M + j w C(w)) Q = B U for every input column with one
factorization per frequency and returns H(w) = diag((j w)^d) Cy Q between chosen inputs (the
generalized force of each, B) and outputs (the output each coordinate makes, Cy, with the
derivative order d of a displacement, velocity or acceleration). The damping may be a function of
the frequency. An undamped resonance is refused. The harmonic response to one input vector
balances the supplied power against the dissipation by mechanism (`harmonicBalance`, the same
numbers as `drivenResponse`).
*Verification:* `TransferMatrix.OneResonatorIsTheClosedFormReceptanceMobilityAndAccelerance`, `TransferMatrix.TwoCoupledResonatorsFollowTheirClosedFormAndAreReciprocal`, `TransferMatrix.ThePowerBalanceClosesAndFrequencyDependentDampingIsUsed`.

### RES-PHC-015 — Networks of Helmholtz resonators

The Helmholtz backend generalizes `manipulators::coupledHelmholtz` to any number of resonators
and cavities: the coordinates are the volumes moved through the necks (a resonator's own neck
into its cavity, a connecting neck from one cavity to another or to the outside), the stiffness
is sum_n (rho c^2 / V_n) a_n a_n^T over the cavities with a_n the net inflow of cavity n, the
inertances are rho L_eff / S with the end corrections of the lumped model, and the radiation and
viscous resistances are evaluated at each frequency of a transfer function (frozen at a reference
frequency in time-domain runs, stated). The input is a driving (blocked) pressure at an open
mouth; the outputs are cavity pressures. The model states its validity (ka, kL, the cavity's size
against the wavelength) and its omitted effects (higher cavity modes, mutual radiation, thermal
losses, nonlinear losses).
*Verification:* `ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels`.

### RES-PHC-016 — Interference from the combined field

Coherent inputs are superposed by the physics: the output of a combination is the response to
all inputs together, and its intensity is |sum p_i|^2 of the combined field, shown with the sum of
the parts' intensities and the interference term; the combined run is checked against the sum
of the single-input runs (linearity). The full-wave FDTD field agrees with the free-field
superposition to within its stated discretization (5 % in magnitude, 0.1 rad in phase at 17
cells per wavelength), including the near-cancellation where two paths differ by half a
wavelength.
*Verification:* `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition`, `ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes`.

### RES-PHC-017 — Digital references and error metrics

Every executed operation has a digital or analytical reference computed from the encoded
inputs (`computing/References.h`): weighted sums, superposition with its interference term, the
second-order band-pass j f B / (f0^2 - f^2 + j f B) and its prewarped bilinear biquad, band
energies, convolution, correlation; and the metrics absolute, relative, RMS, relative RMS,
amplitude and phase error and correlation coefficient. A reference is labelled digital: it
predicts a physical computation and never stands in for one.
*Verification:* the operations' tests compare their physical outputs with these references.

### RES-PHC-018 — Combination and cancellation with the weights a configuration realizes

A weighted combination, an interference combination or a cancellation encodes its inputs as
carriers of one frequency on their channels and reads the output channel. A run with each input
alone gives the physical weight the configuration realizes for it (its response relative to the
first input's); the output is decoded on the first input's scale and compared with sum w_i v_i
(for a cancellation, v1 - v2, with the suppression in dB against the first input alone). The
weights are whatever the physics gives: equal paths realize equal weights, a half-wavelength
path difference realizes a phase of pi with the amplitude ratio of the two path lengths, so the
cancellation is as deep as |1 - r1 / r2| and no deeper.
*Verification:* `ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes`.

### RES-PHC-019 — Filtering, band separation, delay, phase, transforms, convolution, correlation

A frequency-selective filter is characterized from the realized transfer function (peak, -3 dB
edges, bandwidth, stop-band attenuation at half and twice the centre, phase at the peak) against
the second-order band-pass of the requested centre and bandwidth; test tones (synthetic, stated)
are sent through the network in time and read past fourteen time constants over a window that
holds whole periods of every tone, against the phasor prediction. A band separation gives the
separation matrix and the crosstalk. Delay and phase shift are read from the realized transfer
(group delay, phase). A linear transform reports the matrix the network realizes, kept apart from
the same matrix applied numerically. A convolution is the network's response in time to a signal
compared with the digital convolution of the signal with the network's own impulse response, with
its valid conditions stated (linear, zero initial state, resolved band). A correlation of physical
outputs is digital analysis of physical measurements: a hybrid computation, never a physical
correlator. A backend that does not execute an operation refuses it; nothing is substituted.
*Verification:* `ComputingOperations.ASingleResonatorIsTheSecondOrderBandPassItsReferenceDescribes`, `ComputingOperations.AResonatorArraySeparatesBands`, `ComputingOperations.DelayPhaseAndCorrelationAreReadFromTheRealizedResponse`, `ComputingOperations.TheRealizedMatrixIsKeptApartFromTheNumericOne`, `ComputingOperations.ANetworkConvolvesItsInputWithItsOwnImpulseResponse`, `ComputingOperations.WhatABackendDoesNotExecuteIsRefusedNotSubstituted`.

### RES-PHC-020 — Features with their measurements, energy and sensitivity

Feature extraction reports the peak frequencies, resonance amplitudes and phases of each output,
the phase relations and channel ratios at the peaks, the decay constants and modal participation
of the model's modes and the spectral energy distribution of each output, with the transfer
samples they come from; the peaks are checked against the model's eigenvalues. Changing the
configuration changes the operation (a coupled pair shows two resonances where an uncoupled one
shows one). Every run reports the energy balance of its physical part (a resonant gain is a
larger response, never more energy than is supplied) and, when asked, the normalized sensitivity
of its headline result to each physical parameter of the device under a +1 % change.
*Verification:* `ComputingOperations.ChangingTheConfigurationChangesTheOperation`, `ComputingOperations.ASingleResonatorIsTheSecondOrderBandPassItsReferenceDescribes` (the centre's sensitivities +1/2 to the stiffness and -1/2 to the mass).

### RES-PHC-021 — The computational topology as a physical graph

The topology of a configuration (REQ-CHAT-20261128-146) lists its nodes with the physical
component each stands for and its effective parameters, and its edges classified as abstract
connectivity, mechanical connection or acoustic path, with whether the model builds an element
from the edge in this configuration (an abstract edge never does; a switched-off coupling does
not). Next to the graph stand what the model establishes: the actual coupling coefficients of a
lumped network (k_ab = -K_ab / sqrt(K_aa K_bb) and the coupled-mode rate kappa from its matrices)
and the effective transfer between every input and output at the natural frequencies. A free
field states that every source reaches every point through the propagation, not through an edge.
*Verification:* `ComputingTopology.TheGraphKeepsAbstractConnectivityApartFromPhysicalCouplings`.

### RES-PHC-022 — Configurations of one structure compared on one operation

Several configurations of one structure run the same operation, each a complete run with its
configuration key, headline result and comparison with the reference; a configuration
realizes the operation when the operation's precision metric is within its tolerance (stated as
unknown when the operation gives no tolerance or the run no such metric). Changing a
configuration changes what the structure computes (a resonator detuned by ten percent no longer
realizes the band-pass it realized).
*Verification:* `ComputingTopology.ConfigurationsOfOneStructureAreComparedOnOneOperation`, `ComputingOperations.ChangingTheConfigurationChangesTheOperation`.

### RES-PHC-023 — Transitions between configurations and their cost

A transition between two configurations of a mechanical lumped network changes the stiffnesses
and dampings that differ (a coupling switched off is its stiffness going to zero) along the path
of an actuator (`control::Actuator`: rate limit, lag, its own power figures) while the structure is
driven at its operating frequency. The structure is the tunable network of
`oscillators/TunableNetwork.h`, so the ledger external work + parametric work = change of stored
energy + dissipation closes, and the parametric work of the change is reported per element. A
change with no actuator dynamics is an idealized, instantaneous one ("placed in the new state, not
moved there"), its parametric work the jump of the stored energy. The result gives the change's
duration, the actuator's energy and travel, the settling time (the end of the last drive period
whose amplitude lies outside the stated band around the target configuration's phasor solution),
the measurement time after it (eight drive periods) and their sum. A change of mass or of the
nodes is refused (there is no tunable mass), as are identical configurations and configurations
of different devices.
*Verification:* `ComputingTopology.ATransitionCostsParametricWorkActuatorEnergySettlingAndMeasurement`.

### RES-PHC-024 — Programmable structures

The configurations of a physical computing device are configurations in the sense of
Prompt 35's programmable structures: parameter values over the device's, couplings switched,
channels in use, each content-keyed. The transition mechanics are those of the existing
tunable networks and actuator models; when a device's couplings name the connections of a
programmable structure (`physicalRef`), the structure's mechanisms are the ones that change them.
No second reconfiguration engine is introduced.
*Verification:* `ComputingTopology.ATransitionCostsParametricWorkActuatorEnergySettlingAndMeasurement` (the tunable-network ledger and the actuator model), `tools/check_layering.py`.

### RES-PHC-025 — The references of every operation

A benchmark (REQ-CHAT-20261128-147) runs each of its operations on each of its configurations
under its stated operating conditions and records which of the four references exist and why
not: the analytical and digital references from the operation's catalog entry, the simulated
output from the configuration's backend (with its computation class and solver), and the
experimental output only where measured datasets are recorded for the configuration (none
otherwise, stated). The accuracy is the run's comparison with its reference. Each reference carries
its provenance (REQ-CHAT-20261128-168): the analytical and digital references the routine and its
version that compute them, with the design's declared references of the operation; the simulated
output its backend, what produced it and its fidelity label; the experimental output the measured
datasets with their labels, digests and sources - or the statement that no measurement exists and
that none is invented or synthesized in its place.
*Verification:* `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference`.

### RES-PHC-026 — Noise through the readout

For an operation with a decoded value, the physical output is measured through the design's
readout of its channel, with the noise model's sensor, phase, timing and quantization terms added
to the sensor's own (in quadrature; a quantizer replaces the sensor's), repeated with independent
seeds: the repeatability (the deviation of the decoded values) against its prediction
sqrt(2/N) sigma times the decoding factor, the mean and its error, the normalized error
|mean - reference| / 2 sigma and the output SNR. Excitation noise on an input gives the input's
SNR and the deviation it adds to the output through the realized transfer. Without a readout of
the output channel, repeatability and SNR are not computed, and the benchmark says so.
*Verification:* `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference`.

### RES-PHC-027 — Tolerances and the environment

Component tolerances and coupling variation (the uncertainty model's parameters with their
distributions, and the noise model's component spreads) are propagated by seeded Monte Carlo
(the headline's mean, deviation, 95 % interval and range) and by the linear estimate from the
normalized sensitivities; the two agree where the response is linear in the spreads. An
environment source changes a parameter at its stated rate over the benchmark's condition span,
and the headline's drift between the span's ends is reported.
*Verification:* `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` (f0 = sqrt(k/m) / 2 pi: the deviation and the drift against their closed forms).

### RES-PHC-028 — Input perturbations

The headline's change under a perturbation of each input by one percent of its range is
reported with its derivative.
*Verification:* `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference`.

### RES-PHC-029 — Distinguishable states, not channel capacity

The number of distinguishable output levels is computed from the measured (simulated)
repeatability sigma over the output's range: levels equally spaced, decided by the nearest
level, with the error probability per reading 2 (1 - 1/L) Q(spacing / 2 sigma); the largest L
whose probability stays at or below the target is reported with its spacing, error probability
and bits per reading. The figure states its noise model and decision rule and is never a
Shannon capacity. The output's dynamic range, its range over the repeatability in dB, is reported
with it.
*Verification:* `ComputingBenchmark.DistinguishableLevelsFollowTheirErrorProbability` (the formula against 20 000 seeded decisions).

### RES-PHC-030 — Cost inside a stated system boundary

The latency of an operation is the settling of the network to the operation's tolerance (tau ln(1 /
tolerance)), the propagation, the readout window and the sensors' latency; the throughput its
inverse. The energy per operation counts the physical network's supplied power over the
operation time and every component the boundary includes, each only with a stated figure and its
source (a power over the operation time, or an energy); a boundary whose components lack figures
is incomplete and says which. The physical size, the hardware complexity (nodes, couplings,
channels, sensors, converters), the calibration burden, the readout overhead and the
reconfiguration overhead between the benchmark's configurations are reported. A digital system's
latency and energy enter only when the benchmark states them with their source and the boundary is
complete; otherwise no speed or energy comparison is made. No claim of being faster, cheaper or more
accurate is made from anything else. The comparison needs equivalent boundaries
(REQ-CHAT-20261128-168): the digital figures state the components they cover (excitation,
actuation, sensing, digitization, control, electronics), and the physical boundary covers the same
ones besides the computing element on each side (the network, the processor); otherwise the
benchmark says which differ and compares nothing. A physical boundary that counts the passive network
alone is never compared with a digital system. A comparison gives the latency, throughput and
energy ratios of the stated figures, never a verdict.
*Verification:* `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` (an incomplete boundary makes no comparison), `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` (the settling time against tau ln(1/tol); a complete boundary with stated digital figures), `ComputingBenchmark.ADigitalSystemIsComparedOnlyInsideAnEquivalentBoundary`.

### RES-PHC-031 — Nonlinear networks as processing systems

A device of the backend `mechanical.nonlinear-network` (REQ-CHAT-20261128-148) is the lumped
mechanical network of its nodes, springs and dampers with polynomial springs
(f = k1 x + k2 x^2 + k3 x^3 + k5 x^5; k1 may be negative: a snap-through element) as the
polynomial-stiffness elements of `oscillators::NonlinearNetwork`. Its stable states and the
barriers between them are found with `dynamics::findEquilibrium` and classified by their
eigenvalues; a network with one stable state is refused for an operation that needs two.
*Verification:* `ComputingNonlinear.TheSnapThroughElementHasTwoStatesABarrierAndASwitchingForce` (the wells +-sqrt(|k1|/k3), the saddle at the origin, the wells' eigenvalues -c/2m +- j sqrt(2|k1|/m - (c/2m)^2)).

### RES-PHC-032 — Threshold and hysteretic memory

A threshold operation applies a Hann force pulse of each input amplitude (the channel's unit)
to the network at rest in its first state; the state it settles in is the output, against a
digital threshold at the stated level. A hysteretic memory applies the pulses one after another
from the state the previous one left, against a digital set-reset register with thresholds at
+-level. The run reports the agreement, the threshold the pulse actually realizes (by bisection)
against the stated level, the equilibria and the energy ledger. A linear backend refuses these
operations.
*Verification:* `ComputingNonlinear.ABistableElementComputesAThresholdAndHoldsABit`.

### RES-PHC-033 — Characterization before use

Before a nonlinear response is used for computation it is characterized: the quasi-static loop
(a slow force ramp up, down and back) with its switching forces and hysteresis width, which
approach the static switching force 2|k1|/3 sqrt(|k1|/3k3) of a symmetric double well; the
pulse's realized threshold and its normalized sensitivity to every parameter; the switching
probability against the pulse level under seeded force noise (deterministic away from the
threshold, decided by the noise near it); and the state reached from a grid of initial
displacements and velocities.
*Verification:* `ComputingNonlinear.TheSnapThroughElementHasTwoStatesABarrierAndASwitchingForce` (the loop within 5 % of the static force; the threshold's sensitivities +3/2 to |k1| and -1/2 to k3).

### RES-PHC-034 — Chaos told apart from a deterministic response

Under a periodic drive the largest Lyapunov exponent is estimated from two neighbouring
trajectories renormalized every drive period (velocities scaled by the drive's angular
frequency). A positive exponent (above a hundredth of the drive frequency) is reported as
chaotic with the prediction horizon ln(1e-2 / 1e-8) / lambda beyond which the response is not
reproducible from its initial state; otherwise the response is deterministic.
*Verification:* `ComputingNonlinear.ChaosIsToldApartFromADeterministicResponse` (the Duffing-Holmes oscillator x'' + 0.3 x' - x + x^3 = g cos 1.2 t: chaotic at g = 0.5, periodic at g = 0.2; Guckenheimer and Holmes).

### RES-PHC-035 — No advantage from complexity

A nonlinear result states its polynomial model's limits (a truncated expansion valid over the
displacements it was derived for; no contact, no distributed modes) and claims a threshold or a
memory only where the states, the loop and the noise test show them. No computational advantage
is claimed because a response is nonlinear or complex.
*Verification:* the characterization's statement and the operations' records (reduced-order, with their omitted effects).

### RES-PHC-036 — Requests as one entry for every client

Every computation of physical computing is a request of one kind - operation, benchmark,
compare, topology, transition, characterize, field - with its fields, on an inline design or one
kept in the project (REQ-CHAT-20261128-149). Unknown kinds and fields are refused. A result
(format `resonant.physical-computing-result`) repeats its request and the design's content key.
*Verification:* `ComputingRequests.EveryKindRunsFromItsRequestAndUnknownFieldsAreRefused`.

### RES-PHC-037 — Views from the result's own numbers

The views of a result are plot data built from its numbers only (the application's line-plot
model): the combined output with each input's part, the decoded value against the digital
reference, requested and realized weights, the error; transfer magnitude and phase with the
second-order reference and the peaks; the convolution against its digital counterpart; pulses and
states; a transition's envelope with its markers; a nonlinear loop. A pipeline lists the
operation's stages - input, physical field, network state, measured output, decoded result,
digital reference, error - with the views of each. The wave field of a free-field configuration is
computed on a plane by the acoustic field evaluator for the encoded inputs and handed to the
visualization engine as a dataset; nothing is drawn that a solver did not produce.
*Verification:* `ComputingRequests.ViewsComeFromTheResultAndTheFieldFromTheSolver`.

### RES-PHC-038 — The service, the automation API and MCP

PhysicalComputingService keeps designs in the project extension `physical-computing` (setting
and deleting are single undoable steps; a stored design is valid), runs requests in the calling
thread or as jobs with the existing progress and cancellation, returns a job's result and the
views of a result. The methods are in the protobuf contract (documented), the Python client and
MCP. No method substitutes a digital computation for a physical simulation: a request a backend
does not execute is refused.
*Verification:* `PhysicalComputingService.DesignsAreKeptRequestsRunAndJobsFinish`, `python/tests/test_physical_computing_api.py`.

### RES-PHC-039 — The Physical Computing Studio

The Physical Computing Studio (**Panels > Physical Computing Studio**) is the workspace: a design
started from the catalog's example, validated with each issue's place, kept in the project and
found again; requests of every kind run on it; the views of the result in the operation's order;
the computation records of the physical and the digital parts; the provenance (content keys,
configuration, request). It is one panel of the main window, with the help page
`concepts.physical-computing`. The views are plotted on the Run page, which comes to the front when a
run has views or a view is chosen, from whichever page was in front (REQ-AUTO-20261206-005). A plot
of points widens its range by a twentieth on each side, so that points at its ends are not cut by the
frame. Each curve is drawn as its view describes it: a line, points, or a dashed line (a tolerance, a
bound, a reference, a part alone); dashed curves were drawn as points (REQ-AUTO-20261206-009). The
legend goes to the corner of the plot that covers no value; when every corner holds one, the range
is raised at the top below the legend's band, and the axis states the range drawn. A plot too short
for that band keeps its range.
*Verification:* `PhysicalComputingPanelTest.TheExampleIsValidatedRunAndDrawnFromItsOwnNumbers`, `PhysicalComputingPanelTest.ADesignIsKeptInTheProjectAndARefusedRequestShowsNothing`,
`PhysicalComputingPanelTest.ARunsViewsAreOnScreen`,
`PhysicalComputingPanelTest.AComparisonShowsEachConfigurationsErrorAgainstTheDashedTolerance`,
`PhysicalComputingPanelTest.ThePlotsLegendCoversNoValue`.

### RES-PHC-040 — RAPN-1, the reference application

RAPN-1, the Reconfigurable Acoustic Physical Processing Network (REQ-CHAT-20261128-150), is a
design kept in `examples/computing/rapn-1.resonant`: four Helmholtz resonators (two open mouths
driven by loudspeaker pressures, two closed cavities read by microphones) joined by three necks,
with three configurations - all coupled, the neck to cavity 3 plugged, the neck to cavity 2
lengthened by a sleeve - and three operations: band selection at cavity 2, cancellation of the
second input against the first in cavity 2, and the frequency-response features of three cavities.
Its dimensions are illustrative and labelled so; no RAPN-1 has been built or measured. The study
runs from the file (a clean project state) and repeats exactly.
*Verification:* `ComputingReferenceStudy.RapnRunsItsOperationsOnItsConfigurationsFromACleanProject`.

### RES-PHC-041 — The study's results come from its runs

The study runs every operation on every configuration and reports the headline, the operation's
precision metric against its tolerance and whether the configuration realizes the operation;
what changing the configuration changes (the band's centre moves when the sleeve lengthens the
neck; plugging the neck to cavity 3 silences it and halves the resonances); for each configuration
the operating frequency at which its two paths to cavity 2 come closest to cancelling, found from
its realized transfer, and the cancellation there; and the answers to its questions, built from
these numbers. Nothing is entered by hand.
*Verification:* `ComputingReferenceStudy.RapnRunsItsOperationsOnItsConfigurationsFromACleanProject`.

### RES-PHC-042 — The study's checks and measurement

The study checks each open resonator's lumped resonance against the plane-wave stepped-duct model
(an independent model of the same resonator; within 5 %), the time integration against the phasor
solution of the same model, and the power balance of every harmonic run; and it measures the
cancellation through the cavity microphones (the benchmark: repeatability, SNR, distinguishable
levels, cost inside its stated boundary). It states its limits: a lumped acoustic model, modelled
loudspeakers and microphones, and no full-wave model of the network's geometry.
*Verification:* `ComputingReferenceStudy.RapnRunsItsOperationsOnItsConfigurationsFromACleanProject`.

### RES-PHC-043 — Excitation signals

The design's excitation protocols are signals (REQ-CHAT-20261128-151): a harmonic drive
A_c cos(2 pi f t + phi_c) per channel; a multitone of stated lines with Schroeder phases
(-pi k (k - 1) / K, Schroeder 1970) on every channel; a linear sweep of stated amplitude
(the catalog now requires it) over its duration, then silence; and seeded Gaussian noise,
band-limited by zeroing its spectrum outside the stated band and scaled to the stated rms, an
independent sequence per channel. Pulses and slot sequences carry information and are made by
the encodings; an excitation of those kinds is refused here.
*Verification:* `ComputingExperiment.ExcitationsAreTheirFormulas`.

### RES-PHC-044 — Synthetic acquisition where no hardware is attached

An acquisition can be synthesized from a configuration's model, driven by an excitation and read
through the readout's sensor models, for a "built" device whose parameters may differ from the
design (`truth`): periodically (the steady response to the drive repeated with the record as its
period, from the frequency response, the frequency-dependent losses included; the record is a
power of two samples long and the drive has no static part; the power balance at the drive's
strongest lines is reported) or in time from rest (the lumped integrator, resistances frozen at
the model's reference frequency; its energy ledger is reported). The result is a laboratory
import file - a time column, the drive as applied, each sensor's reading - whose header says
`provenance: synthetic`, "not a physical measurement", and the parameters, seed and method it
was made with; it is imported through the laboratory, which keeps its bytes and checksum, and
every dataset from it is labelled synthetic. Hardware is never a prerequisite.
*Verification:* `ComputingExperiment.ASyntheticAcquisitionSaysWhatMadeIt`,
`ComputingExperiment.ANetworkIsMeasuredCalibratedAndValidatedInTheLaboratory`.

### RES-PHC-045 — The network as a laboratory model

The laboratory model `computing.network-transfer` predicts H(output, input) over frequency of a
design kept in the project, in one configuration, by the design's backend; its parameters are
every numeric parameter of the configuration's nodes and active couplings
(`<element>.<parameter>`, the configuration's effective values, SI units from the catalog), so
the laboratory's comparison, calibration and validation apply to a physical computing network
unchanged. A study links the design (model link kind `physical-computing-design`) at its
revision, and a later change of the design is seen.
*Verification:* `ComputingExperiment.TheLaboratoryModelIsTheBackendsTransfer`.

### RES-PHC-046 — Transfer estimation in the laboratory

The laboratory's processing reads a step's reference dataset (transfer function,
cross-correlation, delay) as the step's second input, and an imported file is one recording
(its columns share a run), so the H1 estimate of a response against its reference is taken from
one file and a reference from another file is refused. A processing step `frequency-range`
keeps the points of a spectrum, power spectrum or transfer function within a band - the band an
excitation covered - with their values unchanged.
*Verification:* `ComputingExperiment.ANetworkIsMeasuredCalibratedAndValidatedInTheLaboratory`.

### RES-PHC-047 — The experimental workflow and its labels

For a study that links a design, the workflow reports each step - network identification (the
resonances of each estimated transfer, within its coherent band, against the model's modes),
excitation, sensors, sensor calibration, acquisition (with each source file and whether it is
kept), transfer estimation, input/output comparison, repeatability (repeated estimates against
each other where both coherences are at least 0.9), uncertainty, model calibration, independent
validation - with its status and records, and labels every dataset and result: synthetic,
simulated, imported experimental, live experimental, calibrated model, independently validated
(only for a validation on data the calibration did not consume that passed). The measured data
are never changed and the design only by an explicit revision. The acquisition and the workflow
are in the automation API and MCP.
*Verification:* `ComputingExperiment.ANetworkIsMeasuredCalibratedAndValidatedInTheLaboratory`,
`PhysicalComputingApiTests` (Python).

### RES-PHC-048 — The full-wave model of a Helmholtz network

A Helmholtz-resonator network whose couplings form a tree is laid out in three dimensions
(REQ-CHAT-20261128-152): the first open resonator at the origin, each neighbour along the first
free direction at the distance radius + neck length + radius, so that a coupling neck is the gap
between two cavity walls, at one depth inside every cavity it joins; the mouths of the open
resonators in a rigid baffle at z = 0. The layout is written into the acoustic FDTD grid: air
inside cavities, mouth necks and open coupling necks and above the baffle, rigid walls
elsewhere; a disabled coupling is plugged, a longer coupling a sleeve into the cavity it leads
to (inside a rigid wall of at least one and a half cells); a configuration that changes a cavity
is refused. The grid reports each neck's cross-section and each cavity's volume against the design.
A loop, a cavity without a radius or a mouth without a baffle is refused with the reason.
A piston coupling is a bore of its radius between the two cavities' side walls (its length, or 6 mm
without one), the piston a disk of rigid cells at the bore's middle on its suspension
(RES-FULLWAVE-020, ADR-000332); a programmed piston takes the stiffness of its material state,
resolved before the run. An acoustic cavity given only by its volume is a closed cylinder as deep as
the open cavities, of the radius that holds the volume. The grid reports each disk's area and counts a
bore's air with the cavity it opens into; cells too coarse for air on both sides of a disk are refused
(REQ-CHAT-20261130-008). The examples draw their networks where the layout puts them: RAPN-1's
cavities and necks, and PAPN-1's cavities, necks, piston bores, disks and strips.
*Verification:* `ComputingFullWave.TheNetworkIsLaidOutWithItsNecksAsTheGapsBetweenCavities`,
`ComputingFullWave.ConfigurationsArePlugsAndSleevesInTheGrid`,
`ComputingFullWave.TheExampleDrawsTheNetworkWhereTheFullWaveModelLaysItOut`,
`ComputingFullWave.ACavityGivenByItsVolumeAndAPistonAreLaidOut`,
`ComputingFullWave.PapnOneIsDrawnWhereTheFullWaveModelLaysItOut`.

### RES-PHC-049 — The full-wave run against the lumped network

A full-wave run drives the network with a point source above a mouth (a Ricker pulse or a tone
burst) on the CPU or a CUDA device (an explicit choice, recorded), probes the cavities, and
compares their pressures with the lumped network driven by the blocked pressure the same source
makes on every mouth (the source and its image in the baffle, averaged over the mouth): the
relative RMS difference, the correlation and the peak ratio over the run and over its first 10 ms,
against the lumped network of the design and of the grid's own neck sections and cavity volumes;
inviscid by default, as the solver is. A run of at least 0.2 s matches the cavities' spectral
peaks to the lumped network's undamped modes. Two runs of different cell sizes give the grid
uncertainty. Frames of the pressure on the plane through the mouths and the plane through the
coupling necks are kept for display, each plane drawn on one colour scale for the run whose top is
the 99.9th percentile of |p| over its frames: the source's own cells, several times the pressure
anywhere else, saturate instead of setting the scale (REQ-AUTO-20261206-005). Played, the field
advances 15 frames a second; in a recording on the frame clock it advances with the recorded frames,
by exactly one frame's playback time each, not with the wall clock (RES-DEMO-019,
REQ-AUTO-20261206-007). The result is labelled simulated and states what the solver
omits. It is a request kind (`full-wave`) of the service, the API and MCP. A network with pistons
reports each piston's displacement, velocity and force over the run and its ledger (the pressure's
work on it, its kinetic and spring energy, what its damper took), and the Studio shows each piston's
displacement (the view `piston-<id>`) with the frame in the viewport marked, as on a cavity's view. A
tone-burst run says that its spectrum is the driven response and matches no modes
(REQ-CHAT-20261130-008).
*Verification:* `ComputingFullWave.AShortRunAgreesWithTheLumpedNetworkAndHoldsItsFrames`,
`ComputingFullWave.TheGridStudyAndTheFramesEncoding`,
`ComputingFullWave.AProgrammedPistonPathRunsFullWaveInBothMaterialStates`,
`PhysicalComputingPanelTest.PapnOnesRecordedFullWaveShowsItsPistonsInStepWithTheField`,
`PhysicalComputingPanelTest.TheFieldsColourScaleIsNotSetByTheSourcesCells`,
`PhysicalComputingPanelTest.InARecordingTheFieldPlaysWithTheFrames`; the recorded
1 mm and 1.5 mm reference runs (`docs/computing/RAPN_1_FULL_WAVE.md`) and PAPN-1's recorded runs
(`docs/computing/PAPN_1_FULL_WAVE.md`).

### RES-PHC-050 — Recorded full-wave runs

A full-wave request may name a recorded run of the same design revision and configuration; it is
used when the machine has no usable CUDA device or the request asks for it, and the result says it
is a recorded run, when and on what it was computed and where it came from. A recorded run of
another revision of the design or of another configuration is refused. Recorded runs are the
service's own results, written by `tools/computing/record_full_wave.py` from the full-wave request of a
demonstration's sequence (Demo R's by default, Demo T's for PAPN-1's open and short runs).
*Verification:* `ComputingFullWave.ARecordedRunIsUsedOnlyWhenAskedOrWithoutCuda`,
`PhysicalComputingPanelTest.PapnOnesRecordedFullWaveShowsItsPistonsInStepWithTheField`,
`PhysicalComputingPanelTest.EveryShippedRecordedRunBelongsToItsExampleAsItIsNow` (every recorded run a
demonstration falls back on is accepted for its example as it is now).

### RES-PHC-051 — Demo R: Computing With Waves

Demo R follows RAPN-1 through the twelve stages of a physical computation in the Physical
Computing Studio and the 3D view - the problem, the network (camera moves over the network and
its face), the input information, wave excitation, propagation and interference, resonant
interaction (the full-wave field of the network's own geometry played in the viewport on two
planes, with cavity 2's pressure from the full wave and the lumped network and a marker at the
frame shown), physical transformation with a configuration change that moves the band,
output measurement through modelled microphones, decoding, the digital reference, accuracy and
uncertainty, and the interpretation - runs unattended and writes the RAPN-1 study and a
full-wave run beside its artifact manifest. Its captions say what is computed and that nothing is
measured; it does not present RAPN-1 as a built computer. The action
`computing.network-visibility` shows or hides the network's scene objects; the two mouths, which
stand in front of the plane through them, are hidden with it, and the plane is seen side-on
without the grid. Every view a step names is on screen, and the narration says what the views
show: at the design's 200 Hz configuration A's two paths add (the decoded 0.73 against the digital
0), and the study's answer - no configuration realizes the operations within their precision; the
cancellation is deepest at 379.5 Hz in configuration A - is said in the interpretation and the
conclusion (REQ-AUTO-20261206-005). The interpretation is said over a comparison, not an empty plot
(a study run has no view): after the study, the cancellation runs on the three configurations and
the precision view shows each one's error against the tolerance, every one far above it
(REQ-AUTO-20261206-009).
*Verification:* `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`,
`PhysicalComputingPanelTest.AFullWaveFieldIsShownInTheViewportInStepWithThePlot`,
`PhysicalComputingPanelTest.ARunsViewsAreOnScreen`,
`PhysicalComputingPanelTest.AComparisonShowsEachConfigurationsErrorAgainstTheDashedTolerance`; the
demonstration's views checked on 1920 x 1080 frames of its own steps.

### RES-PHC-052 — Documentation and governance of physical computing

The architecture, encoding, network modelling, operations and references, measurement and
decoding, benchmark methodology, the RAPN-1 study and its full-wave check, Demo R, the API and
MCP, fidelity and limitations, and the validation procedures are documented in `docs/computing/`
and `docs/architecture/PHYSICAL_COMPUTING_ARCHITECTURE.md`; the catalog marks only the kinds an
implementation executes as implemented, and every implemented kind has a registry row with its
reference.
*Verification:* `ReferenceResults.*`, the documentation audits.

## Prompt 37: programmable wave-field computing

Prompt 37 (REQ-CHAT-20261128-163, its stages REQ-CHAT-20261128-164..172) extends this
architecture with the field-programmable constitutive materials (`fpcm.md`, RES-FPCM): a network
whose transfer behaviour changes through controlled local material states. It adds to this
document; it builds no second computing, material-state, solver, optimization or visualization
system.

### RES-PHC-053 — The audit of programmable physical computing

Programmable physical computing starts from an audit of the field-programmable materials (their
data model, mechanisms catalogue, electrostatics, switching and envelope), the programmable
structures, metamaterial cells, the coupled-resonator, acoustic, elastic and FDTD solvers,
transfer-function analysis, nonlinear dynamics, adaptive control, the laboratory, the
visualization engine, optimization, automation and Demo Studio, read from the sources. It is kept
in `docs/architecture/PROGRAMMABLE_PHYSICAL_COMPUTING_ARCHITECTURE.md`: what is reused without
modification, what is extended, what is missing, the dependency map, and which computational
operations the existing models represent physically and which need a new physical model. Only the
mechanisms the catalogue marks implemented program a network; an interface mechanism is never
approximated.
*Verification:* `tools/check_layering.py` (the computing and fpcm modules hold no physics),
`ProgrammableComputingModel.ADesignIsRefusedWhatItsMaterialsCannotDo` (an interface mechanism is
refused).

### RES-PHC-054 — The material configuration

A device may name programmable elements: each binds one parameter of a node or coupling of its
network (a spring's or a resonator's stiffness) to addressable cells of a programmable region of
the project's field-programmable materials, through a programmable-geometry kind of the catalog
that states the constitutive property it needs (axial strips: the effective in-plane modulus) and
the parameters it can determine. A configuration states the material state of every cell of
every element of its device - control-channel values in their inputs' units, a shunt across the
cells' electrodes for a mechanism that takes one, or a commanded state snapshot - and nothing
else determines those parameters: neither the device nor a configuration states a programmed
parameter. The material state is part of the configuration's content key, so two material states
are two reproducible configurations; the binding is part of the device's key. The material layer
is a layer of the architecture (`layerMap`), between the network and the model. The backends do
not compute a programmed device until the field-programmable network stage executes its geometry
(the catalog names the stage).
*Verification:* `ProgrammableComputingModel.TheMaterialConfigurationIsAVersionedReferenceToTheProjectsMaterials`,
`ProgrammableComputingModel.ADesignIsRefusedWhatItsMaterialsCannotDo`,
`ProgrammableComputingModel.NoBackendComputesAProgrammedDeviceBeforeItsStageExecutesIt`,
`PhysicalComputingModel.TheExampleFillsEveryLayer`.

### RES-PHC-055 — References to the materials, never copies

A design's material configuration refers to the project's field-programmable materials by id and
records the revision of each material it was made for; it copies none of their properties. It is
checked against them (`checkMaterialReferences`, and by the service's validate and set-design):
regions, cells, channels and snapshots exist; the region's material's mechanism is implemented
and changes the property the element's geometry needs; a channel drives a control input of that
material and an electrode of the region, within the channel's range and below the material's hard
limit; a shunt is set only on a material that takes one; every cell of every element has a
setting. A value outside the validated range is reported with its envelope class. A recorded
revision that is not the material's current one is reported stale - the configuration is
recomputed, never silently reinterpreted.
*Verification:* `ProgrammableComputingModel.ADesignIsRefusedWhatItsMaterialsCannotDo`,
`ProgrammableComputingModel.AChangedMaterialMakesTheMaterialConfigurationStale`,
`ProgrammableComputingModel.TheServiceChecksADesignAgainstTheProjectsMaterials`.

### RES-PHC-056 — The physical transfer relationship

A transfer relationship H(omega; q, c) - the response at an output channel per unit excitation at
an input channel of a device in one configuration, at a list of frequencies - names its
configuration's content key (which covers the material state) and carries a computation record.
It is computed by a model of the device or obtained from measurements, never written: a
digital-reference record is refused, a computed one is never labelled measured, and a measured
one names its datasets. Its JSON form (`resonant.transfer-relationship`) round-trips.
*Verification:* `ProgrammableComputingModel.ATransferRelationshipIsComputedOrMeasuredNeverWritten`.

### RES-PHC-057 — The material stage of a cell

The state of one addressable cell of a programmable region in a configuration is computed from the
configuration's material-state setting that covers it - a channel's value reaches the material's
control input the channel drives, a shunt is taken as set, a commanded snapshot gives its channels'
values - with the cell's geometry (its length and width in the region's frame, the region's
thickness), the material's revision and where the state came from. Its constitutive response is
the mechanism's (`coupling/FpcmMechanisms`) at a stated frequency; a property the mechanism does
not give is refused with the properties it gives.
*Verification:* `ComputingMaterialState.ACellsStateAndResponseComeFromItsConfigurationStageByStage`.

### RES-PHC-058 — Material-state encoding

A value of a real scalar, or a symbol, may be carried by a commanded material state of a
programmable element's cells: the shunt capacitance of a material that takes a shunt, or a
channel's voltage. The device declares the support on the element - the control, its range and its
step (a capacitor bank's, a DAC's), and the levels of a symbol alphabet - and nothing outside it is
encoded: a voltage range must lie in the material's validated range, a negative capacitance (an
active circuit) is refused, a threshold or hysteretic transition (no switching model) is refused,
a symbol is a declared level. The value maps linearly onto the control or onto the constitutive
property the network sees (found by bisection, the property checked monotonic over the range), and
the control is rounded to the step. The actual state follows the command through the material's
transition law (a first-order drive through the cell's free capacitance; a shunt switches at once,
labelled quasi-static); the state is read after the stated settling time.
*Verification:* `ComputingMaterialState.AShuntCapacitanceCarriesAValueWithinItsStepAndItsUncertainty`,
`ComputingMaterialState.SymbolsAreDeclaredLevelsAndDecodeToThemselves`,
`ComputingMaterialState.AVoltageStateIsReadAfterItsDriveHasSettledOrDecodesWrong`,
`ComputingMaterialState.AnEncodingIsDeclaredByTheDeviceAndRefusedWhatTheMaterialCannotCarry`.

### RES-PHC-059 — The round trip, its accuracy, uncertainty and resolution

The decoder (`material-state`, versioned) reads the constitutive property of the actual state, as
measured with a stated relative standard uncertainty, or the actual control, and inverts the
mapping. The round trip reports for every value the mapped, quantized and actual control, the
property, the decoded value and its error (the step's and the settling residual's), and the
standard uncertainty of the decoded value from the material's parameter uncertainties (Monte Carlo
through the mechanism, a fixed seed) and the readout's; the encoding's resolution is the number of
levels the readout separates at a coverage factor, never more than the control's steps. The result
is a reduced-order computation that states what it omits.
*Verification:* `ComputingMaterialState.AShuntCapacitanceCarriesAValueWithinItsStepAndItsUncertainty`.

### RES-PHC-060 — Programmed element parameters

The parameter a programmable element determines is computed from its configuration's material
state, stage by stage: each cell's state and constitutive response (RES-PHC-057), then the
element's geometry. Axial strips: each cell is a strip of the layer in uniaxial stress along its
length (the 31 mode), k_i = Y_eff,i w t / L, summed over the cells with the stated passive
stiffness; complex with a resistive shunt. The strips' first longitudinal resonance and their mass
are reported, and a transfer above half of that resonance is refused (the quasi-static strip does
not hold there). Every stage is in the programmed configuration's chain.
*Verification:* `ComputingProgrammable.TheStripsStiffnessComesFromTheMaterialStateStageByStage`.

### RES-PHC-061 — The programmed network and H(omega; q, c)

A programmed design is resolved into the network every backend of Prompt 36 computes: each
configuration's computed parameters in place, the elements resolved. A frequency-independent state
(open, short or capacitive shunts, voltages) gives one network for every analysis; a resistive
shunt's stiffness depends on the frequency, so its configuration is resolved at each frequency (the
loss as a damper k''/omega in parallel) and has no network without one - it is left out of a
frequency-independent resolution and said so, never computed with a substitute value. The transfer
relationship of a programmed configuration carries the configuration's own key (its material
state) and states the resolved network it was computed on.
*Verification:* `ComputingProgrammable.TheProgrammedNetworkResonatesAndRespondsAsItsStiffnessSays`,
`ComputingProgrammable.AResistiveShuntIsResolvedAtEachFrequencyAndNeverInTime`,
`ProgrammableComputingModel.NoBackendComputesAProgrammedDeviceExceptThroughItsMaterialState`.

### RES-PHC-062 — Resonator networks: the resonant piston path and arrays

The Helmholtz network gains a resonant piston path (`acoustic-piston`): a rigid piston on a
suspension in the wall between two cavities, or to the outside, moving volume like a neck with its
mass and the fluid's on its faces, its own suspension stiffness and loss - a coupling path whose
band moves with the suspension, which axial strips can program. Mechanical resonator networks of
any graph - chains and two-dimensional arrays among them - are computed by the lumped network; a
graph edge is a physical coupling only when it is one (RES-PHC-003).
*Verification:* `ComputingProgrammable.APistonPathCouplesTwoCavitiesAsItsThreeCoordinateNetworkSays`,
`ComputingProgrammable.ATwoDimensionalArrayHasTheModesOfItsChainsKroneckerSum`.

### RES-PHC-063 — Operations on programmed devices

An operation of the library runs on a programmed device through its resolved network; its result
reports, besides the operation's own figures (the operation library of Prompt 36), the material state of the
configuration it used - its key, the control conditions (channels, shunts, snapshots) and the
programmed chain. An operation on a frequency-dependent state is refused with the reason: its
transfer relationship is computed instead.
*Verification:* `ComputingProgrammable.AnOperationOnAProgrammedDeviceReportsItsMaterialStateAndControls`,
`ComputingProgrammable.AResistiveShuntIsResolvedAtEachFrequencyAndNeverInTime`.

### RES-PHC-064 — Inverse design: a computational objective searched over physical variables

The engineer states a computational objective - an operation of the design's task with its
digital or analytical reference, a device and a base configuration - and the optimization
framework (`optimization.md`, RES-OPT-001..026) searches for a configuration of that device that
performs it, through the adapter `computing.inverse-design` (`coupling/ComputingInverseDesign`),
registered with the other domain adapters and offered in the Optimization Studio by a template.
Before any search the operation's feasibility on the device is assessed (RES-PHC-002: the backend
executes the kind, the device encodes the operation's inputs and has its outputs): an operation the
device cannot realize, a kind without an accuracy against a reference, or a backend other than the
lumped networks is refused at binding, with the reason. The variables are physical only, each with
its group and bounds: the shunt across each programmable cell's electrodes (open, short or a
capacitance: electrode activation and the material-state distribution, which gives each cell its
local constitutive response), each cell's shunt capacitance on the capacitor bank the device
declares (its range and step), the strips' orientation (x or y), the resonators' geometry, masses,
stiffnesses and damping, the couplings' strengths and dimensions, each physical coupling built or
left out (topology; to the ground, a boundary condition), a Helmholtz mouth flanged or not (a
boundary condition), and the input and output channels used. No binding names an output, a
weight, a transfer function or a programmed parameter, and the adapter's configuration takes no
output to assign: a problem that binds one is refused, and an evaluation given one is an invalid
design.
*Verification:* `ComputingInverseDesign.OnlyPhysicalVariablesAreOfferedAndTheOperationMustBeRealizableFirst`.

### RES-PHC-065 — Every candidate is a physically realizable configuration

A candidate is the base configuration with the point applied (one material-state setting per
cell), in a design of the device alone, computed through the whole chain: validated against the
catalog (kinds and ranges), checked against the project's field-programmable materials
(RES-PHC-055: channel ranges and hard limits, the shunts the mechanism takes, revisions), resolved
stage by stage into its network (RES-PHC-060, RES-PHC-061) and run by the operation library against
the operation's reference (RES-PHC-017..020). A candidate whose input does not reach its output
through built couplings, whose strips would work above half their first longitudinal resonance,
whose shunt capacitance is negative (an active circuit) or which the material cannot take is an
invalid design and is never scored. A control outside the material's validated range is counted
(`material.outsideValidated`), and the constraint that the count be zero is required of every
problem (RES-OPT-026). A resistive shunt is not offered: its frequency-dependent stiffness has no
network for an operation (RES-PHC-063). A design is promoted as a configuration of the device (a
new revision when one of that id exists), derived from the base configuration's key, with its
material states and no programmed parameter; a changed orientation is a new revision of the
device.
*Verification:* `ComputingInverseDesign.TheTopologyBoundaryAndChannelsChosenAreTheOnlyOnesWhosePeakIsTheCentre`,
`ComputingInverseDesign.APromotedDesignIsAConfigurationOfTheDeviceWhoseStiffnessComesFromItsMaterialState`,
`ComputingInverseDesign.TheFiguresOfACandidateFollowTheirDefinitions` (a negative capacitance).

### RES-PHC-066 — The objectives, each with its definition

Every candidate reports, each with a definition stated in the adapter's capabilities:
`accuracy.error` (output accuracy: the operation library's comparison with the operation's
reference - for a filter the relative RMS difference of the normalized magnitude from the
second-order band-pass, for a combination or a cancellation max |y - r| / max |r|, for a phase
shift |arg H - phase| / pi), `filter.centerErrorHz` and `filter.bandwidthErrorHz` (filters),
`response.gain` (|H| at the operating frequency), `bandwidth.hz` (frequency bandwidth: the width of
the half-power band around the largest response in f/4 to 4f), `snr.db` (20 log10 of the output's
RMS for a stated input amplitude over the sensor's noise, white noise and quantization in
quadrature), `size.mass` or `size.volume` (physical size: a mechanical network's moving mass with
the strips', or the cavities' volume, as the benchmark's size, RES-PHC-030), `control.energy` and
`control.switchedCells` (electrical control energy: the stated switch energy per cell switched from
the base state), `switching.time` (the shunts switch at once, then the network settles,
ln(1 / tol) / sigma_min), `robustness.sensitivity` (the largest normalized sensitivity of the
operation's headline to a +1 % change of a network parameter), `repeatability.spread` (the
headline's relative deviation from the controls' stated setting repeatability, to first order),
`manufacturing.components`, `.connectedCells`, `.distinctParts` and `.complexity` (manufacturing
complexity, counts), `readout.channels` (readout complexity: the output channels read) and
`material.outsideValidated`. Any of them is an objective or a constraint; several objectives are
compared by the framework's Pareto methods (RES-OPT-005).
*Verification:* `ComputingInverseDesign.TheFiguresOfACandidateFollowTheirDefinitions` (each against its
closed form for one tuned resonator), `ComputingInverseDesign.TheShuntCapacitanceFoundCentresTheFilterAsTheStripsClosedFormSays`,
`ComputingInverseDesign.TheNeckLengthFoundTunesTheHelmholtzResonatorAsItsClosedFormSays`,
`ComputingInverseDesign.AccuracyAgainstControlEnergyIsAParetoFrontOfTheStatesTheCellsCanTake`.

### RES-PHC-067 — Uncertainty-aware optimization and robustness testing

Robust optimization (RES-OPT-016) applies to inverse design: an uncertain parameter is any binding
the adapter offers (a mass, a spring, a neck or a capacitor with its tolerance), with its stated
distribution and source; designs are compared on common samples by the mean, the mean plus k
standard deviations or the worst case. A single design is tested for robustness by
`assessRobustness`: the nominal optimum and the robust optimum each scored both ways.
*Verification:* `ComputingInverseDesign.TheWorstCaseDesignUnderAMassToleranceIsTheClosedFormsAndNotTheNominalOne`
(the worst case of |f(k, m_s) - f_t| over the engine's own mass samples is least where the lightest
and the heaviest sample miss the centre equally: solved independently by bisection).

### RES-PHC-068 — What inverse design does not do

Stated in the adapter's limitations and in `docs/computing/INVERSE_DESIGN.md`:
- electrode voltage is not a variable: no implemented mechanism gives a stiffness from a voltage
  (induced strain changes strain and prestress), so no programmable element is made of a
  voltage-driven region and a configuration of a computing device commands none; electrode
  activation is a cell's shunt connected or open;
- orientation is the strips' axis (x or y); the implemented mechanisms are transversely isotropic
  in plane (d31 = d32), so it changes the strips' length and width only; no continuous orientation
  field of an anisotropic material is modelled;
- local constitutive properties change only through the cells' material states (computed through
  the mechanism, never assigned); choosing a region's material is not a variable;
- a resistive shunt (material damping) is not offered (RES-PHC-063); damping is varied through the
  network's dampers;
- the lumped mechanical network has no geometry: its size is its moving mass;
- the electrical control energy of a passive shunt is the stated switch energy (the switch is not
  modelled); repeatability propagates a stated setting repeatability to first order;
- manufacturing and readout complexity are counts with no cost model;
- only the lumped backends (mechanical and Helmholtz networks) are offered, and only operation kinds
  with an accuracy against a reference (filters, combinations, cancellation, linear transforms,
  phase shifts, convolution);
- an inverse-designed configuration is a prediction of the model, not a validated device.
*Verification:* `ComputingInverseDesign.OnlyPhysicalVariablesAreOfferedAndTheOperationMustBeRealizableFirst`
(no voltage, no resistive shunt, no programmed parameter).

## Digital reference, benchmarking, reliability and numerical integrity of programmable computing (REQ-CHAT-20261128-168, ADR-000302)

Prompt 37 sections 13, 14 and 21. The references, metrics, noise, tolerances, distinguishable states
and costs of Prompt 36 (RES-PHC-025..030) are extended, not duplicated (`docs/computing/BENCHMARK_METHODOLOGY.md`
maps each item of sections 13 and 14 to where it is computed).

### RES-PHC-069 — The numerical integrity of a model's results

Every configuration's model can be checked, and a benchmark adds the checks of each of its
configurations on request: solver convergence (a tone integrated at a step and at half of it),
time-step stability (omega_max dt against the method's limit), frequency resolution (an analysis
grid's spacing against the narrowest half-power bandwidth), boundary-condition validity (the lumped
acoustic network's k D, the free field and the FDTD's absorbing boundaries stated as assumed), mesh
discretization and numerical dispersion (the FDTD's cells per wavelength and the Yee scheme's
phase-velocity error), energy conservation (the harmonic power balance and the integrated ledger),
phase accuracy (the steady tone in time against the phasor solution of the same network), coupling
stability (no growing mode, no negative stiffness), transient settling, sampling and aliasing
(against half the sample rate), and material-state validity (a programmed configuration resolved
stage by stage, its quasi-static strips below their first longitudinal resonance). Each check states
what it computed, its value, its limit and its status - verified, failed, assumed, not applicable or
not evaluated, the last three with the reason; nothing is reported verified that was not computed.
The check is the request kind `integrity` of the service, the automation API, MCP and the Studio.
*Verification:* `ComputingIntegrity.ALumpedNetworkConvergesConservesItsEnergyAndAgreesWithItsPhasor`, `ComputingIntegrity.WhatTheModelCannotResolveIsReportedAsFailed`, `ComputingIntegrity.TheLumpedAcousticNetworkIsCheckedAgainstItsSize`, `ComputingIntegrity.TheFreeFieldStatesItsAssumptionAndTheFdtdGridIsCheckedForResolutionAndDispersion`, `ComputingBenchmark.TheNumericalIntegrityOfEachConfigurationIsReportedOnRequest`, `ComputingRequests.EveryKindRunsFromItsRequestAndUnknownFieldsAreRefused`.

### RES-PHC-070 — Benchmarks of programmed devices

A benchmark of a design with programmed devices resolves its material configuration through the
materials' workspace first - a frequency-dependent state at the benchmark's stated frequency only -
and then runs as RES-PHC-025..030 on the resolved networks. Each row carries its configuration's
material state (the key, the control conditions and the programmed chain); a configuration whose
state has no network there is reported as not run, with the reason; the integrity of each
configuration includes its material-state validity. Without the materials a programmed configuration
does not run. Material-state reproducibility and the resolution of a material-state encoding are the
round trip of RES-PHC-059; component, material and coupling tolerances enter through the uncertainty
model on the resolved parameters.
*Verification:* `ComputingBenchmark.AProgrammedDeviceIsBenchmarkedThroughItsMaterialState`, `ComputingIntegrity.AProgrammedConfigurationIsResolvedThroughItsMaterials`.

### RES-PHC-071 — One fidelity label and the claims a record permits

A computation record has one label wherever it is shown - in reports, requests, views and the
Studio: its computation class, its data label and, where a model computed it, the model's fidelity.
The integrity of a configuration states the claims its record permits: a computed transfer function
or output is labelled computed and never presented as measured; a linear model represents linear
operation only and is never the validation of a nonlinear operation (nonlinear operations are
refused by the linear backends, RES-PHC-031); a reduced-order model lists the effects it omits; a
material configuration that its materials cannot produce is refused before any result exists, so
none is shown as realizable. A record that claims more than its class allows is refused (RES-PHC-004).
*Verification:* `ComputingIntegrity.ALumpedNetworkConvergesConservesItsEnergyAndAgreesWithItsPhasor` (the label and the claims), `PhysicalComputingModel.AComputationRecordClaimsOnlyWhatItsClassAllows`.


## The Physical Computing Studio, its visualization and its automation (REQ-CHAT-20261128-170, ADR-000304)

Prompt 37 sections 15, 16 and 20. The Studio of Prompt 36 (RES-PHC-036..039) is extended into the
workspace of programmable physical computing, not duplicated: the same panel, the same design document,
the same request entry, the same service.

### RES-PHC-072 — The Studio's modules over one design

The Physical Computing Studio (**Panels > Physical Computing Studio**) is organized in eleven modules,
each a view of the one design and of the requests that act on it (`coupling::computingStudioModules`):
A Computational Task Designer (the task: representations with their ranges, operations with their
parameters, precision metric and tolerance, the references asked for), B Physical Architecture Designer
(the devices: backend, nodes, couplings, channels, encodings), C Material Programming (the programmable
elements and every configuration's material states), D Input Encoding (encodings and excitations),
E Physical Simulation, F Readout and Decoding (readouts, calibration profiles, noise models), G Digital
Reference, H Benchmarking (benchmarks, uncertainty models), I Configuration Comparison, J Experimental
Validation (validation records and the laboratory) and K Provenance. A module shows the objects of its
sections as a table read from the design, edits its sections as JSON - applied into the design, which is
then validated whole - prepares the request kinds it runs with a template that fits the design, and opens
the application's existing editors it works with (the scene and properties for geometry, the material
library, the Material State panel, the Acoustics panel's resonators, the Mechanics panel's unit cells, the
Programmable Structures panel, the Laboratory) - none is reimplemented. A physical network is imported
from a design file or a project's stored designs (its devices with the configurations, encodings,
excitations, readouts and calibrations that belong to them; a clashing id is refused, the task kept);
a configuration is made from a saved configuration of a programmable structure
(`configurationFromProgrammable`). Every section of a design is edited by a module and every request
kind is offered by one.
*Verification:* `ComputingStudio.TheModulesAreViewsOfOneDesignAndCoverItsSectionsAndKinds`,
`ComputingStudio.ANetworkAndAConfigurationAreImportedWithWhatBelongsToThem`,
`PhysicalComputingPanelTest.TheModulesShowTheDesignsPartsPrepareTheirRequestsAndOpenTheEditors`.

### RES-PHC-073 — Programmed designs through the project's materials

A request on a design with a material configuration runs with the project's field-programmable
materials (the project extension `fpcm`), which the service passes to it (a job keeps the copy it
started with): an operation through `runProgrammedOperation`, a benchmark and an integrity check with
the materials, and every kind that runs on a network (compare, topology, transition, field,
characterize, full-wave) on the network the materials resolve, its result carrying the material state of
every configuration it rests on. A configuration whose state has no frequency-independent network is
refused for those kinds with the reason. Without the materials nothing programmed is computed and
nothing is substituted. (This lifts the limitation stated by REQ-CHAT-20261128-168: programmed
configurations are no longer refused by the service.)
*Verification:* `ComputingStudio.AProgrammedDesignRunsThroughItsMaterialsAndIsRefusedWithoutThem`,
`PhysicalComputingService.TheStudiosEditsExperimentsAndProgrammedRequestsGoThroughTheService`.

### RES-PHC-074 — The Studio's request kinds

Six kinds join the request entry (RES-PHC-036), each computed by an existing function and labelled:
**program** - a configuration's material programming stage by stage (`programConfiguration`: each
cell's setting, state and constitutive response, each element's parameter, a reduced-order record), the
operating limits (stale references, values outside the validated range) and the electrical control of
each setting: a passive shunt across the cells' electrodes, which applies no field and says so (no
implemented mechanism programs an element's parameter by a voltage, RES-PHC-068, so a valid design
commands no channel voltage on an element; the field of driven electrodes is the field-programmable
materials' own, RES-FPCM-010); **transfer** - H(omega; q, c) from one input to one output over stated frequencies
(`programmedTransfer` for a programmed configuration, the backend's transfer otherwise), a transfer
relationship with its computation record; **encode** - the waveforms an encoding makes of values, or an
excitation's signals (labelled synthetic: a drive, not a measurement); a material-state encoding makes no
waveform and is refused here; **material-encoding** - a material-state encoding's round trip
(`materialStateRoundTrip`); **reference** - the conventional digital reference of an operation from its
own parameters (the second-order band-pass of a filter, sum w_i v_i of a combination, the stated phase or
delay), class digital, label reference; an operation whose reference is the network's own response
(linear transform, convolution, features, correlation) is refused with that reason; **decode** - recorded
samples decoded by an encoding's decoder with their uncertainty; the caller states the samples' label,
which the result carries, and a request without one is refused.
*Verification:* `ComputingStudio.AProgrammedDesignRunsThroughItsMaterialsAndIsRefusedWithoutThem`,
`ComputingStudio.EncodingsReferencesAndDecodingAreLabelledForWhatTheyAre`,
`ComputingStudio.AMaterialStateEncodingRoundTripRunsAsARequest`,
`ComputingRequests.EveryKindRunsFromItsRequestAndUnknownFieldsAreRefused`.

### RES-PHC-075 — Synchronized views from input to output

The views of a result are built from its own numbers (RES-PHC-037) and grouped by the stage of the
computation they show; the Studio selects a stage and shows its views, the 3D view's full-wave field in
step with the plot. Of section 16's twelve views: the input information and its encoding (the encoded
waveforms and each channel's amplitude and phase), the electrical control (each cell's shunt; a passive
shunt applies no field and it is said), the material-state distribution (each cell's state), the
constitutive-property distribution (each cell's effective modulus and loss factor)
and the programmed element parameters, the physical network (topology, transfer magnitude and phase with
its peaks), wave propagation (the free-field plane and the full-wave frames of a Helmholtz network),
interference and resonance (the combined field and its parts, the resonant transfer), the output
measurements, the decoded output, the digital reference and the error and uncertainty (errors, requested
against realized weights, decoded values with their uncertainty, the benchmark's repeats). A programmed
result adds the stages control, material and constitutive before the network, so that an operation is
followed from its input through the material state to its output. Not available, and stated: wave
propagation through a programmed material inside a computing backend (the programmed elements are lumped
strips; the field-programmable plate wave model, RES-FPCM-020, is not a computing backend), a solved
electrical control field (no computing element is voltage-programmed), a spatial map of a region's cells
in the 3D view (cells are plotted by index), and an animation of a material-state transition (a
transition is the response envelope through a stiffness change).
*Verification:* `ComputingStudio.AProgrammedDesignRunsThroughItsMaterialsAndIsRefusedWithoutThem`,
`PhysicalComputingPanelTest.AProgrammedDesignIsFollowedFromItsControlToItsOutputAndSentToTheLaboratory`.

### RES-PHC-076 — The automation operations

Every operation of section 20 is an operation of PhysicalComputingService, the automation API and the
Python client: a physical computing system is created (SetPhysicalComputingDesign); tasks,
encodings, networks, material states and electrical control are defined by EditPhysicalComputingDesign
(an object of a section set or removed, the task replaced, or a configuration's material-state setting -
shunts, channel controls, a snapshot - set at the material's current revision), one undoable step whose
edited design is validated and checked against the materials before it is kept, a changed device or
configuration becoming a new revision chained to the previous one's key (RES-PHC-005), and the design
too; simulations, transfer functions, decoding, digital references, benchmarks, comparisons and
robustness analysis (the benchmark's Monte Carlo over the uncertainty model and an operation's parameter
sensitivities) are request kinds of RunPhysicalComputing and StartPhysicalComputingJob (jobs with the
existing progress and cancellation); a result is exported (ExportPhysicalComputingResult: JSON with its
provenance, or its views as CSV); a laboratory experiment is created (CreatePhysicalComputingExperiment:
a study linking the stored design at its revision, the configuration and its key, the excitation, the
readout and its sensor, and the measurement plan; nothing is measured by planning it). The schemas are
documented in the protobuf contract. Every request kind is reached through MCP by the existing
`run_physical_computing` and `start_physical_computing_job` tools; the three new methods are not yet MCP
tools (RES-PHC-081). No method substitutes a digital computation for a physical one.
*Verification:* `ComputingStudio.EditsChainRevisionsAndAreValidatedBeforeTheyAreKept`,
`ComputingStudio.AnExperimentIsPlannedForAConfigurationAndAResultIsExportedWithItsProvenance`,
`PhysicalComputingService.TheStudiosEditsExperimentsAndProgrammedRequestsGoThroughTheService`,
`python/tests/test_physical_computing_api.py`.

### RES-PHC-077 — Provenance of every run

Every run of the Studio is kept in the session's history with what it rests on
(`coupling::computingProvenance`): the request (the inputs and the solver settings it states), the design
key, revision and parent key, each device's revision, key, backend and model fidelity, each configuration's
revision and key, the material revisions of the regions it uses, the calibration profiles of its readouts,
the material state of a programmed configuration and every computation record in the result (the model or
solver with its version and fidelity). An exported result carries it; a design whose key is not the
result's is not attached to it.
*Verification:* `ComputingStudio.AnExperimentIsPlannedForAConfigurationAndAResultIsExportedWithItsProvenance`,
`PhysicalComputingService.TheStudiosEditsExperimentsAndProgrammedRequestsGoThroughTheService`,
`PhysicalComputingPanelTest.TheModulesShowTheDesignsPartsPrepareTheirRequestsAndOpenTheEditors`.

Stated limitations of the Studio (also in `docs/computing/PHYSICAL_COMPUTING_STUDIO.md`): the design's
parts are edited as JSON in their modules, with tables to read them; there is no graphical network
editor. The field-programmable materials, regions, electrodes and channels are read from the project and
referred to, not edited here (their workspace is REQ-CHAT-20261128-160). Experimental sensors are the
readout's sensor models; acquisition hardware is reached only through the laboratory, and where none is
attached a synthetic acquisition stands in, labelled synthetic.

## Experimental laboratory integration of programmable computing (REQ-CHAT-20261128-172, ADR-000307)

Prompt 37 sections 17, 19, 22, 23 and 25. The laboratory integration of Prompt 36 (RES-PHC-043..047)
is extended to programmed networks, not duplicated: the same laboratory model, the same imports,
processing, comparisons, calibrations and validations, the same workflow.

### RES-PHC-078 — Programmed networks in the laboratory

A design with a material configuration is measured, predicted and identified through the project's
field-programmable materials. The laboratory model `computing.network-transfer` of a programmed
configuration predicts H(output, input) by `programmedTransfer` (a resistive shunt resolved at each
frequency); its parameters are the network parameters that no material state determines and the
material parameters of the mechanism that programs it, `material:<material>.<name>` (the layer's
Young's modulus at constant field, d31, the relative permittivity eps33^T), within half and one and a
half times their values; a programmed element's parameter is never a laboratory parameter, and a value
given for one is refused. A synthetic acquisition of a programmed configuration is generated from the
network its material state programs, with the "built" device's network and material parameters
(`truth`), labelled synthetic, its record naming the materials' revisions; a state whose stiffness
depends on the frequency is not acquired. The workflow identifies the measured resonances against the
modes of the network the configuration's material state programs and reports that material state.
*Verification:* `ComputingExperiment.AProgrammedNetworkIsCalibratedIntoNewRevisionsAndValidatedOnHeldOutData`.

### RES-PHC-079 — Calibration makes new revisions; validation on held-out data

A calibration of a computing network, applied, never changes the design or the materials it was made
of: network parameters become a configuration `<configuration>-cal-<id>` of the same device with the
estimates as its values; material parameters become a calibrated copy of each material
(`<material>-cal-<id>`, the estimates as its parameters with provenance fitted, their standard errors
as uncertainties and the calibration as the source), a region of it for each region the device's
elements are made of, a device whose elements are made of those regions and a configuration of that
device with the measured configuration's material states on them. The design becomes a new revision
chained to the previous key; the original configuration, device and materials keep their content and
revisions. Independent validation is made only on measurements the calibration did not consume (the
laboratory refuses the others), and only a validation that passed labels a result independently
validated. Without acquisition hardware the measurements are synthetic acquisitions (labelled
synthetic) or imported files (labelled imported experimental, the original bytes kept with their
checksum); the repository holds no measurement of a programmed network, so none is imported here.
*Verification:* `ComputingExperiment.AProgrammedNetworkIsCalibratedIntoNewRevisionsAndValidatedOnHeldOutData`,
`ComputingExperiment.ANetworkIsMeasuredCalibratedAndValidatedInTheLaboratory`.

### RES-PHC-080 — Demo T: The Programmable Physical Computer

Demo T (`demos/sequences/demo-t-programmable-physical-computer.json`, `docs/computing/DEMO_T.md`) follows
one computation through a small programmable acoustic network kept in
`examples/computing/programmable-cavities.resonant` with its field-programmable materials: an open
Helmholtz resonator and a closed cavity joined by a rigid piston whose suspension is two shunted PZT-5A
strips. It shows, in the Physical Computing Studio, the thirteen points of section 19: the task (a
band-pass filter), the network, the input information (an amplitude-encoded value), the excitation, the
material-state programming of each strip (state, constitutive response, suspension stiffness), the
propagation and interaction (the network's transfer), the physical computation (the filter against the
requested band-pass), the output measurement and decoding (test tones read from the closed cavity's
integrated pressure record against the phasor prediction), the digital reference (the band-pass of the
same tones) and the error, a change of configuration (both strips short-circuited), the different
resulting operation (the band moves below the requested one; three material states compared) and the
accuracy, uncertainty, energy and integrity (the benchmark with Monte Carlo tolerances, a stated
boundary and each model's integrity). It runs unattended and writes the comparison and the benchmark
beside its artifact manifest. Its captions label every result simulated or reduced-order and say that
nothing was built or measured. It then opens PAPN-1 (REQ-CHAT-20261128-171, RES-PHC-094..097), a separate
and larger design whose pistons ride on strips of the same material, and shows its own geometry in the
full-wave solver in both material states (REQ-CHAT-20261130-008, RES-PHC-048..050): a tone at the open
state's band, the field played on the plane through the necks and pistons, piston 1's displacement and
the combining cavity's pressure from the full wave and the lumped network, computed on a CUDA device or
read from the recorded runs, which the Studio says. PAPN-1's operations, configurations and tolerances
are its study's, not the demonstration's. Each view a step names is on screen (the Studio's Run page,
RES-PHC-039). For PAPN-1's field the drawn network and its two mouths are hidden, the grid is off, each
run plays from its first frame, and the device is shown again for the conclusion; the narration says
that the field shows the tone in the driven resonator and the cavity its neck feeds, and that the
combining cavity's difference is read in its view (REQ-AUTO-20261206-007). Not shown: a wave field of
the two-cavity network (its propagation is the lumped network's transfer) and a control field (the
strips are shunt-controlled).
*Verification:* `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`,
`ComputingStudio.TheMaterialStateOfAPistonsSuspensionChoosesTheBandTwoCavitiesSelect`,
`PhysicalComputingPanelTest.ARunsViewsAreOnScreen`; the demonstration's views checked on 1920 x 1080
frames of its own steps.

### RES-PHC-081 — The milestone's status, stated

The automation methods of the Studio (EditPhysicalComputingDesign, ExportPhysicalComputingResult,
CreatePhysicalComputingExperiment) are MCP tools like the others when the MCP adapter can be changed;
until then they are API and Python methods and every request kind reaches MCP through
`run_physical_computing` (stated in `docs/computing/API_AND_MCP.md`). Of Prompt 37's completion criteria
(section 25), `IMPLEMENTATION_STATUS.md` and `docs/computing/FIDELITY_AND_LIMITATIONS.md` state which are
met and which are not. PAPN-1 and its three operations are delivered (REQ-CHAT-20261128-171:
RES-PHC-094..097), as are field-programmable computation and adaptation (REQ-CHAT-20261128-166:
RES-PHC-082..087) and nonlinear programmable processing (REQ-CHAT-20261128-169: RES-PHC-088..093); the
criterion not fully met is the Studio's three methods as MCP tools (above). Every operation is listed
as physically modelled (reduced-order or full-wave), digitally computed or hybrid, and none as
experimentally validated, because no measurement of a built network exists.
*Verification:* the documentation audits; `ComputingExperiment.AProgrammedNetworkIsCalibratedIntoNewRevisionsAndValidatedOnHeldOutData`.

## Field-programmable computational networks, programmable operations and adaptation (REQ-CHAT-20261128-166, ADR-000314)

Prompt 37 sections 5, 10 and 12. The programmed networks of RES-PHC-054..063, the comparison and
transitions of RES-PHC-021..024, the operation library and the adaptive systems
(`adaptive_systems.md`: the resonance tracker, the sensors) are extended, not duplicated
(`coupling/ComputingReconfiguration`, `coupling/ComputingAdaptive`).

### RES-PHC-082 — What a field-programmable network can change, computed from its mechanisms

For a device's programmable elements, each of the ten changes of section 5 is assessed from the
mechanism of the region's material and the states its cells can take (open, short, the capacitance
range the device declares, a resistive shunt), every figure computed through the material stage
(RES-PHC-057, RES-PHC-060) on states the materials can produce: local stiffness (the element's
parameter from short to open), effective stiffness through electromechanical coupling (the same
shunt law, Y^E unchanged), the effective electromechanical coupling of the shunted element
k31^2 C^T / (C^T + C_s) (from k31^2 open to 0 short; the material's own k31, its poling, is not a
state), local damping (the loss factor of a resistive shunt, at most k31^2 / (2 sqrt(1 - k31^2)) at
omega R C^T = 1 / sqrt(1 - k31^2), frequency dependent), resonant frequencies (the modes of the
network resolved at the extreme states), local wave impedance (the strips' A sqrt(rho Y_eff); the
quasi-static strips carry it into the network only as stiffness), physical coupling paths (a
programmed coupling's strength between two nodes within its range, the model's coupling coefficient
at the extremes; a path switched off is a structural change, never a material state) and boundary
conditions (a programmed spring to the ground: an elastic support within its range). Material
anisotropy and orientation-dependent response are reported unsupported: the implemented mechanisms
are transversely isotropic in plane and leave c^E unchanged, the strips' axis is the device's
geometry (a new device revision), and the mechanisms that would change anisotropy are catalogue
interfaces. Each change states supported, partly or not, how, its range and the reason. The request
kind `programmability` returns it.
*Verification:* `ComputingReconfiguration.WhatTheMaterialsCanChangeIsComputedFromTheirMechanism`.

### RES-PHC-083 — The complete mapping, stage by stage

The material programming of a configuration (the request kind `program`, RES-PHC-074) reports every
stage of control input -> material state -> constitutive response -> element parameter -> physical
network response: the last stage is the network the configuration's elements resolve (at the
request's frequency when the state is frequency dependent) with its modes (natural frequency,
damping ratio, quality factor) and, for each input and output in use, the frequency of the largest
response. Each stage says whether it is calculated or approximated and how. Nothing jumps from a
control value to a transfer function.
*Verification:* `ComputingReconfiguration.TheChainEndsInTheNetworksResponseStageByStage`.

### RES-PHC-084 — Programmable operations and their calculated outcomes

An operation of a task on a device has a profile (the request kind `operation-profile`): the
abstract task, the physical mechanism (the backend's model and the programmable elements'
mechanism), the required material family, the required structure (inputs, outputs, resonant
nodes), the supported input encodings, the control variables (the shunts the materials take, the
capacitor bank the device declares), the operating range (the channels' limits, the validated
control ranges, the strips' quasi-static limit), the output measurement, the decoder, the digital
reference, the fidelity and the limitations. For every configuration of the device the response it
performs is calculated, never assigned: for each input and output in use, the class of the transfer
magnitude from its asymptotic slopes at the ends of a grid spanning the modes (low-pass, band-pass,
high-pass, band-stop, flat), with the frequency and -3 dB band of its largest response, and, with
two or more inputs in use, the weights the configuration realizes at the frequency (multi-channel
interference). One network thus performs several operations through different valid configurations,
and several configurations can perform one operation; which, is computed.
*Verification:* `ComputingReconfiguration.OneNetworkPerformsSeveralOperationsAndSeveralConfigurationsOne`.

### RES-PHC-085 — The feasibility of an operation before optimization

Before any optimization, an operation is assessed on a device (part of `operation-profile`):
structurally (RES-PHC-002: the backend executes the kind, the device encodes its inputs and has its
outputs), then physically, by what the device's material states reach: for a filter, the centres
the response reaches between the elements' extreme states, computed, against the requested centre;
and the operation run on the device's configurations against its precision. The verdict is
`achieved` (a configuration meets the precision), `reachable` (the target lies within what the
material states reach, no configuration meets it yet: a search over the states, inverse design,
RES-PHC-064, can find one), or `not achievable by the material states` with the reachable range
(inverse design over the structure's other physical variables is the next step) or the structural
reason. An arbitrary mathematical function is never assigned to a network.
*Verification:* `ComputingReconfiguration.AnOperationIsAssessedFeasibleOnlyWithinWhatTheMaterialStatesReach`.

### RES-PHC-086 — Reproducible switching between configurations

A sequence of configurations of one device (the request kind `switching`) is programmed step by
step: each step's configuration key, material state and computed response (its modes and its
transfer at stated frequencies); a configuration visited again gives the same key and the same
response, which is checked. Each switch states the cells whose shunt changes, its control energy
(a stated switch energy per cell; the switch is not modelled), the material's transition (a shunt
switches at once, quasi-static, RES-PHC-058) and, on a mechanical network, its transient under the
operating drive (the tunable network of RES-PHC-023 with an instantaneous change: the parametric
work, the settling to the new steady state).
*Verification:* `ComputingReconfiguration.SwitchingBetweenConfigurationsIsReproducibleAndItsTransientIsComputed`.

### RES-PHC-087 — Adaptive physical computing

Three kinds of adaptation are kept apart (ADR-000244, ADR-000314): passive (the material responds by
itself: none of the implemented mechanisms does, a shunted layer is linear), active (the material
state is changed: the cells' shunts switched) and computational (a digital controller analyses
measurements and selects a configuration). An adaptive run (the request kind `adaptive`) drives a
programmed mechanical device through an operating condition that changes (the drive's frequency
following a stated schedule) and simulates in time: a sensor (`control::Sensor`, noise seeded)
measures the input or the output; the resonance tracker (`control::ResonanceTracker`) estimates
the frequency with its uncertainty and lock state (state estimation; the material state is the
commanded one, no material-state sensor); the controller selects, among candidate configurations
that differ only in their material states, the one whose computed response peak is nearest the
estimate, with a hysteresis and a dwell (configuration selection, resonance tracking, material-state
control; sensing the output closes the loop through the network); the shunts switch at once and the
network carries the transient (the parametric work at each switch, the state at the switch). It
reports lock detection (the tracker's lock and the loop's), the settling time after each switch
(the output envelope within a tolerance of the selected configuration's phasor amplitude), the
switching overhead (cells, stated energy, unavailable time), control stability (the dwell against
the slowest settling, the hysteresis against the estimates' uncertainty, reversals counted; stated
criteria, not a proof) and the output against the best fixed configuration's. A run with a
controller is labelled hybrid, its physical part (the network) and its digital part (tracking and
selection) each with its record; without one, nothing adapts and the record is the physical one.
*Verification:* `ComputingAdaptive.AControllerSelectsTheConfigurationNearestTheTrackedToneAndIsLabelledHybrid`,
`ComputingAdaptive.SettlingSwitchingCostAndStabilityAreAssessedFromTheRun`,
`ComputingAdaptive.WithoutAControllerNothingAdaptsAndThePhysicalRecordIsNotHybrid`.

## Nonlinear physical processing (REQ-CHAT-20261128-169, ADR-000318)

Prompt 37 section 8. The nonlinear networks of Prompt 36 (RES-PHC-031..035: polynomial springs, threshold
and hysteretic memory, states, loop, basins, chaos) are extended with the existing nonlinear dynamics
(`oscillators/NonlinearResponse`, `oscillators/Nonlinear`: stepped-sine sweeps, jumps, hysteresis, the
Duffing harmonic balance, steady states, Lyapunov exponents), not duplicated
(`coupling/ComputingNonlinearResponse`; `docs/computing/NONLINEAR_COMPUTING.md`).

### RES-PHC-088 — Nonlinear resonators and the amplitude-dependent frequency response

A configuration of the nonlinear network is characterized over frequency (the request kind
`nonlinear-response`): from its rest state (the stable equilibrium nearest the origin, its modes
linearized there), stepped-sine sweeps up and down at stated drive levels (by default the drives whose
linearized peak is 5 % and 100 % of the elements' scale sqrt(|k1 / k3|)), each point the first harmonic of
the output, its distortion and whether it settled; the jumps and the hysteresis band; the peak and its
shift from the linearized mode; the linearized network's response at the level for comparison. For one
coordinate with a cubic spring (a Duffing resonator) the first harmonic balance is the reference: every
steady amplitude at each frequency, the band where three exist, the backbone at the peak.
*Verification:* `ComputingNonlinearResponse.AHardeningResonatorJumpsWhereItsHarmonicBalanceHasThreeAmplitudes`.

### RES-PHC-089 — Nonlinear transfer relationships and the operating range

At one frequency the drive is swept up and down in amplitude: the output's first harmonic per unit drive
(the gain), its departure from the linearized gain, the distortion, the jumps and the hysteresis. The
linear operating range is the largest drive of the rising sweep up to which every point's gain lies within
a stated tolerance of the linearized gain and its distortion within the tolerance.
*Verification:* `ComputingNonlinearResponse.TheTransferDepartsFromLinearAsItsHarmonicBalanceSays`.

### RES-PHC-090 — Coupled nonlinear oscillators and mode interactions

On two or more coordinates, for each drive level, the response peak nearest each linearized mode, its shift
and the share of each coordinate in it: the amplitude dependence of the coupled modes. Internal resonances
and nonlinear normal modes beyond the swept peaks are not analysed, and that is stated.
*Verification:* `ComputingNonlinearResponse.CoupledHardeningResonatorsMoveTheirPeaksWithTheDrive`.

### RES-PHC-091 — Stability, initial conditions, repeatability, noise, sensitivity and chaos

In the widest hysteresis band the steady responses reached from rest and from a large initial state are
compared (initial-condition dependence); both are reached by time integration and hold still over the
convergence window (attracting), the unstable response between them is never reached by integration and,
for a Duffing resonator, is given by the harmonic balance. The upper response is driven with seeded force
noise and then without it: how often it is kept (noise tolerance) and the spread of its amplitude
(repeatability). The steady amplitude at the transfer frequency is differentiated by +1 % of each
polynomial coefficient (sensitivity). The largest Lyapunov exponent under the top drive tells a
deterministic response from a chaotic one, which carries its prediction horizon and is not offered as a
computational resource (RES-PHC-034, -035).
*Verification:* `ComputingNonlinearResponse.AHardeningResonatorJumpsWhereItsHarmonicBalanceHasThreeAmplitudes`,
`ComputingNonlinearResponse.TheTransferDepartsFromLinearAsItsHarmonicBalanceSays`.

### RES-PHC-092 — The register of nonlinear operations

Every nonlinear operation is listed with its task, its physical implementation, its reference and its
validation method, and its status: implemented (threshold, hysteretic memory: executed as operations with
a digital reference), characterized (the amplitude-dependent frequency response, the nonlinear transfer:
measured and referenced, not offered as operations), or not supported with the reason (amplitude
discrimination by a jump: one input has two outputs; frequency mixing and harmonic generation; logic from
coupled bistable elements; reservoir or chaotic computing; stochastic resonance). The register is part of
every `nonlinear-response` result and of `NONLINEAR_COMPUTING.md`; nothing is called useful because it is
complex.
*Verification:* `ComputingNonlinearResponse.CoupledHardeningResonatorsMoveTheirPeaksWithTheDrive` (every entry states its parts).

### RES-PHC-093 — Nonlinear programmable processing

A nonlinear network may have programmable elements: the axial strips of a field-programmable region set the
stiffness of a linear spring in parallel with a polynomial element (RES-PHC-060). The material state then
changes the network's nonlinear behaviour - the wells, the barrier and the switching force of a bistable
element - computed through the materials (operations through `runProgrammedOperation`, characterizations
and responses on the resolved network, each reporting its material state); a pulse between the two states'
thresholds switches the element in one state and not in the other.
*Verification:* `ComputingNonlinearResponse.AMaterialStateProgramsTheThresholdOfABistableElement`.

### RES-PHC-094 — PAPN-1, the programmable acoustic processing network

PAPN-1, the Programmable Acoustic Physical Processing Network (REQ-CHAT-20261128-171, ADR-000331),
is a design kept in `examples/computing/papn-1.resonant` and written by
`tools/computing/make_papn1.py`. The network is small enough to analyse by hand: two open Helmholtz
resonators driven by loudspeaker pressures (the inputs), three closed cavities read by microphones (the
outputs; the microphone of cavity 2, where the two paths combine, is listed first and is the output an
operation reads unless it names another), two necks and two rigid pistons. Each piston's suspension
is a programmable element: two strips of a region of the project's field-programmable material
(Demonstration T's shunted PZT-5A layer, referenced at its revision). The circuit across each strip's
electrodes sets the strip's stiffness.

The network has four configurations of one network:
- every strip open;
- every strip short-circuited;
- split: piston 1 open, piston 2 short;
- every strip open with the mouths' baffles removed.

The first three differ only in their material state. The last differs only in a boundary condition.

It has three operations:
- a band-pass from input 1 into cavity 2;
- the cancellation of input 2 against input 1 in cavity 2;
- the frequency-response features of the three cavities.

The operating points are taken from the model, never typed in. The filter is centred on the open
state's band, rounded to the nearest hertz, with its computed -3 dB width. The cancellation runs where
the split state's two paths into cavity 2 come closest to opposite. The dimensions, the damping and
the material's spread are illustrative and labelled so. No PAPN-1 has been built or measured.
*Verification:* `ComputingReferenceStudy.PapnIsASmallProgrammedNetworkWithBoundaryAndMaterialConfigurations`.

### RES-PHC-095 — Every operation through the whole chain

The request `{"kind": "study", "study": "papn-1"}` (`coupling::runPapnStudy`) is computed with the
project's field-programmable materials and refused without them. It runs every operation on every
configuration and reports the chain stage by stage:
- the task;
- the network (its boundary and its configuration key);
- the input encoding (for a combination, the drive each encoding gives its channel);
- the material configuration;
- the control-field chain from the configuration's `program` request: control input, material state,
  constitutive response, and the element value the network uses;
- the physical response;
- the output measured through the design's readout, with the sensor model's noise, quantization, band
  limit and calibration, repeated with independent seeds (the benchmark's repeats and seed);
- the decoded result:
  - for the filter, each test tone's measured amplitude over the response's peak gain;
  - for a combination, the complex value on input 1's scale, so that a residual in quadrature counts as
    error;
  - for the features, each peak with its measured amplitude;
- the digital reference:
  - the second-order band-pass;
  - the operation on the encoded values;
  - the damped natural frequencies of the model's eigenvalues;
- the comparison against the operation's stated precision;
- the error with its uncertainty: the readout's U = 2 sigma, and the Monte Carlo interval of the
  headline over the design's uncertainty model, in which the strips' stiffness spread stands for the
  material's.
*Verification:* `ComputingReferenceStudy.PapnRunsEveryOperationThroughTheWholeChainOnEveryConfiguration`.

### RES-PHC-096 — The material state changes the operation

The study compares every pair of configurations that differ only in their material state. For each
operation it gives whether each configuration realizes it and how the headline moves.
`materialChangesAnOperation` is true when such a pair differs in what it realizes. Pairs that differ
only in the network's parameters, such as a boundary condition, are reported apart.

Two other code paths must agree with the chains:
- each operation's profile (`operation-profile`) gives the same realizing configurations;
- the configurations visited in sequence and back reproduce their keys, modes and transfers.

In PAPN-1:
- shorting every strip softens both suspensions and moves the band out of the filter's precision;
- the split state realizes the cancellation, which equal states do not;
- removing the baffles moves the response without changing what is realized.
*Verification:* `ComputingReferenceStudy.PapnsMaterialStateChangesWhatTheNetworkComputes`.

### RES-PHC-097 — Checks, answers and limitations of PAPN-1

The study's checks:
- each open resonator alone, with its baffled mouth: the lumped model against the plane-wave stepped
  duct, with the neck's proportions stated. The plane-wave model has only a baffled mouth, so the
  unbaffled configurations are named and not checked against it;
- the time integration against the phasor solution;
- the power balance of every harmonic run;
- the profiles' agreement;
- the reproducibility of switching.

The answers come from the numbers:
- which configurations realize each operation;
- whether changing only the material state changes an operation;
- whether each realized band survives the manufacturing tolerances (the Monte Carlo interval of its
  centre against the band's width);
- whether each realized cancellation survives them (its error's interval against the tolerance).

The limitations are stated. The material and the network are coupled sequentially: the strips'
quasi-static stiffness at a material point becomes the suspension stiffness, and the network does not
act back on the material. The acoustic model is lumped. The transducers are models. The feature
frequencies are not identified through the readout.

The same design and materials give the same study. Through the request funnel it gives the same
table, and an unknown study is refused.
*Verification:* `ComputingReferenceStudy.PapnsChecksAndAnswersComeFromTheRuns`.
