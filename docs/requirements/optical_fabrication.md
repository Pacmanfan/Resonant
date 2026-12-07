# Optical fabrication and characterization in the shared libraries

**Owner of:** `RES-OFAB-001..010`
**Source:** REQ-CHAT-20261206-021 (LumaForge Prompt 2: "Computational Optical Design, Diffractive Engineering & Microfabrication"), its sections 2.2, 2.3, 11–13, 16, 17, 21–23 and 29.8. Its phases 2, 6 and 7 (REQ-CHAT-20261206-023, -027, -028) implement this document.
**Decisions:** ADR-000338 (builds on ADR-000337)
**Documents:** `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (audit, architecture, plan)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

An optical design says what light should do and which structure does it. Whether a given
machine and material can make that structure, what the made object will do, and how well it
was actually made are separate questions with separate evidence. This document specifies the
shared, Qt-free libraries that answer them: fabrication processes and devices as profiles,
material profiles with provenance, the feasibility analysis, microstructure geometry and its
export, machine jobs prepared but never executed, calibration, and the analysis of optical
measurements. LumaForge is their first user; nothing in them depends on LumaForge.

### RES-OFAB-001 — The design does not know the machine

An optical design (a relief, a phase map, a freeform surface) is described in physical units
and carries no assumption of a process, device or material beyond the optical material it is
designed for. The same design can be assessed against any number of processes. No process's
limits are compiled into the optical engine.
*Verification:* review; tests assess one design against several processes (phase 6).

### RES-OFAB-002 — Devices and processes as profiles

A fabrication process profile states its identifier, type and technology family, supported
materials, minimum feature width, spacing and depth, maximum depth, positioning accuracy, depth
repeatability, surface roughness, working area, output formats, calibration status, limitations
and measured performance. A device profile states its process, coordinate system, working area,
motion and commands, parameter ranges, output format, calibration and safety requirements;
a laser's wavelength, average power, pulse duration, repetition rate, pulse energy, spot size,
scan speed, hatch spacing, focus, passes and scan strategy are given by the profile or by a
characterization, and are otherwise unknown, never assumed.

Every value records whether it is a manufacturer's nominal specification or an experimentally
demonstrated one, with its source. Profiles are versioned and users can create their own.
The technology families of the prompt (fiber, UV, CO2 and ultrafast lasers, photolithography,
grayscale lithography, high-resolution additive manufacturing, CNC micromachining and diamond
turning, master and replication) are all representable. The first available machine (a 20 W
1064 nm fiber laser) is one device profile among others.
*Verification:* tests of profile validation, versioning and serialization (phase 6).

### RES-OFAB-003 — Material profiles with provenance

A material profile gives, where they apply: refractive index and dispersion, absorption,
reflectivity, transmission, density, thermal properties, fabrication compatibility and surface
properties, with wavelength-dependent data. Each profile is generic (theoretical),
manufacturer-characterized or experimentally characterized; measured properties carry their
provenance (source, date, conditions, uncertainty). The published optical data stay in the
engine's reference catalogue (`OpticalMaterialData`, ADR-000336); a profile refers to a catalogue
entry or carries its own data. Profiles are versioned. A generic resin profile is never
presented as an optical-grade specification, and a characterization of one machine and material
combination is never reused for another.
*Verification:* tests of provenance, versioning and the refusal to reuse (phase 6).

### RES-OFAB-004 — Feasibility before fabrication

A structure is assessed against a process and material for: feature width and spacing, relief
depth (minimum and maximum), positioning and depth accuracy, surface roughness, material
compatibility, thermal effects and deformation, toolpath and working-area limits, replication
fidelity and the expected optical degradation. Three resolutions are kept apart and shown:
the design resolution (what the ideal calculation needs), the process resolution (what the
process is expected to achieve) and the demonstrated resolution (what was measured for this
machine and material).

The result is one of: feasible; feasible with reduced performance; experimental; not
supported by the selected process; insufficient characterization data. Each states why, lists
the features that fail, and proposes alternative processes where any qualify. The expected
optical degradation comes from simulating the structure as the process would make it, never
from a rule of thumb.
*Verification:* tests of each classification and its reasons (phases 2 and 6).

### RES-OFAB-005 — Fabrication-aware design, never silent degradation

Where practical, the design is optimized against the process's constraints (larger features,
fewer phase levels, lower spatial frequency, another material, process or distance, a
replication workflow). The constrained design is simulated again, and the ideal and the
constrained performance are shown side by side. A manufacturable approximation is never
substituted without reporting its optical cost.
*Verification:* tests that the constrained result is re-simulated and its loss reported
(phases 2 and 6).

### RES-OFAB-006 — Microstructure geometry and its export

A structure becomes geometry as a height field, a binary or multilevel relief, or a continuous
relief from its phase (phase-to-depth conversion), alone or on a macroscopic surface (hybrid
geometry), and as separate optical surfaces, a master, a mold or a replica. Export goes through
one extensible architecture: STL, 3MF, OBJ and PLY meshes (the shared mesh writers), height maps
(16-bit images and numeric grids with their physical scale) and image-based process
representations (one bitmap per level for lithography or layered laser processing).
Precision is preserved: nothing is quantized or simplified beyond the selected process without
it being reported. Inspection gives the smallest feature, the maximum depth, the surface
continuity and the export resolution.
*Verification:* tests that exported geometry reproduces the relief within the stated precision
(phases 2 and 6).

### RES-OFAB-007 — Master and replication

Both workflows are represented: a direct negative mold, and a positive master followed by a
secondary mold, each with the orientation, shrinkage, material and demolding constraints of
the chosen replication material. Warnings are given for undercuts, fragile features, spatial
frequencies above what the mold material reproduces, expected shrinkage, surface rounding and
demolding difficulty. Replication fidelity is assessed and its optical effect simulated; a
conventional silicone mold or casting resin is never assumed to reproduce every diffractive
structure.
*Verification:* tests of the geometry chain and its warnings (phase 6).

### RES-OFAB-008 — Jobs prepared, never executed

Machine-specific jobs are generated, previewed, validated by a preflight step and exported for a
device profile with a validated output format. Nothing executes a job: direct machine
execution would need a validated device integration with its safety interlocks, enclosure and
emergency stop, which this milestone does not provide. No command format or process model is
assumed common to all lasers. Open-beam operation is never suggested.
*Verification:* tests of preflight refusals and of the exported job (phase 6).

### RES-OFAB-009 — Calibration by evidence

Calibration profiles belong to a machine, material, process and measurement conditions. A
calibration follows: choose a test artifact (linear and crossed gratings of known period,
known-depth reliefs, positioning patterns, repeated features, surface-quality patterns, known
optical references), generate its geometry, export it, record the actual process parameters,
import its measurements, analyse the deviations, update the profile, keep the previous revision.
A process is characterized only by such evidence, never by a specification.
*Verification:* tests of the artifacts' geometry, the deviation analysis and revisioning
(phase 7).

*Delivered (phase 7, REQ-CHAT-20261206-028):* eleven artifacts (`fabrication/ProcessCalibration`:
the six of phase 6 with a crossed grating, a positioning grid, repeated posts, roughness pads and
a zone plate), each stating what to measure on each step; a calibration run (`CalibrationRun`:
the artifact, device, process, material, calibration revision, job, date, who, method, the
parameters as made, each step measured or not come out) validated against its artifact; its
deviations (`analyzeDeviations`: each step's error, the bias, RMS, worst error, a fitted scale and
offset, and the values the run supports by the artifact's rule) applied as the calibration's next
revision, the previous one kept. Tested in `tests/core/test_process_calibration.cpp` and through
the Laboratory (`tests/lumaforge/test_lumaforge_laboratory*.cpp`).

### RES-OFAB-010 — Optical measurements analysed and compared

Measurements come from camera and grayscale images, CSV data, intensity maps, spectra and
manual entries, through interfaces that a future camera or instrument integration can serve
without requiring hardware now. The analysis provides image alignment and registration,
background correction, intensity normalization, contrast, spatial-frequency analysis,
diffraction-order detection, peak location, beam-profile extraction, focal position,
reconstruction correlation and error maps, and compares the measurement with the prediction
it is meant to test.
*Verification:* tests on synthetic measurements with known answers, each labelled synthetic
(phase 7).

*Delivered (phase 7, REQ-CHAT-20261206-028):* `optics/OpticalMeasurement` in the shared engine:
images (8 and 16-bit PNG, PNM, JPEG, BMP, Radiance HDR; a channel, optional sRGB decoding,
saturation counted) and CSV/TSV grids imported with their SHA-256 and provenance; spectra
imported, summarized and compared; background correction (border, plane, percentile, dark frame),
normalization and contrast statistics; registration by phase correlation with a sub-pixel peak;
the dominant spatial frequency; peaks; diffraction orders assigned to the predicted ones (the
axis placed by the predicted efficiencies when the zeroth order is not given) with the measured
period and shares; ISO 11146 beam profiles; a focus from a z-stack; a reconstruction's
correlation and error map. The interfaces take files and values, so a camera or instrument
integration can serve them later; no hardware is needed or driven. Tested on synthetic
measurements computed by the engine's wave optics (`tests/core/test_optical_measurement.cpp`),
each labelled synthetic; the Laboratory compares each analysis with the experiment's prediction.

## Delivered

- Phase 2 (REQ-CHAT-20261206-023): the foundation of RES-OFAB-004 and -005 and RES-OFAB-006 for
  flat reliefs - `src/core/fabrication/{MicroRelief, ReliefExport, ProcessFeasibility}`.
  - RES-OFAB-004: feature width and spacing, depth (maximum and resolution), wall slope, working
    area and levels judged against a process profile whose limits each carry a nominal and a
    demonstrated value with its basis; the design, process and demonstrated resolutions kept
    apart; the five classifications with their reasons, failing features and alternatives from
    the library; the optical degradation from simulating the relief as the process would make it
    (`asMadeRelief`: narrow runs closed, continuous reliefs averaged and rounded, walls limited
    to the process's slope, the depth clipped; the optical model is the caller's, LumaForge's
    diffractive designer simulates both reliefs). Material compatibility, positioning accuracy,
    roughness, thermal effects and replication fidelity are not yet judged; the eight generic
    family templates carry nominal orders of magnitude only (machine and material profiles:
    phase 6, REQ-CHAT-20261206-027).
  - RES-OFAB-005: the as-made relief is simulated again and its optical cost shown beside the
    ideal; nothing is substituted silently. Optimizing a design against the process's
    constraints follows in phase 6.
  - RES-OFAB-006: a relief from a structure's phase (binary, multilevel or continuous), its
    inspection (smallest feature and gap, maximum depth, slope, steps, pitch), a 16-bit height
    map with its physical scale, a CSV grid, one bitmap per level, and a closed solid for the
    shared mesh writers (STL, OBJ, PLY, 3MF, STEP). Hybrid geometry on a macroscopic surface,
    masters, molds and replicas follow in phases 5 and 6.
  - Tested in `tests/core/test_micro_relief.cpp` and `tests/core/test_process_feasibility.cpp`.
- Phase 6 (REQ-CHAT-20261206-027): devices, materials, the full feasibility, fabrication-aware
  variants, replication, jobs and calibration records - `src/core/fabrication/{DeviceProfile,
  Replication, FabricationJob, ProcessCalibration}` and `src/core/optics/MaterialProfile`, with
  `ProcessFeasibility` extended; LumaForge's Fabrication Engineering window and its operations
  (`src/lumaforge/model/FabricationEngineering`, `FabricationOperations`).
  - RES-OFAB-001: a design is assessed against any process of the library (the ten family
    templates, the user's and the project's profiles); no limit is compiled into the optical
    engine.
  - RES-OFAB-002: process profiles gain the type, minimum depth, positioning, depth
    repeatability, roughness, heat-affected zone, output formats, calibration status, the
    device and material they were characterized on and their measured performance; ten family
    templates (resin printing and replication casting added). Device profiles (laser,
    lithography, additive, machining, replication, other) state their process, coordinates,
    working area, motion, commands, strategies, output formats, materials, safety and laser
    parameters, each nominal, demonstrated or unknown with its source, versioned with their
    history (`reviseDevice`). The 20 W 1064 nm fiber laser states its wavelength and maximum
    power only. A process on a device (`effectiveProcess`) takes the device's own spot,
    positioning and working area, unknown when it states none.
  - RES-OFAB-003: eleven material profiles referring to the engine's catalogue or carrying their
    own dispersion, generic, manufacturer or measured, with thermal and mechanical values, the
    processes and roles they suit and their cure shrinkage; values measured on another device are
    set aside (`materialForDevice`). Wavelength-dependent absorption beyond the catalogue's and
    surface properties other than roughness are not carried.
  - RES-OFAB-004: the secondary limits (minimum depth, depth repeatability, positioning, the
    heat-affected zone, roughness against what the optics tolerates, material compatibility)
    are judged where the profile states them and listed as not stated otherwise. Replication
    fidelity is assessed by RES-OFAB-007. Thermal deformation and toolpath limits other than the
    working area are not judged.
  - RES-OFAB-005: variants with fewer levels and, for a grating or a beam splitter, a larger
    period, each simulated as designed and as made beside the original and never substituted.
    Another material, process or distance is offered by the alternatives and the selection, not
    by an automatic optimization.
  - RES-OFAB-006: masters, molds and replicas as reliefs (each mold inverted). Hybrid geometry on
    a macroscopic surface is not generated.
  - RES-OFAB-007: replication chains starting from a master or a negative mold, each step a mold
    or a cast with its material, shrinkage, rounding, smallest feature, aspect ratio and draft;
    the copy, its warnings with locations (aspect ratio, draft, lost detail, rounding below the
    sampling, a positive mold) and its classification; precompensation for the shrinkage; the
    copy simulated against the design. Undercuts cannot exist in a height map and are stated so.
  - RES-OFAB-008: jobs for a device (subtractive, additive or lithographic layers, passes, raster
    hatch, marking time), the preflight (pass, fail, unknown, warning, info; ready only with no
    fail and no unknown) and the export (job JSON, SVG hatch, layer masks, height map, CSV grid,
    STL, 3MF). Nothing executes; no device has a validated integration.
  - RES-OFAB-009 (partly): the test artifacts (line-width, gap and depth-per-pass ladders, level
    staircase, period ladder, slope wedge) for a process and device, exported as jobs;
    measurements recorded as new revisions of a calibration of one device, process and
    material (earlier revisions kept), combined conservatively and applied only to that
    combination. Importing measurements from images and the deviation analysis are phase 7
    (REQ-CHAT-20261206-028, delivered: see RES-OFAB-009 and -010 above).
  - Tested in `tests/core/test_device_profiles.cpp`, `test_replication.cpp`,
    `test_fabrication_jobs.cpp`, `test_process_calibration.cpp`, `test_material_profiles.cpp`,
    `test_process_feasibility.cpp`, and LumaForge's
    `tests/lumaforge/test_lumaforge_fabrication_engineering.cpp` and
    `test_lumaforge_fabrication_engineering_gui.cpp`.
