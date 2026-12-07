# WORK-000308: LumaForge Prompt 2 phase 6: fabrication architecture

**Test-Run:** 20261207T062305-2248773

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-phase-6-fab-req-chat-20261206-027.md
**Requirements:** RES-OFAB-001, RES-OFAB-002, RES-OFAB-003, RES-OFAB-004, RES-OFAB-005, RES-OFAB-006, RES-OFAB-007, RES-OFAB-008, RES-OFAB-009, RES-LUMA-030, RES-LUMA-031, RES-LUMA-036, RES-LUMA-037
**Evidence:** VER-000314

## Scope

LumaForge Prompt 2 phase 6 (REQ-CHAT-20261206-027): the fabrication architecture in the shared
libraries (device registry, process and material profiles, calibration, replication, job
generation and preflight, manufacturing constraints) and LumaForge's Fabrication Engineering
window and operations on them. The first fiber laser (20 W, 1064 nm) is one configurable device
profile with only its wavelength and maximum power stated. Nothing executes a job.

## Decisions

- A device's undeclared parameters are unknown; the process limits a device decides (the spot ->
  smallest feature and gap, positioning, working area) take the device's own values and become
  unknown with it, never the family's (`effectiveProcess`). The 20 W fiber laser's smallest
  feature is therefore unknown until stated or measured.
- The secondary limits (minimum depth, depth repeatability (a tenth of the depth), positioning (a
  fifth of the narrowest feature), heat-affected zone (half the narrowest gap), roughness against
  what the optics tolerates, material) are judged only where the profile states them and listed
  in `unstated` otherwise: a profile is not made insufficient by limits it never claimed.
- A calibration belongs to one device, process and material, is applied only to that
  combination, and is revised (never overwritten). Measurements of one quantity are combined
  conservatively (largest / smallest / mean by quantity). A measured spot sets the nominal
  feature and gap until those are measured.
- The library is layered built-in < user folder (`LUMAFORGE_FABRICATION_DIR` or
  AppLocalData/fabrication) < project section; a later profile replaces an earlier one by id;
  unreadable user files are reported with the reason, never used.
- A device saved over an existing one becomes its next version with the previous in its
  history; saving an unchanged device is refused.
- The project keeps its copies and choice in `fabricationEngineering` and full calibration
  records in `calibrations` (both optional: no schema version); the section is part of the
  design snapshot only when non-empty, so existing fingerprints are unchanged.
- The replication route makes the master with the process (precompensated by default), copies it
  through the chain and simulates the copy's heights on the master's grid with the design's
  forward model; its lateral scale is reported as the angles it changes (a thin element's scalar
  efficiencies do not depend on scale).
- Fabrication-aware variants (fewer levels; a 1.5x and 2x period for a grating or splitter) are
  each simulated as designed and as made and never replace the design; the recommendation is
  the best figure as made among those feasible, feasible-reduced or experimental. Inverse-designed
  elements are not re-run automatically (stated).
- Masks (amplitude structures, complex and amplitude holograms) remain unjudged; the refusal no
  longer promises the fabrication phase and states that LumaForge judges reliefs only.
- The fabrication operations moved from `DiffractiveOperations` to `FabricationOperations`
  (`fabrication.processes` and `fabrication.feasibility` keep their names and arguments,
  extended with device, material and roughness).
- RES-LUMA-030 (sources as profiles) is not advanced: a fabrication laser's parameters are device
  parameters, not a simulation source; characterized source profiles follow with phase 7
  (stated in lumaforge.md).

## Implementation

Shared libraries (Qt-free; `src/core/fabrication` includes no physics domain):
- `src/core/fabrication/DeviceProfile.h/.cpp` (new): device profiles, validation, templates,
  `reviseDevice`, `effectiveProcess`.
- `src/core/fabrication/Replication.h/.cpp` (new): replication chains, `replicate`,
  `precompensate`, located warnings, classification.
- `src/core/fabrication/FabricationJob.h/.cpp` (new): job settings, layers, raster hatch,
  marking time, preflight, export (JSON, SVG hatch, layer PNGs, height map, CSV, STL, 3MF).
- `src/core/fabrication/ProcessCalibration.h/.cpp` (new): six calibration artifacts, calibration
  profiles with revisions, `applyCalibration`.
- `src/core/optics/MaterialProfile.h/.cpp` (new): eleven material profiles with provenance,
  `materialForDevice`, `materialIndex`, `materialMedium`.
- `src/core/fabrication/ProcessFeasibility.h/.cpp`: the new profile fields, ten templates, the
  secondary checks, `AssessmentNeeds`, `unstated`.

LumaForge:
- `src/lumaforge/model/FabricationEngineering.h/.cpp` (new): the library, saving, selection,
  `resolveProcess`, replication route, variants, jobs, calibration records.
- `src/lumaforge/model/FabricationOperations.h/.cpp` (new): the 14 operations.
- `src/lumaforge/model/DiffractiveOperations.*`: the fabrication operations removed (moved).
- `src/lumaforge/model/LumaForgeService.*`: the user library folder, dispatch, access classes.
- `src/lumaforge/model/LumaProject.*`: `fabricationEngineering` read, validated, written and
  snapshotted.
- `src/lumaforge/model/DiffractiveDesign.*`, `ConditionDesign.*`: a `FabricationRoute` (the
  needs and an alternative maker of the as-made relief) through the assessments; the mask
  refusal reworded.
- `src/lumaforge/app/FabricationWorkspace.h/.cpp`, `forms/FabricationWorkspace.ui` (new): the
  window (selection; Device, Feasibility, Replication, Job and Calibration tabs).
- `src/lumaforge/app/LumaMainWindow.*`, `forms/LumaMainWindow.ui`: Design > Fabrication
  Engineering; the user library folder set on the service.
- `src/lumaforge/app/DiffractiveWorkspace.*`, `forms/DiffractiveWorkspace.ui`: the step-6 button.
- `src/lumaforge/app/LumaPaths.*`: `fabricationLibraryDirectory()`.
- `src/lumaforge/app/DocumentationWindow.cpp`: the new guide page in the order.

## Tests

- New core suites: DeviceProfiles, Replication, FabricationJobs, ProcessCalibration,
  MaterialProfiles (`tests/core/test_device_profiles.cpp`, `test_replication.cpp`,
  `test_fabrication_jobs.cpp`, `test_process_calibration.cpp`, `test_material_profiles.cpp`);
  ProcessFeasibility extended (ten templates, the secondary limits).
- LumaForge: `tests/lumaforge/test_lumaforge_fabrication_engineering.cpp` (LumaFabrication: the
  layered library, resolution and calibration on a device and material, device versions and user
  files, the service end to end with a project round trip, argument errors) and
  `test_lumaforge_fabrication_engineering_gui.cpp` (LumaForgeDiffractiveGui: the window from step
  6 through feasibility, variants, replication, device, job export, device version, calibration
  and the menu); `test_lumaforge_diffractive.cpp` updated (ten processes, the error names
  `fabrication.library`).
- t2 run 20261207T062305-2248773: PASS (core/unit, app/gui and app/gui-demos cached from run
  20261207T060346-2182175, which passed them; that run's only failure was lumaforge/demos, three
  cases expecting eight process templates, fixed by counting the library).

## Regression impact and documentation

- Affects the diffractive designer's feasibility (the secondary limits are judged only where
  stated, so the templates' classifications of existing designs are unchanged where they state
  none), the project document (optional new section) and the automation operation list.
- Documentation: `docs/lumaforge/FABRICATION_ENGINEERING.md` (new), `API.md`,
  `PROJECT_FORMAT.md`, `CAPABILITIES.md`, `DIFFRACTIVE_DESIGNER.md`, `README.md`, `SCIENCE.md`;
  `docs/requirements/optical_fabrication.md` (Delivered: phase 6), `lumaforge.md`
  (RES-LUMA-030, -031, -033, -036, -037), `requirements.txt`;
  `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (§6.7, §7.1, §9.1).
- Not delivered (stated): measurement import from images and deviation analysis (phase 7),
  hybrid geometry on a macroscopic surface, automatic re-design of inverse-designed elements,
  mask feasibility, any job execution.

## Traceability

REQ-CHAT-20261206-027 -> RES-OFAB-001, RES-OFAB-002, RES-OFAB-003, RES-OFAB-004, RES-OFAB-005, RES-OFAB-006, RES-OFAB-007, RES-OFAB-008, RES-OFAB-009, RES-LUMA-030, RES-LUMA-031, RES-LUMA-036, RES-LUMA-037 -> WORK-000308 -> evidence (pending)

## Transitions

- 2026-12-07T10:08:15.261944+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T11:26:56.371608+00:00 active -> completed by agent-dev-20261206131719-ff86ad
