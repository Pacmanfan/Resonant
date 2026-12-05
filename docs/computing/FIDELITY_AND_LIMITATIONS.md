# Physical computing: fidelity and limitations

**Status:** current (REQ-CHAT-20261128-152, ADR-000259; REQ-CHAT-20261128-168, ADR-000302: one label; REQ-CHAT-20261128-166, ADR-000314: adaptive runs are hybrid; REQ-CHAT-20261128-169, ADR-000318: nonlinear processing). What each model of physical computing is,
what it leaves out, and how its results are labelled. The catalog (`DescribePhysicalComputing`)
marks every kind `implemented` or `specified`; a specified kind is refused when run, never
approximated, and is not reported as done.

## Computation classes and labels

Every result carries a computation record (`computing/PhysicalComputing.h`): its class -
physical (rests on measured data and names it), simulated (a solver), reduced-order (a model that
states what it omits), digital (a reference implementation) or hybrid (states its split) - and its
data label: synthetic, simulated, imported experimental, live experimental, calibrated model,
independently validated, reference. No physical computation in this application has been measured
on hardware; RAPN-1 is a design.

## One label (REQ-CHAT-20261128-168, RES-PHC-071)

`coupling::fidelityLabel(record)` writes the same label for a computation record in every report,
request result, view and the Studio: the class, the data label and, where a model computed it, the
model's fidelity - "reduced-order computation; simulated data; model fidelity ReducedOrder". Other
modules keep their own fidelity words for their own work; where their results enter physical
computing they read as follows (`NUMERICAL_INTEGRITY.md` checks the models themselves):

| Module's word | Computing class | Data label |
|---|---|---|
| `metastructure::Fidelity` ReducedOrder, AnalyticalUnitCell | reduced-order | simulated |
| `metastructure::Fidelity` Modal | reduced-order (a few modes superposed) or simulated (a solver's eigenproblem), as the result's record states | simulated |
| `metastructure::Fidelity` FrequencyDomainSpatial, TransientSpatial, FullyCoupledMultiphysics | simulated | simulated |
| `optimization::Fidelity` Analytical, Reduced | reduced-order | simulated |
| `optimization::Fidelity` HighFidelity | simulated | simulated |
| `optimization::Fidelity` Experimental | physical (names its measurements) | imported or live experimental |
| `distributed::Fidelity` Analytical, ReducedOrder, Lumped | reduced-order | simulated |
| `distributed::Fidelity` FullWave | simulated | simulated |
| `distributed::Fidelity` Measured | physical (names its measurements) | imported or live experimental |
| `distributed::Fidelity` Descriptive | none: nothing is computed, and nothing is reported as computed | - |

## The models

| Model | Fidelity | What it represents | What it leaves out |
|---|---|---|---|
| `mechanical.lumped-network` | reduced order | masses, springs, dampers and mass-spring resonators (oscillators::Network); harmonic, transient, modes | distributed modes of the parts; nonlinearity of springs and dampers |
| `mechanical.nonlinear-network` | reduced order | polynomial springs (snap-through, hardening), hysteretic memory, Duffing-type chaos | distributed modes; rate dependence of the materials |
| `acoustic.helmholtz-network` | reduced order | cavities and necks small against the wavelength: inertances with end corrections, compliances, radiation and viscous resistances | higher cavity modes and the cavities' own inertia (their effect on RAPN-1's resonances is stated in `RAPN_1_FULL_WAVE.md`); mutual radiation of the mouths; thermal boundary layers; nonlinear jet losses; the frequency dependence of the resistances in transients (frozen at a reference frequency) |
| `acoustic.free-field` | frequency-domain spatial | point sources superposed in a free medium (acoustics::propagationMatrix) | scattering by any object, boundaries, source size and directivity |
| `acoustic.fdtd` | full wave | the same sources on a three-dimensional FDTD grid (the free field's independent check) | the grid's dispersion (cells per wavelength stated), absorbing-layer reflections |
| full-wave Helmholtz network | full wave | the network's own geometry as rigid walls in the FDTD grid, driven above a mouth on a rigid baffle; pistons as rigid disks of cells on a mass-spring-damper suspension (ADR-000332) | viscous and thermal losses (the solver is inviscid); staircased walls (reported per neck, cavity and piston disk); wall vibration; a baffle only as wide as the grid; a piston's stiffness set before the run (the field does not act back on the material) |
| readout | stated model | sensor gain, offset, noise, quantization, range, bandwidth, latency, jitter; calibration profiles | sensor nonlinearity beyond clipping; microphones' own acoustics |

## The full-wave check of RAPN-1

The lumped network and the full-wave model of the same geometry are compared at the cavities
(`RAPN_1_FULL_WAVE.md`): the resonances, the early cavity pressures, and the same comparison
against the lumped network of the grid's own neck sections and cavity volumes (which separates
the staircase from the lumped physics); two cell sizes give the grid uncertainty.

## The full-wave runs of PAPN-1

PAPN-1's own geometry, with its two pistons on their programmed suspensions, is computed in the full-wave
solver in the open and short states (REQ-CHAT-20261130-008, `PAPN_1_FULL_WAVE.md`). These are display
runs at 2 mm, not reference runs. The combining cavity c2 follows the lumped network to a relative RMS
of 2 %, and the ratio of its open to its short peak pressure (3.6) agrees to 0.3 %. Cavity c3, behind a
neck four cells across, is not resolved well enough on that grid to state an agreement.

The piston boundary itself was validated before any use (RES-FULLWAVE-020):
- against the plane-wave transmission of a piston in a duct and the ring frequency of a piston between
  two cavities;
- by its energy ledgers;
- CUDA against the CPU;
- across three grids.

## Operations by kind of computation (Prompt 37, section 23; REQ-CHAT-20261128-172)

| Operation | Physically modelled | Experimentally validated | Reduced-order | Digitally computed | Hybrid |
|---|---|---|---|---|---|
| weighted combination, cancellation, interference | yes: lumped networks, free field, FDTD check | no | lumped networks (free field: frequency-domain spatial) | the reference sum w_i v_i | - |
| frequency-selective filter, band separation | yes: lumped mechanical and Helmholtz networks, programmed networks | no | yes | the second-order band-pass reference | - |
| linear transform, phase shift, delay | yes | no | yes | the matrix applied numerically; the stated phase or delay | - |
| convolution | yes: the network's impulse response | no | yes | the digital convolution with the network's kernel | - |
| correlation | no physical correlator | no | - | - | yes: digital correlation of physical outputs |
| feature extraction | yes: the response's peaks and decays | no | yes | the model's eigenvalues as reference | - |
| threshold, hysteretic memory | yes: polynomial-spring networks, programmed through a material state (REQ-CHAT-20261128-169) | no | yes | the digital threshold and memory | - |
| amplitude-dependent response, nonlinear transfer (characterized, not operations) | yes: sweeps of polynomial-spring networks | no | yes | the Duffing harmonic balance as reference | - |
| material-state encoding | yes: the material stage | no | yes (material points) | the decoder inverts the stated law | - |
| programmed operations (any of the above on a programmed device) | yes: through the material state | no | yes (material points, quasi-static strips) | as the operation | - |
| adaptive reconfiguration (a controller selecting material states as the drive changes) | the network: yes, through the material states | no | the network | the sensing, tracking and selection | yes: labelled hybrid, its split stated |

No operation is experimentally validated: no measurement of a built network exists. Synthetic
acquisitions exercise the laboratory's methods and say so.

## The status of Prompt 37's completion criteria

| Criterion (section 25) | Status |
|---|---|
| a reusable physical computing architecture | met (Prompt 36 and the material layer) |
| encoding and decoding explicit and testable | met (including material-state encoding) |
| physical operations reuse existing simulation | met |
| resonator networks designed and evaluated as processing systems | met (lumped networks, the piston path) |
| field-programmable states alter supported behaviour | met (shunted strips: `examples/computing/programmable-*.resonant`, Demo T) |
| at least three operations demonstrated in PAPN-1 | met (REQ-CHAT-20261128-171, `PAPN_1.md`): band selection, cancellation and multi-channel features on four configurations of one programmed network, each through the whole chain from the control field to the error with its readout and manufacturing uncertainty; the material and the network coupled sequentially (quasi-static strips), stated |
| at least one material-state-dependent operation | met (Demo T's filter) |
| two physical configurations compared | met |
| digital references available, quantitatively compared | met |
| measurement noise and uncertainty represented | met (readouts, benchmarks, round trips) |
| energy and performance inside explicit boundaries | met (benchmarks) |
| Physical Computing Studio functional | met (REQ-CHAT-20261128-170) |
| Experimental Laboratory integration | met for programmed networks (synthetic and imported data; no hardware) |
| automation and MCP documented and tested | the API and Python: met; MCP: every request kind through `run_physical_computing`, the Studio's three methods not yet MCP tools |
| Demo T runs unattended with its manifest | met, on a two-cavity network, ending with PAPN-1's own geometry in the full-wave solver in two material states (REQ-CHAT-20261130-008); PAPN-1's operations are run by its study (`{"kind": "study", "study": "papn-1"}`), not by a demonstration |
| field-programmable computation and adaptation | met (REQ-CHAT-20261128-166): what the materials can change computed with ranges, the chain to the network response, operations profiled with calculated outcomes and a feasibility verdict, reproducible switching, adaptive runs labelled hybrid (`FIELD_PROGRAMMABLE_NETWORKS.md`, `ADAPTIVE_COMPUTING.md`); anisotropy and orientation changes are not supported by the implemented mechanisms |
| nonlinear programmable processing | met (REQ-CHAT-20261128-169): nonlinear networks characterized as processing systems on the existing dynamics (sweeps, jumps, hysteresis, the Duffing harmonic balance, transfer and operating range, coupled modes, coexistence, noise, sensitivity, chaos), a register stating which nonlinear operations are implemented, characterized or not supported, and a material state programming a bistable element's threshold (`NONLINEAR_COMPUTING.md`); only threshold and hysteretic memory are operations |

The milestone is therefore not complete; nothing above marks an unsupported operation complete.

## What is not claimed

- A computed transfer function or output is labelled computed and never presented as a measured
  one; a linear model is not the validation of a nonlinear operation; a reduced-order model lists
  what it omits; a material configuration the materials cannot produce is refused, not shown as
  realizable (`NUMERICAL_INTEGRITY.md`, the claims of a configuration's integrity).

- No result is a measurement of a built physical computer. Imported data are the file's
  statement; synthetic data verify methods.
- Speed and energy comparisons with digital systems are made only inside a stated system
  boundary with stated figures; a boundary with a missing figure gives no comparison.
- Gains in resonant systems are never energy gains: every harmonic run balances the supplied
  power against the dissipation, every transient keeps an energy ledger.
