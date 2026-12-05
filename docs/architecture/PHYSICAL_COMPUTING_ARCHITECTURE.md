# Physical Information Processing: Audit, Capability Map and Architecture

**Status:** current (REQ-CHAT-20261128-143, RES-PHC-001, ADR-000259). Prompt 36, "Wave-Field
Computing and Physical Information Processing".
Requirements: `docs/requirements/physical_computing.md`.

The audit was made by reading the sources and the tests that exercise them before any code of
the milestone was written. Each row names the code and a test; nothing is taken from a class
name or a document alone. "Reusable" means usable as it is; "extend" means it exists and needs
an addition; "missing" means it has to be written; "new solver" means it cannot be supported
without a solver the application does not have.

## 1. What the application had

### Lumped resonator networks (`src/core/oscillators`, no physics domain)

| What | Where | Test | State |
|---|---|---|---|
| M x'' + C x' + K x = f with resonators, couplings, dampers by mechanism, or full matrices from a domain | `oscillators::Network` | `LumpedNetwork.InvalidNetworksAreRefused` | reusable |
| Complex natural modes: damped and undamped frequency, decay, Q, shape, kinetic-energy participation, Q by mechanism | `oscillators::naturalModes` | `LumpedNetwork.IdenticalResonatorsSplitIntoSymmetricAndAntisymmetricModes` | reusable |
| Steady response (K - w^2 M + j w C) X = F for one force pattern, with supplied and dissipated power by mechanism and stored energies | `oscillators::drivenResponse` | `LumpedNetwork.DrivenPeaksDifferFromNaturalFrequenciesAndPowerBalances` | reusable; **extend**: no function returns the transfer matrix H(w) between chosen input and output coordinates (one call per input column) |
| RK4 transients with the energy ledger (coupling energy counted once, residual) and per-element work | `oscillators::integrate` | `LumpedNetwork.BuildupAndDecayFollowTheirTimeConstantsAndTheLedgerBalances` | reusable |
| Nonlinear elements (polynomial, double-well, piecewise, saturating, drag, friction), ledger by element, steady states, sweeps with hysteresis, continuation with Floquet stability | `oscillators::NonlinearNetwork`, `NonlinearResponse` | `NonlinearNetwork.TheEnergyLedgerClosesByElement`, `NonlinearResponse.ContinuationFollowsTheBranchThroughItsTwoSaddleNodes` | reusable |
| Tunable springs and dampers with parametric work | `oscillators::TunableNetwork` | `TunableNetwork.ChangingTheStiffnessUnderLoadDoesParametricWorkAndTheLedgerCloses` | reusable; no tunable mass (so no tunable acoustic inertance) |
| Bistable Duffing branches, Mathieu tongues | `oscillators/Nonlinear.h` | `NonlinearResonance.AHardeningDuffingOscillatorIsBistableAndHysteretic` | reusable |
| One transfer-function entry C(jwI - A)^-1 B + D of a linear state model | `control::frequencyResponse` | `LinearSystem.ThePolesAndTheFrequencyResponseOfAMassSpringDamper` | reusable |

### Acoustic resonators and solvers

| What | Where | Test | State |
|---|---|---|---|
| Helmholtz resonator: inertance, compliance, end corrections, radiation and viscous resistance, Q, validity (ka, kL) | `manipulators::analyzeHelmholtz` | `HelmholtzResonator.LumpedModelFollowsItsClosedForms` | reusable |
| Two coupled Helmholtz resonators as a lumped network | `manipulators::coupledHelmholtz` | `ResonanceExamples.CoupledHelmholtzResonatorsMatchTheTwoByTwoClosedForm` | **extend**: exactly two resonators; a network of N cavities and necks is missing |
| Plane-wave stepped duct, duct with periodic side resonators (ABCD, Bloch, gaps), Webster horn, layered fluids | `manipulators::steppedDuct*`, `ResonatorDuct`, `Horn`; `acoustics::LayeredAcoustics` | `ResonatorDuct.AFiniteArrayAttenuatesAtTheBlochRate`, `AcousticHorn.AUniformDuctMatchesTheTransmissionLineFormula` | reusable pieces; a **branched duct network** (junctions) needs a small new 1D solver (Prompt 35 stage 5 plans a plane-wave duct network: not duplicated here) |
| Free-field superposition of point sources at one frequency; complex pressure, velocity, intensity | `acoustics::FieldEvaluator` | `AcousticInterference.HalfWavelengthPathDifferenceCancels` | reusable |
| The complex propagation matrix H(m, i) from sources to points (the existing linear interference operator) | `acoustics::propagationMatrix` | `AcousticInverse.PropagationMatrixHoldsTheUnitSourceResponses` | reusable |
| Full-wave staggered acoustic FDTD in 2D and 3D: heterogeneous media, rigid, pressure-release, impedance and absorbing boundaries, the Courant limit refused, sources with their own waveform and delay, probes, harmonic extraction, energy, lumped M-R-C resonators in a cell | `fdtd::FdtdGrid`, `fdtd::run`, `fdtd::prepare` | `FdtdPropagation.TwoSourcesInterfere`, `FdtdStability.TimeStepBeyondTheCourantLimitIsRefused`, `LumpedResonator.ASideBranchOnADuctTransmitsAsTheClosedForm` | reusable; at project level one waveform kind is shared by all emitters and the harmonic field is extracted at the first source's frequency |
| Configurations of one grid compared (reference against engineered) | `fdtd::WaveExperiment` | `LivingWaveEngine.BothConfigurationsShareOneGridAreReproducibleAndPassive` | reusable precedent |
| A frequency-domain finite-element (Helmholtz) solver, acoustic modal solver of arbitrary cavities | none | - | **new solver**: not supported; the FDTD (with harmonic extraction) and the analytical models are used |

### Metamaterials, programmable structures

| What | Where | Test | State |
|---|---|---|---|
| Unit cells, assemblies with parameters (no states), dispersion, gaps | `src/core/metastructure` | `Dispersion.GapsOfLumpedLatticesFollowTheirClosedForms` | reusable |
| Six model-fidelity classes with their assumptions | `metastructure::Fidelity` | `Fidelity.SixClassesWithTheirAssumptions` | reusable (the model fidelity of a backend) |
| Programmable structures (Prompt 35, REQ-CHAT-20261128-133..142) | not landed when this audit was made (in progress on another track: `src/core/programmable`) | - | integrated by REQ-CHAT-20261128-146 when available; nothing of it is duplicated here |

### Nonlinear dynamics, control, signal processing, uncertainty

| What | Where | Test | State |
|---|---|---|---|
| State model with units and roles, RK4 and Dormand-Prince 5(4), stability, continuation | `src/core/dynamics` | `Dynamics.TheAdaptivePairMeetsItsToleranceAndReportsItsSteps`, `Stability.EquilibriaOfADoubleWellHaveTheirClosedFormEigenvalues` | reusable |
| Sensor models: rate, gain error, bias, noise, quantization, range, latency, calibration, dropouts | `control::SensorModel` | `Sensors.QuantizedReadingsAreMultiplesOfTheLsbWithAUniformError` | reusable for the readout chain |
| Actuators with rate, lag, backlash and energy; settling time and control energy of a loop | `control::Actuator`, `control::ClosedLoop` | `Actuators.TheRateLimitGivesARampOfExactlyThatSlope` | reusable for reconfiguration cost |
| Resonance tracking with uncertainty | `control::ResonanceTracker` | `ResonanceTracker.AStationaryToneIsEstimatedAtTheCramerRaoBound` | reusable for feature extraction |
| FFT spectra and peaks, Welch, H1 transfer function with coherence, tone amplitude and phase, cross-correlation and delay, FIR filtering, matrix-pencil poles | `src/core/dsp` | `ExperimentDsp.H1RecoversAKnownSystemAndItsCoherence`, `ExperimentDsp.ToneAmplitudeReadsAmplitudeAndPhase`, `ExperimentDsp.DelayEstimateResolvesFractionalDelays` | reusable; no general convolution routine (`applyFir` is one) and no quantizer outside the sensor model |
| Seeded, platform-identical random streams | `optimization::Random` | `OptimizationRobust.StatisticsMatchKnownDistributions` | reusable |
| GUM error budgets, linear and Monte Carlo propagation | `laboratory::ErrorBudget` | `LaboratoryUncertainty.LinearAndMonteCarloPropagation` | reusable |
| Robustness over parameter distributions | `optimization::assessRobustness` | `OptimizationRobust.StatisticsMatchKnownDistributions` | reusable |

### Units, provenance, fidelity

| What | Where | Test | State |
|---|---|---|---|
| Unit expressions parsed into SI dimensions; conversions check the dimension | `foundation/Dimensions.h` | `Dimensions.ConversionsCheckTheDimension`, `DimensionalConsistency.EveryDeclaredUnitParsesIntoSiDimensions` | reusable |
| Data provenance computed / measured / synthetic / derived / imported | `visualization::Provenance` | `VisualizationModel.UnitsMustParseAndMissingFactsMustBeDeclared` | reusable at the visualization boundary |
| Model levels, material provenance, demo caption provenance, measurement data categories | `optimization::Fidelity`, `materials::Provenance`, `demo` captions, `experiments::DataCategory` | various | reusable each in its place |
| A label for the **kind of computation** (physical, simulated, reduced-order, digital, hybrid) and the laboratory's data labels including **live** data | none ("live" occurs nowhere) | - | **missing**: added (RES-PHC-004) |

### Laboratory, visualization, optimization, automation, Demo Studio

| What | Where | Test | State |
|---|---|---|---|
| Laboratory studies with model links (a fixed list of kinds), dataset roles (raw, calibration, validation, holdout, reference, environment), raw files kept with their SHA-256, comparisons with uncertainty, calibration and validation on other data | `laboratory::Laboratory`, `LabImport`, `Validation`, `coupling/LaboratoryModels`, `LaboratoryService` | `LaboratoryModel.StudiesRoundTripAndKeepCalibrationApartFromValidation`, `LaboratoryCalibration.AResonatorIsCalibratedAndValidatedOnAnotherRun` | reusable; **extend**: a model-link kind and a laboratory model for a physical computing network (REQ-CHAT-20261128-151) |
| Scientific visualization data model (points, grids, meshes, axes; fields with time and phasors; provenance) and adapters from the solvers | `src/core/visualization`, `coupling/VisualizationAdapters` | `VisualizationAdapters.TheAcousticFieldIsWrappedAndMatchesTheMonopoleClosedForm` | reusable; adapters for physical computing results are added (REQ-CHAT-20261128-149) |
| Optimization with domain adapters, robustness, linear inverse problems | `optimization::DesignEvaluator`, `coupling/OptimizationRegistry` | `AdaptiveOptimization.APhysicalAndAControlVariableAreOptimizedTogetherUnderAConstraint` | reusable (inverse design is Prompt 37's section 11) |
| Services with permissions, undoable changes and jobs with cancellation; protobuf contract; Python client; MCP tools | `src/core/services`, `src/automation_api`, `python/resonant_api` | `AutomationApi.TheDispatcherImplementsExactlyTheContractsMethods`, `Jobs.CompletedJobPassesThroughQueuedRunningCompleted` | reusable |
| Demo Studio: profiles, sequences with narrated, captioned steps and their provenance, run manifests; `run` and `show` actions dispatched to the panels | `src/core/demo`, `app/DemoController` | `Demo.EveryBundledDemonstrationLoadsAndTellsItsStory`, `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` | reusable; Demo R adds its `run` and `show` branches |
| Project extensions, each with its own format and version | `project::Project::extensions` | `ProjectFormat.UnknownTopLevelDataInExtensionsSurvivesARoundTrip` | reusable |

## 2. Capability and dependency map

| Capability the prompt names | Before | Built on | Request |
|---|---|---|---|
| Physical information-processing data model (task, network, channels, encodings, readout, calibration, noise, uncertainty, references, benchmarks, validation) | missing | foundation units, laboratory SHA-256, metastructure fidelity | REQ-CHAT-20261128-143 |
| Computation classes and data labels | missing | - | REQ-CHAT-20261128-143 |
| Encoders and decoders (amplitude, phase, frequency, time, spatial, multi-channel) with round trips | missing (carriers exist) | `dynamics::Excitation`, `dsp::toneAmplitude`, `dsp` spectra | REQ-CHAT-20261128-144 |
| Readout chain (sensor, sampling, quantization, calibration, decoding) with uncertainty | sensors exist | `control::SensorModel`, `experiments` calibration | REQ-CHAT-20261128-144 |
| Transfer matrix H(w) of a resonator network between input and output channels | extend | `oscillators::drivenResponse` | REQ-CHAT-20261128-145 |
| Interference: complex superposition from the combined field | reusable solvers | `acoustics::FieldEvaluator`, `propagationMatrix`, FDTD | REQ-CHAT-20261128-145 |
| Filtering, band separation, combination, cancellation, delay, phase, correlation, convolution, feature extraction | missing as operations | `oscillators`, `dsp` | REQ-CHAT-20261128-145 |
| Programmable computational topologies, configuration-dependent transfer, transitions with their cost | missing | Prompt 35 when landed, `oscillators::TunableNetwork`, `control::Actuator` | REQ-CHAT-20261128-146 |
| Digital references, error metrics, system-boundary accounting, noise, capacity, Monte Carlo | missing as a benchmark | `optimization::Random`, `laboratory::ErrorBudget`, `laboratory::Validation` | REQ-CHAT-20261128-147 |
| Nonlinear operations (threshold, bistable memory), chaos distinguished | reusable dynamics | `oscillators::NonlinearNetwork`, `dynamics` | REQ-CHAT-20261128-148 |
| Physical Computing Studio, visualization, automation | missing | panels, `visualization`, services | REQ-CHAT-20261128-149 |
| N-resonator Helmholtz network (RAPN-1) | extend | `manipulators::Helmholtz`, `oscillators`; the FDTD as the independent check | REQ-CHAT-20261128-150 |
| Experimental validation of physical computing | extend | `laboratory` | REQ-CHAT-20261128-151 |
| Demo R | missing | Demo Studio, visualization | REQ-CHAT-20261128-152 |
| Frequency-domain FE acoustics, branched duct networks, tunable inertance, electrical analog networks | missing | - | not supported (new solver or model); stated, not substituted |

## 3. Architecture

    src/core/computing        the data model (no physics): classes and labels, the task, the
          ^                   physical network, devices, configurations, encodings, excitations,
          |                   readouts, calibration, noise, uncertainty, references, benchmarks,
          |                   validation records; the catalog; strict versioned documents;
          |                   content keys and revisions; realizability; the layer map
          |
    src/core/coupling/Computing*   the backends (REQ-145 on): a configuration of a device becomes
          ^                        a model of an existing solver - oscillators (lumped networks),
          |                        manipulators::Helmholtz, acoustics::FieldEvaluator, fdtd - and its
          |                        results become computation records
          |
    src/core/services/PhysicalComputingService   describe, validate (REQ-143); runs (REQ-145 on)
          ^
    automation API, Python client, MCP; the Physical Computing Studio (REQ-149); Demo R (REQ-152)

- **The task is stated without a device.** A computational operation names representations
  and a kind; a device names a backend and a physical network. Which devices can realize which
  operation is computed (`realizability`), never assumed.
- **A graph edge is not a wave path.** A coupling is either a physical element of a domain
  (spring, damper, acoustic neck, free-field path) with parameters and units, or abstract
  connectivity that no backend ever builds an element from. A physical coupling between nodes
  of another domain is refused.
- **Every device declares its encodings and their limits** on its channels; an encoding not
  declared on a channel, or outside its limits, is refused.
- **Five kinds of computation, kept apart.** Every output carries a computation record:
  physical (measured, with the data named), simulated (the solver named), reduced-order
  (the omitted effects stated), digital (a reference) or hybrid (the split stated). The
  laboratory's labels (synthetic, simulated, imported-experimental, live-experimental,
  calibrated-model, independently-validated) and a reference label go with it.
- **Identity.** A design, a device and a configuration have a revision and a content key (the
  SHA-256 of the canonical document without names and provenance, as the architected-matter
  revisions do); a result names the configuration key it came from.
- **The catalog says what runs.** Each kind is "implemented" (with its independent reference)
  or "specified" with the request that executes it; a specified kind is refused when run.
- `tools/check_layering.py` forbids `computing` to include a physics domain, the lumped
  networks, the coupling layer or the experiment framework.

## 4. How the prompt's sections are delivered

REQ-CHAT-20261128-143 holds the whole prompt; its stages are separate requests.

| Section of the prompt | Request |
|---|---|
| 1 audit, 2 architecture, 18 fidelity labels (foundation); 14 the service's first methods | REQ-CHAT-20261128-143 |
| 3 information encoding, 9 readout, measurement and calibration | REQ-CHAT-20261128-144 |
| 4 interference, 5 resonator networks, 6 physical filtering and signal transformation | REQ-CHAT-20261128-145 |
| 7 programmable computational topologies | REQ-CHAT-20261128-146 |
| 10 physical computation versus digital reference, 11 noise, precision and capacity | REQ-CHAT-20261128-147 |
| 8 nonlinear physical computing | REQ-CHAT-20261128-148 |
| 12 Physical Computing Studio, 13 visualization, 14 automation | REQ-CHAT-20261128-149 |
| 15 RAPN-1 | REQ-CHAT-20261128-150 |
| 17 experimental validation | REQ-CHAT-20261128-151 |
| 16 Demo R; 19-22 testing, documentation, completion | REQ-CHAT-20261128-152 |

## 5. Overlaps with other prompts

- **Prompt 37, programmable wave-field computing** (REQ-CHAT-20261128-163..172) covers the same
  ground with field-programmable materials (the second Prompt 36, REQ-CHAT-20261128-153..162).
  It extends this architecture and does not build a second one: material-state encodings are
  new encoding kinds of the same catalog; field-programmable networks are configurations of
  the same devices; its operation library adds operation kinds; its inverse design is an
  optimization adapter on this design document; PAPN-1 grows out of RAPN-1 (its study sits beside
  RAPN-1's, `docs/computing/PAPN_1.md`); its studio is this
  studio. Nothing of Prompt 37 is implemented by this milestone.
- **Prompt 35, programmable structures** (REQ-CHAT-20261128-133..142) describes reconfigurable
  structures, their configurations and transitions in `src/core/programmable`. Section 7 of
  this prompt uses that description where it exists when REQ-CHAT-20261128-146 is processed;
  its plane-wave duct network (Prompt 35 stage 5) is not duplicated.

## 6. Where the prompt stands (REQ-CHAT-20261128-152)

All ten stages are delivered. The catalog marks what an implementation executes as
"implemented", each with its reference (`docs/verification/REFERENCE_RESULTS.md`); what it
describes but does not execute stays "specified" and is refused when run. The documents:

| Subject | Document |
|---|---|
| information encoding | `docs/computing/INFORMATION_ENCODING.md` |
| measurement and decoding | `docs/computing/MEASUREMENT_AND_DECODING.md` |
| physical network modelling | `docs/computing/PHYSICAL_NETWORKS.md` |
| operations and reference models | `docs/computing/OPERATIONS_AND_REFERENCES.md` |
| programmable topologies | `docs/computing/PROGRAMMABLE_TOPOLOGIES.md` |
| benchmark methodology | `docs/computing/BENCHMARK_METHODOLOGY.md` |
| nonlinear computing | `docs/computing/NONLINEAR_COMPUTING.md` |
| the Studio | `docs/computing/PHYSICAL_COMPUTING_STUDIO.md` |
| RAPN-1 and its full-wave check | `docs/computing/RAPN_1_REFERENCE_STUDY.md`, `docs/computing/RAPN_1_FULL_WAVE.md` |
| experiments in the laboratory | `docs/computing/EXPERIMENTAL_VALIDATION.md` |
| Demo R | `docs/computing/DEMO_R.md` |
| API and MCP | `docs/computing/API_AND_MCP.md` |
| fidelity and limitations | `docs/computing/FIDELITY_AND_LIMITATIONS.md` |
| validation procedures | `docs/computing/VALIDATION_PROCEDURES.md` |

Nothing in it is a measurement of built hardware; RAPN-1 is a design.
