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
