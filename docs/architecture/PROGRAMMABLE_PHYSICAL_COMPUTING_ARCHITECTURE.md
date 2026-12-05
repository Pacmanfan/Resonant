# Programmable physical computing: audit, dependency map and architecture

**Status:** current (REQ-CHAT-20261128-163, RES-PHC-053..056, ADR-000259, ADR-000294; extended by REQ-CHAT-20261128-166, ADR-000314; REQ-CHAT-20261128-169, ADR-000318). Prompt 37, sections 1 and 2. It extends the physical computing architecture of
Prompt 36 (`PHYSICAL_COMPUTING_ARCHITECTURE.md`, REQ-CHAT-20261128-143..152) with the
field-programmable constitutive materials of `FPCM_ARCHITECTURE.md` (REQ-CHAT-20261128-153..162).
Nothing here is a second computing, material-state, solver, optimization or visualization system.

## 1. What exists

### 1.1 Physical computing (Prompt 36) - reused, extended

| Piece | Where | Status for Prompt 37 |
|---|---|---|
| Data model: task, representations, operations, devices, networks, channels, configurations, encodings, excitations, readouts, calibration, noise, uncertainty, references, benchmarks, validations; computation classes and data labels; computation records | `computing/PhysicalComputing.h`, `ComputingDesign.h` | reused; extended with the material configuration (section 3) |
| Catalog of kinds with status and stage | `computing/ComputingCatalog.h` | reused; new kinds marked specified until their stage executes them |
| Encodings and decoding, readout chain, calibration | `computing/Encoding.h`, `computing/Readout.h` | reused; material-state encoding added (REQ-CHAT-20261128-164) |
| Backends: lumped mechanical network, Helmholtz network, free field, FDTD check, nonlinear network | `coupling/ComputingBackends.h`, `ComputingNonlinear.h` | reused; programmed elements computed from the material state, a resonant piston path (REQ-CHAT-20261128-165) |
| Operations with digital references | `coupling/ComputingOperations.h`, `computing/References.h` | reused; H(w; q, c) of programmed networks with the material state in every report (REQ-CHAT-20261128-165) |
| Topologies, transitions, Prompt 35 configurations | `coupling/ComputingTopology.h` | reused |
| Benchmark, capacity, cost inside a boundary | `coupling/ComputingBenchmark.h` | reused; extended (REQ-CHAT-20261128-168: the references' provenance, equivalent boundaries, the dynamic range, programmed devices; the numerical integrity in `coupling/ComputingIntegrity.h`) |
| Studio, requests, views, API, MCP | `services/PhysicalComputingServices.cpp`, `app/PhysicalComputing*`, `coupling/ComputingStudio.h` | extended (REQ-CHAT-20261128-170, ADR-000304): the Studio's modules A..K over one design, programmed requests through the project's materials, the kinds program, transfer, encode, material-encoding, reference and decode, views by stage, design edits, export, laboratory experiments, provenance |
| RAPN-1 study, its full-wave check, Demo R | `coupling/ComputingReferenceStudy.h`, `ComputingFullWave.h` | extended (REQ-CHAT-20261128-171, ADR-000331): PAPN-1's study `runPapnStudy` beside RAPN-1's, composing program, operation, benchmark, operation-profile and switching with the measurement through the readout (`docs/computing/PAPN_1.md`); Demo T (REQ-CHAT-20261128-172) is built on a two-cavity programmable network of its own |
| Laboratory experiments | `coupling/ComputingExperiment.h` | extended (REQ-CHAT-20261128-172, ADR-000307): programmed networks predicted, acquired and identified through the materials; material parameters estimated; calibrations applied as new revisions |
| Field-programmable networks, programmable operations, adaptation | `coupling/ComputingReconfiguration.h`, `coupling/ComputingAdaptive.h` | added (REQ-CHAT-20261128-166, ADR-000314): what the materials can change, the chain to the network response, operation profiles with calculated outcomes and feasibility, reproducible switching, adaptive runs with the tracker and sensors (hybrid) |

### 1.2 Field-programmable constitutive materials - reused without modification

| Piece | Where | Use |
|---|---|---|
| Field-responsive material (reference to a library material, mechanism, state variables, controls, transition law, envelope, calibration), electrodes, channels, programmable regions with addressable cells, state snapshots (commanded, actual, measured) bound to the material's revision | `fpcm/FieldProgrammableMaterial.h` (project extension `fpcm`) | the material configuration of a computing device refers to these by id and revision; it never copies their properties |
| Mechanisms catalogue: `piezoelectric.induced-strain` and `piezoelectric.shunt-stiffness` implemented, the others interfaces | `fpcm/Mechanisms.h`, `coupling/FpcmMechanisms.h` | the constitutive stage of a programmable element: the effective modulus Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)) and the loss factor of a shunted strip, the prestress of a restrained layer |
| Electrostatics of a region (solved potential, fringing) | `coupling/FpcmElectrostatics.h` | the field a cell sees, instead of V / t, where the region has it |
| Switching (drive circuit, energy of a step and a cycle), envelope classification, uncertainty propagation | `coupling/FpcmSwitching.h` | the transition of a material state and its control energy |

### 1.3 Other infrastructure - reused

| Piece | Where | Use |
|---|---|---|
| Programmable structures, connections, configurations, transitions, gain-scheduled control, reconfigurable waveguide networks | `programmable/`, `coupling/Programmable*.h` | configuration switching (already mapped in Prompt 36), plane-wave duct networks |
| Metamaterial unit cells, dispersion | `metastructure/` | dispersion of periodic programmable cells (stated as infinite periodic approximations) |
| Coupled oscillators, modes, transfer matrices | `oscillators/` | the lumped networks |
| Acoustic free field, Helmholtz resonators, ducts, FDTD | `acoustics/`, `manipulators/Helmholtz.h`, `fdtd/` | acoustic computation and its full-wave check |
| Plates, piezoelectric solids | `mechanics/` | strips and plates of programmable elements |
| Adaptive systems: trackers, controllers, actuators, loops | `control/`, `coupling/Adaptive*.h` | adaptive reconfiguration (REQ-CHAT-20261128-166: the sensor and the tracker reused in `coupling/ComputingAdaptive`) |
| Optimization: design evaluators (domain adapters), algorithms, robust and multi-fidelity, sensitivity | `optimization/` | inverse design of physical computation through a computing adapter (REQ-CHAT-20261128-167) |
| Laboratory: imports, processing, comparison, calibration, validation | `laboratory/`, `coupling/Laboratory*.h` | measured programmable networks (REQ-CHAT-20261128-172) |
| Visualization engine, viewport field layer, Demo Studio | `visualization/`, `render/`, `app/Demo*` | Demo T (REQ-CHAT-20261128-172) |
| Automation and MCP | `proto/resonant/v1/computing/`, `python/resonant_api/mcp.py` | new requests through the existing service |

## 2. Dependency map

```text
fpcm (data: materials, regions, channels, snapshots)          computing (data: designs, catalog)
        |                                                              |
coupling/FpcmMechanisms  FpcmSwitching  FpcmElectrostatics             |
        |  (control -> state -> constitutive)                          |
        +--------------------> coupling/ComputingProgrammable <--------+
                                   (element parameters from the constitutive response)
                                            |
                         coupling/ComputingBackends (oscillators, Helmholtz, free field, FDTD)
                                            |
           ComputingOperations / Benchmark / Topology / Nonlinear / Experiment / FullWave
                                            |
              services/PhysicalComputingServices  ->  automation API, MCP, Studio, Demo Studio
                                            |
                         optimization (a computing design evaluator, REQ-CHAT-20261128-167)
```

The data modules (`computing`, `fpcm`) hold no physics (the layering rule); every equation is in
the domains and their adapters in `coupling`.

## 3. Which operations the existing models represent

| Operation | Existing physical model | Programmable through | New model needed |
|---|---|---|---|
| Weighted combination, cancellation (interference) | free-field superposition, Helmholtz network | source phases, a programmable path's stiffness or compliance | no |
| Frequency-selective filtering, band separation | lumped mechanical and Helmholtz networks | an element's stiffness (shunted piezoelectric strips), the suspension of a resonant piston between cavities | the programmed elements and the piston path (REQ-CHAT-20261128-165) |
| Linear transform, phase shift, delay | the same networks, free-field paths | as above | no |
| Convolution | the network's impulse response | as above | no |
| Correlation | digital analysis of physical outputs (hybrid) | - | no physical correlator is claimed |
| Feature extraction | resonances, ratios, decay | the material state moves the features | no |
| Threshold, hysteretic memory | polynomial-spring nonlinear network | a shunt changes the linear stiffness of a bistable element | no: programmed strips in parallel with the element (REQ-CHAT-20261128-169, `coupling/ComputingNonlinearResponse` characterizes it) |
| Material-state encoding | the FPCM state and its transition | control channels | REQ-CHAT-20261128-164 |
| Anisotropy, orientation, magnetostriction, dielectric elastomers, phase change | interfaces only in the FPCM catalogue | - | not implemented: refused, never approximated |

## 4. The layers (Prompt 37, section 2)

| Prompt 37 layer | Where it lives |
|---|---|
| 1 computational task | `ComputingTask` |
| 2 information representation | `InformationRepresentation` |
| 3 input encoding | `InformationEncoding` |
| 4 physical computational architecture | `PhysicalComputingDevice`, `PhysicalNetwork` |
| 5 material and structural configuration | `Configuration` with its material states (section 5) |
| 6 physical excitation | `ExcitationProtocol` |
| 7 propagation and interaction | the backends |
| 8 measurement and readout | `Readout`, `Sensor` |
| 9 output decoding | the encodings' decoders (versioned) |
| 10 digital reference | `DigitalReference`, `computing/References` |
| 11 performance and reliability | `BenchmarkDefinition`, the benchmark |
| 12 experimental validation | `ValidationRecord`, the laboratory |

## 5. The material configuration

A device names the programmable elements of its network: each binds one parameter of a node or a
coupling (a stiffness, a compliance) to a cell of a programmable region of the project's `fpcm`
workspace, with the geometry that turns the cell's constitutive response into that parameter (an
axially loaded strip: k = n Y_eff A / L). A configuration states the material state of each region
it uses: the control values of its channels (and a shunt where the mechanism takes one), or a
state snapshot of the workspace. The mapping

    control input -> material state -> constitutive response -> element parameter -> network response

is computed stage by stage (REQ-CHAT-20261128-165; the chain report with the network-response stage, REQ-CHAT-20261128-166) and every stage is reported; a configuration never states a
transfer function. The references carry the material's revision: a changed material makes the
configuration stale, and it is said.

## 6. Section to request

| Section of Prompt 37 | Request |
|---|---|
| 1 reconnaissance, 2 foundational architecture | REQ-CHAT-20261128-163 |
| 3 information encoding (material-state encoding), 9 readout | REQ-CHAT-20261128-164 |
| 4 interference, 6 resonator networks (with the programmed elements), 7 operation library | REQ-CHAT-20261128-165 |
| 5 field-programmable networks, 10 programmable operations, 12 adaptation | REQ-CHAT-20261128-166 |
| 11 inverse design (the adapter `computing.inverse-design`, `docs/computing/INVERSE_DESIGN.md`) | REQ-CHAT-20261128-167 |
| 13 benchmarking, 14 noise and capacity, 21 numerical integrity | REQ-CHAT-20261128-168 |
| 8 nonlinear processing | REQ-CHAT-20261128-169 |
| 15 Studio, 16 visualization, 20 automation | REQ-CHAT-20261128-170 |
| 18 PAPN-1 (`docs/computing/PAPN_1.md`) | REQ-CHAT-20261128-171 |
| 17 laboratory, 19 Demo T, 22-25 testing, documentation, completion | REQ-CHAT-20261128-172 |

## 7. Limits

Only the implemented FPCM mechanisms program a network: a shunted or a driven piezoelectric
layer. Every other mechanism of the catalogue is an interface and a configuration that needs it
is refused. Nothing here is a measurement of built hardware.
