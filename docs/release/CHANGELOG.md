# Resonant changelog

## Unreleased (since 0.1.0)

Everything below was added after the 0.1.0 ZIP (built from `642f1cf`) and is
on `master`; it is in the next ZIP.

- **License:** Resonant is now under the GNU Lesser General Public License,
  version 3 (the owner's decision of 2026-12-07; `NOTICE`, `LICENSE`,
  `docs/release/LICENSING_DECISION.md`). What was published before that day
  was under the MIT License and stays under it for whoever received it. The
  package carries the license's whole text and the GNU General Public License
  it incorporates, and both About dialogs name it.
- **Demonstrations:** fifteen new ones, I to W (23 in all; `docs/demos/DEMO_CATALOG.md`).
  A to H moved to the presentation system with numbers checked against independent
  references, and G now imports a Touchstone file. Demo Studio gained a cinematic
  camera (shots, paths, bookmarks), a presentation timeline with paces, transitions
  and annotations, visualization choreography, playback of transient, harmonic and
  modal results on one clock, an authoring workspace that checks a demonstration
  before it runs, reusable components, versioned formats and shareable packages,
  recording profiles with checked videos, presentation packages, frame-clock
  recordings that are the same on every run, and a coverage registry. Every
  demonstration is recorded as a narrated video by `tools/demo/record_videos.py`
  (`docs/demos/DEMO_VIDEOS.md`); recording no longer counts against a
  demonstration's time budget, and the narration lies over the 3D view, never
  under a panel.
- **LumaForge videos:** LumaForge, the computational optical design application,
  records its nine Demo Studio demonstrations as narrated videos
  (`lumaforge --record-demo`, `docs/lumaforge/DEMO_STUDIO.md`). A
  video is the Demo Studio window itself, running the calculation it then shows.
  No number in the narration is typed: each is filled from the run, and a recording
  whose run does not match what was spoken fails. The nine are published with
  Resonant's videos.
- **Scientific visualization:** the visualization workspace and dock with a layer
  stack: scalar fields, vectors, volumes, particles, flow lines and LIC,
  isosurfaces and cross-sections, tensors, waves and phase, structures and
  materials, analytical views (phase portraits, spectrograms, MAC), uncertainty
  and residuals, energy flow, presets, interactive probes and comparisons, and
  GPU budgets.
- **The Living Wave Engine:** an ultrasonic burst animated in 3D through a graded
  sphere and a uniform one (LWE-1, Demo V).
- **Energy conversion:** the Electric Bell, a struck hand bell whose sound reaches
  an electrical load (Demo I); the Resonant Energy Harvester REH-1 with its
  workspace, optimization and laboratory tests (Demo O).
- **Adaptive resonant systems:** nonlinear dynamics, resonance tracking, feedback
  control and adaptive energy capture; ARS-1 (Demo P) and two coupled pendulums
  (Demo N).
- **Programmable structures:** structures that reconfigure, with joints,
  actuators, planned transitions and their energy; reconfigurable waveguides;
  PWS-1 (Demo Q).
- **Physical computing:** the Physical Computing Studio; computation by networks
  of resonators, linear and nonlinear, benchmarked against a digital reference
  and designed by inverse design; RAPN-1 (Demo R) and PAPN-1 (Demo T).
- **Field-programmable materials:** the Field-Programmable Materials Studio;
  plates whose piezoelectric patches and circuits change how they guide waves;
  EPEWL-1 (Demo S).
- **Distributed physical systems:** the Distributed Physical Systems Studio;
  networks of acoustic nodes that sense, message and cooperate; CAN-1 (Demo U).
- **Architected matter and engineered waves:** the Architected Matter workspace,
  internal architecture as a design variable with a manufacturability report,
  elastic homogenization of periodic cells, non-ideal interfaces, starter
  structures of engineered acoustic waves with tolerance studies, the
  energy-focusing metamaterial EFM-1 (Demo J) and the flagship panel AP-1 (Demo K).
- **The Vibrational Matter Fabricator:** plates of any outline and Chladni
  patterns, the singing bowl and its water, particles in sound fields (the
  acoustic radiation force), acoustic assembly (VMA-1) with its fabrication
  record, inverse design of trapping fields, the Matter Fabricator Studio and
  Demo W.
- **Laboratory and energy:** Touchstone (`.sNp`) import; laboratory models of the
  bell, the harvester, programmed networks and programmable materials; the
  laboratory's workflow as Demo L and the energy ledger as Demo M.
- **Mechanics:** curved walls of 20-node elements, with the stiffening measured
  and stated; the eigensolver returns every mode of a degenerate cluster.
- **Robustness:** job, event and log listeners can be removed safely while
  other threads call them; a struck-bell calculation stops promptly when
  cancelled; the Python API works with the distribution's protobuf as well as
  protobuf 6.

## 0.1.0 (first Linux ZIP)

The first packaged release of Resonant, the wave field engineering studio:
everything below is in the ZIP and runs from wherever it is extracted.

- **Application foundation:** the main window, a 3D OpenGL viewport, the
  scene graph, primitives, materials, project files, undo and redo,
  background jobs and logging.
- **Acoustics:** emitters and phased arrays, analytical wave-field
  simulation, focusing and multi-target inverse design, field regions,
  probes and field visualization.
- **Passive wave manipulation:** reflectors, lenses, waveguides and
  cavities, a Kirchhoff reflector field model, ray paths and hybrid focusing.
- **Full-wave acoustics:** a staggered-grid FDTD solver with boundaries,
  material interfaces, transient sources and frequency analysis.
- **Mechanics:** structural finite elements with modal, harmonic, transient
  and static analyses.
- **Electromagnetics:** antennas, arrays and array factors, RF analysis and a
  Yee full-wave solver.
- **Compute:** deterministic multi-threading, an optional CUDA backend and
  VOLK vector kernels.
- **Experiments:** a hardware abstraction, simulated instruments,
  acquisition, calibration and correlation with simulation (physical outputs
  only ever start with an explicit authorization).
- **Optimization:** inverse design, geometry and topology optimization across
  the domains, in the Optimization Studio.
- **Python, help and demonstrations:** a Python API with a console and a
  script editor, workflows, plugins, the offline HTML help and Demo Studio.
- **Automation API:** application services behind a protobuf contract, a
  local endpoint and a gRPC bridge, events, jobs, transactions, a Python
  client and an MCP adapter.
- **Distribution:** this self-contained Linux ZIP with its own Qt, Python and
  libraries, a launcher with system checks, `--check-runtime` and
  `--diagnostics`, the help as `help/index.html` for any browser, and the
  third-party notices.
