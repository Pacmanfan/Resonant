# Example Projects

Projects that open in the current version of Resonant. A test
(`Examples.EveryExampleProjectLoads`) loads each of them, so they cannot
silently go stale.

| Project | Shows | Assumptions and limits |
|---|---|---|
| `foundation/primitives.resonant` | the seven primitive shapes, a group with its own transform, material assignments | geometry only: no simulation is attached. Materials are the illustrative example library. |
| `acoustics/a-two-source-interference.resonant` | two coherent emitters 3 wavelengths apart, a field plane, one probe where the paths are equal and one where they differ by half a wavelength | free field, omnidirectional sources, 40 kHz in ideal-gas air at 20 degC. Change the emitters' positions to change the separation. |
| `acoustics/b-linear-array.resonant` | a 16-element linear array at half-wavelength spacing, a field plane, probes on axis and 30 degrees off | as above; unsteered and unfocused |
| `acoustics/c-focused-planar-array.resonant` | an 8 x 8 planar array at 10 mm pitch with phase focusing applied for a target at (10, 0, 100) mm, and a field plane through the focus | as above; the stored per-element phases are valid at 40 kHz only |
| `acoustics/d-multiple-target-points.resonant` | the same array driven by an inverse-design solution for three targets: 60 Pa, 40 Pa at +90 degrees, and a null | as above; amplitude and phase control, no amplitude limit |
| `manipulators/a-parabolic-reflector.resonant` | a rigid parabolic reflector (f = 50 mm, aperture 200 mm), an emitter 1 m away on its axis, a field plane around the focus | reflector model (Kirchhoff approximation, one reflection; not full-wave). The peak is at the mirror-equation image, 2.6 mm beyond the geometric focus. |
| `manipulators/b-elliptical-reflector.resonant` | half a prolate spheroid, an emitter at one focus and a target at the other | as above |
| `manipulators/c-acoustic-lens.resonant` | a biconcave acrylic lens in water with its estimated focal length | **analytical estimate only**: the simulated field is the emitter's free field; the lens is not simulated. Material values are illustrative. |
| `manipulators/d-hybrid-focusing.resonant` | a 6 x 6 array facing a parabolic reflector, with phases that align direct and reflected sound at a target | reflector model; phases valid at 40 kHz only |
| `manipulators/e-geometry-optimization.resonant` | a reflector with f = 40 mm and, hidden beside it, the design the optimizer found for a target at 70 mm | reflector model; show one reflector and hide the other to compare (a hidden reflector is not simulated) |
| `living_wave_engine/lwe-1.resonant` | LWE-1, the Living Wave Engine: a monopole, a 50 mm sphere of ten graded layers (a Luneburg profile of idealized effective fluids) and a hidden uniform sphere of the same mass, a target region, four probes and the wave experiment that compares the two | **full-wave (FDTD), 3D**, about ten million cells per configuration; see `docs/demos/LIVING_WAVE_ENGINE.md` |
| `conversion/electric-bell.resonant` | The Electric Bell's reference configuration in the project extension `electricBell`: a prescribed 224 Hz tone source, a baffled brass / PZT-5A cantilever and a 36 kOhm load; Demonstration I runs on it | **reduced-order and modal chain** of `docs/physics/ELECTRIC_BELL.md`; the scene objects are labels for orientation; nothing measured; see `docs/demos/ELECTRIC_BELL_DEMO.md` |
| `fabricator/vma-1.resonant` | VMA-1 in the project extension `matterFabricator`: eight beads assembled into the corners of a cube of side one wavelength between two opposed 16 x 16 arrays of 40 kHz elements, then turned an eighth of a turn; run it in the Matter Fabricator Studio | **the reference study's settings** (Level 2 reduced-order assembly model of `docs/physics/ACOUSTIC_ASSEMBLY.md`); the arrays in the scene are labels; consolidation not modelled; see `fabricator/README.md` |
| `fabricator/demo-w.resonant` | Demonstration W's project: two Chladni plates of different outline and mode, the singing bowl with water at two singing modes, and VMA-1's cube, as Matter Fabricator Studio experiments | each experiment is the run of its stated model, calculated when Demo W runs (`docs/demos/VIBRATIONAL_MATTER_FABRICATOR_DEMO.md`); see `fabricator/README.md` |
| `fabricator/studio.resonant` | the Matter Fabricator Studio's Chladni plate, singing bowl and sculptor experiments with their defaults, and two target designs | each experiment is the run of its stated model (`docs/physics/MATTER_FABRICATOR_STUDIO.md`); the bench is a label; see `fabricator/README.md` |
| `adaptive/ars-1.resonant` | The studies of Demonstration P, the Adaptive Resonator, kept in the project extension `adaptive`: the fixed resonator's response, the response over the drive amplitude, hysteresis, REH-1A under a drift, resonance tracking, the retuning loop, and ARS-1 (four cases; with `depth: full` sensitivity, drift rate and break-even); the scene holds the cantilever's outline | **simulation of lumped models**, no result is stored: each study is computed when it runs; REH-1A is the existing cantilever model with stated sizes, nothing measured (`docs/physics/ARS_1_REFERENCE_STUDY.md`) |
| `programmable/waveguide-router.resonant` | A reconfigurable waveguide in the project extension `programmable`: an inlet, a junction, a through branch with a sliding gate and three side Helmholtz resonators under covers, a side branch with a sliding gate; configurations direct, attenuate and redirect; the scene shows the current state | **simulation**: plane-wave network per configuration, rigid-body transitions from stated actuator limits; illustrative dimensions, nothing measured (`docs/programmable/WORKSPACE_AND_AUTOMATION.md`) |
| `programmable/pws-1.resonant` | PWS-1, the programmable acoustic wave structure, in the project extension `programmable`: a square aluminium waveguide on a frame on rubber mounts, sliding steel gates with linear drives, three side resonators behind solenoid covers; configurations A direct, B attenuate, C redirect; Demonstration Q runs on it | **simulation**: plane-wave and lumped models per configuration, rigid-body transitions; illustrative dimensions and actuators, nothing measured (`docs/programmable/PWS_1_REFERENCE_STUDY.md`) |
| `distributed/cooperative-focusing.resonant` | A distributed physical system in the project extension `distributed`: four emitters, a target station with a pilot, a passive Helmholtz resonator and a supervisor in air, coupled through the free field and connected by digital radio links; hybrid coordination (phase conjugation under supervision); the Distributed Systems panel opens on it | **simulation**: the network operator of compact monopole apertures in a free medium, quasi-static control epochs; synthetic, nothing measured (`docs/distributed/STUDIO_AND_AUTOMATION.md`) |
| `distributed/can-1.resonant` | CAN-1, the Cooperative Acoustic Network: four nodes, each a driver and microphone at its mouth, a piston on a shunted PZT-5A strip (material `pzt-membrane`), a policy and a radio; a target, a quiet-zone monitor and a coordinator; **Analysis > CAN-1 study** runs experiments A-F | **simulation**: the network operator, the coordination engine, the material chain; illustrative values, nothing measured (`docs/distributed/CAN_1_REFERENCE_STUDY.md`) |
| `fpcm/programmable-plate.resonant` | Field-programmable materials in the project extension `fpcm`: a PZT-5A actuator strip with four segmented electrodes on their channels (induced strain, an illustrative envelope, d31 with its uncertainty) and a lens of 8 x 8 shunted PZT-5A patches on an aluminium plate with the commanded state upper-open; the Field-Programmable Materials panel opens on it | **simulation**: the coupled static piezoelectric solid, the shunted patches' laminates in a Kirchhoff plate; illustrative values, nothing measured (`docs/fpcm/STUDIO_AND_AUTOMATION.md`) |
| `fpcm/epewl-1.resonant` | EPEWL-1, the electrically programmable elastic-wave lens: 14 x 12 shunted PZT-5A patches (10 mm cells, 0.5 mm) on a 1 mm aluminium plate and one voltage-driven cell on its channel `bias` for the prestress investigation; **Simulation > Lens study EPEWL-1** calculates the baseline, two electrical configurations, their foci and the control energy | **simulation**: the shunted patches' laminates in a Kirchhoff plate, the coupled static piezoelectric solid; illustrative values, nothing measured (`docs/fpcm/EPEWL_1_REFERENCE_APPLICATION.md`) |
| `advanced_acoustics/a-free-field-pulse-2d.resonant` | a Gaussian pulse spreading from an emitter, two probes | **full-wave (FDTD), 2D**: the emitter is a line source; 12 cells per wavelength; absorbing layers |
| `advanced_acoustics/a-free-field-pulse-3d.resonant` | the same in a 34 mm cube | full-wave, 3D; 10 cells per wavelength, 8-cell absorbing layers |
| `advanced_acoustics/b-reflection.resonant` | an emitter above a rigid plate: standing wave, shadow behind | full-wave, 2D, continuous signal |
| `advanced_acoustics/c-diffraction.resonant` | a rigid plate with a 5 mm slit; probes on the axis and in the geometric shadow | full-wave, 2D; the analytical solvers would ignore the plate |
| `advanced_acoustics/d-material-interface.resonant` | a 100 kHz pulse in water entering an acrylic block | full-wave, 2D; acrylic as a fluid (no shear waves); illustrative material values |
| `advanced_acoustics/e-resonant-cavity.resonant` | a rigid 40 x 30 mm cavity excited by a broadband pulse; the probe's spectrum shows its resonances | full-wave, 2D, 30 cells per wavelength, rigid domain, 10 ms |
| `advanced_acoustics/f-passive-focusing.resonant` | a parabolic reflector focusing an emitter 150 mm away | full-wave, 2D: the reflector is a trough of that cross-section |
| `advanced_acoustics/g-hybrid-focusing.resonant` | an 8-element array focused through a parabolic reflector, phases obtained from the full-wave solver by reciprocity | full-wave, 2D; phases valid at 40 kHz |
| `mechanics/a-vibrating-beam.resonant` | an aluminium cantilever 500 x 30 x 5 mm | Euler-Bernoulli beam; run modal analysis (Mechanics menu) |
| `mechanics/b-vibrating-plate.resonant` | a simply supported aluminium plate 400 x 300 x 2 mm | Kirchhoff plate; modes show nodal lines with the signed out-of-plane colouring |
| `mechanics/c-forced-resonance.resonant` | the cantilever with an ideal force at the tip and two accelerometers; sweep 5 - 500 Hz | loss factor 0.02; the force is applied as set (no shaker model) |
| `mechanics/d-transient-vibration.resonant` | a clamped steel plate struck by a Ricker force pulse | Newmark integration, light Rayleigh damping |
| `mechanics/e-wave-propagation.resonant` | a free steel rod 2 m long, axial force pulse, two sensors | rod theory; the pulse returns from the free end |
| `mechanics/f-vibration-concentration.resonant` | four actuators on a plate, one 10 um target and two quiet points at 150 Hz, with solved inputs | harmonic, loss factor 0.01 |
| `mechanics/g-phononic-rod.resonant` | a steel rod of 8 cells of two diameters | longitudinal waves; band structure from the Mechanics panel |
| `mechanics/h-stepped-horn.resonant` | a stepped titanium horn 20 / 10 mm | half-wave axial mode with displacement gain 4 |
| `mechanics/i-resonant-pendulum.resonant` | two steel pendulums (50 mm spheres on 0.5 m arms) clamped 0.3 m apart on a 1.8 mm steel torsion rod (extension `resonantPendulum`) | Demonstration N: the modes, the beat, resonance and damping of the pair, calculated when the project opens |
| `electromagnetics/a-half-wave-dipole.resonant` | a copper half-wave dipole at 1 GHz | analytical: 73.08 + j42.51 ohm, directivity 1.64, gain and realized gain against 50 ohm |
| `electromagnetics/b-quarter-wave-monopole.resonant` | a quarter-wave monopole at 1 GHz | analytical, infinite ground plane by images: half the impedance, twice the directivity |
| `electromagnetics/c-linear-array.resonant` | 16 half-wave dipoles, half-wave spacing, Dolph-Chebyshev 30 dB | array factor (no coupling): -30 dB sidelobes |
| `electromagnetics/d-phased-array-steering.resonant` | an 8 x 8 planar array steered to (30, 45) deg | array factor; widen the spacing to see a grating-lobe warning |
| `electromagnetics/e-near-field.resonant` | the dipole with an XZ field plane of two wavelengths | analytical exact near field; Fields tab: evaluate, probe |
| `electromagnetics/f-rectangular-waveguide.resonant` | a WR-90 guide at 10 GHz | closed-form modes (TE10 cut-off 6.557 GHz) and the TE10 cross-section |
| `electromagnetics/g-full-wave-scattering.resonant` | a copper cylinder (radius lambda / 2) lit by a line source, 5 x 5 wavelength plane | full-wave Yee FDTD, 2D TM, 30 cells per wavelength; checked against the exact series |

Run **Acoustics > Run Field Simulation** (F5) after opening an acoustic
example: the sampled field is not stored in the project file. The acoustic
examples are generated by the engine (`tests/core/test_acoustic_examples.cpp`)
and compared with it on every test run; the manipulator examples likewise
(`tests/core/test_manipulator_examples.cpp`).

The full-wave examples are run with **Simulation > Run Full-Wave
Simulation** (F6); their solver settings are stored in the project. They
are generated and checked by `tests/core/test_fdtd_scene.cpp`.

The mechanics examples are run from the Mechanics menu or panel; their
analysis settings are stored in the project. They are generated and checked
by `tests/core/test_mechanics_scene.cpp`.

The electromagnetics examples are analysed from the Electromagnetics menu
or panel (example G with **Run Full-Wave** in the Fields tab); their
settings are stored in the project. They are generated and checked by
`tests/core/test_electromagnetics_scene.cpp`.

## Experiments

| Project | Shows | Assumptions and limits |
|---|---|---|
| `experiments/acoustic_experiments.resonant` | speaker characterization (H1, calibrated to Pa/FS), field mapping at 2 kHz, focusing validation with two delayed loudspeakers, ultrasonic element characterization | **simulated devices**: generated data; the microphone calibration is the simulated model's sensitivity |
| `experiments/mechanical_experiments.resonant` | modal test (accelerance FRFs, resonances), vibration characterization at 120 Hz, shaker calibration | simulated vibration DAQ and modal structure; nominal sensitivities as calibrations |
| `experiments/rf_experiments.resonant` | antenna S11 with a VNA, array channel calibration, radiation pattern from an angular scan | simulated RF devices; transmission only with authorization |
| `experiments/rlc_antenna_and_line.s2p` | a two-port Touchstone file | **synthetic**, from the simulated VNA's model: not a measurement |

Every experiment with an output needs an explicit authorization before it
runs (Run > Authorize Output...), and a saved project (raw data is stored
next to it). They are generated and checked by
`tests/core/test_experiment_examples.cpp`.

## Optimization

Each project holds a scene and an optimization problem (Optimization Studio,
or `resonant <project> --run-optimization first`). They are generated and
checked by `tests/core/test_optimization_examples.cpp`, which runs every
problem with the real physics.

| Project | Shows | Assumptions and limits |
|---|---|---|
| `optimization/a-acoustic-focal-array.resonant` | eight elements: phases and amplitudes for the largest pressure at an off-axis focus, against the uniform excitation | free field; the optimum is the coherent sum, reached to 0.1 %; a field plane allows full-wave re-evaluation (2D) |
| `optimization/b-acoustic-reflector.resonant` | a parabolic reflector's focal length swept for a target 80 mm from the vertex; candidates compared | Kirchhoff model (one reflection); optimum within 5 % of the mirror equation |
| `optimization/c-mechanical-vibration-suppression.resonant` | two actuators on a plate at 120 Hz: a quiet point and a point with 2 um motion | finite elements, loss factor 0.02; the linear inverse solution is available |
| `optimization/d-mechanical-resonator.resonant` | a cantilever tuned to 25 Hz by length, stock thickness and library material, at most 250 g | screened with Euler-Bernoulli, validated with finite elements; illustrative material values |
| `optimization/e-electromagnetic-beam-steering.resonant` | a 4 x 4 planar array steered to (30, 45) degrees by its phases | array factor, isotropic elements, no coupling |
| `optimization/f-sidelobe-reduction.resonant` | a symmetric taper (derived variables) of a 10-element array: directivity against sidelobes, Pareto | array factor; compare with Dolph-Chebyshev |
| `optimization/g-robust-design.resonant` | a taper for the worst directivity toward 30 degrees over 0.9 - 1.1 GHz, against the 1 GHz optimum | the band is a stated requirement, sampled at eight common frequencies |
| `optimization/read_run.py` | reads an exported run record (standard library; `--plot` with NumPy and matplotlib) | |
| `visualization/linear-array-layers.vis.json` | a saved visualization state for `acoustics/b-linear-array.resonant`: the pressure as a colour map with level contours, a probe on the axis, the camera facing the field plane; restore it in **Panels > Visualization > Presets** after running the field simulation (`visualization/README.md`) | the layers are drawn from a new run of the same simulation, as the dock states |
| `multiphysics/a-microwave-heated-slab.resonant` | a physical system: a lossy slab heated by a 2.45 GHz plane wave, its loss rising with temperature, its expansion feeding back into the wave solution, iterated with an energy ledger (`multiphysics/README.md`) | layered 1D models of the Coupled Energy–Matter Engine; illustrative material values; run through the automation API (no panel yet) |
| `functional/a-microwave-cavity.resonant` … `functional/f-coupled-slab.resonant` | six functional structures: a microwave cavity, a two-mirror optical resonator, an acoustic horn, a mechanical resonator, a photonic unit cell and a coupled slab, each with parameters, objectives and constraints (`functional/README.md`) | the models of each analysis; open the Functional Structures panel |
| `resonance/a-helmholtz-resonator.resonant` … `resonance/d-heated-cavity.resonant` | a Helmholtz resonator, coupled cantilevers, coupled Helmholtz resonators and a heated cavity through the coupled engine (`resonance/README.md`) | lumped and closed-form models; open the Functional Structures panel |
| `optics/a-refractive-typography.json`, `optics/b-grayscale-caustics.json`, `optics/c-reflective-caustics.json` | Sculpting Light A–C as caustic design specifications: a PMMA plate that writes RESONANT in sunlight, grayscale images (a public-domain portrait, an SVG logo, an abstract image), and an aluminium mirror that writes LIGHT, a symbol and a pattern; designed by `runDesign` and validated by the forward tracer (`optics/README.md`, `docs/optics/INVERSE_DESIGN.md`) | geometric optics of incoherent light; designed at the mean wavelength; not project files: the Optical Engineering workspace is phase 5 (REQ-CHAT-20261206-007) |
| `wave_structures/a-sonic-crystal.resonant` … `wave_structures/f-line-defect-guide.resonant` | starter structures of engineered acoustic waves: a sonic crystal, a water-acrylic Bragg stack, membranes on a duct, a graded stack, a point defect and a line-defect waveguide, with the Helmholtz array and the EFM-1 lens of `metamaterials/`; each with its principle, fidelity, range, assumptions, expected behaviour and validation (`wave_structures/README.md`, `catalog.json`) | Bloch, transfer-matrix and retrieval models; open the Functional Structures panel |
| `metamaterials/a-mass-in-mass-lattice.resonant` … `metamaterials/e-layered-thermal.resonant` | a locally resonant lattice, a duct with Helmholtz resonators, a layered dielectric, a split-ring array and a copper-epoxy laminate: effective properties derived from the structure, with their validity (`metamaterials/README.md`) | one-dimensional and circuit models; open the Functional Structures panel; effective materials can be saved into the library |
| `multiscale/a-crystalline-argon.resonant` … `multiscale/e-cross-scale-investigation.resonant` | an argon crystal to a cantilever, a graphite polycrystal, porous alumina, a porous dielectric in a layered metamaterial, and a heated pad whose RVE is iterated at its temperature (`multiscale/README.md`) | Lennard-Jones and voxel-RVE models; open the Material Scales panel; derived values keep their lineage |
| `materialstate/a-evolving-conductor.resonant` … `materialstate/f-hysteretic-core.resonant` | an evolving conductor, a constrained heated plate, a plastic steel bar, a damaged cantilever whose frequencies fall, a melting paraffin wall and a hysteretic ferrite core (`materialstate/README.md`) | constitutive models with state and time-stepped evolutions; open the Material State panel; a run's record can be committed to a material with its lineage |
| `accounting/a-closed-collision.resonant` … `accounting/h-torsional-flywheels.resonant` | a collision, a damped driven oscillator, a resonator's Q and ring-down, coupled resonators, microwave absorption through the coupled engine, radiation pressure, the energy of evolving materials and torsional flywheels (`accounting/README.md`) | where the energy and momentum go, for any system boundary; open the Accounting panel |
| `laboratory/a-resonator-frf.resonant` … `laboratory/h-thermoelectric-bench.resonant` | a resonator's frequency response, a ring-down, a heated sheet through the coupled engine, a dielectric sheet's S11, a tensile coupon, an energy balance, files with problems, and a thermoelectric module across domains (load sweep, temperature profile, energy by domain), all with synthetic data (`laboratory/README.md`) | measurements against models: import, compare, calibrate, validate; open the Laboratory panel |
| `matter/a-homogeneous-plate.resonant` … `matter/h-oriented-film.resonant` | a homogeneous plate, a vibration energy converter (bonded and deposited), a thermal barrier with a contact resistance, a graded metal-ceramic, a Salisbury screen, a multimaterial lattice structure, a power-stiffness trade-off and an oriented PVDF film (`matter/README.md`) | the organization of matter as a design variable; open the Matter panel |
| `computing/rapn-1.resonant` | RAPN-1, the reconfigurable acoustic processing network of physical computing: four Helmholtz resonators, three configurations, three operations (illustrative dimensions) |
| `computing/papn-1.resonant` | PAPN-1, the programmable acoustic processing network: two open resonators, three cavities, two necks and two pistons on shunted PZT-5A strips (Demonstration T's material); four configurations, three operations, the study papn-1; the scene draws the network where the full-wave model lays it out (`docs/computing/PAPN_1.md`, `docs/computing/PAPN_1_FULL_WAVE.md`; written by `tools/computing/make_papn1.py`, illustrative dimensions) |
| `computing/programmable-resonator.resonant` | a resonator tuned by its material state, for the Physical Computing Studio's Material Programming: one mass on two shunted piezoelectric strips (the project's field-programmable materials), open, short and capacitive shunts, a material-state encoding, a band-pass filter at the open-circuit resonance and the measurement chain of the laboratory example (illustrative constants and dimensions; nothing measured) |
| `computing/programmable-cavities.resonant` | Demo T's network: an open Helmholtz resonator and a closed cavity joined by a rigid piston whose suspension is two shunted piezoelectric strips (the project's field-programmable materials); open, mixed and short-circuited shunts choose the band the piston passes (illustrative dimensions; nothing measured; not PAPN-1) |
| `computing/data/rapn-1-full-wave-*.json` | recorded full-wave runs of RAPN-1 (simulated on a CUDA device by `tools/computing/record_full_wave.py`): Demo R's field where no CUDA device is, and the 1 mm and 1.5 mm reference runs of the lumped-against-full-wave comparison |
| `computing/data/papn-1-full-wave-*.json` | recorded full-wave runs of PAPN-1, every strip open and every strip shorted (simulated on a CUDA device by `tools/computing/record_full_wave.py` from Demo T's requests): Demo T's PAPN-1 scenes where no CUDA device is (`docs/computing/PAPN_1_FULL_WAVE.md`) |
