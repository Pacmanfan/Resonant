# Implementation Status

What Resonant can actually do today. Each line is in exactly one of these
states:

* **Tested** — implemented and covered by automated tests that pass.
* **Untested** — implemented, exercised by hand, not covered by an automated test.
* **Partial** — some of it works; what is missing is stated.
* **Missing** — not implemented.
* **Deferred** — deliberately left to a later milestone, with the reason.

Milestones and the requests that deliver them are in
`docs/architecture/roadmap.md`. Last updated for REQ-CHAT-20261128-011.

## Five categories (Prompt 27, Part XII)

Every capability is in one of five categories. The states above map onto them:

| Category | States | Rule |
|---|---|---|
| 1. Implemented and verified | Tested, with an independent reference (`docs/verification/REFERENCE_RESULTS.md`) | a solver's result is compared with a closed form, a benchmark or a second method |
| 2. Implemented with limitations | Tested or Partial, with the limitation in the notes | the limitation is stated where the result is shown |
| 3. Architecturally prepared, not implemented | Partial or Missing, where an interface, a record or a refusal exists but no physics | never described as working; refused with the reason when used |
| 4. Dependent on unavailable external software | Partial, with the software named | runs only when the software is found; nothing is installed for it |
| 5. Not supported | Missing or Deferred | stated, not hidden |

Architectural preparation is never described as completed scientific functionality.

### Milestone 27 capabilities by category

| Capability | Category | Notes |
|---|---|---|
| Layered 3D solids, explicit interfaces, 3D conduction (ADR-000232) | 1 | Lamé, Timoshenko, logarithmic conduction |
| Piezoelectric continuum, thermoelectric couple, single-diode cell (ADR-000233) | 1 | uniform-field, constant-property, Lambert-W closed forms |
| Magnetostrictive rod and coil | 2 | verified against a time integration and closed forms; linear about the bias; no hysteresis, saturation or eddy currents |
| Tensor material fields, microstructure statistics (ADR-000234) | 1 | fields read by the 3D solids |
| Atomistic bridge: in-house static lattice and NVE dynamics | 2 | Lennard-Jones only; NVE with equipartition and dt^2 drift |
| LAMMPS and GROMACS adapters | 4 | decks written and parsed; run only when the engine is found; none is installed |
| Built-in automation server, one dispatch path (ADR-000235) | 1 | verified in the package and on clean machines |
| C++ gRPC transport | 5 | dropped by the owner; the grpcio bridge is an optional gateway |
| Manufacturing-aware, multi-objective design (ADR-000236) | 2 | process windows and tolerances; no process simulation |
| 3D material view, STEP / STL export, Matter editor (ADR-000237) | 2 | faceted STEP checked structurally (no STEP reader installed); the magnetic field is refused |
| Laboratory in every measurement domain, energy by domain (ADR-000238) | 2 | magnetic and optical models are standalone devices; no optical spectra, no flux-density model |
| Linux ZIP verified on clean machines (ADR-000239) | 2 | x86-64, glibc 2.38+; no real GPU desktop or native Wayland tested |
| Independent references, dimensional and conservation checks (ADR-000240) | 1 | 71 entries; one stated gap |
| Thermal conductivity as a function of temperature in the coupled engine | 2 | experimental: evaluated, no independent coupled reference |
| Planned couplings (acoustic pressure on structures, Lorentz force, radiation pressure, magnetic loss, piezoelectric in the engine, fluid-structure) | 3 | registered and refused by validation |
| Material-state models marked not implemented (fracture propagation, fatigue, finite-strain plasticity, hyperelasticity, nonlinear dielectrics, nonlinear optics and acoustics, chemistry) | 3 | model cards only; refused |
| Flagship scenarios (electric bell, metamaterial, pendulum) and the recording infrastructure | 3 / 1 | scenarios prepared and checked, not built; captions, exports and frames verified |
| A timeline playing transients with their plots; scene animation | 3 | planned (Prompts 28-29) |
| A ledger for full-wave fields | 3 | planned |
| Hardware outputs, SDR device modules, real GPU drivers | 4 | null device and discovery only; containers use software rendering |
| Bayesian calibration, NetCDF / TDMS / image imports, Windows and macOS packages, glibc below 2.38 | 5 | not supported |

## Application foundation (V0.1) — `docs/requirements/application_foundation.md`

| Capability | State | Notes |
|---|---|---|
| Build with CMake (Debug, Release) | Tested | suite `cmake` builds the tree and runs CTest |
| Build with qmake | Tested | the development-control system's build |
| Core library independent of Qt and OpenGL | Tested | suite `layering` |
| Main window, menus, toolbars, dockable panels | Tested | every action is connected |
| Workspace layout, view options and display unit persist | Tested | |
| 3D viewport, OpenGL 4.5 Core | Tested | offscreen pixel tests and the real window on Mesa llvmpipe (software renderer); not yet run on a hardware GPU driver |
| Camera orbit, pan, zoom, frame, standard views | Tested | |
| Ground grid and axes | Tested | the grid spacing follows the camera distance |
| Lit geometry, selection highlight | Tested | one headlight plus ambient; no shadows, no material colours |
| Selection by clicking in the viewport | Tested | CPU ray cast against display meshes |
| Message instead of a silent fallback when OpenGL 4.5 is unavailable | Untested | the code path exists; no machine without OpenGL 4.5 was available to run it |
| Scene graph: ids, names, types, transforms, visibility, hierarchy | Tested | |
| Primitives: box, sphere, cylinder, cone, plane, disc, ellipsoid | Tested | parameters validated; display meshes checked against areas and bounds |
| Create, select, rename, hide/show, duplicate, delete | Tested | |
| Move, rotate, scale | Tested | numerically in the Properties panel only |
| Move, rotate, scale by dragging handles in the viewport | Missing | |
| Groups; moving an object to the top level | Tested | |
| Moving an object into a group from the user interface | Missing | the command exists and is tested; there is no menu entry or drag-and-drop for it yet |
| Undo / redo of every scene and material edit | Tested | |
| SI units internally; display length unit m / cm / mm / in; angles in degrees | Tested | |
| Material model: per-domain property sets, provenance, validity range, frequency tables | Tested | |
| Example material library (eighteen materials) | Tested | every value is illustrative, not authoritative |
| Material browser / editor, assignment to objects | Tested | frequency tables can be stored and loaded but not edited in the dialog |
| Editing temperature validity ranges and frequency tables in the dialog | Missing | |
| Project save / load (JSON), Save As, New | Tested | atomic save |
| Validation of project files, clear errors, current project kept on failure | Tested | |
| Unsaved-changes detection and prompt | Tested | |
| Schema version check, migration chain, refusal of newer files | Tested | no migration step exists yet because format 1 is the first |
| External / binary assets beside the project file | Deferred | no large data exists before the simulation milestones; the format reserves `extensions` and a later version adds referenced binary files |
| Simulation configuration and result-metadata records | Tested | data structures only; no solver uses them yet |
| Background jobs: states, progress, cancellation | Tested | listeners hear each job's changes in order; waiting returns after they were told (ADR-000231; the flaky cancellation test fixed); a removed listener is never called again once `removeListener()` returns, so its owner may then be destroyed (ADR-000295; the intermittent heap corruption of the core tests under load fixed). The event bus and the log sinks do not wait for a call in progress yet (REQ-AUTO-20261202-001) |
| Demonstrator job | Tested | performs no calculation; it only exercises the job system |
| Structured logging, Console panel, Diagnostics panel | Tested | |
| Example project `examples/foundation/primitives.resonant` | Tested | loaded by a test |

## Acoustic engine — `docs/requirements/acoustics.md`, `docs/acoustics/`

| Capability | State | Notes |
|---|---|---|
| Acoustic emitter object (frequency, amplitude, phase, delay, directivity, active, radius) | Tested | radiates along local +Z |
| Directivity: omnidirectional, cardioid family, baffled circular piston | Tested | the piston pattern is a far-field formula used at all distances |
| Measured transducer response, phase response, impedance, calibration | Missing | an emitter can be marked as a physical transducer and name a profile; nothing is modelled from it |
| Waveform other than a sinusoid | Missing | the field is a single-frequency harmonic solution; the waveform field is a label |
| Arrays: linear, planar, circular, cylindrical, spherical, custom | Tested | spherical is a full-sphere Fibonacci lattice |
| Per-element overrides that survive layout changes | Tested | keyed by element index |
| Selecting one array element in the viewport | Missing | elements are edited in the array editor's table (first 512) |
| Propagation medium: ideal-gas air, nominal water, custom | Tested | temperature dependence for air only; attenuation is one user-entered coefficient |
| Analytical free-field propagation, superposition | Tested | see `docs/acoustics/ACOUSTIC_VALIDATION.md` |
| Reflection, transmission, refraction, diffraction, scattering | Missing | objects do not affect the field; every result states this |
| Pressure, magnitude, phase, RMS, SPL | Tested | |
| Active intensity from particle velocity | Tested | exact for omnidirectional sources, approximate with directivity (flagged) |
| Focusing by phase and by true time delay; tapers | Tested | |
| Target points, weights, suppression | Tested | |
| Line, plane, surface, volume targets | Partial | stored in the data model; no solver uses them, and they are reported as unused |
| Inverse design for multiple point targets (regularized least squares) | Tested | amplitude and phase control at one frequency |
| Phase-only inverse design | Missing | |
| Field regions: planes XY / XZ / YZ, rotated planes, volumes | Tested | |
| Preflight estimate, memory limit, resolution warnings | Tested | |
| Multi-threaded, cancellable field job with progress | Tested | |
| Field maps and volume slices: magnitude, phase, instantaneous, relative intensity | Tested | |
| Animation of instantaneous pressure from the stored field | Tested | |
| Isosurfaces, volume rendering | Missing | |
| Colour scale: normalized or absolute, stated in words | Tested | no colour-bar legend is drawn in the viewport yet |
| Field analysis panel, probes, CSV / JSON export | Tested | |
| Result metadata, results as snapshots, several results per session | Tested | |
| Side-by-side or difference view of two results | Missing | results are compared by switching between them |
| Saving sampled fields in the project | Deferred | the project stores configuration and run records; fields are recomputed (binary storage comes with the numerical-solver milestone) |
| Example projects A to D | Tested | |

## Not part of any completed milestone

| Capability | State | Notes |
|---|---|---|
| Geometry import from CAD or mesh files | Missing | no request covers it yet; it is part of V1 (RES-PRODUCT-015) |
| Windows and macOS builds | Untested | nothing platform-specific is used on purpose, but only Linux has been built and run |
| Binary installer / distribution package | Tested | the self-contained Linux ZIP (REQ-CHAT-20261126-013, ADR-000218, `docs/release/LINUX_ZIP_DISTRIBUTION.md`); `make install` / `cmake --install` as before; no installer for other systems |

(Full-wave acoustics, wave manipulators, hardware and measurements, optimization,
Python scripting, the help system and demonstrations were delivered by the
milestones below.)

## Passive wave manipulation — `docs/requirements/wave_manipulators.md`, `docs/manipulators/`

| Capability | State | Notes |
|---|---|---|
| Manipulator object: category, boundary condition, intended focus and source, notes | Tested | undoable, saved in the project |
| Reflector geometry: parabolic, elliptical, spherical, cylindrical trough, flat | Tested | generated from the equations; characteristic points shown |
| Freeform reflectors, extruded 2D ellipse | Missing | |
| Lens geometry (spherical surfaces) | Tested | geometry only in simulations |
| Lens estimate: acoustic refractive index, thick-lens focal length, interface transmission | Tested | paraxial, fluid-like lens; an estimate, not a field result |
| Field through a lens | Missing | needs a full-wave solver (request 005) |
| Waveguide geometry (circular straight / tapered, rectangular) and cut-off estimates | Tested | rigid walls; entry cross-section only for a taper |
| Curved or branching waveguides; field inside a waveguide | Missing | |
| Cavity geometry (box, cylinder, sphere) and resonance estimates; Helmholtz and quarter-wave formulas | Tested | rigid, lossless; the two resonator formulas are functions without a geometry kind |
| Cavity mode shapes, frequency response | Missing | |
| Slit plate | Tested | geometry only; no diffraction field |
| Periodic, layered, metamaterial structures | Missing | |
| Reflector field model (Kirchhoff approximation), four boundary behaviours | Tested | one reflection; no mutual shadowing; not full-wave; validated against closed-form limits only |
| Particle velocity and intensity with the reflector model | Missing | shown as not calculated |
| Surface resolution setting, preflight with surface elements, convergence | Tested | |
| Ray paths for the selected reflector | Tested | geometric aid only |
| Focus metrics: peak, location, widths, displacement, sidelobe ratio, focal gain | Tested | energy-based efficiency is not reported |
| Result comparison table | Tested | results of the current session |
| Hybrid focusing (phase) and inverse design with the reflector model | Tested | time-delay focusing compensates direct paths only, and says so |
| Geometry optimization interfaces; one-parameter reflector optimization in the editor | Tested | local search; general framework is request 009 |
| Manufacturing constraint checks | Tested | wall thickness, largest dimension, curvature radius, feature size; in the core, used by the optimizer; no editor for them |
| Example projects A to E in `examples/manipulators` | Tested | |

## Full-wave acoustic simulation — `docs/requirements/full_wave_acoustics.md`, `docs/advanced_acoustics/`

| Capability | State | Notes |
|---|---|---|
| Solver registry: declared capabilities and limitations of the three acoustic solvers | Tested | |
| Assessment of what each solver would leave out; no automatic selection | Tested | shown in the Full-Wave Solver panel |
| FDTD, 2D | Tested | staggered grid, second order; validated against closed forms |
| FDTD, 3D | Partial | implemented; validated for a point source in open space (amplitude, spreading, phase), by a 3D example and, with layered fluid materials, against the exact series of a monopole behind a layered sphere (within 1.2 % at ten cells per wavelength for a sphere three quarters of a wavelength in radius, RES-LWE-013). Rigid and pressure-release bodies and the reflecting boundary kinds are tested in 2D only |
| Snapshot stride, per-cell field statistics (peak pressure, exposure), a fixed cell size (RES-FULLWAVE-019) | Tested | off by default; older projects are written unchanged |
| Courant stability check before execution; failed run on a non-finite field | Tested | |
| Cells per wavelength and time-step fraction as settings; never lowered automatically | Tested | |
| Preflight: grid, time step, duration, resolution, dispersion error, memory, work, time estimate, objects, warnings | Tested | the time estimate is rough |
| Domain faces: rigid, pressure release, impedance, absorbing | Tested | one kind for all faces in the panel; per face in the core |
| Periodic and symmetry boundaries | Missing | a rigid wall is the symmetry plane of an even field |
| Absorbing layers (split-field PML), configurable thickness | Tested | below 0.2 % reflection at normal incidence with 12 cells; long runs with layers not tested |
| Per-cell density, speed of sound, attenuation; interfaces | Tested | reflection, transmission, speed, refraction, attenuation against closed forms |
| Solids as elastic bodies (shear waves) | Missing | solids are fluids with their density and speed of sound |
| Frequency-dependent attenuation, dispersion, anisotropy | Missing | |
| Moving media, flow, continuous property gradients | Missing | layered media can be built from objects |
| Simulation geometry from each geometry kind's definition | Tested | stepped at the cell size; thin shells thickened with a note |
| Mesh generation, refinement, mesh-quality tools; Gmsh | Missing | the solver uses a uniform grid |
| Signals: continuous, tone burst, Gaussian pulse, Ricker, sweep | Tested | one kind per run |
| Sampled signal | Partial | core and project file; no editor in the panel |
| True time delay of emitters | Tested | |
| Emitter directivity in full-wave runs | Missing | every emitter is a monopole; stated in the result |
| Recording: probe signals, snapshots, steady-state field, energy | Tested | |
| Particle-velocity fields, intensity, region-of-interest storage, full field histories | Missing | velocity is solver state but is not recorded |
| HDF5 or other binary result files; checkpointing and resumption | Missing | results live in memory for the session; probe signals export as CSV |
| Spectra of probe signals with resolution, window, aliasing limit | Tested | own radix-2 FFT |
| Resonance identification from response peaks | Tested | labelled as response peaks |
| Eigenmode analysis, mode shapes | Missing | |
| Steady-state field as an ordinary result: display, metrics, comparison, run record | Tested | |
| Recorded instants shown in the viewport as instantaneous pressure | Tested | slider in the Time Signals tab |
| Plots: pressure over time, spectrum magnitude and phase, energy over time | Tested | one curve at a time |
| Isosurfaces, volume rendering, arbitrary cross-sections, probe-to-probe comparison plots | Missing | |
| Background job with progress and cancellation; memory and work limits | Tested | |
| Threads, SIMD, GPU backends; backend selection | Partial | threads (bit-identical, 1.9x); optional CUDA backend implemented, not yet validated on a GPU (see Compute backends) |
| FEM, BEM, angular spectrum, pseudospectral solvers | Missing | |
| Nonlinear, thermoviscous, streaming, cavitation effects | Missing | requirements for each are listed in `ADVANCED_ACOUSTICS.md` |
| Example projects A (2D, 3D), B to G in `examples/advanced_acoustics` | Tested | |

## Mechanical waves and structural vibration — `docs/requirements/mechanics.md`, `docs/mechanics/`

| Capability | State | Notes |
|---|---|---|
| Separate mechanical module; signals shared through `src/core/dsp`; coupling module | Tested | |
| Isotropic elastic materials (E, nu, rho, loss factor) with derived constants | Tested | anisotropic and frequency-dependent library data: Missing; plastic, damaging and viscoelastic states: see Dynamic material state |
| Material library: stainless steel, brass, titanium, ABS, PLA, nylon, polycarbonate, alumina added | Tested | illustrative values; composites not included (need orthotropy) |
| Structural idealization chosen by the user, explained, with warnings | Tested | boxes, cylinders, planes, horns, periodic rods; other geometry refused |
| Euler-Bernoulli 3D frame element | Tested | shear deformation and rotary inertia neglected (stated) |
| Kirchhoff plate (ACM rectangle) | Tested | out-of-plane bending only; thin plates |
| Pre-tensioned membrane | Tested | frequencies validated; no stress |
| Trilinear hexahedral solid | Partial | exact in tension; too stiff in bending unless finely meshed (measured and stated) |
| Shells, multi-member frames, trusses, layered and composite structures | Missing | |
| Mesh generation for arbitrary geometry; Gmsh | Missing | structured meshes only |
| Static analysis with stresses | Tested | beam, plate, solid; refuses structures that are not held |
| Modal analysis: frequencies, shapes, effective mass, residuals | Tested | dense and shift-invert Lanczos; deflated restarts return every member of a degenerate cluster within the count (rigid-body modes, symmetric pairs; REQ-CHAT-20261130-021), at the cost of at least one more Lanczos run per solve |
| Harmonic analysis: direct and modal superposition, Rayleigh / loss factor / modal damping | Tested | |
| Transient analysis: Newmark, actuator signals and delays, sensors, snapshots, energy | Tested | stress and strain histories not recorded |
| Actuator, sensor, vibration-target objects; property editor; markers | Tested | prescribed displacement / velocity and physical actuator response models: Missing |
| Deformed display with separate visual magnification, outline, animation, colour by quantity | Tested | strain not displayed |
| Frequency-response plots with mode markers; transient plots; mode table | Tested | |
| Measured frequency responses from CSV, stored and compared | Tested | no hardware acquisition |
| Vibration targeting (actuator inputs by regularized least squares), applied undoably | Tested | structural parameter optimization: request 009 |
| Horn geometry (conical, exponential, stepped) | Tested | analysed as a member of varying section |
| Layered 3D solids: 20-node hexahedra on plane, cylindrical, spherical or revolved surfaces; isotropic, orthotropic, graded layers; varying thickness (RES-MECH-019) | Tested | linear, small displacements; at most 60000 elements |
| Interfaces in 3D: perfect bonding (declared), springs, sliding, Coulomb contact (Newton), debonded regions, initiation index (RES-MECH-020) | Tested | no damage evolution or cohesive zones; no contact in debonded regions; holonomic friction |
| 3D steady conduction with contact resistances (RES-MECH-021) | Tested | isotropic layers, no radiation |
| Architected-matter stacks as 3D bodies: `layered-solid`, `layered-solid-thermal`, the Matter panel and service (RES-MECH-022) | Tested | surface, supports and loads from the options; in-plane orthotropic sets refused |
| Periodic rod: longitudinal Bloch band structure, stop bands, finite-rod attenuation | Tested | 2D/3D phononic crystals, locally resonant metamaterials: Missing |
| One-way sound radiation from plates and membranes (Rayleigh) | Tested | two-way fluid-structure interaction: Missing |
| Threads, SIMD, GPU backends | Missing | single-threaded sparse direct solvers (not accelerated by decision: ADR-000212) |
| Example projects A to H in `examples/mechanics` | Tested | |

## Electromagnetic waves, antennas and RF — `docs/requirements/electromagnetics.md`, `docs/electromagnetics/`

| Capability | State | Notes |
|---|---|---|
| Separate electromagnetic module; conventions `e^{+jωt}`, peak phasors, SI | Tested | |
| Electromagnetic materials: er, mur, sigma, loss tangent, classification, skin depth | Tested | example values illustrative; dispersive models (Debye, Drude, Lorentz) Missing |
| Ideal sources: electric dipole, magnetic dipole, plane wave | Tested | |
| Antennas: dipole, monopole (infinite ground), small loop — analytical | Tested | thin-wire, assumed current; moment-method wire solver Missing |
| Antennas: patch, horn, helix — design estimates only | Partial | no field, pattern or impedance calculated |
| Feed impedance (induced EMF), matching, sweeps, VSWR, return loss | Tested | |
| Directivity, radiation efficiency (conductor loss), gain, realized gain | Tested | dielectric and ground losses Missing |
| Patterns: 2D cuts and 3D surface | Tested | |
| Exact near fields, probes, fields on regions, far-field distance | Tested | |
| Arrays: linear, planar, circular, custom; per-element overrides; markers | Tested | mutual coupling Missing (stated everywhere) |
| Array factor analysis, phase / true-time-delay steering, squint | Tested | |
| Grating-lobe prediction and warnings | Tested | regular lattices; other layouts via near-equal maxima |
| Dolph-Chebyshev tapers; least-squares beam and null synthesis | Tested | |
| Lines: coax, microstrip, stripline, CPW; loaded lines, transformers, L-networks, losses | Tested | |
| Guides and cavities: modes, propagation, TE10 field; guide objects | Tested | waveguide fields other than TE10 Missing |
| Yee FDTD full-wave solver (2D TM, 3D; PML; PEC; materials; thin wires) | Tested | validated against series solutions with refinement |
| Full-wave setup from a scene: dipoles, monopoles, current elements, bodies | Tested | loops, patches, horns, helices, plane waves, arrays not represented |
| Field display: components, magnitude / phase / instantaneous / dB, normalized or absolute | Tested | the viewport shows one field at a time |
| Touchstone one-port import and export; measured vs calculated | Tested | multi-port Missing; no instrument control |
| Reproducibility metadata and run records | Tested | fields kept in memory, not in the project file |
| Electromagnetic optimization | Partial | synthesis, tapers, resonant length, matching; general optimization: request 009 |
| Threads, SIMD, GPU backends | Partial | Yee solver, analytical fields and patterns threaded (bit-identical, Yee 4.4x); optional CUDA Yee backend implemented, not yet validated on a GPU |
| Example projects A to G in `examples/electromagnetics` | Tested | |

## Compute backends — `docs/requirements/compute.md`, `docs/compute/`

| Capability | State | Notes |
|---|---|---|
| `src/core/compute`: thread pool, compute options, capability detection | Tested | chunked scheduling for hybrid CPUs |
| Threaded acoustic FDTD and Yee solvers, bit-identical to one thread | Tested | 1.9x and 4.4x on 16 threads (memory bandwidth limits the acoustic solver) |
| Threaded analytical EM fields and pattern sampling | Tested | bit-identical |
| CUDA backend for both full-wave solvers (double precision, no FMA) | Partial | implemented and compiled (sm_75..sm_120 + PTX); GPU comparison tests skipped here because the GPU's memory was taken by another program: NOT validated yet |
| Backend choice in the panels, plan "Runs on", refusal without a usable device, backend in results | Tested | never a silent fall-back |
| VOLK vector kernels with plain fallbacks | Tested | used for field display magnitudes and complex field components |
| Optional VOLK / CUDA in CMake and qmake; static CUDA runtime | Tested | builds without either work (stubs) |
| Compute capabilities in Diagnostics and the startup log | Tested | |
| Benchmark in the perf lane | Tested | figures in `docs/compute/ACCELERATION_AUDIT.md` |
| Vendor-neutral GPU backend; single precision on the GPU | Missing | the stepper interface allows them |
| Mechanics solvers accelerated | Missing | by decision (ADR-000212) |

## Experimental hardware, measurement and calibration — `docs/requirements/experiments.md`, `docs/experiments/`

| Capability | State | Notes |
|---|---|---|
| Domain-independent experiment framework; drivers in `resonant_hardware`; layering rules | Tested | `tools/check_layering.py` |
| Experiment definition, templates (10), validation without hardware, persistence in the project | Tested | run-time states not saved |
| Hardware abstraction, capabilities, statuses, asynchronous discovery | Tested | |
| Simulated instruments (audio interface, vibration DAQ, RF receiver, signal generator, VNA, positioner) with fault injection | Tested | data marked generated, not measured |
| Asynchronous acquisition: bounded queue, backpressure, gaps as NaN, clipping, timestamps, device errors, live view | Tested | |
| Measurement records and the HDF5 / binary store next to the project (exclusive, read-only) | Tested | HDF5 1.10 here |
| Calibration records, append-only library, frequency-dependent application, procedures | Tested | calibrator, comparison, channel-to-channel, actuator, ultrasonic and RF arrays |
| Processing: 17 explicit operations, deterministic ids, reproduction from archives | Tested | Welch, H1 with coherence, filters, resampling, delay |
| Spatial scans and plane reconstruction with coverage flags | Tested | inverse-distance weighting only |
| Comparison with simulation (generic and per domain) | Tested | acoustic free field, antenna S11, modes, patterns; relative only on request |
| Uncertainty budgets carried through calibration and processing | Tested | uncorrelated components only |
| Execution engine (13 steps, states), background job, cancellation | Tested | |
| Output authorization, safety limits, latched emergency stop | Tested | never saved; checked per output block |
| HTML reports, experiment archives | Tested | |
| Acoustic, mechanical and RF workflows; N-port Touchstone 1.1 / 2.0 | Tested | on simulated devices |
| ALSA capture and playback | Partial | tested on the ALSA `null` device only; no physical interface was used |
| SoapySDR | Partial | discovery and capabilities; streaming not implemented (no SDR to test) |
| Experimental Hardware dock, Experiments menu, viewport markers, `--run-experiment` / `--authorize-output` | Tested | |
| Level triggering; motorized positioners other than the simulated one; SCPI / VISA, UHD, libiio, PortAudio drivers | Missing | the abstraction admits them (ADR-000213) |
| Correlated uncertainty, Monte Carlo propagation | Missing | |

## Optimization, inverse design and automated engineering — `docs/requirements/optimization.md`, `docs/optimization/`

| Capability | State | Notes |
|---|---|---|
| Domain-independent framework (problems, variables, objectives, constraints, runs, candidates); adapters registered in `coupling`; layering rule | Tested | `tools/check_layering.py` |
| Design variables: continuous, stepped, integer, categorical; locks, activation, groups; derived variables by expression | Tested | expressions have no units |
| Objectives (minimize, maximize, target, thresholds) with normalization; documented quantities of three adapters | Tested | |
| Hard and soft constraints on quantities and expressions; violations reported; feasibility | Tested | |
| Sweeps, random and Latin-hypercube sampling, Nelder-Mead, L-BFGS-B (finite differences), differential evolution, NSGA-II, Bayesian optimization; recommendation | Tested | SQP, CMA-ES, Powell: Missing |
| Pareto fronts, priorities after the run, no single best for several objectives | Tested | |
| Finite-difference gradients with reliability checks; local sensitivities, rankings, heat map, response curves, correlations | Tested | exact / adjoint gradients: Missing |
| Linear inverse source design: Tikhonov, power penalty, minimum norm, bounded weights, sparse excitation; classification | Tested | acoustic, mechanical, electromagnetic response matrices |
| Geometry optimization with regeneration, joint validation of parameters, invalid designs never evaluated | Tested | |
| Passive focusing judged by the Kirchhoff and full-wave models | Tested | lenses and waveguides only in the full-wave model |
| Material selection from the library; hypothetical property scalings labelled | Tested | |
| Multi-fidelity: model levels, recorded per candidate, re-evaluation as linked candidates, validation status | Tested | experimental level not an optimization model yet |
| Surrogates (quadratic, RBF, Gaussian process) with training and leave-one-out errors; active learning | Tested | isotropic length scale |
| Robust optimization: uniform / normal uncertain parameters with required sources, common Latin-hypercube samples, mean / mean + k sigma / worst case, constraint probability | Tested | independent parameters only |
| Jobs: background runs, live candidates, parallel evaluations with a limit, time and memory limits, cancellation, checkpoints, restart by replay, exact caching | Tested | one optimization job at a time in the Studio |
| Candidate comparison; promotion as one undoable revision with lineage; candidate and run export (JSON, CSV, STL, OBJ with mesh checks) | Tested | STEP: Missing |
| Topology optimization: 2D SIMP compliance proof of concept, filter, cleanup, extrusion | Tested | not acoustic or electromagnetic; not a finished design |
| Optimization Studio dock, Optimization menu, `--run-optimization` | Tested | |
| Seven example projects (A-G) run by the tests | Tested | `examples/optimization/` |
| Python workflows | Tested | the `resonant.optimization` API (REQ-CHAT-20261126-010) and the versioned JSON / CSV exchange |
| Mutual coupling in array optimization; Yee full-wave evaluation of arrays | Missing | both array models assume isolated elements |
| Constraints an adapter requires of every problem, added to each run and stated in its notes | Tested | RES-OPT-026, ADR-000236 |

## Python, automation, plugins, help and demonstrations — `docs/requirements/automation.md`, `docs/python/`, `docs/automation/`, `docs/plugins/`, `docs/help/`, `docs/demos/`

| Capability | State | Notes |
|---|---|---|
| Python API 1.0: pybind11 module over the core, documented package by domain, versioning, id-based object references | Tested | built when pybind11 and the Python headers are found; skipped with the reason otherwise |
| Python: scene construction (every object type), settings, acoustic fields and pressures, FDTD, modal and harmonic analyses, antennas, patterns, steering, tapers, optimization with promotion, workflows, experiment validation; NumPy results | Tested | experiments are run only from the Experiments panel (outputs need authorization) |
| Errors as `resonant.Error`, progress and cancellation callbacks, GIL released, parallel projects in threads | Tested | |
| Python console (worker process): multi-line input, highlighting, completion, history, inspection, Stop, crash isolation, `app.apply` as one undoable step | Tested | the console works on a copy of the project |
| Script editor: line numbers, indentation, completion, run / run selection / stop, error navigation, templates, examples, scripts in the project | Tested | no debugger |
| Seven example scripts run by the tests | Tested | `python/examples/` |
| Workflow engine (`resonant.workflow` v1): parameters, conditions, repetition, dependencies, failure behaviour, cancellation, jobs on snapshots, history | Tested | steps run one after another |
| Workflow actions for every domain; five templates; Workflows dialog; `--run-workflow` | Tested | |
| Plugins: manifests, discovery, validation, dependencies, explicit enabling, states and reasons; workflow-pack, Python and native kinds; Plugins dialog; Tools > Extensions | Tested | not sandboxed (stated); native plugins can crash the application |
| Example plugins (geometry generator, analysis, importer, workflow pack) and deliberately failing test plugins | Tested | the importer's bundled data is synthetic |
| Offline in-app help: 120 topics in 12 categories with statuses, navigation, ranked search with highlighting, images and readable equations, missing-topic handling | Tested | QTextBrowser (no web engine): simple styling |
| Help build (both build systems): validation of links, anchors, related topics, images, screenshot manifest, statuses; navigation and search index; installed with the application; `--check-help` | Tested | the development build uses `--draft` for not-yet-captured screenshots |
| Context help (F1) from a central topic registry; Help menu; help buttons; failure messages mapped to troubleshooting | Tested | |
| 22 screenshots captured from the running application by Demo Studio sequences, with annotated copies | Tested | `--capture-screenshots help/screenshots/manifest.json` |
| Generated Python API reference; documentation coverage report | Tested | `tools/help/generate_api_reference.py`, `tools/help/coverage.py` |
| Demo Studio: profiles, application-level step sequences, event-based waiting, time limits, failure handling, stop, restart, run manifests; `--run-demo` | Tested | |
| Presenter mode: clean layout, presenter bar with instructions, notes, progress, pause / resume / next / restart / exit | Tested | |
| Demonstrations A-F and H run by the tests from a clean state | Tested | |
| Demonstration G (experimental correlation) | Partial | imports labelled synthetic S11 data and compares it with a dipole model; no calibration step; no live acquisition (every bundled experiment drives outputs, which a demonstration never authorizes) |
| RF_IQ_Analyst reference audit | Done | `docs/reference/ANALYST_REFERENCE_AUDIT.md`; the reference was not modified |
| The demonstration standard: narration per step shown in an overlay; live walk-through with Next, Back and Pause, step by step or following the narration; tours of several demonstrations with optional stops; every bundled demonstration narrated (RES-DEMO-013, RES-DEMO-016) | Tested | Back shows a step again and does not undo; the loader checks only that explanatory narration holds no number |
| Voice of a narration: a recording per step, else a configured voice command (any local engine; lines cached by engine and text), else `espeak-ng`, else none; stated per step and per run (RES-DEMO-014) | Tested | tested with a stand-in command; no voice engine, model or generated speech is in the repository; a live voice needs an installed audio player |
| Recording engine: frames of the application's own window (viewport, plots, tables, numerical panels, narration, callouts) with the views of each frame indexed; workspace and clean presentation compositions; a step's callouts (RES-DEMO-018) | Tested | no camera movement or visualization transition of its own: they are captured when the viewport draws them (cinematic camera: REQ-CHAT-20261128-182 and the rest of Prompt 29); a composition of the viewport alone is not offered; the capture rate is limited by how fast the window can be grabbed (about 5 frames per second at 1400 x 1200 on the tested machine under load) |
| Deterministic recording: the frame clock (`--demo-clock frames`: frame k at k / fps, every frame rendered, calculations taking no time on the clock, holds, narration and animations counted in frames, offline when slower than real time); the frame-locked wave experiment and field animations; the reproduction record (configuration and SHA-256s, application, solvers and versions, datasets, seeds, camera keyframes, visualization settings, where runs can still differ); per-frame camera and pixel SHA-256; `--compare-demo-runs` (RES-DEMO-019) | Tested | the wall clock stays the default; pictures were shown identical between two runs on one machine and one renderer (the test's offscreen platform), not across machines, GPUs or drivers, where times, frames and results compare but pixels may not; an offline render takes as long as its frames take to draw and save; a calculation's progress is not in the picture on the frame clock (the picture waits for it); the first frame shows the window as the run found it |
| Video export: MP4 / H.264 / AAC by an external `ffmpeg` (quality factor or target bitrate, preset, rate, size, sound); five recording profiles (preview 720p, standard, high quality and presentation 1080p, high resolution 4K) with antialiasing and rendering quality; every written video checked by `ffprobe` against what was asked for; recording diagnostics in Demo Studio and on the command line; a temporary file renamed when complete, so a stopped encoding leaves no video; the manifest's `recording` entry; the presentation package (video, subtitles, thumbnail, manifests, results, screenshots, data, presenter notes, reproduction instructions), standing on its own (RES-DEMO-020) | Tested | validated on one machine only (Xvfb, Mesa llvmpipe software OpenGL; the table in `docs/demos/VIDEO_PRODUCTION_GUIDE.md`): every profile passed there, 4K included, at 0.43 s per 4K frame; other machines, GPUs and drivers are not validated; the main window with its panels is taller than 1080 pixels, so the profiles record the clean presentation layout and a whole-workspace 1080p picture is not possible; antialiasing is fixed when the window opens (Demo Studio cannot change it) and this renderer gives at most 4 samples; ffmpeg and ffprobe are not bundled; the package is a folder, not an archive |
| Narration placement (delay, pause after), volume and fades; a step's other sounds as labelled supplied files; presenter notes in parts with a suggested narration duration; SubRip subtitles for a run and a recorded tour (RES-DEMO-017) | Tested | volume, fades and other sounds apply to recordings only (a live voice is played as it is); subtitles are a separate file, not embedded; no bundled demonstration uses a sound yet |
| Voiced video from one command (`--demo-video`, `--run-tour`): frames of the window with the narration in them, clips at their steps' times, assembled by `ffmpeg` (RES-DEMO-015) | Tested | needs `ffmpeg` (reported when missing); frame timing follows the wall clock unless the frame clock is chosen (RES-DEMO-019); recording profiles, diagnostics and the package: RES-DEMO-020 |
| The demonstration definition: scientific and learning objectives, physics capabilities matched against the sequence, simulation configuration, geometry, materials, the initial camera and visualization applied, an unattended time budget, numerical verification criteria on numbers the run computed (a failing one fails the run), export defaults preselected in Demo Studio; recorded in the run manifest (RES-DEMO-022) | Tested | demonstrations A-H give the whole definition with numerical checks against independent references (REQ-CHAT-20261128-047); the later demonstrations not all yet; a criterion reads one number and checks a range: ratios or comparisons of two numbers are not expressible; the command line does not read the export defaults |
| Demonstration execution: ten explicit run states derived by the engine, recorded with their times and checked against one transition table; run modes (interactive, presenter, unattended, recording, replay on the frame clock); every step's operations (scientific, visualization, camera, data, annotation, text, wait, verification, screenshot, marker); `marker`, `wait` (until idle) and `verify` steps; failure context in `failure.json` with the run's log, a safe state restored, controlled restart; no `continue` after a failed calculation or check (RES-DEMO-023) | Tested | `wait` waits for the job manager's calculations only (the wave experiment and the bell wait through their own steps); the safe state stops what the run started and leaves the project and its results as they are (nothing is undone) |
| Cinematic camera (RES-DEMO-024): camera shots as `camera` steps - move, orbit, pan, zoom (the lens), dolly, focus on an object, a region or the shown field's peak or high region, bookmarks, keyframes (position or yaw and pitch, target, field of view, distance, near plane, time, transition cut / blend / fly, five easings), paths (circular, elliptical, linear, spline, waypoints, follow; geometry-relative), fly-through and tracking; bundled bookmarks (overview, front, side, top, isometric, close-up, field) usable in any project, the sequence's own and the user's saved views (Demo Studio); camera safety sampled at 60 per second - the eye kept out of solids and clear of the near plane, zoom and lens limits, the subject in view, turn and zoom rates, no implicit start cut - corrected or refused with the reason; played frame by frame on the frame clock; demonstration D orbits its beam | Tested | no roll; the subject's visibility is a frustum test (no occlusion test); the inside test assumes closed surfaces; field features come from the field the viewport shows, not from the visualization workspace's layers; A-H move by eased shots since REQ-CHAT-20261128-047; the Living Wave Engine, the bell and the pendulum keep their own one-segment camera eases |
| Scientific presentation sequences (RES-DEMO-025): the presentation timeline in nine lanes (steps, camera, simulation, visualization, annotations, graphs, numerical callouts, narration, markers) with open waits marked; the presentation editor (Demo Studio > Timeline...): play, pause, stop, restart, looping, scrubbing (an earlier step shown again), step selection, zoom, duration, pace, place, scene transition and annotation times edited and checked, saved as a sequence file; step paces fixed, presenter, condition (checks of expect, event-based) and calculation; scene transitions (dissolve, fade) blending only the picture; annotations: callouts, labels, arrows, leader lines, highlights, bounding boxes, coordinate markers, numbers the run computed with units, quantities, equations and legends, on the screen or in the world (following the camera), timed with fades, counted in frames on the frame clock | Tested | scrubbing reaches only steps already run; equations are typeset text (no LaTeX); world annotations are drawn over the picture without a depth test; parametric layer transitions belong to visualization choreography (REQ-CHAT-20261128-038); the editor edits timing, pace, order, transitions and annotation times, not step content |
| Visualization choreography (RES-DEMO-026): `layers` operations that change the visualization workspace while a demonstration runs - `animate` (a layer's opacity, colour range, thresholds, density, glyph size, levels, harmonic phase or fixed time eased over time; colour map and technique switched at the end; fades of visibility; never its data), `ensemble` (several layers checked and added together or not at all), `sync` (one simulation time, every visible view's frame and data source checked, readouts at points), `spotlight` (one phenomenon kept, the rest dimmed or faded out; restored), `compare` (from one saved state to another as a dissolve, a wipe or a cut, with their names); frame by frame on the frame clock | Tested | `sync` covers the workspace's layers and probes, not the analysis, accounting or laboratory plots or the presentation controllers' clocks; colour maps and techniques switch (or are carried by a picture dissolve), never morph; a comparison blends window pictures |
| Demonstration authoring (RES-DEMO-028): Demo Studio's Author... opens the authoring workspace, the presentation editor extended to the whole demonstration - steps added from their action's template, duplicated, removed and their content written (renames followed), camera keyframes taken from the viewport, a visualization step's state or the workspace's layers, presenter notes, the profile's metadata, initial configuration and recording defaults, a new demonstration; every edit checked like the file. Validation before a run in eight parts (physics engines, datasets, geometry, visualization, step dependencies, camera, recording, output) with errors and warnings: Demo Studio's Check, Run, tour stops and Play refuse errors, every manifest records the report; every bundled demonstration passes | Tested | the camera's safety is checked when a shot is planned during the run, not before; datasets the run produces cannot be checked before it; objects created by project actions, workflows or Python are warnings; every engine is compiled in, so the engine check finds unknown calculations, Python and workflows; a step's content is edited as its JSON, not with a form per action |
| Reusable demonstration components (RES-DEMO-029): camera sequences, visualization presets, presentation sequences, annotation sets, recording profiles and scientific data displays as component files with parameters - seven bundled in demos/components, the user's in the data folder (by id over bundled), saved from the authoring workspace; `use` steps and `set` annotations expanded before the check (its components part), the timeline and a run; every use in the run's reproduction record with origin and SHA-256; component recording profiles in Demo Studio and the workspace; component files read through the versioning migrations, and an imported package's own components loaded with it for its uses (REQ-CHAT-20261204-005) | Tested | one level (components do not use components); the component format has one version, so no older component file exists to migrate yet; a package's recording-profile components are not offered among the recording profiles; a change to a component reaches every demonstration that uses it, which is the point and also the risk; `--recording-profile` knows only the built-in profiles before the library loads; a use step's failure behaviour does not pass to its steps |
| Demonstration versioning and packages (RES-DEMO-030): every demonstration format with its version, the oldest it reads and its history; older files read through a migration chain in memory (what changed and what to check shown in Demo Studio and recorded in the run manifest), newer ones refused with the reason; `--migrate-demo` writes a migrated file keeping its layout; profile format 2 (`profileVersion`; `datasets` with origin, source, licence, redistributable), every bundled profile migrated with the tool; demonstration packages exported from Demo Studio or `--export-demo` (definition, projects with their geometry and materials, datasets, files its steps and projects name, camera bookmarks used, narration recordings, sounds, notes, screenshots, README, `package.json` with each file's role, origin, provenance, licence, size and SHA-256); the user's own files and data not to be redistributed only with a recorded authorization, otherwise listed by name only; checked import (paths, links, sizes, SHA-256, the demonstration loading alone) into the user's demonstrations folder, loaded as imported with its paths resolved in its own folder first | Tested | a package is a folder, not an archive; help topics are not packaged (every installation has them); a file named only inside a script's code is not found; an imported demonstration cannot take the id of one of the application's own; sequences, tours and bookmarks have one format version so far (no migration of theirs has been needed); the MCP tools do not export or import packages |
| Demonstrations A-H on the presentation system (RES-DEMO-009, REQ-CHAT-20261128-047): each with its whole definition and checks of numbers it computes against independent references (the pressure at a focused array's target against the coherent sum of its elements, a reflector's maximum on its axis, the cantilever's first mode, the half-wave dipole's directivity and resistance, the analytical optimum of a focal array, the values synthetic data were generated with); eased camera shots and orbits instead of cuts; scene dissolves, world annotations and computed numbers on screen; B's two fields kept as layers, its wavefronts and a wipe between them; G's calibration on one synthetic run and validation on the repeat run in the laboratory; acoustic field and antenna steps record their numbers | Tested | G stays partial: the dipole's Touchstone file is compared, not calibrated (the laboratory imports no Touchstone file and has no antenna model), and the laboratory's comparison of complex S-parameter data fails on a mislabelled quantity, so G uses its calibration and validation only; scientific animation (REQ-CHAT-20261128-039) is not used yet; only B uses the visualization choreography |
| Demonstration coverage (RES-DEMO-031): the registry `demos/coverage.json` of the major capabilities (the 41 of the earlier documentation coverage report and those added since) with their evidence, demonstrations, preparations, help topics and documents; assessed against the demonstrations - demonstrated only through a step that does it, partially, prepared, not demonstrated, not supported - with the demonstrations' objectives, the visualization techniques read from their sequences, the verification status from the criteria that read a showing step, and the screenshots (captured or not, never evidence); `resonant --demo-coverage` writes `docs/demos/DEMONSTRATION_COVERAGE.md`, checked current; six new screenshots (laboratory, accounting, adaptive systems, physical computing, programmable structures, forced response) in their help topics | Tested | the evidence is a step kind: a step that runs a capability counts as showing it, however briefly; partial scopes are stated in words; the help's own coverage report keeps its hand-kept demonstration column; screenshots are captured on Xvfb with software OpenGL |
| Demonstration assets and the catalog (RES-DEMO-010, REQ-CHAT-20261128-055): every demonstration's assets of eight kinds - thumbnail, preview image, screenshots, camera sequences, narration, captions, exported videos, scientific result summary - listed with where each is and where it comes from; the preview (the window after a named step of a recorded run), its thumbnail and the run's result summary kept in `demos/assets/<id>/` with an asset record (`resonant.demo-assets`: kind, provenance, how it was made, size, SHA-256, the run, the command) written by `resonant --run-demo <id> --demo-assets demos/assets`; a file changed, missing or unlisted is reported; `resonant --demo-catalog` generates `docs/demos/DEMO_CATALOG.md` (name, objective, duration, required capabilities, preview, visualization techniques, execution, limitations, story, checks, recorded run, assets), checked current; Demo Studio shows the thumbnail with its origin | Tested | previews are window grabs on Xvfb with software OpenGL, at the size each demonstration's layout gives the window; the recorded run's numbers are those of the run named (date, versions) until the assets are made again; videos are never kept in the repository; the kept assets are not part of a demonstration package; profiles without an `objective` show their problem in its place |
| Demo Studio regression testing (RES-DEMO-005, -009, -020; REQ-CHAT-20261128-056): every bundled demonstration's own case checks its step progression (each step begins after the one before it finished; every calculating step recorded its result), its captures at their recorded sizes and its manifest; every demonstration stopped in its first steps in presenter mode, restarted from its first step and stopped again, the layout given back; a recording's frame index checked for missing, repeated, misplaced and off-clock frames (`frames.check`); the video's frame count and sound length checked against the plan and the picture; no blank frame; recording differences classed as scientific, presentation or rendering (an acceptable rendering variation told apart from a scientific difference); a bundled demonstration recorded twice on the frame clock reproduced; `tools/demo/benchmark_demonstrations.py` with one machine's measurements (`docs/demos/DEMO_REGRESSION_TESTING.md`) | Tested | the benchmarks ran once on one machine under the load of other work and are not a test (no performance lane for the application's tests); "interactive" is measured as each step's duration in an unattended run, not with a presenter; the blank-frame check samples every eighth pixel; visualization states are checked by the pre-run validation, not by a separate per-layer audit after the run |
| Scientific animation (RES-DEMO-027): the `playback` step plays simulation data on one clock - `transient` (simulated time from/to at a rate or over playback seconds; every workspace layer on the scene's time shows the frame at or before it - fields, waves, volumes, vectors, particles; the structure's transient snapshot with one magnification), `harmonic` (the phase of a steady-state solution: frequency selection, phase selection, speed, cycle count, a phase reference as an angle or a point, amplitude scaling with one colour range; the phasor layers, a reconstructed series, the structure's harmonic response and the acoustic field view; stated as a reconstruction, not a transient simulation), `modal` (modes in turn at their natural frequencies, displayed with their ratios; the mode shape as the deformation with amplitude scaling and phase control; the reference geometry outlined; arbitrary amplitude stated); what a dataset is decides what may be played (a reconstruction is never played as a transient, a steady-state solution never as a mode); every view - and a graph with a cursor - set from one clock reading and read back at every frame; own-timer animations stopped while it plays; the clock's statement and graph painted over the viewport; frame by frame on the frame clock | Tested | the analysis, accounting and laboratory plots and the electromagnetic view are not driven; the wave experiment, bell and pendulum keep their own playbacks; modes are compared one after the other, not side by side; no thermal-diffusion or energy-transfer series is produced by the application yet (one registered in the workspace plays like any transient) |

## Automation API — `docs/requirements/automation_api.md`, `docs/architecture/AUTOMATION_ARCHITECTURE.md`, `docs/reference/`

| Capability | State | Notes |
|---|---|---|
| Application service layer (project, scene, geometry, materials, emitters, arrays, simulation, jobs, results, optimization, workflows, transactions, application) with sessions, permissions, structured errors, dry runs, idempotent retries and an audit trail | Tested | Qt-free in `src/core/services`; layering-checked |
| Revisions counted from the scene and the undo history (also GUI commands, undo, redo, Python edits); optimistic concurrency with `CONFLICT` and the current revision | Tested | |
| One ordered event stream; subscriptions with snapshot, resumption and gap notices; filters | Tested | 10 000 events retained |
| Jobs through the API: acoustic field runs, workflows, optimizations; wait, cancel; field results as summaries with provenance, chunked slices with a stride and a limit, point samples | Tested | |
| Mechanical, electromagnetic and full-wave (FDTD) runs through the API | Missing | available in their panels and from Python; listed by `GetCapabilities` / `ListSolvers` as not startable through the API |
| Atomic batches and staged transactions (one undo step, base-revision conflicts) | Tested | project changes only: no rollback of files, jobs or hardware |
| proto3 contract `proto/resonant/v1` (16 services, 68 methods), generated at build time in qmake and CMake, descriptor set, compatibility check against a baseline, generated reference | Tested | optional: builds without protoc / libprotobuf |
| The built-in automation server (Unix socket, same user; loopback TCP when asked; sessions opened by a Hello with the token; calls and streams multiplexed by request id; Cancel; Discover; a discovery file) in the GUI and in the headless host `resonant-automation` | Tested | ADR-000235, RES-API-SRV-001..004 (after RF_IQ_Analyst's pattern) |
| gRPC gateway (optional) | Tested | a grpcio bridge process (`python3 -m resonant_api.bridge`), loopback by default, a client of the built-in server; checked when grpcio is installed |
| C++ gRPC transport | Not planned | dropped by the owner (2026-11-28, ADR-000235, RES-API-SRV-006): no build needs `libgrpc++`; the built-in server serves every client |
| The command line `resonant-automation call METHOD [JSON]` / `methods` through the same Dispatcher (proto3 JSON) | Tested | RES-API-SRV-005; acts as the application on its project, `--save` writes it back |
| The GUI's operations through the services (create, rename, move, show / hide, reparent, parameters, materials, library, delete, duplicate, undo, redo, save, field runs); Tools > Automation Server (permissions, token, bridge, sessions) | Tested | domain panels that set a whole component state still push one command (counted like any change) |
| Python client `resonant_api` (the built-in server over its socket or TCP, the gRPC gateway, in process; `find_servers()`) and in-process dispatch in the native module | Tested | `SubscribeEvents` needs the server or the gateway |
| MCP adapter: tools from the contract by permission level, dry runs, its own MCP session | Tested | tested without an MCP client; `serve_stdio` uses the `mcp` package |
| Python client and MCP adapter on the distribution's protobuf (4.21) and on protobuf 6.x; the CMake check stops with the reason when its private profile's protobuf cannot serve them (REQ-CHAT-20261202-007) | Tested | `ProtobufCompatibilityTests` (the distribution's release through `python3 -s`); releases in between are expected to work but are not tested; `protobuf_problem()` names what a release lacks |
| Latency: GetProject median 0.07 ms over the server's socket, 0.10 ms over its loopback TCP port, 0.35 ms through the gRPC gateway (this machine, 2026-11-28) | Measured | `AutomationApiTests.test_call_latency` |
| Authentication beyond the local token (TLS, users) | Missing | the bridge is unencrypted and loopback by default |


## Linux ZIP distribution — `docs/requirements/distribution.md`, `docs/release/`

| Capability | State | Notes |
|---|---|---|
| One command makes `dist/RESONANT-Linux-x86_64-<version>.zip` and `.sha256` from a Release CMake tree (`tools/release/build_linux_zip.sh`, target `package_linux_zip`) | Tested | a Debug tree is refused; the qmake build is not packaged |
| Bundled runtime by an explicit policy: Qt 6.4 with selected plugins, 78 libraries, Python 3.12 with NumPy, protobuf, grpcio; system libraries (C library, C++ runtime, OpenGL/EGL, X11/xcb, fonts, ALSA, zlib, expat) never bundled | Tested | an unclassified dependency fails the build |
| Relocatable: relative DT_RPATH on every ELF file, `bin/qt.conf`, no source, build or staging path in any file, no links | Tested | renamed, moved, path with spaces, through a link, read-only |
| Unified runtime paths (bundle, installation, build tree; user directories outside the installation) | Tested | `RuntimePathsTest.*` |
| Launcher `resonant` / `resonant.sh`: architecture, glibc, display and system-library checks with the packages to install, argument and exit-status pass-through, `--software-gl` | Tested | POSIX sh (dash and bash) |
| `--check-runtime`, `--diagnostics [--report]` (OpenGL 4.5 core context, Python, help, plugins, compute, package integrity; no private data, no telemetry) | Tested | OpenGL checked with Intel Mesa, NVIDIA and llvmpipe |
| Offline help in the ZIP, `help/index.html` with search for browsers, release build (no draft), link and asset validation | Tested | browser search checked with Node.js |
| Every example project opens from the package; every demonstration runs from it | Tested | 94 projects, 8 demonstrations, also in clean containers (2026-11-28) |
| Licenses: every bundled component in `tools/release/third_party.json`, `THIRD_PARTY_NOTICES.txt`, `licenses/` | Tested | the application's own license is not chosen yet (owner decision) |
| Validation of the final ZIP (42 checks) and clean-container tests (Ubuntu 24.04, Fedora 41, Fedora 42 offline; Ubuntu 22.04 and Debian 12 refused) | Tested | `docs/release/RELEASE_REPORT.md`; refreshed 2026-11-28 from commit `642f1cf` (REQ-CHAT-20261128-010) |
| The essential operations in the package and on clean machines (`--check-essentials`: resources, physics against closed forms and a field job, import, save and reopen, the automation server with the bundled Python client, the command line, MCP) | Tested | 8 of 8 in the validation and in each offline container; a real GPU desktop and native Wayland not tested |
| A real desktop session on another machine; native Wayland; AMD GPUs | Missing | not available here |
| Builds for older distributions (glibc < 2.38), other architectures | Missing | needs a build on an older baseline |

## Shape–Function–Energy direction — `docs/requirements/shape_function_energy.md`, `docs/vision/`, `docs/physics/`, `docs/materials/`, `docs/geometry/`

| Capability | State | Notes |
|---|---|---|
| The direction, its requirements (RES-SFE-001..012), the audit, the coupled multiphysics architecture and the twelve-stage research roadmap | Documented | ADR-000219; no code changed |
| Conventions shared by every domain (SI, `e^{+jωt}` peak phasors, provenance) | Tested | checked consistent by the audit |
| Single-domain energy records (acoustic FDTD, Yee, mechanical transient balance) | Tested | the first entries of the planned ledger |
| Single-domain resonances (acoustic cavity estimates, modal analysis, EM cavity modes, 1D Bloch band structure) | Tested | no shared resonance description, no Q from losses |
| One-way structure-to-sound coupling | Tested | outside the coupled engine (listed there as an external model) |
| Coupled Energy–Matter Engine, material state of temperature, thermal domain | Tested | see the section below (REQ-CHAT-20261126-016) |
| Material state of stress or fields; anisotropic tensors; laws in the material library | Partial | material-state fields (REQ-CHAT-20261126-021); anisotropic sets on architecture regions (REQ-CHAT-20261127-001); no tensors or laws in the library itself (REQ-CHAT-20261128-006) |
| Shared resonance description, Q, mode extraction, coupled resonators | Tested | resonance engineering (REQ-CHAT-20261126-018, `docs/requirements/resonance.md`) |
| Unit cells, lattices, 2D/3D Bloch analysis, effective properties | Partial | 1D lattices, layered and resonator cells, effective properties with validity (REQ-CHAT-20261126-019); 2D/3D Bloch of continua missing |
| Multiscale adapters to external tools | Partial | detection and requirements of external engines, built-in Lennard-Jones references (REQ-CHAT-20261126-020); no engine installed (REQ-CHAT-20261128-006) |
| Nonlinear, viscoelastic, plastic, damaging, phase-changing materials | Tested | see Dynamic material state (REQ-CHAT-20261126-021); finite strain, fracture and fatigue: Missing |
| Optical resonators and photonics | Missing | theoretical future (the electromagnetic domain is RF) |

## Coupled Energy–Matter Engine — `docs/requirements/coupled_engine.md`, `docs/architecture/COUPLED_ENGINE_ARCHITECTURE.md`

| Capability | State | Notes |
|---|---|---|
| Typed physical quantities, field data on cell grids, conservative and interpolating transfer with reports | Tested | `src/core/multiphysics`; mesh-to-mesh mapping and local frames are planned |
| Material state: region laws (constant, linear, table) of temperature with validity, extrapolation warnings, revisions, history | Tested | laws live in the physical system, not yet in the material library |
| Geometry state: reference and current layer thicknesses, revisions, stale-solution reporting | Tested | layered systems only |
| Physical systems in the project (undoable, saved, validated), the coupling-model registry with real maturity | Tested | `layered-slab` systems only; scene-object systems are planned |
| One-way, sequential and iterative coupling with relaxation; failure, invalid-value and cancellation handling; jobs and provenance | Tested | no multirate time-dependent coupling, no checkpoint resume |
| Energy ledger: per-participant and system residuals, transfer records, attribution | Tested | momentum and force accounting are planned |
| Thermal domain: finite-volume conduction, steady and transient (implicit Euler), thermal property set | Tested | `src/core/thermal`; no GUI panel; the example library has no thermal values |
| Layered-media plane-wave solution (exact, lossy layers, absorbed power) | Tested | normal incidence |
| Thermal loads and thermal stress in the finite-element model (solids, frames) | Tested | plates and membranes refused |
| Couplings EM → heat, temperature → EM, expansion, temperature → modulus, deformation → geometry | Tested | validated against analytical or independent references in 1D (`docs/physics/COUPLED_SIMULATION_VALIDATION.md`) |
| `MultiphysicsService` (8 methods), Python, MCP, capabilities | Tested | `tests/core/test_multiphysics_services.cpp`, `python/tests/test_multiphysics_api.py` |
| A physical-system panel, ledger and coupling-graph views in the GUI | Missing | planned (`docs/architecture/COUPLED_ENGINE_ROADMAP.md`) |
| Yee, FDTD, finite-element plates and 3D conduction as participants | Missing | planned |
| Acoustic ↔ structure, Lorentz, radiation-pressure, magnetic-loss, piezoelectric, acoustic-heating and fluid couplings | Missing | registered as planned; validation refuses them |

## Functional structures — `docs/requirements/functional_structures.md`, `docs/architecture/FUNCTIONAL_STRUCTURE_ARCHITECTURE.md`

| Capability | State | Notes |
|---|---|---|
| Functional structures as project resources (undoable, saved, validated) with bodies, regions, boundaries, analysis, objectives, constraints | Tested | `src/core/functional`; created through Python, the API or example projects |
| Bound, free and derived parameters; changes as one undoable step through the geometry kinds' rules; optimistic concurrency | Tested | rotations and material choices are not structure parameters yet |
| Content-keyed staleness of results (geometry, material, definition, discretization), stale-on-completion, the simulation-geometry cache | Tested | |
| Microwave cavity: modes, fields, stored energy, wall and fill Q, bandwidth, port response, sensitivity, thermal detuning; Yee full-wave frequencies and fill decay | Tested | rectangular cavities; lumped port; Yee walls perfectly conducting |
| Two-mirror optical resonator (paraxial): stability, waist, spots, spacing, finesse, Q, clipping | Tested | no misalignment, no diffraction calculation |
| Acoustic horn (Webster, baffled piston) and the `horn.acoustic` geometry kind | Tested | plane waves, lossless walls |
| Mechanical resonator (finite elements, closed form) | Tested | reuses the mechanics studies |
| Photonic two-layer cell (exact Bloch, finite stack, homogenized index) and the periodic rod | Tested | 1D, normal incidence |
| Coupled slab through the Coupled Energy–Matter Engine with geometry from the scene | Tested | layered systems |
| Sweeps, sensitivities, mode tracking, objectives, constraints (manufacturing), explained candidates; optimization through the existing framework | Tested | no adjoints, no topology optimization of structures |
| `FunctionalStructureService` (14 operations), Python, MCP, capabilities | Tested | `tests/core/test_functional_services.cpp`, `python/tests/test_functional_api.py` |
| Functional Structures panel (parameters, analysis, metrics, modes, staleness, curves, sweep) | Tested | `tests/app/test_functional_panel.cpp`; no structure editor, no viewport overlays of functional results |
| CAD import, OpenCASCADE | Missing | no CAD kernel in Resonant (open V1 item RES-PRODUCT-015) |
| Force and momentum metrics, coupled resonators, cylindrical cavities, 2D/3D lattices | Missing | planned (`docs/architecture/ENERGY_MATTER_RESEARCH_ROADMAP.md`) |

## Resonance engineering — `docs/requirements/resonance.md`, `docs/physics/RESONANCE_ARCHITECTURE.md`

| Capability | State | Notes |
|---|---|---|
| One resonance description: nature (natural, driven-peak, identified), decay, bandwidth, Q by loss mechanism | Tested | every functional analysis; in the contract (`FunctionalResult.modes`) and the panel |
| Spectroscopy: matrix-pencil poles of signals, Lorentzian fits of spectra, uncertainty, overlap and asymmetry flags, refusals | Tested | `src/core/dsp/Resonance`; `ResonanceService.IdentifyResonances` |
| Lumped oscillator networks: complex modes, driven response, transient integration with an energy ledger, coupled-mode theory as an approximation | Tested | `src/core/oscillators` |
| Coupled cantilevers and coupled Helmholtz resonators: splitting, hybrid modes, localization, avoided crossings, energy exchange | Tested | lumped; individual resonators from their domain models |
| Helmholtz resonator: end corrections, radiation and viscous Q, impedance, pressure gain; plane-wave stepped duct; `resonator.helmholtz` | Tested | no thermal loss in the cavity |
| Cantilever as a resonator: modes, tip modal mass and stiffness, Q, frequency response, ring-down | Tested | Euler–Bernoulli |
| Cavity ring-down: complex poles of the Yee record | Tested | |
| Duffing (backbone, bistability, hysteresis) and Mathieu (Floquet tongue) | Tested | single lumped oscillators |
| Resonant cavity in the Coupled Energy–Matter Engine (`rectangular-cavity`, `em.cavity.mode`, `thermal.lumped`, `thermal.uniform-expansion`) | Tested | lumped thermal model |
| Q against extraction (β/(1+β)) as a tradeoff | Tested | through sweeps and objectives |
| Coupled resonators as one finite-element model, Q of open radiating structures, fluid resonances beyond lumped acoustics, nonlinear field solvers | Missing | planned |

## Metamaterials and effective properties — `docs/requirements/metamaterials.md`, `docs/materials/METAMATERIAL_ARCHITECTURE.md`

| Capability | State | Notes |
|---|---|---|
| Effective-medium analyses as functional structures, constituents / unit cell / periodic / effective / equivalent kept apart | Tested | category `effective-medium`; `details.representations` |
| Bloch–Floquet analysis of lumped cells (numerical, phase-shifted links) | Tested | `src/core/oscillators/BlochLattice`; against monatomic, diatomic and mass-in-mass closed forms |
| Locally resonant mass-in-mass lattice: gap, negative effective mass, finite-chain attenuation, long-wave speed | Tested | cell masses from geometry in the example |
| Duct with Helmholtz resonators: Bloch dispersion, hybridization and Bragg gaps, effective bulk modulus, finite-array attenuation | Tested | plane waves; lumped resonators |
| Layered media at oblique incidence (TE, TM, lossy), uniaxial effective slab, oblique Bloch waves | Tested | against the layered-media solver, Airy and Brewster |
| S-parameter retrieval: branch by continuity, passivity, conditioning, locality and antiresonance flags | Tested | negative-index slab retrieved |
| Split-ring arrays: circuit model, Lorentzian permeability, negative band, Kramers–Kronig and passivity | Tested | an approximation; no full-wave check |
| Layered thermal conductivity tensor against finite volumes | Tested | |
| Validity with every effective value; no effective material outside it | Tested | `docs/physics/HOMOGENIZATION_AND_VALIDITY.md` |
| Effective materials saved into the library (provenance `homogenized`, undoable, stale results refused) and used by the coupled engine | Tested | `CreateEffectiveMaterial`; Python, MCP, the panel's Save effective material |
| 2D/3D Bloch of continua, full-wave split rings, anisotropic (tensor) library materials, architected and graded lattices, nonlinear or time-varying metamaterials | Missing | planned |

## Engineered wave structures (Prompt 31) — `docs/requirements/metamaterials.md` (RES-META-013 and later), `docs/architecture/ENGINEERED_WAVE_STRUCTURE_AUDIT.md`

Each capability is reported as fully implemented, implemented with limitations, partially implemented, prepared for future work or not implemented (RES-META-014).

| Capability | State | Notes |
|---|---|---|
| Architecture audit; ownership of the shared periodic and dispersion interfaces (ADR-000241) | Tested | a document checked by the documentation audits; fully implemented |
| Unit cells: lattices (chain, square, rectangular, triangular, hexagonal, cubic, custom) with reciprocal vectors and rotations; regions (circle / sphere, rectangle, ellipse, polygon, layer, ring) with periodic images; embedded resonators and interfaces as data; design parameters; symmetry; validation with manufacturing limits (RES-META-015) | Tested | fully implemented as a description; polygons and rings in two dimensions only; the minimum-wall check covers a region against its own periodic image, not two different regions |
| Finite assemblies: counts in one to three directions, missing / modified / replaced cells, graded parameters (linear, power, table, symmetric), graded cell lengths, placed cells, finite against infinite-approximation (RES-META-016) | Tested | fully implemented as a description; a cell length varies only along its own translation; no curved or conformal arrangements |
| Material assignment at cell, region, inclusion, layer and interface level; the acoustic view of the library with provenance, uncertainty (propagated to impedance and bulk modulus) and frequency tables read at a stated frequency (RES-META-017) | Tested | implemented with limitations: acoustic properties are isotropic scalars (anisotropy is not represented and the result says so); a time-domain run uses one value per material across its bandwidth; interface materials are listed, not modeled as layers |
| Structures in the full-wave solver: an assembly written into the grid's cell materials (rigid and pressure-release treatments included), property fields (density, speed, attenuation) exact or in stated levels (RES-META-018) | Tested | implemented with limitations: stepped at the cell size (cells across the smallest feature reported); at most 255 materials per grid; verified in 2D; 3D grids are filled the same way but not validated |
| Layered fluids in the frequency domain: transfer matrices, reflection / transmission / absorbed power at normal and oblique incidence, Bloch wavenumber and stop bands of a repeated cell (RES-META-018) | Tested | fully implemented for fluids; analytical; a solid layer is a fluid (exact at normal incidence only); the band search (`LayeredDispersion`) cuts the relation at its extrema, so bands that meet where a gap closes (an exact quarter-wave stack at the zone centre) are found as a double root and gaps narrower than the scan step are found (REQ-CHAT-20261204-006); a gap narrower than about one part in a million of its frequency is reported closed, and two extrema of the relation closer than two scan steps are not resolved |
| Full-wave solver against the layered model on a periodic stack (pass bands and stop band) | Tested | two formulations of the same physics agree within 0.02 in transmitted power |
| Fidelity classes (six) named by every result | Tested | `metastructure/Fidelity.h` |
| Bloch-Floquet analysis of periodic fluids: plane-wave expansion for any lattice in one and two dimensions, bands along high-symmetry or custom paths, convergence against a coarser truncation (RES-META-019) | Tested | implemented with limitations: fluids only (no shear waves), lossless, non-dispersive; rigid bodies and lumped resonators refused; light inclusions in a heavy fluid converge slowly (reported); against the empty lattice, the layered relation, the mixing rule and reference values |
| Bloch-Floquet analysis in three dimensions | Partial | the same formulation runs for a cubic or custom 3D lattice and reproduces the empty lattice; no 3D structure is validated beyond that, and mode inspection is 1D / 2D only |
| Band gaps: edges, where they lie, width, relative width; complete on the path against directional; whole-zone check (RES-META-020) | Tested | "complete" is established on the sampled path and, where asked, on a zone grid; it is a statement about the infinite periodic cell |
| Dispersion curves as an analysis of a functional structure (`acoustic.periodic-bands`): bands over high-symmetry or custom paths, gaps and directional gaps, long-wave speed, two models compared on layered cells (RES-META-021) | Tested | implemented with limitations: one and two dimensions; the Functional Structures panel plots the band curves; a band diagram with shaded gaps and node labels is data in the result, not yet a dedicated view |
| Mode inspection: field on the cell, pressure and energy shares, participation ratio, group velocity, mirror parity, classification with evidence | Tested | implemented with limitations: 1D and 2D cells; parity only for wavevectors along a mirror line of the cell; a classification is withheld ("unclassified") when the numbers do not support one |
| Local resonators coupled to the full-wave field: Helmholtz, mass-spring and membrane resonators of a unit cell as lumped elements attached to grid cells; energy of field and resonator (RES-META-022) | Tested | implemented with limitations: lumped (the element small against the wavelength), CPU backend only, verified in 2D ducts against the side-branch closed form and a transfer-matrix array; viscous and radiation losses only as a stated resistance or loss factor; a side branch is built as geometry |
| Resonators resolved as geometry (cavities with necks, open rings as rigid regions) | Partial | the cell describes them and the full-wave solver computes them like any rigid region; their resonance frequencies are not validated against end-correction formulas |
| Waves through finite structures: plane-wave experiment in the full-wave solver, reflected / transmitted / remainder spectra, mirror walls for an infinitely wide slab, residual energy reported (RES-META-023) | Tested | implemented with limitations: 2D, normal incidence, lattices along the axes (chain, square, rectangular); above the duct's cross-mode cut-off only the plane-wave order is measured and the remainder is labelled accordingly |
| Oblique incidence and angular distribution of scattered waves from a finite structure | Partial | the open-region focusing experiment sends plane waves at an angle and gives the angular spectra of the incident, reflected and transmitted waves (RES-META-024); the duct experiment of RES-META-023 stays at normal incidence and measures the plane-wave order only |
| Focusing by graded structures: design relations (Rayleigh rod index, sech graded-index lens, flat phase-gradient lens) and the focusing experiment in the full-wave solver with a reference run, gain, focusing measures and steadiness (RES-META-024) | Tested | implemented with limitations: 2D; rods on a square lattice; plane-wave (line of sources) or point source; the ray relations are estimates, and the computed focus of a lens a few wavelengths wide lies short of them (shown in the tests) |
| Geometric focusing by lenses and reflectors | Tested | the wave-manipulator models (`wave_manipulators.md`), unchanged |
| Resonant focusing | Missing | not offered: no resonant focusing structure has been validated |
| Energy audit of full-wave runs: source work, flux through each face of a box, absorption, resonators and stored energy, closing to rounding (RES-META-025) | Tested | fully implemented on the CPU backend, 2D and 3D boxes (verified in 2D); not on the CUDA backend |
| Energy of a pulse through a finite structure: incident = reflected + transmitted + absorbed + resonators + stored, residual reported; a ledger; the analysis `acoustic.structure-transmission` | Tested | implemented with limitations: the incident energy is taken from the run of the empty duct (stated); normal incidence; momentum and radiation force of the field are not accounted |
| Focusing measures with written definitions: peak, focal position, spot widths, target integral and mean, reference mean, concentration ratio, gain, operating range; the analysis `acoustic.structure-focusing` (RES-META-026) | Tested | implemented with limitations: 2D maps; circular and rectangular regions; the regions are set in the analysis settings (no interactive placement in the viewport) |
| Effective acoustic properties: long-wave homogenization (density by direction, bulk modulus) and frequency-dependent retrieval from a slab's reflection and transmission, with validity, uncertainty, flags and labelled negative intervals; the analysis `acoustic.effective-properties` (RES-META-027) | Tested | implemented with limitations: retrieval for one-dimensional chains (layers and lumped resonators) by transfer matrices; no retrieval from full-wave runs of 2D structures; the library stores one isotropic component; negative values are reported, not stored |
| Design and inverse design: the structure's parameters as design variables, the analyses' metrics as objectives and constraints, through the existing optimization framework; fronts for competing objectives (RES-META-028) | Tested | implemented with limitations: continuous parameters of the description; material assignment and defect placement are not offered as categorical variables by the adapter; stress or strength constraints do not apply (acoustic fluids); no adjoint gradients |
| Sensitivity and uncertainty: tolerances with sources on geometry, materials and settings; local sensitivities; robust ranges over Latin-hypercube samples; invalid samples counted (RES-META-029) | Tested | implemented with limitations: a core function (`coupling::engineeredToleranceStudy`), not yet offered in the panel or as a service call; tolerances are independent; correlated or measured distributions are not supported |
| Display through the existing displays: steady fields as acoustic field results (with and without the structure), analysis curves in the Functional Structures panel, difference and ratio maps, the energy ledger, the structure's outline as data (RES-META-030) | Tested | implemented with limitations: the data and the conversions exist and are tested; a computed field is not yet placed in the viewport automatically after an analysis (the conversion is a core function) |
| Design workspace: structures as functional structures in the Functional Structures panel, the material library, the Optimization Studio, services, Python and MCP; workflow actions `functional.define` and `functional.analyze`; the guided workflow `acoustic.metamaterial-design`; a help page (RES-META-031) | Tested | implemented with limitations: the description is edited as text (JSON) in the analysis settings |
| A graphical unit-cell editor, periodic-assembly controls and a dedicated workspace dock | Missing | not implemented: stated in the help page and here |
| Engineered structures in the visualization engine: datasets of the focusing experiment (pressure phasor, energy density, intensity vectors, materials, instantaneous pressure over a period with wavefront contours, gain over the reference run), fluid-displacement tracers flagged as tracers with their legend, Bloch modes on their cells (RES-META-030) | Tested | implemented with limitations: 2D; the engine's layers take the datasets, but no panel yet opens a focusing experiment's datasets in the viewport by itself |
| A band-diagram view with shaded gaps and clickable modes, interactive placement of the target region in the viewport, linked side-by-side comparison views | Missing | not implemented: the bands, gaps, modes (as datasets), regions and comparisons are computed; these interactive views are not built |
| Localization: participation ratio and the half-peak region (area, equivalent radius, share, centroid) of any computed density map; defect states of point-defect supercells (frequency, defect-cell share, decay, coupling of neighbouring defects); the full-wave ring-down of local resonances (frequency, decay, quality factor) (RES-META-026) | Tested | implemented with limitations: 2D; point defects of square lattices (one cell emptied); the supercell is the lossless plane-wave Bloch model with a coarse truncation per cell (its convergence reported); the ring-down identifies what its probe sees; the defect states are offered as the `defect` setting of `acoustic.periodic-bands` (REQ-CHAT-20261128-090) |
| Wave redirection: oblique incidence in the focusing experiment, angular spectra of the incident, reflected and transmitted waves with their directions, local energy flow, wavefront and energy-flow directions of Bloch waves (RES-META-024) | Tested | implemented with limitations: 2D; the spectra assume that each line's waves cross it one way; a line of length L resolves directions about lambda / L apart; Bloch directions for two-dimensional lattices, lossless |
| Waveguiding along line defects: guided bands of a supercell inside the crystal's complete gap, dispersion, group velocity, confinement, parity, coupling of adjacent guides (RES-META-024) | Tested | implemented with limitations: straight rows of square or rectangular crystals; the plane-wave Bloch model (fluids, lossless, upper-bound frequencies, the truncation's convergence reported); offered as the `defect` setting of `acoustic.periodic-bands` (REQ-CHAT-20261128-090) |
| Starter structures (Prompt 31, 9.2): a sonic crystal, a Bragg stack, Helmholtz and membrane arrays on ducts, a graded stack, a point defect, the EFM-1 lens and a line-defect waveguide, each with its principle, fidelity, range, assumptions, expected behaviour, validation and classification in `examples/wave_structures/catalog.json`, checked against closed forms (RES-META-012) | Tested | implemented with limitations: one- and two-dimensional models; membranes in the duct wall only (in-line membranes, with a negative effective density, are not modelled); defects and guides in infinite crystals (no leakage) |
| Leakage and propagation loss of guided waves; bent guides | Missing | not modelled: the supercell's cladding is infinite and lossless; a finite crystal with a channel can be computed by the full-wave experiment, but no leakage measure is derived from it |
| Bloch-periodic faces in the full-wave solver | Missing | not implemented: band structures come from the plane-wave expansion; the full-wave solver checks finite structures |
| Elastic waves in engineered structures (shear, flexural band structures of continua) | Missing | not implemented: the mechanical domain has structural elements and the one-dimensional periodic rod; no elastic metamaterial field solver is claimed |
| EFM-1, the energy-focusing metamaterial: a graded rod lens of the design relations and a uniform slab of the same rods' total cross-section, resolved cell by cell in 2D steady focusing experiments and a 3D wave experiment (rods of finite height), the axis cell's bands; the classification stated with its grounds (RES-META-032) | Tested | implemented with limitations: rigid rods, lossless air; the steady fields are 2D, the 3D runs transient; illustrative design, nothing measured |
| A focusing experiment's whole result for the application (`coupling::runStructureFocusing`); its datasets in the visualization workspace (pressure, energy, intensity, flow downstream of the source for streamlines, materials, propagation, gain, tracers, the run without the structure); the power through a box's sides from the conserved discrete intensity (`fdtd::powerBox`); the wave experiment's 3D statistics, snapshots and materials importable for volumes (isosurfaces of the snapshots only) (RES-META-033) | Tested | fully implemented for 2D focusing experiments; the power box needs fluid cells along its sides |
| Demonstration J, the Energy-Focusing Metamaterial: ten scenes from the structure to the comparison results, volumes of the 3D run, isosurfaces of its instantaneous pressure, wavefronts, tracers, streamlines, density and energy maps of the plane, a frequency sweep, the comparison in the run folder; run steps `structure.analyze`, `structure.sweep`, `metamaterial.focus`, `metamaterial.compare` (RES-META-034) | Tested | the tests run the 3D experiment at an eighth of its frequency (rods not resolved there); the full-resolution run is recorded as evidence; a geometry parameter (the axis rods' radius) is changed and its effect computed, and the lens is compared with its reference geometry as a difference map (REQ-CHAT-20261128-091); no optimization is run in the demonstration (the lens can be optimized in the Optimization Studio) |
| Validation catalogue of the milestone: every analytical benchmark, convergence study, energy, dispersion and focusing check, independent cross-check and failure report mapped to its test and its independent reference; the shared interfaces for other wave domains; the twenty-four acceptance criteria classified (RES-META-035) | Tested | `docs/physics/ENGINEERED_WAVE_STRUCTURE_VALIDATION.md`; no comparison with measurements (nothing was built) |
| Numerical convergence of the full-wave experiment: mesh refinement (second order against the transfer matrices), time-step refinement (`timeStepFraction`, second order to the semi-discrete solution), absorbing-end sensitivity, the record's frequency resolution (`recordLengthChange`; an automatic duration doubled while it misses more than 0.01; a set one warned); the convergence study of `acoustic.structure-transmission` (`settings.convergence`) with its observed order and a warning when it does not converge (RES-META-035) | Tested | implemented with limitations: the study refines the plane-wave (duct) experiment only, not the focusing experiment; a two-dimensional level costs eight times the previous one; the record's bound assumes one decaying ring-down dominates the tail (conservative by a factor of about five in the tests) |

## Multiscale material modeling — `docs/requirements/multiscale.md`, `docs/materials/MULTISCALE_ARCHITECTURE.md`

| Capability | State | Notes |
|---|---|---|
| Representations per scale (electronic … continuum) with revisions, provenance, validation, model cards; relationships | Tested | project extension `multiscale` |
| Material lineage: derivation records, uncertainty, provenances computed / database / fitted / surrogate; save and reload; staleness | Tested | `docs/materials/MATERIAL_LINEAGE.md` |
| Voxel RVEs: layered, spheres, pores, Voronoi grains with random or aligned orientations, imported voxels | Tested | seeded; labelled synthetic or imported |
| Computational homogenization of the steady potential problem (thermal, electrical, static permittivity) with periodic, linear, flux and mixed boundaries | Tested | against exact, Maxwell-Garnett, Hashin-Shtrikman and self-consistent references |
| RVE size studies, realizations, uncertainty, representativeness | Tested | |
| Crystals, XYZ and POSCAR import, force-field records with applicability | Tested | CIF and PDB not supported |
| Lennard-Jones lattice statics (elastic constants, stability, cutoff sensitivity) and NVE dynamics | Tested | reference implementations for pair potentials |
| Derivation pipeline: applicability, reliability, assignment to library materials (one undo step) | Tested | `MultiscaleService` |
| Local states of coupled results; iterative region-RVE coupling | Tested | one temperature per region |
| Derived materials in the coupled engine, functional structures, metamaterial analyses | Tested | |
| Material Scales panel, Python, MCP | Tested | |
| External engines (LAMMPS, OpenMM, Quantum ESPRESSO, CP2K, GPAW, phonopy) | Missing | listed with detection and requirements; none installed or integrated |
| Electronic-structure and molecular calculations | Missing | representations only |
| Elastic RVE homogenization, FE2, concurrent coupling, uncertainty propagated through chains | Missing | planned |
| Atomistic engine adapters: applicability, availability, input preparation, running; in-house static lattice; LAMMPS strain decks and log parser (run only when found); GROMACS applicability | Tested | `docs/architecture/ATOMISTIC_INTEGRATION.md`, RES-MSC-015; no external engine installed, so the LAMMPS run path is not exercised |
| The atomistic-to-continuum bridge record (orders, units, frames, conditions, uncertainty, provenance) as a computed material field | Tested | RES-MSC-016 |
| Microstructure statistics (phases, porosity, grains, boundary densities, inclusions, defect records) and a grain-boundary resistance in the homogenized conductivity | Tested | RES-MSC-017; diffuse-interface approximation, exact for planar boundaries normal to an axis |

## Dynamic material state — `docs/requirements/material_state.md`, `docs/materials/DYNAMIC_MATERIAL_STATE.md`

| Capability | State | Notes |
|---|---|---|
| State variables with unit and class (reversible, irreversible, history), fields with summaries, model cards | Tested | `src/core/materialstate` |
| State records in the project (extension `material-state`), save and reload, undo | Tested | |
| J2 plasticity: isotropic and kinematic hardening, radial return, consistent tangent, energy split; uniaxial point; indeterminate bar | Tested | small strain |
| Scalar damage (exponential, power law); a cantilever accumulating damage with its modes from the damaged stiffness | Tested | also the functional analysis `mechanics.damaged-cantilever` |
| Standard linear solid: exact relaxation, storage and loss moduli | Tested | one branch (no Prony series) |
| Phase change by the enthalpy method: latent heat, phase properties, energy balance, Stefan front, refused unstable steps | Tested | one-dimensional slab |
| Preisach hysteresis: loops, return-point memory, congruent minor loops, loss per cycle, core power | Tested | scalar, rate-independent |
| Time-stepped coupled evolution: temperature-dependent properties per step, thermo-mechanical stress and thickness, energy per step | Tested | the coupled solvers carry temperature laws only |
| Commit of an evolved state to a library material: provenance computed, derivation, lineage, staleness of dependents | Tested | |
| Catalogue naming the models that are not implemented | Tested | |
| MaterialStateService, Python, MCP, Material State panel, examples a–f | Tested | |
| Crack propagation, fatigue, finite-strain plasticity, hyperelasticity | Missing | listed as not implemented |
| Nonlinear dielectrics, nonlinear optics, nonlinear acoustics, reaction kinetics | Missing | listed as not implemented |

## Unified accounting — `docs/requirements/accounting.md`, `docs/architecture/ACCOUNTING_ARCHITECTURE.md`

| Capability | State | Notes |
|---|---|---|
| Dimensional analysis of unit expressions, checked conversions | Tested | `foundation/Dimensions`; affine temperature scales refused |
| Quantity families with dimensions and a conserved flag; typed quantities with context | Tested | torque ≠ energy, entropy ≠ heat capacity, pressure ≠ momentum flux |
| Ledger: entities, holdings, exchanges, generations, forces, missing data, numerical errors, scale contracts; JSON | Tested | rate and interval bases, per-volume normalization |
| Systems and control volumes: an exchange classified internal, input, output or dissipated by membership | Tested | the same record for every boundary |
| Conservation and consistency registry; checks with honest statuses, attribution to stated numerical errors, histories | Tested | `docs/physics/CONSERVATION_MONITORING.md` |
| Coupled engine: terms and transfers as a ledger; every coupled result carries its accounting; evolutions step by step | Tested | momentum declared missing (the participants report none) |
| Lumped networks: element work and impulses (the integrator's stages), momentum, forces with pairs; rotational networks with torques | Tested | |
| Driven resonators: Q = ω E / P by mechanism against the modal Q; buildup and decay | Tested | light damping only |
| Radiation force on layered bodies: vacuum Maxwell stress, Lorentz volume force, (1 + R − T) I / c; local and global absorption | Tested | vacuum half-spaces, non-magnetic layers |
| Material-state energies and entropy (J2, damage, viscoelasticity, the damaged cantilever, phase change, Preisach against the hysterons) | Tested | |
| Refinement studies; scale contracts of effective materials; double-counting detection | Tested | |
| AccountingService, Python, MCP, Accounting panel, examples a–h | Tested | |
| The energy of a layered system in a plane wave in space: energy density, converted power density, Poynting vector, energy velocity, temperature and heat flux on the plane through the slab, tracers at the energy's own speed, the local checks of its junctions (RES-ACC-017) | Tested | layered slabs in a plane wave at normal incidence only; the non-dispersive energy density |
| The junctions of a ledger (every internal transfer given against received, each participant's own balance); input against output plus storage over time; Show in space (RES-ACC-017) | Tested | read from the result, nothing recomputed |
| Demo M, The Energy Ledger: nine steps on the microwave-heated food layer in Demo Studio, every qualitative claim of the narration checked by its step (RES-ACC-017) | Tested | simulation-based: nothing measured; illustrative material values |
| Momentum of the coupled participants, acoustic radiation force, full-wave Maxwell stress, MD momentum | Missing | reported as missing or not applicable |
| Moving control volumes, mass and charge balances, open systems with mass flow | Missing | registered models without data |
| 3D spatial accounting views | Partial | the layered profiles; the plane through a layered slab in a plane wave (RES-ACC-017) |

## Energy conversion — `docs/requirements/energy_conversion.md`, `docs/physics/ENERGY_CONVERSION.md`

| Capability | State | Notes |
|---|---|---|
| Conversion stages and chains in one ledger: each stage's balance and every join checked; missing terms reported (RES-CONV-001) | Tested | |
| 3D piezoelectric continuum: stress-charge constants rotated with surface and poling, electrodes and terminals, static, short- and open-circuit modes, harmonic with loads and a balance (RES-CONV-002) | Tested | no dielectric loss, ferroelectric switching or electrode stiffness; the engine's piezoelectric participant planned |
| Thermoelectric couples: alpha, rho, kappa of T; Joule, Peltier, Thomson; generator and cooler; entropy (RES-CONV-003) | Tested | 1D legs, imposed junction temperatures; not yet an analysis of architectures |
| Magnetostrictive rods: linear piezomagnetic actuator and coil harvester (RES-CONV-004) | Tested | linear about a bias only: no hysteresis, saturation or Delta-E effect |
| Photovoltaic cells: single-diode circuit (Newton and Lambert W), spectral photocurrent, temperature, a term-by-term light budget (RES-CONV-005) | Tested | no semiconductor transport; a scaled black-body spectrum unless one is given |
| Acoustic to electrical chain: a duct plane wave, a piezoelectric plate, a load (RES-CONV-006) | Tested | 1D plane wave; nothing behind the plate |

## The Electric Bell (milestone 30) — `docs/requirements/electric_bell.md`, `docs/physics/ELECTRIC_BELL.md`

Each row is added by the request that delivers it (REQ-CHAT-20261128-057..073).

| Capability | State | Notes |
|---|---|---|
| The audit before the model: reusable and missing models and couplings, numerical limits, prerequisites (RES-BELL-001) | Documented | a document; it adds no capability |
| One parameterized definition: source, medium, layered cantilever with its mounting, transducer layers, electrodes, load network; JSON form; parameters by path; refusals with reasons (RES-BELL-002) | Tested | a definition: it computes no response by itself. The source is prescribed (no bell shell is solved); the resonator is a layered cantilever only; baffle or sealed housing only |
| The reference configuration, its lumped properties and four fidelity labels (RES-BELL-003) | Tested | reduced-order: one Rayleigh mode, 1.5 % above the exact beam frequency; handbook constants, not a measured device |
| Prescribed acoustic excitation: monopole, dipole, plane wave; harmonic, tone burst, sweep; exact pressure and velocity; transient fields (RES-BELL-004) | Tested | prescribed: no source dynamics; free field; transients in lossless media only |
| The acoustic environment: density, speed of sound, attenuation, ambient pressure; air, water, the acoustic module's media; baffle or housing (RES-BELL-005) | Tested | no room, no finite-baffle diffraction |
| Sound pressure loading a face, integrated in amplitude and phase, and the face's radiation resistance; `acoustic.pressure-to-structure` external (RES-BELL-006) | Tested | flat shielded rectangular face; radiation for k L < 1 only; added mass estimated, not applied; not an engine participant |
| The resonator's bending modes by Rayleigh-Ritz: clamped or spring-held root, tip mass, layered section; frequencies, shapes, modal masses (RES-BELL-007) | Tested | Euler-Bernoulli, uniform section, narrow beam; a rotational root spring only |
| The modal piezoelectric resonator: each mode's coupling from its slope across the electrode; strain-node cancellation (RES-BELL-008) | Tested | one damping ratio for all modes; the lumped model stays the reduced-order reference and is clamped |
| The piezoelectric constitutive model: stress-charge tensors of PZT-5A, PZT-5H and PZT-4 with provenance, both constitutive forms, the uniaxial reduction of a bending layer, direct and converse effect, open and short circuit, electrodes, poling and wiring (RES-BELL-009) | Tested | linear; no dielectric or piezoelectric loss; narrow beam (no plane-strain reduction); handbook constants, batches differ by 10-20 % |
| The electrical load: open, short, resistor, capacitor, both in parallel (admittance, voltage, current, charge, power, stored energy), and a diode bridge with storage in time (RES-BELL-010) | Tested | ideal elements; a constant diode drop; no inductive load, diode capacitance or lead resistance; the rectifier's switching resolved to one time step |
| One reusable transduction system: modal structure and electrical states with a two-way coupling; piezoelectric and moving-coil transducers from the same equations (RES-BELL-011) | Tested | linear; lumped or modal structures only |
| The coupled chain from the source's field to the load: harmonic and transient, reduced-order and modal, every result with its fidelity label (RES-BELL-012) | Tested | no spatially resolved solution of the whole chain; one damping ratio for all modes; a transient's radiation resistance at the source's centre frequency |
| Time-step limits, residual checks, a partitioned iteration as coupling-convergence check, energy-balance monitoring (RES-BELL-013) | Tested | the rectifier's balance closes to its switching resolution (under 1 %) |
| Energy accounting of the chain in the one ledger: every pathway of Part V.1 with its role (the sound's work, re-radiated sound, structural loss, the transfers into motion and into the circuit as internal, load, diode loss, field, capacitive and storage energy) or named as outside the boundary; the bell as a source of the accounting studies; a project's bell systems; a transient's terms in time (RES-BELL-014) | Tested | the boundary is the resonator with its transducer and circuit: the source's power and the passing sound are outside it and reported as references; no dielectric loss |
| Efficiencies with numerator, denominator, interval and boundary; the capture ratio marked as not bounded by one; average, peak, instantaneous power and the energy over the interval; residual, largest imbalance, balance in time, each domain's balance, transfer residuals at every join; a failed balance reported as failed (RES-BELL-015) | Tested | tolerances: 1e-6 (harmonic and linear transients), 1e-2 with the rectifier; reflection, transmission, absorption in the medium and dielectric loss are named but not computed |
| A validation report on any design: analytical references (forced response, the damped oscillator's free decay, charge, open-circuit voltage, open against short resonance, load power), time-step, quadrature and modal convergence, conservation, each check with its numbers; checks that do not apply are named (RES-BELL-016) | Tested | reduced-order and modal models; mesh refinement does not apply to them |
| Independent verification: time against frequency domain, partitioned against direct coupling, load and radiation through the absorption cross-section (RES-BELL-017) | Tested | no measurement of a real device exists; nothing is compared with an experiment |
| The resonator resolved in space: a 3D piezoelectric body under the source's blocked pressure - modes, driven solution with its balance; displacement and potential at every node; strain, stress, electric field, electric displacement and polarization in every element; static open-circuit fields; the body's frame in the scene (RES-BELL-018) | Tested | spatially resolved, not fully coupled: the air is not solved, no radiation, a uniform pressure on the face (refused above 10 % non-uniformity); one tabulated transducer layer; resistor, open or short; element fields at the centres. It shows the reduced models' narrow-beam error for the reference strip: 6 % in frequency, 29 % in coupling |
| The source's sound pressure on a grid with the baffle's image: harmonic, and at an instant from switch-on (RES-BELL-019) | Tested | the prescribed source's field: the resonator does not scatter into it; the instant needs a lossless medium |
| Parameter sweeps by path, of the drive frequency and of the material, at a fixed or re-tuned drive; refused values kept as invalid points (RES-BELL-020) | Tested | one-dimensional sweeps; reduced-order or modal; no rectifier |
| Frequency response with resonances, half-power bandwidth and Q; open, shorted and loaded (RES-BELL-021) | Tested | |
| Design revisions kept in the project, never overwritten, results recomputed when read; comparison of parameters, settings and results (RES-BELL-022) | Tested | |
| The bell in the optimization framework: variables by parameter path and material, figures of merit as quantities, each design at its own power resonance or at the stated drive, Pareto trade-offs, stated limits as a required constraint, provenance into revisions (RES-BELL-023) | Tested | designs within the family of baffled layered cantilevers with a prescribed source; reduced-order or modal; an optimized design is a prediction |
| Demonstration I, The Electric Bell, starting from a hand bell struck by its clapper: the system, the strike, the ringing partials (n, m), the sound leaving the bell, the Helmholtz resonator, the cantilever, the piezoelectric layer, the electrical output, the ledger from the clapper to the load, comparisons and the conclusion, narrated, at about four minutes, started from Tools or Demo Studio (RES-BELLDEMO-001, -005, -006, -008) | Tested | an illustrative bell with assumed damping; one-way air coupling; a lumped resonator and a reduced-order cantilever - all stated on screen; `docs/demos/ELECTRIC_BELL_DEMO.md` |
| The struck bell's calculation for the demonstration in two background parts (modes and strike in about 40 s on the converged mesh, then the ringing with its full-wave sound, the chain and its readings, reusing the modes; the converged mesh with REQ-CHAT-20261130-021's deflated restarts adds about 40 s to the critical path: 38 s and 155 s in a run at load ~30), kept per configuration in the session (`coupling::computeStruckBellPreview`, `computeStruckBellDemonstration`; RES-BELLDEMO-010); the ringing job starts from the preview job's modes, and a cancellation stops either job within a fraction of a second, every long part asking its job (REQ-CHAT-20261204-009) | Tested | readings of coupling/HandBell's ringing only; tens of seconds of background calculation (a full-wave run per partial and resolution); the stiffness assembly and the cantilever's transient without the resonator run to their end after a cancellation (each well under a second) |
| The bell's computed ringing heard: written into the run folder (`bell` operation `sound`), played live and in the recording as a computed sound named so in the manifest (RES-BELLDEMO-009, RES-DEMO-017) | Tested | the listener's pressure normalized to its peak; the sum of the kept partials |
| One calculation of everything the demonstration shows, in the background when the project opens (`coupling/BellDemonstration`; RES-BELLDEMO-002) | Tested | readings of the chain only; best loads located on the sweep's grid |
| Strain, field and generated charge along the beam reconstructed from the lumped or modal state (RES-BELLDEMO-003) | Tested | a reconstruction with the bending-layer constants; its charge equals the model's theta q |
| Narrated numbers checked against the run (`says`; RES-BELLDEMO-004) | Tested | only the numbers a step lists are checked; the prose around them is reviewed |
| A hand bell: an illustrative bronze shell of revolution held at its crown, its modes by 20-node elements, classified by kind, n and m with degenerate pairs (RES-BELL-024); its reference mesh converged - 48 around, 2 through, 20 along graded towards the crown, every quoted mode within 0.5 % of a finer mesh (REQ-CHAT-20261130-020) | Tested | illustrative profile and typical constants (no measured bell); the crown clamped rigidly by the handle, which sets the rocking pair and the axial mode; the converged mesh's 24 lowest modes take tens of seconds, about ten times the first mesh |
| The clapper's strike: Hertz contact through the bell's modes, the contact force in time and the energy left in the bell (RES-BELL-025) | Tested | the wall flat at the contact; damping ratio assumed |
| The bell's sound from its own surface: the full-wave solver with the bell rigid and its surface velocity injected, per partial; the listener's pressure as audio (RES-BELL-026) | Tested | one-way (the air does not load the bell); a sum of lightly damped partials, the strike's transient not resolved in the sound; the wall at least one cell thick on the grid |
| The bell's pressure on the face drives the cantilever, transducer and load; the ledger from the strike to the load (RES-BELL-027) | Tested | the cantilever retuned to the prime (stated); the resonator's absorption not taken from the bell's sound |
| Presentation quality: framed camera moves, fading panels and field, one slow-motion rate with continuous phase, a key-number callout per scene, diverging scales with units, segments timed to the voice; the recording (RES-BELLDEMO-007) | Tested | the recorder captures the window on the wall clock (about 8 distinct frames per second at 1920 x 1184 on the development machine) |
| A Helmholtz resonator between the bell's sound and the cantilever: its mouth in the wall, the cantilever in its cavity's back wall, the lumped model and the cantilever solved together in time (two-way, REQ-CHAT-20261129-011), the cavity chosen for the load at the prime, its gain and losses in the ledger, every join checked (RES-BELL-028) | Tested | lumped (neck and cavity small against the wavelength); losses at the resonator's own resonance; the cantilever reduced-order and the load linear; the bell's sound not changed by the resonator |
| The bell's results as visualization datasets: acoustic pressure (harmonic, from switch-on) and intensity; the resonator's mesh, displacement, strain, stress, strain energy density and mode shapes; potential, electric field, electric displacement, polarization and electrode charge; voltage, current, power, stored energy and the ledger's terms in time; the load response (RES-BELL-029) | Tested | the datasets reach the data model; how each is drawn is the engine's renderers' (Prompt 28); the air is not solved, the pressure is the prescribed source's with its image |
| One coordinated scene by domain: one frequency for every phasor, one time axis for every record, each domain alone or all together, the fidelity of each part stated (RES-BELL-030) | Tested | mixed fidelities: spatially resolved fields, reduced-order records |
| The Electric Bell in the interface: ElectricBellService (catalog, systems and revisions, every evaluation by name with its fidelity; storing, deleting and keeping a revision as undoable changes), the automation API and MCP tools, Panels > Electric Bell (guided setup, solver controls, results, pathways, validation, scene by domain) (RES-BELL-031) | Tested | the panel lists the scene's datasets by domain; drawing them is the viewport's; the hand bell's operations are evaluations, not stored in the project |
| The bell in the laboratory: the model conversion.electric-bell (voltage, current, power, tip displacement or velocity over frequency) compared with imported measurements with their residuals and uncertainty (RES-BELL-032) | Tested | on synthetic data only, labelled so: no measured bell exists |
| Calibrating the bell: physical parameters only, identifiability reported, validation on independent data, applied only as a new system and revision (RES-BELL-033) | Tested | as above |
| The Electric Bell's acceptance: each criterion of Prompt 30 with its owner, tests and status, the limitations listed; the whole chain over frequencies and loads, the load's action on the resonance, the transient's approach to the steady state (RES-BELL-034) | Tested | criteria 15 and 16 (the video and its manifest) rest on the demonstration track's recording, not on the test suites; experimental comparison only on synthetic data |


## Experimental laboratory — `docs/requirements/laboratory.md`, `docs/experiments/LABORATORY_ARCHITECTURE.md`

| Capability | State | Notes |
|---|---|---|
| Studies: objective, hypothesis, specimen, model links with revisions and staleness, measured deviations, dataset roles | Tested | a dataset cannot be both calibration and validation |
| Imports of CSV, TSV, JSON and WAV into raw records with an import report; the original kept under its SHA-256 | Tested | Touchstone through the Experiments workspace; needs a saved project |
| Units converted to SI and recorded; degC to K; synthetic data labelled | Tested | `docs/experiments/DATA_IMPORT.md` |
| Comparisons: scalars (E_n), frequency responses, transients, fields after a frame transform | Tested | both uncertainties combined; different frames refused |
| Error budgets with distributions, stated correlations, Welch–Satterthwaite, Student t; linear and Monte Carlo propagation | Tested | |
| Parameter estimation: weighted Levenberg–Marquardt, bounds, Gaussian priors, joint fits, covariance, intervals, identifiability | Tested | `docs/experiments/MODEL_CALIBRATION.md` |
| Predictions from lumped resonators, layered electromagnetics, the coupled evolution, J2, functional metrics, library properties, design revisions | Tested | only physical parameters may be calibrated |
| Calibration as a job, kept explicitly; validation on independent data; application as a new material or material-state revision | Tested | validation on calibration data refused; not-identifiable results not applied |
| Measured resonances classified with evidence; ring-downs | Tested | nothing called a mode without phase |
| Experimental energy balances as measured accounting ledgers | Tested | judged against the expanded measurement uncertainty |
| Measurements in every domain: current, flux density, temperature gradient, heat flux, irradiance; sweeps; sweep comparisons; models for acoustic, magnetic, electrical, optical and thermal-gradient data; quantity and axis checks | Tested | `docs/experiments/MEASUREMENT_DOMAINS.md`; the magnetic and optical models are standalone devices; no optical spectra or flux-density model |
| Energy balances by domain: totals, fractions of the input (conversion or transmission), correlated and untraceable terms named, synthetic terms first | Tested | the closure is the accounting module's; correlations named, not modelled |
| Evidence summaries and reports (Markdown, HTML) | Tested | deterministic; change nothing |
| LaboratoryService, Python, MCP, Laboratory panel, examples a–h | Tested | |
| The original record of a study checked without changing it: kept originals against their import reports' SHA-256 and read-only, stored datasets against a fresh reading of those bytes, calibrations' starting values, applied revisions (RES-LAB-021) | Tested | reported, never repaired; the Report tab's button and Demo L |
| Demo L, From Experiment to Model: the workflow in ten steps through the Laboratory panel in Demo Studio (import, report, data with its uncertainty band, comparison, calibration, identifiability, independent validation, residuals, new material revision, original record) (RES-LAB-021) | Tested | the data files are synthetic (no physical measurement is in the repository); the new revision is not assigned to the scene |
| NetCDF, TDMS, external HDF5 and image imports | Missing | |
| Bayesian sampling of posteriors | Missing | maximum a posteriori with Gaussian priors only |
| New instrument protocol adapters (VISA, SCPI, serial); instrument control through the automation API | Missing | acquisition stays in the Experiments workspace |

## Functionally architected matter — `docs/requirements/architected_matter.md`, `docs/materials/ARCHITECTED_MATTER.md`

| Capability | State | Notes |
|---|---|---|
| Architectures: regions (composition, phases, microstructure, orientation, anisotropic and piezoelectric sets), stacks, interfaces, fields, functions, adaptive class, processes, records; validation; persistence without loss | Tested | extension `matter`; projects without one unchanged |
| Property resolution (field, region value, composition by its method, library) and effective-property estimators with bounds | Tested | no unqualified average; missing properties reported |
| Interfaces with models and derived quantities (acoustic transmission, mismatch stress, temperature jump) | Tested | `docs/materials/INTERFACE_ENGINEERING.md` |
| Solver capability declarations and compatibility checks | Tested | `docs/materials/SOLVER_CAPABILITY_MATRIX.md` |
| Lamination theory (ABD, moduli, neutral surface, thermal curvature, ply stresses); beam and plate modes coated and bare | Tested | Kirchhoff, perfect bonding |
| Piezoelectric cantilever (unimorph, bimorph; series, parallel; electrode span; orientation; energy balance in the accounting framework) | Tested | lumped, first mode |
| Through-thickness conduction and electrical analysis with contact resistances; the layered electromagnetic solver on stacks | Tested | |
| Contact resistance in the thermal conduction problem and the coupled engine; stacks as physical systems with laws | Tested | |
| Optimizer adapter `matter`: thickness, angle, coverage, material choice, interface parameters; manufacturing constrained or rejected; Pareto | Tested | an optimized design is not a validated one |
| Manufacturing: process kinds, stated constraints, residual stress at the process temperature, records | Tested | `docs/materials/MANUFACTURING_AWARENESS.md` |
| Exploration (findings apart from hypotheses), mechanisms and cascades, transformation pathways with ledgers | Tested | deterministic; changes nothing |
| Laboratory link and the `matter.stack-metric` model; MatterService, Python, MCP, Matter panel, examples a–h | Tested | |
| Shell or solid finite-element models of layered bodies (the bell) | Missing | coated beams and plates only |
| Thermoelectric, magnetostrictive, photovoltaic, triboelectric, induction and chemical conversion | Missing | listed as mechanisms, not modeled |
| Finite-stiffness, frictional, diffusive, reactive and charge-transfer interfaces in the solvers | Missing | recorded and refused |
| Fields in two and three dimensions; CAD export; 3D field rendering; editing in the panel | Missing | through the service and files today |
| Tensor material fields (frames, local bases, analytic or sampled forms, sources; no extrapolation) read by the 3D layered and piezoelectric solids and stored in architectures for the analyses that declare `tensor-field` | Tested | `docs/materials/MATERIAL_FIELDS.md`, RES-FAM-021; element-constant in the solids |
| Manufacturing check: substrate classes, aspect ratios, tolerances the process cannot hold (violations), built-in stress margins, each layer's process tolerance | Tested | RES-FAM-022, `docs/materials/MANUFACTURING_AWARENESS.md` |
| Manufacturing-aware multi-objective design: the manufacturing constraint required by default, `report` flags every violating design, `ignore` refused; margins as quantities; power-law field exponents as variables; process tolerances for robust runs | Tested | RES-FAM-023, ADR-000236 |
| The 3D piezoelectric harvester of a stack (`piezoelectric-solid`): power, efficiency, coupling, energy balance; constants from tensor fields | Tested | RES-FAM-024; all piezoelectric layers on one load in parallel |
| 3D material view of a stack: region solids, layer boundaries, interfaces, directions, one field (properties, static stress / strain / energy density / displacement, temperature, electric field) with unit, range, sampling and solver; the magnetic field refused | Tested | RES-FAM-025, `docs/materials/MATTER_VISUALIZATION.md`; surfaces only (no volumes or isosurfaces) |
| CAD export of a stack's regions: STEP (AP214 faceted B-reps) and STL, what is not carried stated | Tested | RES-FAM-026, `docs/materials/CAD_EXPORT.md`; checked structurally, no third-party STEP reader available |
| The Matter editor: regions, layers, interface parameters, material fields, functions, processes; one described undoable revision per Apply; library materials never changed | Tested | RES-FAM-027, `docs/materials/MATTER_EDITOR.md`; adds no regions or interfaces |

## Release readiness (milestone 27) — `docs/requirements/release_readiness.md`, `docs/architecture/MILESTONE_27_GAP_ANALYSIS.md`

| Capability | State | Notes |
|---|---|---|
| Baseline gap analysis and the phase plan (REQ-CHAT-20261128-001..011) | Tested | the status classes V, L, P, X, N per capability |
| Licensing decision document | Done | the owner's decision recorded: the MIT License (`docs/release/LICENSING_DECISION.md`, `LICENSE`, `tools/release/LICENSE.txt`) |
| Decision-number integrity (ADR-000217 recorded as unused) | Tested | numbers are never reused |
| The deployment process and a concrete package lane (validate, clean-machine) | Tested | the process change approved by the owner (ADR-000230); both groups passed on the ZIP of commit `642f1cf` (REQ-CHAT-20261128-010, ADR-000239); publishing the LGPL sources beside a release is the owner's release step |
| Demonstration readiness audit (electric bell, energy-focusing metamaterial, resonant pendulum) | Tested | the audit; the scenarios depend on phases 3-10 (`docs/demos/DEMONSTRATION_READINESS.md`) |
| Flagship scenario files, each stage's capability checked against the catalogs (REQ-CHAT-20261128-011) | Tested | `demos/scenarios/*.json`, `DemoScenarios.*`; the bell not ready, the metamaterial and the pendulum partly ready (`docs/demos/DEMO_SCENARIOS.md`) |
| Recording infrastructure: captions with provenance, read-only exports into the run folder, frames at a fixed rate | Tested | `DemoStudioTest.CaptionsExportsAndFramesAreRecordedWithTheRun`; the video is assembled outside the application; no transient timeline |
| An independent reference for every solver, analysis, model and coupling | Tested | 71 entries checked against the live catalogs (`ReferenceResults.*`, `docs/verification/REFERENCE_RESULTS.md`); seven added by the audit; one experimental coupling a stated gap |
| Dimensional consistency of every declared unit; conservation of every energy converter | Tested | `DimensionalConsistency.*`, `Conservation.*`; found and fixed the split-ring resistance's "Ohm" (`docs/verification/TEST_COVERAGE.md`) |


## Architected-material engineering (milestone 32) — `docs/requirements/architected_matter.md`, `docs/materials/ARCHITECTED_MATERIAL_ENGINEERING_AUDIT.md`

Each row is added by the request that delivers it (REQ-CHAT-20261128-094..113), with its category (1 to 5).

| Capability | Category | Notes |
|---|---|---|
| The audit: what exists, what is missing, the dependencies and the request for each gap (RES-FAM-028, -029, ADR-000243) | 1 | a document; it adds no capability |
| Features inside regions: inclusions, voids, channels, lattices, cellular zones, embedded resonators, reinforcements, coatings, each with a shape and sourced dimensions (or the unit cell or geometry that defines it) and a material assignment; fractions stated, computed or unknown (RES-FAM-030) | 2 | records with geometry: no stack analysis resolves them (each says so); positions and overlaps are not checked; a network's relative density is not derived here |
| The origin of every value: provenance (with `calibrated`), unit, uncertainty and conditions (temperature, frequency, orientation, state); one report over regions, microstructures, interfaces, features and fields; unstated values listed, never given an origin (RES-FAM-031) | 1 | library materials keep their own provenance per property |
| Revisions: a calibrated, optimized or derived architecture is a new record naming its source revision, its basis, the evidence and what changed; the source is never replaced in place (RES-FAM-032); `EvaluateArchitecture`, `DeriveArchitectureRevision` | 1 | lineage inside one project; no merge of revisions |
| Hierarchy: levels (constituent to assembly) and references to lower-level architectures, multiscale representations, wave-structure unit cells, library materials and geometry, by id and never by copy; descending levels, cycles, stale and missing references checked; the resolved tree with a deep revision and where-used; a referenced architecture is not deleted (RES-FAM-033) | 1 | a wave-structure unit cell is named, not looked up; the levels are an ordering, with no physics attached |
| User-defined architecture: parametric geometry with a content key, imported files with a checksum, procedural representations, unit-cell assemblies with counts, spatial assignment, Boolean constructions recorded (RES-FAM-034) | 2 | no solid Boolean operations: the construction is recorded and the solid is not computed; imported files are named, not read |
| Architectural families as geometry: cubic, octet-truss and tetrahedral strut lattices, gyroid, diamond and primitive sheet lattices, closed cubic cells, custom implicit surfaces; relative density exact, first order or counted with its error; hybrids, graded cells, the parameter for a density; cells as voxel RVEs (RES-FAM-035) | 1 | cubic cells only; round struts with spherical nodes; stochastic foams and non-periodic lattices are the multiscale generators' and the wave structures' assemblies, not families here |
| Each family's own relations with direction, validity and source; a feature's fraction from its family (RES-FAM-036) | 2 | first-order relations for slender members; conduction checked against the voxelized cells; stiffness relations are cited, and checked by the elastic homogenization of a later request |
| Unidirectional fibre laminae (rule of mixtures, Halpin-Tsai) as in-plane orthotropic sets turned by the layer's angle (RES-FAM-037) | 2 | isotropic fibres and matrix; semi-empirical above a fibre fraction of about 0.6; no woven or random-mat models |
| Declared functions classed as measurable, stated, intent or label; twelve function kinds with their measuring quantity (RES-FAM-038) | 1 | acoustic absorption of a stack has no analysis here: such a target is reported as stated, not measurable |
| Grading functions: polynomial, layered steps, user-defined expressions, sums and products of fields, and a geometry-driven measure (distance from the nearest surface); read by every stack analysis (RES-FAM-039) | 1 | along one axis; a combination's terms share its axis; tensor gradings stay the material fields' frames and profiles |
| Orientation fields through a layer, principal directions, tensor rotation and the symmetry class of a stiffness in its basis; the anisotropy of a region reported (RES-FAM-040) | 2 | symmetry axes turned away from the basis are not searched for; trigonal symmetry is not distinguished; an orientation field turns about the stack axis only |
| Consistency checks that state the numerical finding and its physical meaning: tensors, in-plane constants, property ranges, units, orientations, continuity (RES-FAM-041) | 1 | nothing is repaired |
| Interfaces that respond: the through-thickness series stiffness against perfect bonding, displacement jumps, stored and dissipated energy per interface, interfacial damping (a model kind of its own), Coulomb contact states, initiation indices, parameters with provenance and uncertainty (`interface-response`, RES-FAM-042, RES-MECH-023) | 1 | one-dimensional: uniform tractions, no edge effects; contact as a state under the stated stresses, not a load history |
| Cohesive failure beyond initiation, fatigue of interfaces, rate-dependent friction | 3 | recorded and refused or reported as an index only: no damage evolution |
| Explicit microstructure: the voxel model of a feature's family cell or of a region's RVE, with resolved dimensions, voxel size, phase thicknesses in voxels, interfaces, the nominal feature in voxels, and the local fields of steady conduction per voxel; a model below the required voxels is reported under-resolved, never resolved (RES-FAM-043, RES-MSC-018) | 2 | voxel models: staircase surfaces, piecewise trilinear fields; local fields for steady conduction only; local elastic fields are not reported |
| Elastic homogenization of a periodic voxel cell: the full 6x6 stiffness with its symmetry class, engineering constants, isotropic average, density, quasi-static wave speeds and impedances; a derivation method with stated reliability (`rve.elastic-stiffness`, RES-MECH-024, RES-MSC-019) | 1 | isotropic phases, perfect bonding; trilinear voxel elements are too stiff for members of few voxels (reported); no dynamic effective properties |
| Effective properties of a feature's or a region's cell as tensors, with the family's relation beside the computed value (`homogenize`: elastic, thermal; RES-FAM-044) | 2 | electrical conductivity and permittivity through the stored-RVE derivations only; no effective magnetic permeability |
| Validity of homogenized descriptions: wavelength, cells across the component, the cell's resonance, grading, contrast, anisotropy and periodicity, each with its ratio, thresholds and status; unknown inputs are not assessed; the apparent conductivity of finite blocks of cells against the periodic value (RES-FAM-045) | 2 | thresholds are stated conventions; the cell's first resonance and the wave speed are inputs, not computed here; the finite-block study is for steady conduction |
| The multiscale transfer: a cell homogenized, assessed, assigned to a region as computed fields in a new revision, read by the 3D component analyses, and returned to for local fields; the mapping kept and reported stale when the cell changes (RES-FAM-046) | 2 | elastic and thermal; uniform effective fields per region (no concurrent FE2 coupling); uncertainty is the homogenization's stated reliability, not a propagated distribution |
| Process descriptions: the kinds of the request (material extrusion, vat photopolymerization, casting, composite layup, user-defined beside the earlier ones), a catalogue of constraints with units (sizes, overhang, bridges, supports, enclosed voids, tool access, finish, tolerances, compatibility, layer orientations), descriptions read as stated, not stated or wrong (RES-FAM-047) | 1 | values are the architecture's own, with their source: no process database is shipped |
| The process-induced state: each effect marked simulated, measured, metadata or not known (RES-FAM-048) | 2 | simulated: thermal-mismatch stress and curvature only; no process simulation (melt pool, cure, sintering) |
| The manufacturability report of internal geometry: geometry, feature size, support (strut inclinations, bridges, flat sheet area, enclosed voids), tool access, a second material, build-orientation sensitivity, expected deviation with its effect on the solid fraction, and the layer check; feasible only when every question is answered and none violated (RES-FAM-049) | 2 | seven build directions tried; supports' removal, drainage holes, distortion during the build and tool access beyond channels are not assessed |
| Architecture as a design variable: feature dimensions, the solid fraction and the family of a cell, constituent fractions; cell quantities from homogenization with partly filled voxels; manufacturing from the report of the internal geometry; inverse designs and process tolerances for robust runs (RES-FAM-050) | 2 | cell values at search resolution rank designs and are flagged when not resolved; local search results, not global optima; no defect placement and no free cell topology |
| Multiphysics coverage of an architecture: each behaviour with its analysis, its metrics and how its domains are connected (coupled, one-way, independent, not modeled), and whether the analyses accept a stack; Euler buckling of the stack, heat capacity per area, electrostatic field concentration in a cell (RES-FAM-051) | 2 | thermomechanics is one-way with a uniform temperature change; no acoustic-structural interaction, no piezoelectric cell homogenization, no local buckling; wave behaviour is the wave-structure analyses' |
| Atomistic bridge as a recorded workflow: define, execute, validate (convergence, stability, scope), extract, uncertainty, units, a transfer plan to a derived architecture revision, read by the continuum analyses (RES-MSC-020) | 2 | runs with the in-house static lattice only (noble-gas pair potentials, 0 K); LAMMPS and GROMACS stop at "not available"; no orientation average for polycrystals; force-field uncertainty not estimated |
| Characterization of architected materials: specimen record on a study (revision, process, orientation, method, instrument, calibration status, conditions, uncertainty), specimen held against the model's revision and processes, measurement kinds mapped to models, laboratory model `matter.cell-property`, measured dimensions as an as-built plan (RES-FAM-052) | 2 | linear slopes only for stress-strain and force-displacement; acoustic absorption not modeled; no image analysis; constituent properties are not parameters of the cell model |
| Calibration of architecture parameters to a derived revision: identified parameters applied with provenance, uncertainty and evidence; unidentified ones kept and listed; validation evidence kept apart from calibration data; repeatability statistics (RES-FAM-053) | 2 | material properties of library materials are calibrated as materials, not through an architecture; no Bayesian or multi-specimen hierarchical calibration; repeatability is a statistic of stated values, not an automatic analysis of repeated datasets |
| The internal architecture in the visualization engine: voxel phases with their roles, interfaces, grain axes, the representative tiling; local conduction and electrostatic fields over the cell and a local region; the homogenized conductivity as a tensor dataset with its directional surface; the levels component, representative, cell and local labelled resolved or homogenized (RES-VIS-003); thin-feature and overhang maps against the process; a laboratory comparison as measured, predicted, residual and uncertainty on the measured points; the service evaluation `visualization`; the Matter panel registers the datasets in the workspace (RES-FAM-054) | 2 | voxel models only; no local stress or strain inside a cell (its effective stiffness only); the component level shows the conduction tensor; overhangs for axis-aligned build directions; no process-induced field (no process simulation); the panel keeps its own drawing of the stack view, which is also an engine dataset |
| The Architected Matter workspace: the fifteen parts of the work and the fourteen steps of the guided workflow read from the project (done, attention, open, not applicable) with their evidence and where each is done, and the next step; the Matter panel's Workspace and History tabs; the comparison of architectures by geometry, constituent and effective properties, mass, uncertainty and the laboratory's agreement beside the analyses' metrics ; the workflow actions matter.workspace, matter.manufacturability, matter.homogenize, matter.revise and the built-in review matter.architecture-review (RES-FAM-055) | 2 | a reading of the project: it does not judge a step beyond the findings it names; the laboratory steps are not scripted by the workflow engine (the guided review covers the guide, manufacturability and a cell's homogenization); mass per area of the first stack only |
| Demonstration K, Architected Matter: AP-1 (a graded printed lattice core between brazed skins, a bonded PZT skin) in ten scenes through the Matter panel - regions, layers, the lattice resolved, interfaces, graded density and stiffness, the model with the homogenized tensor and the scale separation, static and thermal response, joints' failure index, the full manufacturability report (a finer lattice infeasible), three architectures compared at the same mass; run steps `matter.analyze`, `matter.view`, `matter.visualize`, `matter.manufacturability`, `matter.compare`, `matter.evaluate`; the comparison and the Manufacture tab judged by the full report, graded regions averaged through the thickness (RES-FAM-056, ADR-000329) | Tested | no experimental correlation, unit-cell zoom, resolved-against-homogenized component or optimization scene (REQ-CHAT-20261128-112); the panel analyses use an effective core; the deformed shape is not drawn |
| Scientific validation of the architected-matter work (Part XV, RES-FAM-020): every item of geometry, materials, multiscale, interfaces, manufacturing, experiments and visualization mapped to its test and independent reference; benchmarks added for the stiffness rotation, an off-axis ply, the two-phase Hashin-Shtrikman bounds, Levin's expansion range, Hashin's composite cylinders, the homogenized against the exact layered wave and contact resistances in series, and the calibration's estimate and residuals in closed form (`docs/materials/ARCHITECTED_MATTER_VALIDATION.md`, REQ-CHAT-20261128-113) | 1 | found and fixed: the thermal expansion estimate was described as uniform stress (it is Turner's uniform strain; two phases now carry Levin's exact range as bounds), and an interface model without its parameter was read through a null pointer; stated, not benchmarked: transient homogenized conduction, a process residual stress against the thin-film closed form, the tensor display of a turned region, the stack views beyond their extremes; the error of a homogenized wave speed depends on the contrast (1.2 % at lambda/a = 10 and 10 % at 4 for steel and epoxy) |

## Adaptive resonant systems (milestone 34) — `docs/requirements/adaptive_systems.md`, `docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md`

Each row is added by the request that delivers it (REQ-CHAT-20261128-123..132), with its category (1 to 5). Everything in this section is computed on lumped models; nothing is measured and nothing drives a hardware output.

| Capability | Category | Notes |
|---|---|---|
| The audit and capability matrix (RES-ADS-001, ADR-000244) | 1 | a document; it adds no capability |
| State model dx/dt = f(x, u, p, t), y = g(x, u, p, t) with named variables, units and roles (`src/core/dynamics`, RES-ADS-002) | 1 | models are built by code (the lumped networks); there is no editor for arbitrary equations |
| Time integration: Runge-Kutta 4 (fixed step) and Dormand-Prince 5(4) (adaptive), diagnostics, step-convergence study (RES-ADS-003) | 2 | explicit methods only: a stiff system is detected and reported, not integrated efficiently; no implicit, Newmark, generalized-α or symplectic method |
| Nonlinear components on lumped networks: polynomial stiffness, pendulum, piecewise stiffness with a gap, saturating spring, quadratic drag, amplitude-dependent damping, regularized Coulomb friction; energy ledger by mechanism and element (RES-ADS-004) | 2 | lumped coordinates only; no hysteretic element with internal state, no impact with restitution, no nonlinear element in the finite-element models |
| Duffing oscillator (hardening, softening, linear limit; free, forced, transient, steady state) and pendulum, against elliptic-integral periods, the linear closed form and harmonic balance (RES-ADS-005) | 1 | the steady state reached depends on the initial state and is not assumed unique; a softening oscillator leaving its well is reported |
| Studies run by `AdaptiveSystemsService` (`DescribeAdaptiveSystems`, `RunAdaptiveStudy`), Python and MCP; results repeat their configuration (RES-ADS-006) | 2 | one kind so far (`nonlinear-transient`); studies run synchronously and are not stored in the project; no panel yet |
| Nonlinear frequency and amplitude response: stepped sweeps up and down, hysteresis, jumps (as observations), the linear prediction, and the branch of periodic responses by continuation (`nonlinear-frequency-sweep`, `nonlinear-amplitude-sweep`; RES-ADS-007) | 1 | lumped networks; sweeps reach only stable responses; isolated branches are not found |
| Stability: equilibria by Jacobian eigenvalues, periodic responses by shooting and Floquet multipliers, limit cycles (`stability` study; RES-ADS-008) | 2 | local statements only, and stated as such; no global (Lyapunov) stability, no basins of attraction |
| Bifurcations with their evidence: saddle-node, period-doubling, Neimark-Sacker along a continued branch; Hopf of an equilibrium (RES-ADS-009) | 2 | detection on one branch; no branch switching, no continuation of period-doubled or torus branches, no chaos measures |
| Coupled nonlinear resonators: nonlinear coupling elements, energy by resonator and by coupling, dissipation and external work, transfer and localization, modes of the linearized network (`coupled-resonators`; RES-ADS-010, -011) | 1 | lumped; beams and membranes through their modal parameters; independent resonators are refused as an array; internal resonance and synchronization are not analysed by a dedicated method |
| Resonance tracking: spectral peak (response frequency), phase, response fit and ring-down (natural frequency); uncertainty, signal quality, confidence, latency, drift, lock and loss of lock; invalid estimates with reasons (`resonance-tracking`; RES-ADS-012..014) | 2 | one frequency per tracker; no recursive adaptive filter; verified on simulated (synthetic, labelled) signals only: no tracker has been run on a measured signal |
| Control architecture on state models: PID (anti-windup, derivative on the measurement, feedforward), linearization, zero-order hold, controllability, observability, pole placement and observer gains for one input (RES-ADS-015, -016) | 1 | no LQR, MPC, multi-input placement, gain scheduling or automatic tuning; state feedback is in the module and its tests, not a study kind |
| Sensor models (rate, bias, scale error, noise, quantization, range, latency, calibration, dropouts) and state estimation: Luenberger observer, Kalman filter with multi-rate fusion, extended Kalman filter (RES-ADS-017) | 2 | no unscented or particle filter; a late reading is treated as current; sensors are models: none is connected to an instrument |
| Closed-loop simulation with performance metrics; poles, gain, phase and delay margins of the linearized loop, agreeing with the simulation at the margins (`closed-loop`, `linear-analysis`; RES-ADS-018) | 2 | stability results hold for the linearized loop only and say so; one control input |
| Model-level operating constraints: actuator limits, envelopes, fault, sensor-invalid, shutdown and disabled states, loss-of-measurement behaviour (RES-ADS-019) | 2 | constraints of a simulation, not a hardware safety function; no hardware output exists in this module |
| Tunable springs and dampers with the parametric work of tuning in the ledger (RES-ADS-020) | 1 | no tunable mass |
| Tuning mechanisms: axial preload of a pinned beam, capacitive shunt of a piezoelectric transducer; actuators with range, rate, lag, backlash and energy (RES-ADS-021) | 2 | two mechanisms; anything else is an idealized control input and is labelled so; no switched capacitor bank, moved mass, variable geometry or material-state tuning |
| The tracking and retuning loop with verified adjustments, hold on loss of estimate, a supervisor over several resonators, and the comparison with the same plant without the loop (`adaptive-resonator`; RES-ADS-022) | 2 | tracks the excitation by the spectral peak only; the loop is a simulation and drives no hardware |
| Tunable band gap of a mass-in-mass lattice: dispersion and finite-chain transmission per resonator stiffness (`tunable-bandgap`; RES-ADS-022) | 2 | a static parameter variation, labelled; no time-varying lattice, no switchable inclusions, no adaptive waveguiding |
| REH-1A: the piezoelectric cantilever harvester in the time domain with fixed, passive nonlinear, actively tuned, multi-resonator and adaptive multi-resonator modes under one environment (`adaptive-harvester`; RES-ADS-023, -024) | 2 | REH-1 of Prompt 33 does not exist: the baseline is the existing cantilever model; the acoustic stage is not modelled (the base acceleration is given); one mode, a resistive load, no peak stress |
| Net useful energy: gross output and control consumption by term (sensor, electronics, standby, actuator, supplied parametric work) with a configurable boundary; modes compared on net energy with stated verdicts (RES-ADS-025) | 1 | conditioning as one efficiency; no storage element |
| Joint physical and control optimization: the `adaptive` adapter of the optimization framework evaluates the complete closed-loop study per candidate; physical and control variables; objectives and constraints on the run's outputs (RES-ADS-026) | 2 | quantities of the lumped loop only: no peak stress, strain, control voltage, stability-margin or manufacturing constraint; structural choices are not variables; one simulation per candidate |
| Scenario sets with per-scenario, mean and worst-case quantities; probabilistic evaluation through the framework's robust settings (RES-ADS-027) | 2 | scenarios are a stated finite list, not a distribution |
| Views of adaptive studies: curves from the result's own numbers for every study kind, branches split by computed stability, Poincaré sections, one shared time with a read-out of every signal (RES-ADS-028) | 2 | data for the existing line plot; the visualization engine is not integrated: no 3D geometry, field, stress, strain or mode-shape display in step with the plots; no stability regions; dashed curves are drawn as points |
| Adaptive Systems panel: a study from the kind's example, run, viewed, kept in the project; stored studies and views through the automation interface (RES-ADS-029) | 2 | the study is edited as JSON (no form per component, no block diagram); runs in the calling thread; results are not stored |
| ARS-1, the reference study: REH-1A as fixed linear, passive nonlinear, actively tuned and adaptive coupled array under one documented environment; the table and the answers to its seven questions built from the runs (RES-ADS-030, -031) | 2 | lumped models; no peak stress; the acoustic stage is not modelled; stability judged from the simulated record, no margin; **not experimentally validated: no measured data** |
| ARS-1 at full depth: sensitivity to stated variations, the drift rate the loop follows, the break-even drift span and control power (RES-ADS-032) | 2 | finite sets of variations, rates and spans, not distributions |
| Demonstration N, the Resonant Pendulum: two pendulums clamped on one steel torsion rod (the rod's twist their only coupling), the model from the apparatus' geometry and the project's materials; the modes, the lossless release and each mode, a damped release, a resonance sweep with the steady power balance, the build-up at each peak, every ledger; the pendulums animated in the viewport with markers on their paths and the plots at the same time; ten scenes in Demo Studio with the profile's checks and the report in the run folder (RES-ADS-033..036) | 2 | simulation-based, nothing measured; point masses on massless arms, the rod's inertia neglected, viscous dampers, a constant drag coefficient; the presentation plays this demonstration's runs (no general timeline for other networks) |

## Programmable matter and reconfigurable wave structures (milestone 35) — `docs/requirements/programmable_structures.md`, `docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md`

Each row is added by the stage that delivers it (REQ-CHAT-20261128-133..142), with its category (1 to 5). Stage 1 is a description: no physics is computed from it yet.

| Capability | Category | Notes |
|---|---|---|
| The audit, reuse map and architecture (RES-PGM-001, ADR-000258) | 1 | a document; it adds no capability |
| The description of programmable structures: components with identity, frames, shapes, mass properties, referenced materials and material states, parameters with units; fixed, revolute and prismatic joints; connections whose states are physical engagements; mechanisms; sensors; the design kept apart from the current configuration (`src/core/programmable`, RES-PGM-002) | 2 | the description itself computes nothing: closed loops, interference (stage 2) and actuator force, timing and energy (stage 3) are built on it; sensors are described, their signals are recorded data |
| Permanent identity, validated and revisioned design edits with their history (RES-PGM-003, -004) | 1 | edits through the core functions, the service and the panel as undoable steps (stage 8) |
| Configurations with intent, content-keyed geometry, material and topology revisions, stale detection; save, restore, compare by physical differences with their mechanisms; forward kinematics; the record of state changes with fidelity (RES-PGM-005..007) | 2 | the comparison lists physical changes, not changes of behaviour: no analysis reads a configuration yet (stages 4 to 7); every state change so far is idealized (set by the designer) |
| The versioned document and the project extension `programmable` (RES-PGM-008) | 1 | versions 1 and 2 migrate to the current schema; exposed through the service, Python and MCP (stage 8) |
| Reconfigurable geometry: revolute and prismatic joints for hinged, sliding, rotating, telescoping, variable-angle and repositionable members and adjustable apertures; closed loops (linkages, foldable and deployable chains) by coincident, distance, point-on-line and angle constraints solved within the joint limits, with rank, mobility and redundancy; contact constraints checked (RES-PGM-009, -010) | 1 | Gauss-Newton closure from a guess: another assembly mode is reported, not searched; no contact forces (contacts are checked, never enforced) |
| Interference: exact convex distances (GJK) of boxes, spheres, capsules and cylinders, clearances, the envelope, connection integrity, configuration validity; paths checked between their samples by conservative advancement (RES-PGM-011, -012) | 1 | no penetration depth; for closed loops the passive joints are assumed monotone between samples (stated); the discrete method says what it misses |
| Connectivity graph and topology metrics (components, detached parts, loops, bridges, algebraic connectivity, chains, edge-disjoint redundancy), changes between configurations (RES-PGM-013) | 1 | graph connectivity only: not a stiffness or a transmission, and stated so |
| The mechanical element of each connection state, the energy and momentum of switching a connection (plastic engagement, released and supplied spring energy), reconfigurable lumped resonator networks along a direction (RES-PGM-014) | 1 | the lumped network is one-dimensional and translational; contact and controlled connections are refused there; a stiffness varying continuously with a mechanism is not modelled (discrete states only) |
| Actuators with stated limits (force or torque, speed, acceleration, continuous rating, efficiency, regeneration, holding and standby power, lag, backlash; switches with time and energy), their command behaviour by the control module's actuator model (RES-PGM-015) | 2 | stated numbers: no motor, amplifier or thermal model; manual and material mechanisms are idealized and labelled |
| Transition planning: release, motion on trapezoidal or triangular profiles within the limits (synchronized or sequential), engagement (RES-PGM-016) | 1 | joint-space profiles only: no path optimization around obstacles (sequences through configurations: stage 6) |
| Transition mechanics: rigid-body Lagrange dynamics along the commanded motion with gravity, springs, friction and damping, closed loops projected; forces, work, electrical energy, recovered energy and drive losses, with the work balance's residual (RES-PGM-017) | 1 | rigid components; free passive joints of open chains must be held by their friction (forward dynamics of free joints is not modelled) |
| Transition feasibility under the actuators' and the structure's limits, the followed path's interference, latched connections and settling; performing only feasible transitions (RES-PGM-018) | 1 | the path is checked on 60 sampled states of the motion, linear between them |
| Reconfiguration as a dynamic process: engagements after settling with their switching effects, a spring-mounted base's response to the drives' reactions (RES-PGM-019) | 2 | a staged, one-way approximation for the base; no elastic vibration of the components, no wave field during the transition |
| Transition scheduling by time, signals (conditions, resonance estimates, controller outputs, energy) with hold times, and commands, within feasibility, dwell and the safety monitor's state (RES-PGM-020) | 2 | logic over recorded signals; drives no hardware |
| Frame models of configurations: beams as Euler-Bernoulli frame elements, hinges by end releases, discrete springs and point masses (additions to the mechanics domain's frame model), supports from joints and connections to the ground (RES-PGM-021) | 1 | frames only (no plates or solids of programmable structures); hinges about a member's section axes only |
| Configuration-dependent statics, modes, forced response, stresses, reactions, strain energy and linear buckling by the consistent geometric stiffness (RES-PGM-022) | 1 | linear, small displacements; buckling is a bifurcation analysis without imperfections or torsional terms |
| Load-path comparison and structural validity against stated allowable stresses and a required buckling factor (RES-PGM-023) | 2 | a member without a stated allowable stress is reported, not assessed |
| Material-state changes of components and effective properties of the finite structure (RES-PGM-024) | 2 | no homogenization of periodic lattices |
| Manufacturing against stated constraints (process, feature size, clearance), joint-tolerance sensitivity, assembly order, material pairs, wear-sensitive interfaces (RES-PGM-025) | 2 | accessibility, assembly feasibility, actuator placement, material compatibility and service life are not assessed (no fatigue or wear model) |
| Export of configurations as named faceted solids (STEP, STL) with the assembly document (RES-PGM-026) | 2 | no assembly tree, joint definitions or dynamic behaviour in the CAD file (listed with every export) |
| Plane-wave waveguide networks in the acoustic domain: ducts with Kirchhoff wall losses, junctions, side Helmholtz resonators, series apertures, rigid, anechoic, open and stated terminations, sources; the complete power balance; the cut-off stated (RES-PGM-027) | 1 | below the first cross mode only; no junction mass or evanescent fields; linear acoustics |
| Configuration-dependent wave propagation and routing from the components (channels, apertures, resonators) with joint-driven parameters, and the comparison of configurations (RES-PGM-028, -029) | 1 | the stated linear laws of driven parameters; frequency domain per configuration |
| Reconfigurable unit cells: the Bloch dispersion and gaps per configuration (an infinite periodic approximation, labelled) checked by the finite structure's network (RES-PGM-030) | 2 | duct-and-Helmholtz cells only; the full-wave solver is not run on these structures |
| Configuration optimization: the `programmable` adapter (saved configurations, driven joints, connection, material and service states) on the configuration check, the waveguide network and the transition mechanics, physical validity and reachability as required constraints (RES-PGM-031) | 2 | candidates are states of one design: dimensions are not variables; structural quantities are not offered by the adapter |
| Sequence planning through checked intermediate configurations by energy, time or steps (RES-PGM-032) | 1 | over the saved configurations only: no new intermediate states are invented |
| Supervisory selection from a measured condition with uncertainty, latency, hysteresis, dwell, energy budget and safe fallback (RES-PGM-033) | 2 | logic over recorded estimates; drives no hardware |
| Controller stability across configurations, gain scheduling with a passive fallback (RES-PGM-034) | 2 | the linearized loop only; no control during a transition |
| Transition and operating ledgers in the accounting framework with a stated boundary; the holding and standby cost of a configuration (RES-PGM-035, -036) | 1 | the rigid-body model's energy (the mount's ringing is a separate staged result); steady-state operating ledgers |
| Net useful energy of a reconfigurable harvester and the economics of reconfiguring (break-even dwell, cycles to recover a round trip) (RES-PGM-036, -037) | 2 | the harvesting load as a damper with a stated conversion efficiency; no electrical circuit model here |
| Programmable structures in the visualization engine: configuration geometry, connectivity, the simulated motion of a transition, the wave field along the channels, the frame model's response, drive and energy series as data-model datasets (RES-PGM-038) | 1 | datasets for the engine's layers; the wave field is the plane-wave amplitude along the channel axes |
| The Programmable Structures panel and the scene display of a state (RES-PGM-039); ProgrammableStructureService, its protobuf API, Python client and MCP tools (RES-PGM-040) | 1 | the panel shows the service's results; every change one undoable step |
| PWS-1, the programmable acoustic wave structure: the reference design in three configurations and its reproducible reconfiguration study (wave, resonance, structural, energy per configuration; the transitions' time, energy and mount transient; reachability; manifest) (RES-PGM-041, -042) | 1 | illustrative dimensions and actuators; plane-wave and lumped models; a simulation, nothing measured |
| Demo Q, Matter That Reconfigures: ten scenes from a static duct to the reconfigured structure, every number computed in the run (RES-PGM-043) | 1 | the covers are switch characteristics, not simulated motions; the 3D view shows the states and samples, the fields are plots |
| Programmable structures in the Experimental Laboratory: transmission, joint trajectory and transition energy models, the configuration state recorded with a measurement and checked before a comparison, the programmable-structure model link (RES-PGM-044) | 1 | no measured PWS-1 data; the comparison method is verified with synthetic data |
| Verification of the milestone (RES-PGM-045): every item of its verification section mapped to its test and independent reference (`docs/programmable/PROGRAMMABLE_STRUCTURE_VALIDATION.md`); closed forms per configuration (a connection created and removed, a cantilever in five configurations, a gate that makes a quarter-wave stub, a failed transition, the transition history through the project file, structure creation through the service); every capability's fidelity class and the classes none claims, in the catalog | 1 | verification against closed forms, not validation against a built structure; a failure part-way through a motion is not modelled (feasibility is decided before it starts); the panel does not create new structures |

## Physical information processing (Prompt 36) — `docs/requirements/physical_computing.md`, `docs/architecture/PHYSICAL_COMPUTING_ARCHITECTURE.md`

Each row is added by the request that delivers it (REQ-CHAT-20261128-143..152), with its category (1 to 5). Nothing in this section is a manufactured physical computer: every result states its computation class (physical, simulated, reduced-order, digital, hybrid), and no physical computing hardware has been built or measured.

| Capability | Category | Notes |
|---|---|---|
| The audit and the capability and dependency map (RES-PHC-001, ADR-000259) | 1 | a document; it adds no capability |
| The physical computing data model (`src/core/computing`): task apart from the device, devices with physical networks, channels and declared encodings, configurations, encodings, excitations, readouts, calibration, noise and uncertainty models, references, benchmarks with a system boundary, validation records; units checked and converted; realizability and the layer map (RES-PHC-002, -003) | 3 | a description: no backend executes a design at this stage; every kind of the catalog is "specified" with the request that executes it |
| Five computation classes and the data labels, enforced on computation records (RES-PHC-004) | 2 | enforced on the record; the results that carry records arrive with the backends (REQ-CHAT-20261128-145 on) |
| Versioned, strictly read, content-keyed designs, devices and configurations with chained revisions (RES-PHC-005) | 2 | designs are not yet stored in the project; only version 1 exists, so there is no migration |
| `PhysicalComputingService` (`DescribePhysicalComputing`, `ValidatePhysicalComputingDesign`), Python and MCP (RES-PHC-006) | 2 | describe and validate only: no run, no stored designs, no panel yet |

| Information encoding and decoding: amplitude (signed and unsigned, dynamic-range floor), phase (gap between the extremes), frequency (tones resolved in their duration, inside the declared band), pulse-position time encoding (pulse in its slot, its band in the channel's), spatial, multi-channel; round trips; refusals with the reason (RES-PHC-007, -008) | 1 | signal mathematics on the channels' quantities: no physical network acts between the encoder and the decoder at this stage (the backends come with REQ-CHAT-20261128-145); steady carriers only for amplitude and phase; no coherent multi-level (QAM-like) encodings |
| Symbol decisions with their margin and the error probability the stated noise implies, verified against the noncoherent orthogonal M-ary formula (RES-PHC-009) | 1 | white Gaussian noise; orthogonal tones and non-overlapping slots; intersymbol interference from a network's ringing is not in the formula |
| The readout chain: first-order bandwidth, sampling with jitter and a phase-reference clock offset, `control::Sensor` (gain error, offset, noise, clipping, quantization, latency), calibration, decoding; the decoded uncertainty from noise, quantization, calibration gain and phase, phase reference and jitter (RES-PHC-010, -012) | 1 | models of sensors acting on simulated or synthetic signals only: measured data enter through the laboratory (REQ-CHAT-20261128-151); no anti-aliasing filter beyond the first-order bandwidth, no 1/f noise, no cross-axis sensitivity, no temperature drift |
| Calibration of a readout against a known reference signal (gain, phase, offset with their uncertainties) into a new profile; cross-channel ratios with their uncertainty (RES-PHC-011, -012) | 2 | one frequency per calibration; drift is stated by the profile's validity date, not modelled |
| Backends on the existing solvers: `mechanical.lumped-network` (oscillators), `acoustic.helmholtz-network` (the N-resonator generalization of `coupledHelmholtz`, resistances evaluated at each frequency), `acoustic.free-field` (`propagationMatrix`), `acoustic.fdtd` (`fdtd::run` on a 3D grid around the nodes); configurations applied; computation records with the omitted effects (RES-PHC-013, -015, -016) | 1 | lumped models are reduced-order and say so; the Helmholtz network freezes its resistances at a reference frequency in time-domain runs; the FDTD backend models free-field devices only (no scattering objects); no frequency-domain finite elements |
| The transfer matrix H(w) of lumped networks between chosen inputs and outputs (displacement, velocity, acceleration), with frequency-dependent damping and the power balance (`oscillators::transferMatrix`, RES-PHC-014) | 1 | constant mass and stiffness |
| Digital references and error metrics (RES-PHC-017) | 1 | the benchmark built on them comes with REQ-CHAT-20261128-147 |
| Operations end to end: weighted combination, interference combination, cancellation (the weights a configuration realizes, the combined field's intensity), frequency-selective filtering and band separation (transfer function against the second-order band-pass, test tones in time), delay, phase shift, linear transform (realized against numeric), convolution (by the network's own impulse response), correlation (hybrid: digital analysis of physical outputs), feature extraction (peaks against eigenvalues, measurements kept); energy balance and +1 % parameter sensitivities (RES-PHC-018..020) | 1 | ideal readout inside these runs (the sensor chain of REQ-CHAT-20261128-144 is applied by the reference application and the laboratory); no physical correlator; a convolution's kernel is the network's own impulse response, never an arbitrary one; amplitude-encoded inputs for combinations |
| The computational topology as a physical graph: nodes with their components, edges classified (abstract, mechanical, acoustic) with whether the model builds them, coupling coefficients from the model's matrices, effective transfer at the natural frequencies (RES-PHC-021) | 1 | coupling coefficients for lumped networks; a free field has none (stated) |
| Configurations of one structure compared on one operation against its stated precision (RES-PHC-022) | 2 | each configuration is a complete run; no search over configurations (Prompt 37's inverse design) |
| Transitions between configurations: an actuator path (rate limit, lag, power figures) changing stiffness and damping under the operating drive, the tunable-network ledger with the parametric work per element, actuator energy and travel, settling against the target's phasor solution, measurement time (RES-PHC-023, -024) | 2 | mechanical lumped networks only; no tunable mass; the actuator acts open loop; Prompt 35's programmable structures are referenced through physicalRef, their mechanisms are not executed here |
| Benchmarks of operations on configurations: which references exist, accuracy, noise through the readout (repeatability, SNR, normalized error, input SNR, excitation noise), Monte Carlo tolerances against the linear estimate, environmental drift, input perturbations (RES-PHC-025..028) | 1 | the noisy readout is applied to decoded-value operations (combinations); filters report accuracy and robustness; Gaussian white noise; no measured data: every figure is simulated |
| Distinguishable output levels from the measured (simulated) repeatability with the nearest-level rule and its error probability (RES-PHC-029) | 1 | a practical figure from the model's readout, not a Shannon capacity and not measured on hardware |
| Cost inside a stated system boundary: latency (settling, propagation, readout window, sensor latency), throughput, energy per operation (each component counted only with a figure and its source), size, hardware complexity, calibration burden, readout and reconfiguration overhead; a digital comparison only with stated digital figures and a complete boundary (RES-PHC-030) | 2 | decoding time is not counted; the digital figures are stated by the user, never measured here; the energy of the physical network is its supplied power over the operation time |
| Nonlinear networks (polynomial springs on the lumped mechanical network) with their stable states, barriers and eigenvalues; threshold and hysteretic memory by force pulses against a digital threshold and set-reset register (RES-PHC-031, -032) | 1 | one-dimensional switching read as the nearest stable state; pulses of one shape (Hann); no contact, impact or distributed elements |
| Characterization: quasi-static loop and hysteresis, the pulse's realized threshold and sensitivities, switching probability under seeded force noise, initial-state basins (RES-PHC-033) | 1 | white force noise held over a fiftieth of the pulse; finite grids and trial counts, stated |
| Chaos told apart from deterministic response by the largest Lyapunov exponent, with the prediction horizon (RES-PHC-034, -035) | 1 | one exponent (the largest) from two trajectories; no Poincare-section analysis or correlation dimension |
| Requests of every kind (operation, benchmark, compare, topology, transition, characterize, field) as one JSON entry; views from the result's own numbers with the pipeline of the operation's stages; the wave field of a free-field configuration from the field evaluator as a visualization dataset (RES-PHC-036, -037) | 1 | plot data for the line plot; the field is a plane at one frequency (no animation in time here); lumped networks have no spatial field |
| PhysicalComputingService: designs kept in the project (undoable), runs synchronous and as jobs with cancellation, results, views; the contract, Python and MCP (RES-PHC-038) | 1 | a job's progress is reported only at its end |
| The Physical Computing Studio panel: design from the example, validation with places, kept in the project, requests run, views, records, provenance (RES-PHC-039) | 2 | the design is edited as JSON (no graphical network editor); runs in the GUI thread |
| RAPN-1: four Helmholtz resonators, three necks, three configurations, three operations (band selection, cancellation, features) in `examples/computing/rapn-1.resonant`; the table, configuration effects, best cancellation frequencies and answers from the runs; checks against the plane-wave stepped-duct model, the phasor solution and the power balance; the measurement through modelled microphones (RES-PHC-040..042) | 1 | lumped acoustic model; illustrative dimensions; no RAPN-1 has been built or measured; no full-wave model of the network's geometry is compared |
| Experiments in the laboratory: excitation signals (harmonic, multitone, sweep, band-limited noise); synthetic acquisition (periodic from the frequency response or transient in time) imported into the laboratory and labelled synthetic; the laboratory model `computing.network-transfer` and the model link `physical-computing-design`; H1 estimation from a response and its reference of one run and the step `frequency-range`; the eleven-step workflow with labels (RES-PHC-043..047) | 4 | no acquisition hardware is driven: live acquisition goes through the experiment framework's devices; the synthetic data come from the same model family that is calibrated (it verifies the workflow, it is not physical evidence) |
| The full-wave model of a Helmholtz network: its layout in three dimensions, rigid walls in the FDTD grid (plugs, sleeves, the staircase reported), the cavities against the lumped network of the design and of the grid's geometry, the modes, the grid study, frames on two planes; recorded runs for machines without a CUDA device (RES-PHC-048..050) | 2 | the solver is inviscid and staircases the walls; on RAPN-1 the full-wave resonances lie a few per cent below the lumped network's (stated in the full-wave report); a network whose couplings form a loop cannot be laid out |
| Demo R, Computing With Waves: twelve stages from the problem to the interpretation in the Studio and the 3D view, the full-wave field played in step with the lumped computation, a configuration change, measurement through modelled microphones, decoding, the digital reference, accuracy and uncertainty; unattended, with its artifact manifest (RES-PHC-051) | 1 | RAPN-1 is a design: nothing is measured; without a CUDA device the field is the recorded run |
| Documentation and governance: API and MCP, fidelity and limitations, validation procedures, the catalog's implemented and specified kinds (RES-PHC-052) | - | the specified kinds (e.g. physical correlation) stay specified and are refused when run |


## Programmable physical computing (Prompt 37) — `docs/requirements/physical_computing.md`, `docs/architecture/PROGRAMMABLE_PHYSICAL_COMPUTING_ARCHITECTURE.md`

Each row is added by the request that delivers it (REQ-CHAT-20261128-163..172), with its category (1 to 5). Prompt 37 extends Prompt 36's architecture with the field-programmable constitutive materials (Prompt 36, `fpcm.md`): element parameters computed from material states. Nothing in this section is a manufactured device: PAPN-1 is a design, and every result states how it was computed.

| Capability | Category | Notes |
|---|---|---|
| The audit of programmable physical computing and its architecture (RES-PHC-053, ADR-000294) | - | a document; it adds no capability |
| Programmable elements on a device and material-state settings on a configuration, referring to the project's field-programmable materials and regions at their revisions; the material layer; the axial-strip geometry in the catalog (RES-PHC-054, -055) | 2 | references are checked and staleness reported; nothing computes a programmed element yet (its stage arrives with REQ-CHAT-20261128-164, -165) |
| The physical transfer relationship H(omega; q, c) as a record with its configuration's key (RES-PHC-056) | 2 | the record only; its computation arrives with the programmed network |
| The material stage of a cell: its commanded control, its state and its constitutive response through the field-programmable mechanisms (RES-PHC-057) | 1 | quasi-static, at material points; the linear piezoelectric shunt law checked against its closed form |
| Material-state encoding: a value carried by a material state over a declared support, decoded through the constitutive property with its accuracy, uncertainty and resolution (RES-PHC-058, -059) | 1 | the encoding's stated readout uncertainty; the decoder inverts the stated constitutive law |
| Programmed element parameters: a configuration's material states computed into its elements (the strips' axial stiffness, a resistive shunt's loss at each frequency) (RES-PHC-060) | 1 | frequency-dependent configurations stay unresolved without a frequency, and say so |
| The programmed network and its transfer H(omega; q, c); the resonant piston path between two cavities (`acoustic-piston`) with its faces' fluid mass (RES-PHC-061, -062) | 1 | lumped: a rigid piston, quasi-static strips |
| Operations on programmed devices through the Prompt 36 pipeline, each result with its material states (RES-PHC-063) | 2 | the operations and references are Prompt 36's |
| Inverse design of physical computation: the optimization framework's adapter `computing.inverse-design` searches cell shunts and capacitances on the declared bank, strip orientation, resonator and coupling parameters, couplings and boundary springs built or left out, flanges and the channels used for an operation, after its feasibility check; every candidate through the material and network checks; accuracy, bandwidth, SNR, size, control energy, switching time, robustness, repeatability, manufacturing and readout complexity; Pareto and robust optimization; a Studio template (RES-PHC-064..067) | 2 | lumped backends only; no electrode voltage (no mechanism programs an element by a voltage), no resistive shunt, no region-material choice, orientation only as the strips' axis; the switch energy and the setting repeatability are stated figures; complexities are counts; a result is a prediction of the model (RES-PHC-068) |
| Digital reference, benchmarking and numerical integrity of programmable computing: the references' provenance (experimental: none exist, stated), the output's dynamic range, a digital system compared only inside an equivalent boundary and never with a passive network alone, benchmarks of programmed devices through their material states, the numerical integrity of every configuration's model (convergence, time step, frequency resolution, boundary, mesh, dispersion, energy, phase, stability, settling, sampling, material state) with the claims its record permits, one fidelity label; the request kind `integrity` (RES-PHC-069..071) | 2 | checks at one tone and one grid, not a proof at every operating point; the FDTD's own balance and grid study stay with the full-wave check; the service's requests carry no materials' workspace, so programmed configurations are benchmarked through the core function; nothing measured |
| The Physical Computing Studio as modules A..K over one design (task, architecture, material programming, input encoding, simulation, readout and decoding, digital reference, benchmarking, comparison, experimental validation, provenance) with tables, section editing validated whole, design-aware request templates, the existing editors opened (geometry, material library, Material State, resonators, metamaterial cells, Programmable Structures, Laboratory), a network imported and a configuration made from a programmable structure; programmed designs run through the project's field-programmable materials by every request kind; the kinds program, transfer, encode, material-encoding, reference and decode; views grouped by stage with control, material and constitutive stages and a filter's error across the band; EditPhysicalComputingDesign (chained revisions), ExportPhysicalComputingResult and CreatePhysicalComputingExperiment in the API; the provenance of every run; an example project with its materials (RES-PHC-072..077, ADR-000304) | 2 | design parts are edited as JSON in their modules, no graphical network editor; the materials are read from the project, not edited (REQ-CHAT-20261128-160); every programmed element is shunt-controlled, so no control field is solved; no wave propagation through a programmed material in a computing backend, cells plotted by index, transitions shown as envelopes; sensors are the readout's models and hardware is reached only through the laboratory (synthetic acquisitions are labelled); the laboratory model of programmed networks is REQ-CHAT-20261128-172's |
| Programmed networks in the Experimental Laboratory: the laboratory model, the synthetic acquisition and the workflow through the project's field-programmable materials; the material's parameters (Young's modulus, d31, eps33^T) as laboratory parameters, never a programmed stiffness; a calibration applied as new revisions beside the originals (a calibrated material copy, region, device and configuration, or a calibrated configuration), validated on held-out data; Demo T, The Programmable Physical Computer, on a two-cavity network whose piston's suspension is two shunted strips, with a filter's signal test as a view; the operations listed by kind of computation and the milestone's completion criteria stated (RES-PHC-078..081, ADR-000307) | 2 | no hardware: measurements are synthetic (labelled) or imported, and the repository holds no measurement of a programmed network, so nothing is experimentally validated; PAPN-1 (REQ-CHAT-20261128-171) is not delivered, so Prompt 37 is not complete (field-programmable computation and adaptation, -166, and nonlinear programmable processing, -169, are delivered below); Demo T uses its own two-cavity network, shows no wave field (no full-wave piston layout) and no control field; the Studio's three new methods are not MCP tools yet |
| Field-programmable computational networks, programmable operations and adaptation: what a device's materials can change (local and effective stiffness, the shunted element's effective coupling, resistive damping, resonances, the strips' wave impedance, coupling paths, elastic supports) computed with ranges from programmed states; the material chain ending in the network response; operation profiles (task, mechanism, material family, structure, encodings, controls, range, measurement, decoder, reference, fidelity, limitations) with what each configuration performs classified from its computed response and a feasibility verdict before optimization (achieved, reachable, not reachable, not realizable); reproducible switching sequences with each switch's cells, stated energy and transient; adaptive runs in time - sensor, resonance tracker, selection among material states, lock, settling, switching overhead, stability criteria - labelled hybrid with a controller; request kinds programmability, operation-profile, switching, adaptive (RES-PHC-082..087, ADR-000314) | 2 | anisotropy, orientation and the material's own coupling are not states of the implemented mechanisms (unsupported, stated); a resistive shunt's damping appears only in transfer relationships; the reach of the states is computed for filters only; switching transients and adaptive runs on mechanical lumped networks only; the switch is ideal with a stated energy per cell; stability is assessed by stated criteria, not proven; no passive adaptation in the implemented mechanisms; nothing measured |
| Nonlinear physical processing: nonlinear networks characterized as processing systems on the existing nonlinear dynamics - sweeps up and down with jumps and the hysteresis band against the Duffing harmonic balance, the nonlinear transfer with its linear operating range, coupled modes with their shifts and shares, coexisting responses from different initial states, noise tolerance and repeatability, sensitivity, deterministic or chaotic; the register of nonlinear operations (implemented, characterized, not supported, each with its task, implementation, reference and validation or reason); nonlinear programmable processing - a material state sets a bistable element's threshold; the request kind nonlinear-response (RES-PHC-088..093, ADR-000318) | 2 | only threshold and hysteretic memory are operations; the amplitude-dependent response and the nonlinear transfer are characterized, not offered; polynomial restoring forces; sweeps reach only attracting responses (no isolated branches); the harmonic balance is the reference for one coordinate with a cubic spring only; internal resonances and nonlinear normal modes not analysed; nothing measured |

## Field-programmable constitutive materials (Prompt 36) — `docs/requirements/fpcm.md`, `docs/architecture/FPCM_ARCHITECTURE.md`

Each row is added by the stage that delivers it (REQ-CHAT-20261128-153..162), with its category (1 to 5). Stage 1 is the data model and the catalogue: no mechanism is implemented yet (category 3 for each).

| Capability | Category | Notes |
|---|---|---|
| The audit, dependency map and architecture (RES-FPCM-001, ADR-000279) | 2 | a document; it adds no capability |
| Field-responsive materials referencing their material, with a mechanism, state variables, controls, parameters with provenance and uncertainty, a transition law, an envelope and a calibration; content revisions (RES-FPCM-002) | 2 | data only; no editor, service or solver reads it yet |
| Kinds of change and the mechanisms catalogue for every family of Prompt 36 (RES-FPCM-003, -004) | 3 | every mechanism is an interface at this stage, each naming what is missing |
| Programmable regions with addressable cells, electrodes and control channels; commanded, actual and measured state snapshots bound to the material revision; the project extension fpcm (RES-FPCM-005) | 2 | a regular grid of cells over a rectangular region; schema version 1 |
| The operating envelope and its four classes (RES-FPCM-006) | 2 | applied to stored values; no solver consults it yet |
| The piezoelectric induced strain and prestress of a cell from its voltage, with the envelope's classification (RES-FPCM-007, -008) | 1 | material point, the reduced-order field V / t; compared with the closed forms d31 V / t and the restrained prestress |
| The shunt-dependent stiffness and loss of a piezoelectric layer: open, short, capacitive, resistive (RES-FPCM-009) | 1 | the 31 mode of a thin layer; compared with the open-short ratio 1 / (1 - k31^2) and the resistive loss peak k31^2 / (2 sqrt(1 - k31^2)) |
| The electric potential and field of a programmable region solved from its electrodes and channel voltages; per-cell fields against the reduced-order V / t; the channels' charge and energy (RES-FPCM-010..012) | 1 | the coupled static piezoelectric finite elements; full electrodes give V / t within 2 %; 1/2 sum V Q equals the stored energy within 1e-6 |
| A channel's switching through its drive: commanded and actual state, supplied, dissipated and stored energy, a verified conversion chain (RES-FPCM-013, -014) | 1 | a lumped RC drive and the material's transition law; the RC energies against C V2 (V2 - V1), 1/2 C (V2 - V1)^2 |
| The energy and power of repeated switching, the envelope's switching frequency and cycles, the temperature rise (RES-FPCM-015) | 2 | a lumped thermal resistance; fatigue is the cycle count against the envelope, not a damage model |
| A response property's spread from the parameters' uncertainties (RES-FPCM-016) | 2 | Monte Carlo with a fixed seed; independent normal parameters |
| Configurations of a region's cells and their property maps, each value from the cell's mechanism; graded configurations from a property field; resampling by integer factors (RES-FPCM-017..019) | 2 | cell-constant maps; a graded profile is quantized to the cells |
| Flexural waves on a plate whose patches are programmed by their shunts: the laminate of every cell, the harmonic field, the targets' energy, the power balance (RES-FPCM-020, -021) | 1 | Kirchhoff plate finite elements; the bare plate's wavenumber against the closed form; input power equals dissipated power within 1e-6 |
| Suppression, routing and comparison of configurations (RES-FPCM-022, -023) | 2 | equivalent isotropic cells; the absorbing border reflects a little |
| Inverse design of a region's cells with the optimization framework: only the mechanism's shunts offered, each candidate solved, designs kept as commanded states (RES-FPCM-024, -025) | 1 | an exhaustive sweep agrees with solving every combination directly |
| Each cell's sensitivity (RES-FPCM-026) | 2 | one cell changed at a time; no interaction terms |
| The Field-Programmable Materials panel: eight focused sections over one workspace (mechanism, states, electrodes, field and properties, simulation, inverse design, transitions, validation), every change one undoable step (RES-FPCM-027) | 1 | sections over the existing widgets and the visualization workspace |
| Edits under the workspace's rules: materials, channels, regions, electrodes, segmentation, commanded states (RES-FPCM-028) | 1 | the calibration status is the laboratory's, never edited here |
| Configurations by areas, graded or from the solved field; the coupled chain stated step by step; wave evaluation by targets, comparison, sweep (RES-FPCM-029) | 1 | the voltage-driven and the shunted chains are separate (the plate refuses prestress mechanisms) |
| Inverse design, transitions between states and validation in the studio (RES-FPCM-030) | 1 | an optimized design is a prediction of the model; threshold and hysteresis laws refused |
| Visualization datasets from the control input through the material to the wave: electrodes, potential, field vectors, states, property maps with the anisotropy glyph and the spread, strain and stress, displacement, energy density, scattering, transitions (RES-FPCM-031) | 1 | no structural intensity; no anisotropy glyph for a uniaxial shunted layer |
| FieldProgrammableMaterialService with six RPCs, long evaluations as cancellable jobs, reports (RES-FPCM-032) | 1 | the MCP tool rows are not offered yet (`python/resonant_api/mcp.py` was held by another request); laboratory experiments are REQ-CHAT-20261128-162 |
| EPEWL-1, the electrically programmable elastic-wave lens: shunted patches as a gradient-index lens by a lens law on the solver's own laminate; the baseline and two electrical configurations with their commanded states, property maps and solved fields; the focus found and compared with the baseline; the focus moved by the control; the shunts' zero holding power; the voltage-driven prestress alternative estimated; the study as an evaluation, a job and a studio action; `examples/fpcm/epewl-1.resonant` (RES-FPCM-033..036) | 1 | a weak lens (about 4 % wavenumber contrast, focal gain under 2); cells sample the profile at 2.4 per wavelength; ideal lossless shunts, switching energy not modelled; the prestress effect is a closed-form estimate (no geometric stiffness in the plate model); illustrative values, nothing measured; no MCP tool rows |
| Field-responsive materials in the Experimental Laboratory: the models fpcm.induced-strain, fpcm.shunt-response and fpcm.switching with the material constants as parameters; synthetic files; characterization of loops, cycling, temperature and switching against the models; a calibration applied as a calibrated material copy, validated only on independent measured data; the studio unable to write a calibration profile (RES-FPCM-037..039, ADR-000316) | 2 | no physical measurement exists: every file in the tests and examples is synthetic, so no field-responsive material is experimentally validated; hysteresis, ageing and temperature are characterized, not modelled |
| Demo S, A Material That Changes Its Mind: 28 unattended steps through the studio from a fixed material to EPEWL-1's two configurations, the energy and the limits (RES-FPCM-040) | 1 | a numerical simulation of illustrative values; the views are layers of one viewport, not linked side-by-side views |
| The verification of section 20 mapped item by item, with a plate's resonance converging with its mesh, a slab reflecting and transmitting without creating energy, the shunts moving resonances by their kind of curvature and a reproducible inverse design added; the completion criteria stated (RES-FPCM-041) | 2 | the MCP tool rows stay open; orientation transforms do not apply (the poling is the layer normal) |

## Distributed physical systems (Prompt 38) — `docs/requirements/distributed_physical_systems.md`, `docs/architecture/DISTRIBUTED_ARCHITECTURE.md`

Each row is added by the stage that delivers it (REQ-CHAT-20261128-173..180), with its category (1 to 5). Stage 1 is the description and its rules; stage 2 computes the network operator from the acoustic and mechanical models.

| Capability | Category | Notes |
|---|---|---|
| The audit, dependency map and architecture (RES-DPS-001, ADR-000281) | 2 | a document; it adds no capability |
| Nodes with identity, kind, position, interfaces, boundary conditions, fidelity, solver dependencies and references to what they are made of; state values carrying their origin (RES-DPS-002) | 2 | data only; no solver, editor or service reads it yet |
| Physical couplings computed by catalogued coupling models with exactly their parameters (RES-DPS-003) | 3 | the catalogue names the solver of each model; the available ones are executed by the network operator (RES-DPS-009, -012, -013); elastic, thermal, electrical and near-field models are interfaces without a solver |
| Information channels kept apart from couplings: digital, or wave-mediated through named couplings; the four relations of two nodes (RES-DPS-004) | 2 | no message is sent or delivered yet (stage 3) |
| Local control declarations, measurable objectives, the project extension distributed (RES-DPS-005..007) | 2 | policies are declarations; schema version 1 |
| Port models on interfaces: rigid, lumped impedance, Helmholtz resonator, lumped mechanical coordinate (RES-DPS-008) | 1 | validated like the coupling models; stored with the interface (schema 1, optional field) |
| The acoustic network operator y = H x from free-field and duct couplings and port devices, multiple scattering solved; per-coupling length, delay, phase, attenuation, band and power (RES-DPS-009) | 1 | reduced order: compact monopole apertures in a homogeneous free medium, plane-wave ducts, lumped devices; no reflection from or transmission through structures; compared with two-monopole, unitary-limit, Foldy-pair and duct-solver references |
| The network's energy balance with the far-field integral as the independent check; the reduced-order statement with the error of adding independent responses (RES-DPS-010) | 1 | the far-field check applies when every pair is coupled, reciprocal and without attenuation |
| Network answers: contributions per input and per port, paths by scattering order, interference, port influence, power gain against concentration, sweeps (RES-DPS-011) | 1 | influence = the port made rigid; the region is sampled on up to 9 x 9 x 9 points |
| Mechanical couplings between nodes through springs and dampers on lumped coordinates (RES-DPS-012) | 1 | no transduction between a node's acoustic and mechanical interfaces: H has no cross-domain terms |
| The full-wave reference of the network with FDTD and lumped grid resonators (RES-DPS-013) | 1 | free medium only; ducts and impedance ports refused; field within 4 % in the test, the resonator's flow within 15 % (the grid's cell reactance) |
| Sensors with their characteristics (bias, drift, noise, latency, range, dropouts, failures), estimators, true / measured / estimated kept apart (RES-DPS-014) | 1 | phasor readings per epoch; the estimator is the existing control/ one |
| One message protocol over digital and wave-mediated channels: latency, bandwidth, loss, expiry, acknowledgment, energy per bit; FSK signalling on the wave field with its error probability (RES-DPS-015) | 1 | wave channels are evaluated per message from the network operator's transfer, not simulated sample by sample |
| Local clocks (offset, drift, jitter) and their synchronization (reference, consensus) with the stability of the correction loop (RES-DPS-016, -020) | 1 | stability is established for the linear loops the mathematics covers; elsewhere it is stated as not established |
| Centralized, hierarchical, decentralized and hybrid coordination executed on the network operator with executable policies (hold, report, pilot, phase conjugation, phase stepping, model phase, supervise) (RES-DPS-017, -018) | 1 | quasi-static epochs: each epoch is a steady state of the operator; no learned policy executes (none has training data) |
| Objectives measured physically: efficiency against the coherent optimum over the epochs without a pilot, control and communication energy, message flow, decisions (RES-DPS-019) | 1 | the optimum is the coherent sum at full amplitude on the true network of each epoch |
| Material ports in the network: a lumped mass or a piston on a shunted piezoelectric strip, through the chain command -> actual shunt -> Y_eff -> network, reported link by link (RES-DPS-021) | 1 | one mechanism (piezoelectric.shunt-stiffness, linear passive shunts); the other fpcm mechanisms are not in the network |
| Transitions by the material's law, with the network along them (RES-DPS-022) | 1 | instantaneous (quasi-static) and first-order; threshold and hysteresis laws refused (no model) |
| Costs and limits of a material state: switching time, switching-loss bound, shunt power, voltage in the envelope, reversibility (RES-DPS-023); uncertainty through the chain (RES-DPS-024) | 1 | thermal effects, fatigue and degradation not modelled |
| Coordinated against independently chosen material states, measured on the network (RES-DPS-025) | 1 | the joint choice is computed from the model at one place (exhaustive up to 4096 combinations); it is not executed through the coordination engine's messages |
| Faults as models in a coordination run (sensor, actuator, node shutdown, communication loss, delay, stale information, reduced authority, controller instability, coupling degradation, material failure) with detection, isolation, fallback, reconfiguration and recovery (RES-DPS-026, -027) | 1 | detection by a central controller from health reports only; decentralized nodes do not supervise each other; recovery stability only for the linear loops |
| Node criticality and compensation recalculated on the network operator (RES-DPS-028) | 1 | phase-aligned focusing as the objective; simulated fault tolerance, not verified reliability |
| Independent, centralized and decentralized optimization compared against the closed-form optimum (RES-DPS-029) | 1 | focusing only; no hierarchical optimization, decomposition, robust optimization or reconfiguration planning; the adapter is not in the Optimization Studio |
| Emergence assessed against isolated nodes (RES-DPS-030) | 1 | an assessment of a stated claim; the isolated prediction exists for focusing (the incoherent sum) |
| The network ledger in the accounting framework: transfers once, losses, radiation out, control overhead, net useful energy and an efficiency that includes it (RES-DPS-031) | 1 | quasi-static (no storage between epochs); regenerative actuation not modelled |
| The network editor: every edit by name with the description's rules, one undoable step each; the map with couplings solid and channels dashed, nodes dragged, filters by relation, kind, state and neighbourhood (RES-DPS-032) | 1 | the map is a view from above; z is edited in the form; a coupling model that needs parameters is added through the JSON edit |
| Node inspection in the network's context: geometry, materials, state by origin, constitutive models, sensors, actuators, controller, objectives, communication, couplings, energy balance, fidelity (RES-DPS-033) | 1 | from the description, a solved steady state and a run; what is missing is reported as missing |
| The coordination run as a resumable engine; a session operated by initialize, start, pause, step, resume, stop, reset with faults, the medium and modes changed while it runs; simulated and wall-clock time apart; strategies compared on the same measures (RES-DPS-034) | 1 | a run stepped through equals the batch run bit for bit; edits of the system act at the next initialization; a change of the medium does not reach wave-mediated channels' transfer |
| Network analysis: connectivity both ways, coupling strength, signal paths, delays, node health, synchronization, energy transfer, objective performance, fault impact (RES-DPS-035) | 1 | one solved steady state (and a run); the fault impact solves the network once per driven node |
| Visualization datasets: network, wave (pressure, particle velocity, intensity, interference, scattering), material, control series on one time axis, energy with the ledger's pathway; physical and information datasets in their own units (RES-DPS-036) | 1 | no anisotropy or orientation for lumped material ports; no reflection from walls; no field between epochs |
| DistributedSystemService with seven RPCs, the protobuf contract and the Python client; reproducible studies exported and replayed; validation results (RES-DPS-037) | 1 | operations live in the session, not in the project; the MCP tool rows are not offered yet (`python/resonant_api/mcp.py` was held by another request) |
| Measurements of several nodes in the laboratory: records associated with nodes, interfaces and sensors and kept apart; clock offsets from a shared acoustic event with their uncertainty; node states against the coupled and isolated models; field points; channels against their models; the laboratory model distributed.node-transfer and calibration into a new system revision; validation reports; synthetic campaigns (RES-DPS-038, -039, ADR-000319) | 2 | no distributed system has been built or measured: every campaign is synthetic and labelled so, and nothing is experimentally validated |
| CAN-1, the Cooperative Acoustic Network: experiments A-F (independent, centralized, decentralized with latency and loss, material states, fault and recovery, synchronization) with fields, energy, overhead, convergence and recovery measured; `examples/distributed/can-1.resonant` (RES-DPS-040) | 1 | free-field point apertures, quasi-static epochs, point-like membranes, modelled clocks and channels; illustrative values |
| Demo U, A Cooperative Physical Network, and the studio's CAN-1 study and Demo Studio actions (RES-DPS-041) | 1 | latency, synchronization, material states and the fault are shown from CAN-1's table, not replayed epoch by epoch; the MCP tool rows stay open |
| Numerical integrity and model fidelity (RES-DPS-042, ADR-000321): a model card per model in the catalogue (equations, assumptions, resolution, solver, coupling, stability, convergence, fidelity, limitations, checks, tests); the integrity checks of a run as the evaluation `integrity`; the run warns of epochs short against the ports' ringing, a duration off the epoch grid, off-grid policy and sensor periods and the network's warnings, keeps the duct loss and the solves' residual and condition, and its energy statement books the ducts' losses (`docs/distributed/NUMERICAL_INTEGRITY.md`) | 1 | the checks say where the quasi-static run is a poor approximation; they do not make it a transient simulation; decay times leave out coupling dampers and shunt losses; the full-wave reference has no grid convergence study; the MCP tool rows stay open |

## The Living Wave Engine (Prompt 39) — `docs/requirements/living_wave_engine.md`, `docs/demos/LIVING_WAVE_ENGINE.md`

| Capability | State | Notes |
|---|---|---|
| A wave experiment as project data: region, source, target region, observation region, configurations (RES-LWE-002) | Tested | no result and no expected value is stored |
| LWE-1: a monopole, a ten-layer Luneburg sphere and a uniform sphere of the same mass (RES-LWE-003) | Tested | idealized lossless effective fluids, labelled theoretical; no microstructure, nothing measured |
| Comparable runs on one grid; frequency scaling; an explicit backend request (RES-LWE-004) | Tested | reproducible bit for bit on the CPU; CPU and CUDA agree to rounding only |
| Measurements of a transient run: peak and its place, target region, spot width, concentration, sidelobes, energy residual; the comparison (RES-LWE-005) | Tested | fluence and plane energy are plane-wave estimates; reflected and transmitted energy are not separated |
| Volume display of a real scalar field with the solver's material map, cut-away and slices (RES-LWE-006, -008) | Tested | blended over the frame: not hidden by scene objects in front of it; no isosurfaces |
| Playback of recorded time steps: play, pause, restart, step, speed, time; on the video's clock while recording, the playback line stating the true rate (RES-LWE-007) | Tested | one recorded snapshot per frame, never blended in time; display data at every third cell; a recording is as smooth as the machine captures (3 to 11 frames per second at 1080p on integrated graphics), not frame-exact offline (REQ-CHAT-20261128-041) |
| Cinematic, engineering and analytical modes on the same results (RES-LWE-009) | Tested | |
| Eased, deterministic camera moves that can be switched off (RES-LWE-010) | Tested | a pose per demonstration step; no free-form path editor |
| Stale results marked, the last valid ones kept; source frequency, amplitude and target position editable (RES-LWE-011) | Tested | other parameters are edited with the application's own tools and make results stale the same way |
| Demo V, started from the Tools menu, the panel or the command line (RES-LWE-012) | Tested | at a fifth or an eighth of the frequency in the test suites; the full-resolution run is evidence |
| Calculations ahead of the presentation: the shown configuration first, prepare without waiting, await of named configurations, a camera move without results; Demo V paced to about three minutes (RES-LWE-011, -012) | Tested | without CUDA the first await waits (visibly) for the engineered configuration |
| A result cache of the session keyed by the configured project, frequency scale, backend request and build; the origin of every result shown (RES-LWE-014) | Tested | in memory, at most four results (about 0.5 GB each at full resolution); nothing on disk, a new session calculates again |
| Elastic waves, losses, a manufacturable microstructure, intensity vectors, video encoding in the application | Not implemented | stated in the document's limitations |

## The Vibrational Matter Fabricator (Prompt 40) — `docs/requirements/matter_fabricator.md`, `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md`

Each row is added by the stage that delivers it (REQ-CHAT-20261129-004 is stage 1; the later stages are their own requests), with its category (1 to 5). Stage 1 is the audit, the fidelity levels and the plan: **nothing of the fabricator is computed yet.**

| Capability | Category | Notes |
|---|---|---|
| The audit, fidelity levels, models and stage plan (RES-VMF-001..010, ADR-000293) | 2 | a document; it adds no capability |
| Plate modes and forced response on rectangles | 1 | the existing ACM plate element (reused, Level 1) |
| Plates of any outline: discrete Kirchhoff triangle, outline meshing, supports, in-element deflection, harmonic input and dissipated power (RES-VMF-011..014) | 1 | closed forms on four outlines and a cantilever, second-order convergence; thin plates only, star-shaped outlines, the disc's edge is the inscribed polygon; the scene's plate idealization still builds rectangles |
| Chladni patterns: grains moved by the computed deflection, the plate-grain ledger, grains as a particle dataset (RES-VMF-015..019) | 2 | Level 2 reduced-order hop-diffusion; grains line the quiet band's edges; the time scale rests on an uncalibrated horizontal ratio; no grain collisions, sliding, slope drift or air streaming; one-way (coupling error reported, flagged above 1 %); not compared with a measurement; no studio or demo yet (stages 8, 9) |
| The singing bowl's water: surface waves, added mass, onset of nonlinearity | 5 | Missing: Resonant has no fluid dynamics; a reduced Level 2 model is planned (stage 3) |
| Droplet ejection, wave breaking, surface fracture | 5 | Deferred (Level 3): needs a nonlinear free-surface solver; never drawn |
| Acoustic radiation force on small spheres: the field's second derivatives, Gor'kov's potential, force and trap stiffness, validity checks (RES-VMF-030..033) | 2 | Level 2 reduced-order; references: the one-dimensional standing wave and the trap stiffness (registered); refused outside k a <= 0.4, a viscous boundary layer <= 0.1 a, a sphere, exact second derivatives and no travelling-wave dominance; no viscous or thermal corrections, no large or non-spherical particles, no streaming or secondary forces (`docs/physics/ACOUSTIC_RADIATION_FORCE.md`) |
| Particle dynamics, trapping, assembly, VMA-1 | 5 | Missing: planned (stages 4b, 5); the radiation force they need exists (stage 4a) |
| Consolidation of an assembled structure | 5 | Deferred: research-only in the frame of Prompt 41 (ADR-000287); arrangements are temporary |
| Matter Fabricator Studio, Demo W | 5 | Missing: planned (stages 8, 9) |

## Universal scientific visualization (Prompt 28) — `docs/requirements/visualization.md`, `docs/visualization/`

Each technique is recorded in one of the four states the prompt asks for:
1 implemented and verified, 2 implemented with limitations, 3 architecturally
prepared, 4 not implemented.

| Capability | State | Notes |
|---|---|---|
| Visualization audit: techniques, data types, GPU and CPU work, copies, memory and precision (RES-VIS-001) | 1 | `docs/visualization/VISUALIZATION_AUDIT.md` |
| One data model independent of rendering and physics, enforced by the layering check (RES-VIS-002) | 1 | `src/core/visualization`; the render layers do not consume it yet |
| Metadata with units that parse, frames, time, interpolation, precision, provenance, uncertainty by source and declared unknowns (RES-VIS-003) | 1 | uncertainty is not propagated through derivations (declared, not computed) |
| Geometry: point sets, structured grids, cell meshes (vertex to 20-node hexahedron), sampled axes, regions, features (RES-VIS-004) | 1 | no polyhedral or wedge/pyramid cells |
| Scalar, vector, tensor and complex fields with association, frames, masks and categories; wrapped solver memory (RES-VIS-005, -006) | 1 | vectors are three-component; 2D vectors store a zero third component |
| Particle datasets, simulated or tracers (RES-VIS-007) | 1 | no particle solver exists besides molecular dynamics; tracers are a dataset type, nothing generates them yet |
| Derived quantities: magnitude, parts, phase (wrapped, unwrapped along a path), instantaneous value, components, von Mises, principal values and directions, trace, levels (RES-VIS-008) | 1 | no determinant or second invariant yet (Part VII) |
| Frame transforms of positions, vectors and tensors (RES-VIS-009) | 1 | rigid transforms only (no curvilinear frames) |
| Sampling by the stated interpolation on grids, meshes, point sets and axes (RES-VIS-010) | 2 | point location on a mesh tests every cell: for probes, not for millions of queries |
| Validation and the versioned JSON form `resonant.vis-dataset` v1 (RES-VIS-011) | 1 | values written as JSON numbers: large datasets belong in a binary store (Part XVI) |
| Adapters: acoustic field, full-wave snapshots, statistics, harmonic field and materials, EM fields, layered-solid displacement and stress, the material view, measurement records, structures, MD trajectories (RES-VIS-012) | 1 | structural (non-layered) results, thermal fields and the coupled engine's fields are not mapped yet; network parameters, scalar and vector records are refused |
| Colour maps with their design stated (viridis, grey, two diverging, the isoluminant phase circle, the hue wheel, categories), custom maps from JSON (RES-VIS-013) | 1 | perceptual properties tested in OKLab; colour-vision-deficiency safety is the design of viridis and the blue/orange arms, not simulated here |
| Colour scales: linear, logarithmic, symmetric, automatic or fixed range, bands, thresholds, opacity, cyclic wrapping; nice ticks (RES-VIS-014) | 1 | |
| Legends with quantity, unit, range, ticks, colours and every note that changes the reading; the legend widget (RES-VIS-015) | 2 | `ColorLegendWidget` is implemented and tested but not yet placed in the workspace (Part XIX) |
| Contour lines and filled contours on planar grids and triangle / quadrilateral surfaces, automatic levels, labels (RES-VIS-016) | 2 | lines straight between edge crossings inside a grid cell; filled bands piecewise linear inside a grid cell; volumes have isosurfaces (Part III.4) |
| Particle density maps (count, mass, charge or energy per cell; column densities and slabs) (RES-VIS-017) | 1 | histograms (nearest grid point), no kernel smoothing |
| The scalar-field render layer: planar grids and surface meshes, values mapped per fragment, thresholds, bands, masks, opacity, contour lines (RES-VIS-018) | 2 | unlit; planar grids only; values uploaded as single precision (a copy per frame of data); not yet used by the existing panels (Part XIII) |
| Vector glyphs: arrows, cones, lines, ribbons, axes; stated length scale, normalization, stride or resampling, colour by magnitude or another quantity, opacity (RES-VIS-019) | 1 | point location on meshes for resampling is brute force (slow for very large meshes) |
| Glyphs show only what the data contains: principal directions as axes, phasors refused until an instant (RES-VIS-020) | 1 | |
| The instanced glyph layer, several vector fields at once (RES-VIS-021) | 2 | ribbons face the camera (not stream ribbons); not yet used by the existing panels (Part XIX) |
| Transfer functions: opacity curve, gamma, threshold, contrast, brightness, gradient response, extinction per metre, JSON (RES-VIS-022) | 1 | |
| Volume appearance presets on the data's own range (RES-VIS-023) | 1 | |
| Volume rendering of data-model datasets through transfer functions, clipping boxes and up to six planes (RES-VIS-024) | 2 | emission-absorption without scattering or shadows; not yet chosen from the existing panels (Part XIX) |
| Volume performance: no copy of packed volumes, stated level of detail, adaptive steps, empty-space skipping, GPU bytes reported (RES-VIS-025) | 2 | progressive refinement is not implemented |
| Particle views at recorded frames, interpolation only where the dataset allows it, reverse playback and scrubbing (RES-VIS-026) | 1 | |
| Particle encodings: colour, size, opacity by density, direction, trails, display limit (RES-VIS-027) | 1 | density opacity counts neighbours on a uniform bin grid |
| The instanced particle layer: sphere impostors, discs, points, streaks, trails, GPU-timed draws (RES-VIS-028) | 2 | not yet chosen from the existing panels (Part XIX); performance measured in Part XVI |
| Particle inspection and ray picking (RES-VIS-029) | 1 | picking tests every particle of the view |
| Streamlines (RK4, Dormand-Prince 5(4)), seeds, termination reasons, time of flight (RES-VIS-030) | 1 | point location on meshes is brute force |
| Pathlines and streaklines from a time series of a velocity (RES-VIS-031) | 1 | linear in time between frames |
| Tracers moved along streamlines by their time of flight (RES-VIS-032) | 1 | steady-flow tracers only |
| Line integral convolution, static and animated (RES-VIS-033) | 1 | planar fields (volumes on slices); CPU, O(texels x kernel) |
| Flow lines drawn, coloured by speed or time of flight (RES-VIS-034) | 2 | lines one pixel wide; not yet chosen from the existing panels (Part XIX) |
| Isosurfaces by marching tetrahedra, several levels, oriented, gradient normals (RES-VIS-035) | 1 | about twice the triangles of marching cubes; never smoothed |
| Cross-sections and values read on surfaces (RES-VIS-036) | 1 | per-sample uncertainty is not carried onto a cross-section |
| Isosurfaces drawn, opaque or translucent (RES-VIS-037) | 2 | translucent surfaces are not depth-sorted per triangle; not yet chosen from the existing panels (Part XIX) |
| Tensor invariants and the deviator norm as named derivations (RES-VIS-038) | 1 | |
| Tensor glyphs: ellipsoids and principal axes, signs kept (RES-VIS-039) | 1 | repeated principal values: directions masked |
| Material anisotropy: directional surfaces and Young's modulus (RES-VIS-040) | 1 | |
| The instanced tensor-glyph layer (RES-VIS-041) | 2 | not yet chosen from the existing panels (Part XIX) |
| Phase and magnitude drawn together, phase offset, opacity from amplitude, the phase legend (RES-VIS-042) | 2 | scalars only (a vector's component or polarization is chosen first); not yet chosen from the existing panels (Part XIX) |
| Wavefronts as zero crossings of the instantaneous field (RES-VIS-043) | 1 | |
| Interference, standing waves, nodes and antinodes (RES-VIS-044) | 1 | one frequency |
| Local wave vector and phase speed; group speed from two frequencies (RES-VIS-045) | 1 | central differences on grids (the discrete wavenumber sin(k h) / h) |
| Propagation animation from the phasors; superposition in time (RES-VIS-046) | 1 | |
| Outer surfaces of solid meshes carrying fields unchanged (RES-VIS-047) | 1 | faces keyed by sorted corners, O(cells log cells) |
| Deformation with the exaggeration stated (RES-VIS-048) | 1 | |
| Stress and strain on structures from element values (RES-VIS-049) | 2 | not yet chosen from the mechanics panel (Part XIX) |
| Region maps, interfaces and their states, graded properties as fields (RES-VIS-050) | 1 | interface states from the layered solid only |
| Region kinds and particle representations stated (RES-VIS-051) | 1 | |
| Phase portraits, Poincare sections, rest-point estimates (RES-VIS-052) | 1 | rest points are estimates from a trajectory |
| Spectrograms (RES-VIS-053) | 1 | uniformly sampled series |
| Wavelet scalograms (RES-VIS-054) | 1 | Morlet (omega0 = 6) only; direct convolution, O(n x scales x support) |
| Modal assurance criterion (RES-VIS-055) | 1 | |
| Analytical views drawn with their axes (RES-VIS-056) | 2 | the image widget samples per pixel on the CPU; not yet placed in the workspace (Part XIX) |
| Uncertainty by source, combined only when asked (RES-VIS-057) | 1 | uncorrelated root-sum-square only |
| Confidence bands, relative uncertainty, opacity from uncertainty (RES-VIS-058) | 1 | |
| Sensitivities and influence rankings (RES-VIS-059) | 1 | two runs per parameter (central differences) |
| Residuals between measurement and prediction (RES-VIS-060) | 1 | |
| Poynting vector, acoustic intensity and energy density from phasors (RES-VIS-061) | 1 | central differences for the particle velocity on grids |
| Energy pathways from the accounting report (RES-VIS-062) | 1 | as complete as the ledger it reads |
| Multiphysics conversion chains as one pathway (RES-VIS-063) | 1 | |
| Conservation with its residual and status (RES-VIS-064) | 1 | |
| The universal probe (RES-VIS-065) | 1 | point location on meshes is brute force |
| Profiles along paths (RES-VIS-066) | 1 | |
| Linked views (RES-VIS-067) | 1 | the state object; the views that listen to it are Part XIX |
| The timeline (RES-VIS-068) | 1 | |
| Comparisons of runs (RES-VIS-069) | 1 | series only at the same instants |
| Measurement tools (RES-VIS-070) | 1 | |
| The layer stack over one dataset registry (RES-VIS-071) | 1 | |
| Techniques checked against the data (RES-VIS-072) | 1 | |
| The stack drawn, saved and restored (RES-VIS-073) | 2 | translucent layers blend in stack order; not yet edited from the workspace (Part XIX) |
| Engineering, cinematic, analytical and material-science presets (RES-VIS-074) | 1 | starting points: the stack they build is edited like any other |
| Custom presets saved and loaded (RES-VIS-075) | 1 | |
| Multidimensional encodings checked against technique and data (RES-VIS-076) | 2 | the channels are checked, given legends and saved; the stack renderer draws a layer's colour channel and its technique's own length, orientation and size - texture, animation speed and trail persistence are not yet drawn from an encoding |
| A legend for every encoding (RES-VIS-077) | 1 | |
| Large data on the GPU from the data model's memory (RES-VIS-078) | 2 | extraction (isosurfaces, contours, flow lines, LIC) runs on the CPU; measured on the test machine only (`docs/visualization/PERFORMANCE.md`) |
| Diagnostics: frame rate, CPU and GPU times, memory, layers (RES-VIS-079) | 2 | GPU memory only where the driver reports it; shown in the dock (Part XIX) |
| Budgets, level of detail, quality and stated fallbacks (RES-VIS-080) | 1 | mesh simplification is not implemented (triangle budgets are reported, not enforced) |
| Every view one serializable configuration (RES-VIS-081) | 1 | datasets by reference: re-running a simulation is the user's step |
| Reproducible, or the difference said (RES-VIS-082) | 1 | |
| Versioned and migrated; presets imported and exported (RES-VIS-083) | 1 | |
| The visualization workspace and the Demo Studio's layers action (RES-VIS-084) | 1 | imports the displayed acoustic field and the latest full-wave and electromagnetic results |
| Presentation states, transitions, deterministic screenshots (RES-VIS-085) | 1 | an unattended transition completes its camera path at once |
| The existing demonstrations audited and preserved; foundations of the planned ones (RES-VIS-086) | 1 | the improvements are recorded (`docs/visualization/DEMOS.md`), not yet made to the recorded sequences |
| The Visualization dock: layers, technique and quantity, colour map, transfer function, glyph controls (RES-VIS-087) | 1 | the transfer function is chosen from the presets (its opacity curve is edited as data, not drawn) |
| Probe, time, slice, camera and comparison controls (RES-VIS-088) | 1 | the probe position is typed (picking in the viewport is not wired to the probe) |
| Presets, states, diagnostics, discoverable (RES-VIS-089) | 1 | |
| Every method against a known case, mapped item by item (RES-VIS-090) | 1 | `docs/visualization/VALIDATION.md` |
| GUI coverage of the visualization workspace (RES-VIS-091) | 1 | |
| Benchmarks with their hardware; documentation and screenshots from the application (RES-VIS-092) | 1 | benchmarks measured on a virtual display with Mesa llvmpipe (software rendering); no discrete-GPU numbers are claimed |

## The Resonant Energy Harvester (milestone 33) — `docs/requirements/energy_harvester.md`, `docs/architecture/ENERGY_HARVESTER_ARCHITECTURE.md`

Each row is added by the request that delivers it (REQ-CHAT-20261128-114..122), with its category (1 to 5). Everything in this section is a calculation: no harvester has been measured, and nothing is presented as validated against experiment.

| Capability | Category | Notes |
|---|---|---|
| The device: nine replaceable stages over the Electric Bell's models, one JSON form, stage replacement by merge patch with refusals by name, parameters by path with the basis of every value, devices and revisions in the project (RES-REH-002, -003, -008) | 1 | one structure kind (`none`) and one layer architecture (`homogeneous`); one cantilever per device |
| REH-1, the reference device, and what follows from its definition: the incident intensity (active; p_rms^2/(rho c) only for a plane wave), the aperture and its available power, the collector's tuning, fidelity per stage, the control volume (RES-REH-003..007) | 1 | the available power is the compact aperture's (k a < 1) |
| The coupled response: the incident wave through the collector into the cantilevers, transducers and loads in the frequency domain (two-way; several cantilevers coupled through one cavity), the chain's stages and joins, the ratios with their denominators; frequency responses, coupled natural frequencies and power peaks, load sweeps with a refined optimum, bands of plane-wave noise (RES-REH-009..013, -015, -016) | 1 | reduced-order: the lumped Helmholtz resonator and the cantilevers' first mode, rigid roots, linear loads behind the cavity |
| The response in time: behind the Helmholtz resonator by the hand bell's cavity chain (one cantilever, linear load), behind a baffle or a housing by the bell's transient with the rectifier into storage (RES-REH-014) | 2 | several cantilevers in one cavity in the frequency domain only; the resistances at the resonator's own resonance in time |
| Acoustic structures in front of the collector as plane-wave two-ports of the existing models - a duct, a horn (manipulators/Horn's Webster integration), a locally resonant duct (manipulators/ResonatorDuct cells, graded when they differ), layered fluids - with the power through them and each element's loss checked; the device's aperture is the structure's mouth (a baffled piston's available power) (RES-REH-017..019) | 1 | plane waves in the channel (refused beyond k a = 1.84 at the mouth); rigid lossless walls apart from the side branches and stated attenuation; frequency domain only |
| Architected layers of the cantilever: graded through the thickness (a matter/PropertyField grading of the fraction, matter::combine's Voigt, Reuss, Hill or Hashin-Shtrikman bounds over sublayers) and lattices homogenized by their family's stiffness law, resolved into the sublayers the cantilever's models solve (RES-REH-020, -021) | 1 | a transducer layer is not architected; lattices within scale separation and their family's law only; grading through the thickness only |
| Conventional and engineered designs compared under one incident wave, each at its own power resonance: the outputs, the useful band, the mass, the peak stress, and the gain over the baseline factored into availability, collection, coupling, conversion and delivery (RES-REH-022, -023) | 1 | the mass is the cantilevers' (the collector's and the structure's walls not counted); designs under another wave are refused |
| The device's ledger in the accounting framework (a steady state's rate ledger, a run's interval ledger: one source, each stage a body, each join an internal transfer counted once) and conservation diagnostics with their tolerances and bases - imbalance, missing pathways, double counting, intervals, units, negative dissipation, stability - a failing result not presentable (RES-REH-024..026) | 1 | judged against the reduced-order model's own tolerances, not against experiment |
| The useful operating band with its threshold and basis, both coupled modes counted (RES-REH-027) | 1 | from the steady response over a stated range |
| Arrays of a device in one rigid wall coupled through the half-space mutual radiation impedance of their apertures, each copy's chain balanced, the interaction factor (RES-REH-028, -029) | 1 | identical copies, sound coupling only, the steady state only |
| The device in the optimization framework (adapter `conversion.energy-harvester`): its parameters by path as design variables, each candidate at its own power resonance, its figures of merit as quantities, the lumped model's validity a required constraint, stated limits constrained or reported, the template `harvester.load-and-tuning`; an optimum verified by a direct load sweep; robustness under stated tolerances (RES-REH-030..033) | 1 | every candidate by the reduced-order model; outside its validity rejected, not extrapolated |

## Field-programmable matter engineering (Prompt 41) — `docs/requirements/field_programmable_matter.md`, `docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md`

Prompt 41 (REQ-CHAT-20261129-005) is architecture and knowledge: it adds no capability, no data type and no interface. **Resonant does not perform field-programmable fabrication.** What it reuses is listed with its own status in the architecture's audit (section 2).

| Capability | Category | Notes |
|---|---|---|
| The discipline, its audit, the distinct operations, the field taxonomy and the source-to-result chain, the interaction, synthesis, coordination, material-state, process and validation models (RES-FPM-001..007, -011, -013, ADR-000287) | 3 | documents; nothing reads them; each future implementation is its own request (architecture section 15) |
| Knowledge records of the field-material mechanisms (RES-FPM-008) | 3 | physics Resonant does not compute; each record states what exists for it |
| The reference library: 38 references in nine collections, each verified against Crossref, the DOI handle service or PubMed; the request's ten starting references resolved (two wrong journals, one wrong PubMed id) (RES-FPM-009, -010) | 2 | Markdown read by no code; a record without an abstract supports nothing beyond its title; three classical sources without a registry record are named, not registered |
| Acoustic radiation force on particles, streaming, trapping, particle dynamics in fields | 5 | Missing; planned by Prompt 40 (REQ-CHAT-20261129-004) |
| Electrostatics outside piezoelectric bodies, dielectrophoresis, electrophoresis, magnetostatics, magnetophoresis, magnetic torque | 5 | Missing |
| Optical trapping, photopolymerization and cure depth, two-photon and upconversion curing | 5 | Missing |
| Powder compaction, ultrasonic consolidation, sintering | 5 | Missing |
| The reference experiments VME-1 and VME-2 | 5 | research-only: represented in the architecture with what each step needs; nothing of them is simulated or measured |
| Every evaluation of a device by name through `EnergyHarvesterService`, the automation interface (`resonant.v1.EnergyHarvesterService`), MCP and the workspace, each result naming the device, its revision, the fidelity and the configuration (RES-REH-034) | 1 | read-only; storing a device and keeping a revision are undoable changes |
| The scene: every domain's datasets for the visualization engine from one steady solution (the cutaway, the pressure, velocity and intensity in front of the wall, the standing wave, a structure's channel, the beam's fields, the piezoelectric fields, the electrical curves, the energy flow), the state at a selected instant, and four presentation styles whose every encoding has a physical meaning and an engine colour map (RES-REH-035..037) | 1 | the beam's fields reconstructed from the lumped state; the air's field is the incident wave, its reflection and the aperture's simple source (not within the aperture's radius); no particle visualization |
| The Energy Harvester workspace: nine sections from the device's architecture to its comparison, the optimization problem added in the Optimization panel with its runs' history (RES-REH-038) | 1 | measurements in the Laboratory panel; optimization runs in the Optimization panel |
| The laboratory model `acoustic.energy-harvester` (voltage, current, power, tip displacement, velocity and acceleration, cavity and incident pressure, the terminals' impedance), calibration applied as a new device and revision, the status against experiment from the laboratory's records; the example's synthetic sweeps (RES-REH-039..042) | 2 | **no measurement of REH-1 exists: unvalidated against experiment**; the example's data are synthetic; steady harmonic outputs only |
| REH-1's reference study from its definition alone, reproducible by its run id - the environment, the resonator, the transducer, the load, the ledger, the sweep, the material and engineered-propagation comparisons, an optimization verified by a direct sweep, sensitivities and robustness, a validation-ready measurement - with its engineering report (markdown, HTML) and exports naming the device revision and the run (RES-REH-043, -044) | 1 | a calculation of an illustrative design; unvalidated against experiment |
| Demo O, the Resonant Energy Harvester: ten scenes on the workspace in Demo Studio, every number computed in the run and none in the captions, the study's report in the run folder (RES-REH-045) | 2 | simulation-based: nothing is measured |
| REH-1 verified as an engineering system (RES-REH-046..047, REQ-CHAT-20261128-122): every item of the verification plan mapped to a test that compares with an independent value (`docs/physics/REH_1_VERIFICATION.md`); new: the transducer at open and short circuit against V = theta x / C and I = omega theta x, the coupling energy against the open and shorted resonances, the 1/L^2 and 1/sqrt(V) scaling laws, reversed poling, the damper's work, the transient independent of its step, a duct's reflection and power, a voltage limit enforced by an optimization run, an edited device surviving save and reopen, and Demo O's incident wave, ledger and optimum checked in its test | Tested | the laboratory has synthetic data only (unvalidated against experiment); no report export in the workspace itself (the reference study writes it); the harvester's laboratory files are SI only; sensitivities are not checked against a finite difference; Demo O's profile has no numerical criteria of its own (its test checks the numbers); the study's optimum is 6 % below the direct sweep's after 40 evaluations, reported, not bounded |
