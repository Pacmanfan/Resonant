# LumaForge optical engineering: final acceptance audit (Prompt 2, phase 8)

**Request:** REQ-CHAT-20261206-029 (LumaForge Prompt 2, phase 8: integration and release).
**Work:** WORK-000310. **Decisions:** ADR-000336 (the optical engine), ADR-000337 (LumaForge),
ADR-000338 (wave optics and optical engineering for LumaForge). **Requirements:** RES-LUMA-024
to RES-LUMA-039 (`docs/requirements/lumaforge.md`), RES-WOPT-* (`docs/requirements/wave_optics.md`),
RES-OFAB-* (`docs/requirements/optical_fabrication.md`).
**Date:** 2026-12-07 (UTC). **Version:** LumaForge 0.1.0.

This audit covers the second LumaForge milestone ("Computational Optical Engineering"). It
records:
- the full regression;
- the performance review;
- the demonstration verification;
- the documentation against the prompt's §30;
- the packaging;
- the prompt's final acceptance criteria (§34), one by one, each with its evidence or its
  stated limitation.

It states only what ran. Where something was not verified, it says so.

## 1. The phases and their evidence

| Phase | Request | Work | Evidence | t2 run (classification) |
|---|---|---|---|---|
| 0 · Audit and architecture | REQ-CHAT-20261206-021 | WORK-000299 | VER-000304 | 20261206T224904-200449 (PASS) |
| 1 · Wave optics foundation | REQ-CHAT-20261206-022 | WORK-000300 | VER-000305 | 20261206T225721-243559 (PASS) |
| 2 · Diffractive design | REQ-CHAT-20261206-023 | WORK-000301 | VER-000308 | 20261207T001210-1023668 (PASS) |
| 3 · Phase engineering and beam shaping | REQ-CHAT-20261206-024 | WORK-000303 | VER-000309 | 20261207T011725-1301561 (PASS) |
| 4 · Holography | REQ-CHAT-20261206-025 | WORK-000305 | VER-000310 | 20261207T031018-1674610 (PASS) |
| 5 · Multi-condition and broadband | REQ-CHAT-20261206-026 | WORK-000306 | VER-000313 | 20261207T045312-2040335 (PASS) |
| 6 · Fabrication architecture | REQ-CHAT-20261206-027 | WORK-000308 | VER-000314 | 20261207T062305-2248773 (PASS) |
| 7 · Experimental validation | REQ-CHAT-20261206-028 | WORK-000309 | VER-000315 | 20261207T073645-2403698 (PASS) |
| 8 · Integration and release | REQ-CHAT-20261206-029 | WORK-000310 | VER-000316 | 20261207T082255-2497099 (PASS) |

Phases 4, 6 and 7 each had a failed first run, recorded in their work records and evidence and
fixed before the passing run. These are the only runs linked as evidence.

## 2. Full regression

The t2 tier ran on the phase's code on 2026-12-07 from 13:22 UTC: run `20261207T082255-2497099`
(`--build`, `--jobs 6`), classification **PASS**, 197 s wall. It ran:
- the 184 LumaForge cases in five groups, all passed: model 82, diffractive 33, demos 16, GUI 45
  (under a virtual display) and the example rebuilds 8;
- the layering rules;
- the repository, drift, documentation-integrity, invariant and evidence-path audits.

t2 selects the suites the change affects and skips groups whose binary and inputs are unchanged
since they last passed (ADR-000186). Three groups were skipped this way (CACHED):
- `core/unit` (the engine's wave-optics, fabrication and measurement suites among them) last ran
  and passed in run `20261207T072651-2360827` (phase 7);
- `app/gui` and `app/gui-demos` last ran and passed in run `20261207T060346-2182175` (phase 6).

Both of those runs failed in other groups: a header name and an artifact count in phase 7, and
a demonstration count in phase 6. Those failures were fixed before each phase's passing run
(§1). The groups skipped here passed in them.

Nothing under `src/core`, `tests/core`, `src/automation_api` or `proto` changed in phase 8.

Before t2, the whole LumaForge test program ran locally under a virtual display (184 cases).
One case failed: `LumaFabrication.TheServiceSelectsAssessesReplicatesPreparesAndRecords`, which
expected two feasibility views where the overlay is now the third. The test was corrected to
check the overlay. It is the only regression this phase found in its own tests.

Phase 8 adds these tests:

| Test | What it checks |
|---|---|
| `LumaDiffractiveService.TheElementPlaneIsTheSimulationsOwnSampling` | the element plane of an eight-level grating: all the light passes, the eight levels span 7/8 of a wave, the relief is inspected, a view read back from its JSON is the same |
| `LumaDiffractiveService.TheSpectrumFindsTheGratingsOrder` | the angular spectrum puts the 10° grating's first order at sin 10° with more than 85 % of the light |
| `LumaDiffractiveService.PropagationTakesTheControlsChosenAndReportsTheEnginesChecks` | to the focus the light lands on the axis; the engine's checks and power balance come back; too little padding and a too-near Fraunhofer are refused with the reason, and accepted as unreliable when asked; the lens's focal plane |
| `LumaDiffractiveService.TheFocalRegionFindsTheFocus` | the axial scan finds the zone plate's focus within 5 % of its focal length |
| `LumaDiffractiveService.TheMaterialIsTheEnginesCatalogue` | PMMA's n at 589 nm (1.4906) and one wave's depth λ/(n − 1); λ/2n₀ in reflection |
| `LumaDiffractiveService.TheAnalysesRefuseWhatHasNoElementYet` | an inverse design before it is designed, and a structural colour, are refused with the reason |
| `LumaDiffractiveService.TheInverseDesignsIterationsAreADesignField` | `target.iterations` is absent unless set, 5..2000, part of the key, and used: 5 iterations run fewer than the default |
| `LumaDiffractiveService.TheFeasibilityOverlayShowsWhereTheProcessChangesTheRelief` | as made − as designed: zero for the same relief, the rise for a raised one, nothing on different grids; the relief read back from its picture |
| `LumaDiffractiveService.TheAnalysesAreServiceOperationsAndEveryOperationIsDocumented` | the five operations are listed with their access, work on the open project, and every one of the service's 111 operations is documented in `docs/lumaforge/API.md` |
| `LumaProjectPackage.AProjectMovedElsewhereCalculatesTheSame` | a project saved as a package and as a folder, moved to another folder, reopens and calculates the same figures; no file names the folder it was saved in |
| `LumaDiffractive.TheEightLevelLensIsCalculatedInFull` | the default eight-level lens is calculated in full (it was refused before, §3) and meets its scalar-theory reference |
| `LumaForgeDiffractiveGui.TheAdvancedWorkspaceAnalysesTheOpenDesign` | the Advanced Workspace from the Design menu: every tab driven, a parameter applied and a refused one kept, the 3D relief, the engine's checks, the focal region, the material, the fabrication limits |
| `LumaForgeDiffractiveGui.TheAdvancedWorkspaceDesignsAnInverseElementAgain` | from the designer's Advanced button: a beam shaper designed again with 12 iterations and seed 7, validated and applied, then analysed |
| `LumaForgeDiffractiveGui.ThePlaygroundRecomputesWhenAControlChanges` (extended) | the Playground's surface in 3D beside its relief |
| `LumaForgeFabricationGui` (extended) | Fabrication Engineering shows the overlay as its sixth picture |

## 3. Performance review

Times were measured on 2026-12-07 at about 13:00 UTC, through the automation transport: a
`lumaforge --serve` Unix socket, called by the bundled Python client (`python/resonant_api`).
That is the path a script or a tool takes. The build was the development tree (`-O2`), on a
16-core Intel Core Ultra 7 255H with 30 GB, shared with other work (load average 2.4 to 4.3
during the run). Each time is the best of the repeats shown, and includes the transport.

| Operation | Time |
|---|---|
| `service.describe` (111 operations) | 0.001 s |
| `diffractive.simulate`: 10° grating, 8 levels | 0.04 s |
| `diffractive.simulate`: f = 50 mm lens, 8 levels, preview | 0.44 s |
| `diffractive.simulate`: f = 50 mm lens, 8 levels, full | 3.08 s |
| `diffractive.element` (the lens) | 0.36 s |
| `diffractive.spectrum` (the lens, padding 2) | 0.51 s |
| `diffractive.propagate`: 50 mm, as the engine recommends | 1.22 s |
| `diffractive.propagate`: 2 mm, angular spectrum, padding 4 | 0.50 s |
| `diffractive.focalRegion`: 121 planes | 0.43 s |
| `materials.dispersion` (81 wavelengths) | 0.001 s |
| `fabrication.feasibility` (photolithography, simulated as made) | 1.51 s |
| `diffractive.design`: beam shaper, 64 × 64 cells | 0.27 s |
| `diffractive.design`: beam shaper, 128 × 128 cells | 0.68 s |
| `diffractive.design`: hologram portrait, 128 cells | 0.78 s |
| `diffractive.simulate`: the hologram, independently validated with its sensitivities | 5.77 s |
| `hybrid.simulate`: grating plate and lens | 0.74 s |
| `playground.compute`: zone plate, wave optics | 0.05 s |
| `demos.run`: A Rainbow Signature · B Light Splitter · C Flat Lens | 0.06 s · 0.26 s · 8.49 s |
| `demos.run`: D Hidden Message · E Holographic Portrait · F Vortex Beam | 11.6 s · 10.2 s · 0.54 s |
| `demos.run`: G Two Images, One Surface · H Sculpted Light · I Structural Color | 2.96 s · 14.3 s · 0.51 s |

Findings:
- Interactive operations answer within about half a second. The Playground answers in 0.05 s.
  A diffractive design's preview takes 0.4 s.
- Full calculations take 1 to 6 s, and the demonstrations up to 14 s. Every window runs them in
  the background with progress, so the window never waits.
- **Fixed: the full calculation of the designer's default eight-level lens was refused.** The
  angular spectrum's band limit at the focus removed 0.13 % of the light (the staircase's
  higher orders), at the padding of the axial scan. The focal plane is now computed as the
  engine recommends, and the statements say so. The test is
  `LumaDiffractive.TheEightLevelLensIsCalculatedInFull`.
- **Fixed: `lumaforge --run-demo` computed on one core.** It now uses the thread pool, as the
  Demo Studio window and `demos.run` do. All nine demonstrations took 115.0 s before and 50.0 s
  after.
- Memory: running all nine demonstrations peaks at 654 MB resident. The largest single grid is
  the recommended focal plane of the eight-level lens, 3584 × 3584 complex samples (196 MB).

## 4. Demonstration verification

`lumaforge --run-demo all` ran on 2026-12-07 at about 13:08 UTC, with no window, against the
demonstrations in `examples/lumaforge-demos`. It exited 0 in 50.0 s. All nine passed, and every
one of their 38 acceptance criteria was met:

| Demo | Result | Time |
|---|---|---|
| A · Rainbow Signature | PASSED | 0.1 s |
| B · Light Splitter | PASSED | 0.2 s |
| C · Flat Lens | PASSED | 8.3 s |
| D · Hidden Message | PASSED | 12.5 s |
| E · Holographic Portrait | PASSED | 11.0 s |
| F · Vortex Beam | PASSED | 0.5 s |
| G · Two Images, One Surface | PASSED | 3.3 s |
| H · Sculpted Light | PASSED | 13.2 s |
| I · Structural Color | PASSED | 0.5 s |

The same criteria run in every t2 run (`LumaDemoStudio`, `LumaForgeDemoStudioGui`). Each run
writes its manifest, its views and their pictures. Every demonstration states its feasibility
against the process templates (`LumaDiffractive.TheDemonstrationsStateTheirFeasibility` and the
manifests), and its page in `docs/lumaforge/DEMO_STUDIO.md` gives its physics, criteria, views
and limitations.

## 5. Documentation against the prompt's §30

| Required | Where |
|---|---|
| LumaForge optical architecture | `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md`; `docs/lumaforge/SCIENCE.md` (the user version) |
| Geometric versus wave optics | `docs/optics/WAVE_OPTICS.md` (its introduction: where diffraction and interference matter); `docs/lumaforge/PLAYGROUND.md` (the three light models side by side, and what rays cannot say about a diffractive structure); `docs/lumaforge/SCIENCE.md` ("Light as rays" and when it holds) |
| Wave propagation methods | `docs/optics/WAVE_OPTICS.md` ("Propagation", "The checks"); `docs/lumaforge/ADVANCED_WORKSPACE.md` (the controls) |
| Diffractive optical structures | `docs/optics/WAVE_OPTICS.md` ("Gratings", "Zone plates", "Diffractive structures"); `docs/lumaforge/DIFFRACTIVE_DESIGNER.md` |
| Computer-generated holography | `docs/optics/WAVE_OPTICS.md` ("Holograms"); `docs/lumaforge/DIFFRACTIVE_DESIGNER.md`; demos D and E |
| Hybrid optical systems | `docs/optics/WAVE_OPTICS.md` ("Hybrid optics"); `docs/lumaforge/HYBRID.md` |
| Inverse design | `docs/optics/WAVE_OPTICS.md` ("Inverse design", "Several conditions"); `docs/lumaforge/ADVANCED_WORKSPACE.md` (Optimization) |
| Fabrication process architecture | `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` §6; `docs/lumaforge/FABRICATION_ENGINEERING.md` |
| Fabrication feasibility | `docs/lumaforge/FABRICATION_ENGINEERING.md` ("Feasibility"); `docs/lumaforge/DIFFRACTIVE_DESIGNER.md` (step 7); `docs/optics/WAVE_OPTICS.md` ("Microstructure geometry and feasibility") |
| Material characterization | `docs/lumaforge/FABRICATION_ENGINEERING.md` ("Process, device and material", "Calibration"); `docs/lumaforge/MATERIALS.md` |
| Calibration | `docs/lumaforge/FABRICATION_ENGINEERING.md` ("Calibration"); `docs/lumaforge/LABORATORY.md` ("Calibration") |
| Experimental workflows | `docs/lumaforge/LABORATORY.md` |
| Automation API | `docs/lumaforge/API.md` (every operation, checked by a test); `docs/optics/API_AND_AUTOMATION.md` |
| All nine demonstrations | `docs/lumaforge/DEMO_STUDIO.md`, one section each (A to I) |

The equations and their references are in `docs/optics/WAVE_OPTICS.md` and in the references
of `docs/lumaforge/SCIENCE.md`. These include:
- Goodman; Born & Wolf; Siegman;
- Voelz (added in this phase, for the sampling checks);
- Matsushima & Shimobaba; Gerchberg & Saxton; Fienup;
- O'Shea et al.; Allen et al.

The architecture's plan also named Saleh & Teich and Dammann & Görtler. They are not cited,
because no delivered method rests on them: demonstration B's splitter is a binary grating with
closed-form efficiencies, not an optimized Dammann design (architecture §7.6).

The five kinds of claim are kept apart:
- `SCIENCE.md` separates established physics, numerical approximations, engineering
  assumptions, and what is not implemented;
- every view names its method and normalization;
- process limits are *nominal*, *demonstrated* or *unknown*, never assumed
  (`FABRICATION_ENGINEERING.md`);
- every measurement carries its provenance, and a synthetic one says it is not evidence of a
  made part (`LABORATORY.md`).

No unvalidated performance is presented as a capability. The process templates are generic
orders of magnitude, nothing has been made or measured on a bench, and the documents say so.

## 6. Packaging

The release ZIP was built on 2026-12-07 by `tools/release/build_linux_zip.sh --jobs 6`:
- from the committed interim tree of this phase, commit `408503bd`, in a separate worktree, so
  it is not `-dirty`;
- as a Release CMake tree, then bundled (78 libraries bundled, 33 left to the system, 61
  licensed components, minimum glibc 2.38).

The ZIP is `RESONANT-Linux-x86_64-0.1.0.zip`, 215.6 MB, with SHA-256
`e182971f579eada92b5e0277704de40878180b7d63c5d2971a75d9693eb7c719`. Its checksum file verifies.
The commits after `408503bd` change documentation and process records only: this audit, the
work record, the Voelz reference in `SCIENCE.md` and a note in the architecture.

| Check | Result |
|---|---|
| Bundle validation (`validate_bundle.py`, the package lane's `validate`: layout, runtime closure, licences, help, start-up and every RESONANT demonstration under a virtual display) | **71 passed, 0 failed** (2234.7 s). Among them: `lumaforge --version`; LumaForge starting on its own (`--smoke-test`, its examples, guide and demonstrations found in `share/lumaforge`); the automation server (`--serve`: 111 operations, an example opened and its design calculated and checked against its expectation) |
| The packaged LumaForge's nine demonstrations (`bin/lumaforge --run-demo all`, on the build machine) | 9 of 9 passed, 38 of 38 criteria met, 47.9 s, 655 MB resident |
| The package lane's `clean-machine` group (`tools/release/package_lane.sh clean-machine`, docker, offline) | ubuntu:24.04: bare image refused with the missing libraries named (PASS); desktop image PASS (121 projects, 32 of 32 demonstrations, 8 essentials, restart and relocation). ubuntu:22.04 and debian:bookworm: refused for their older glibc, as they must (PASS). fedora:41 and fedora:42: bare images PASS; desktop images **FAIL**, see below |
| LumaForge on the same clean desktop images, offline (`lumaforge --version`, `--smoke-test` and `--run-demo all` under a virtual display) | ubuntu:24.04, fedora:41 and fedora:42: each started, reported ready, and passed all nine demonstrations with their 38 criteria |

**The Fedora desktop failure is pre-existing and outside LumaForge (EXPECTED / PRE-EXISTING).**
On fedora:41 and fedora:42, `resonant --run-demo <id> --demo-output /root/demo-run` stops
before the run with "the output folder is not writable". RESONANT's demonstration readiness
check (`src/core/demo/DemoValidation.cpp`, since 2026-12-04, commit `a7689f5e`) judges the
nearest existing folder above the output by its permission bits. On the Fedora images `/root` has
mode 0550, which root can nevertheless write to, so the check refuses a location that is in fact
writable. Ubuntu's `/root` is 0700, which is why Ubuntu passes.

Phase 8 changed nothing under `src/core`, and LumaForge's demonstrations do not use that check:
they passed on both Fedora images. The defect is recorded as request REQ-AUTO-20261207-001 (BUG)
for the owner of the RESONANT demonstrations.

The clean-machine group is part of the package lane, which must pass on the exact ZIP before
publication. **The ZIP is therefore not publishable as it stands, and it is not published.**
Publication also needs:
- the owner's licensing decision (`docs/release/LICENSING_DECISION.md`);
- the LGPL corresponding sources next to the ZIP.

The lane's two groups were run by their own commands (`build_linux_zip.sh` validates, then
`package_lane.sh clean-machine`), not through `run_tests.py --tier package`. Their records are
copied to this phase's evidence, `evidence/VER-000316/`.

## 7. Final acceptance criteria (§34)

### Architecture

| Criterion | Result | Evidence |
|---|---|---|
| LumaForge remains a standalone application | Met | Its own executable `lumaforge`, with a window and without one (`--run-demo`, `--serve`, `--smoke-test`), and its own guide, examples and demonstrations. It shares no window with RESONANT (ADR-000337; `LumaForgeLaunch`) |
| Shared RESONANT infrastructure is reused appropriately | Met | It uses the shared optical engine (`src/core/optics`: wave optics, tracer, materials, sources), the fabrication library (`src/core/fabrication`), the automation API and transport, and the renderer. It implements no tracer, material catalogue, source model or caustic solver of its own (ADR-000338) |
| Geometric and wave-optics engines have clear boundaries | Met | Wave optics is in new, separately named files of the engine (ADR-000338); `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` §4.1. The layering rules (`tools/check_layering.py`) run in every t2 run |
| Hybrid optics has a defined integration architecture | Met | §4.7 of the architecture; `docs/optics/WAVE_OPTICS.md` ("Hybrid optics"); `docs/lumaforge/HYBRID.md` gives the two routes, their assumptions and what is refused (phase 5, VER-000313) |
| Fabrication and measurement systems are independent subsystems | Met | `src/core/fabrication` includes no physics domain, and `optics/OpticalMeasurement` analyses only what is imported. Both are checked by the layering rules |
| Automation APIs expose the new operations | Met | 111 operations over the existing transport (`proto/resonant/v1/lumaforge`), all documented and checked by `TheAnalysesAreServiceOperationsAndEveryOperationIsDocumented`; the Python client test |
| Project files remain versioned and portable | Met | Schema version 2 with a tested migration of every version-1 project and example (`LumaDiffractive.ProjectsOfVersionOneMigrateAndDiffractiveOnesRoundTrip`); `LumaProjectPackage.AProjectMovedElsewhereCalculatesTheSame` |

### Optical engineering

| Criterion | Result | Evidence |
|---|---|---|
| Grating calculations are validated | Met | `WaveGratings` (the grating equation, scalar efficiencies against the Fourier coefficients, crossed gratings), `DiffractiveStructures.ASampledGratingDiffractsAsScalarTheorySays`, `QuantizationToLevelsGivesTheStaircaseEfficiency` |
| Fresnel zone plate calculations are validated | Met | `WaveZonePlates` (zone radii, orders' focal lengths and efficiencies, the focus found by propagation); `LumaDiffractive.TheEightLevelLensIsCalculatedInFull` |
| Wave propagation is validated | Met | `WavePropagation`: a Gaussian beam's spread and Gouy phase, the Airy pattern, a slit's Fresnel integrals, a rectangle's far-field zeros, the refusal of undersampled fields, the scans against full propagation |
| Phase structures can be generated and simulated | Met | `DiffractiveStructures` (fourteen primitives), the designer's goals (`LumaDiffractive`), the vortex (`WaveVortices`) |
| At least one CGH method is implemented and validated | Met | Gerchberg-Saxton and the adjoint gradient, with phase, amplitude and complex encodings, in Fourier and Fresnel planes (`WaveHolograms`); demos D and E |
| Forward simulation independently evaluates inverse-designed results | Met | Every inverse design is validated by an independent propagation on a finer grid (`WaveDesign.EachAlgorithmImprovesTheIndependentlyPropagatedResult`, `WaveHolograms.TheReconstructionComesFromThePropagatedElement`); the Advanced Workspace's Design again validates the same way |
| Hybrid simulation assumptions are documented | Met | `docs/lumaforge/HYBRID.md` ("The two routes", "What it does not do yet"); `docs/optics/WAVE_OPTICS.md` ("Hybrid optics") |

### Fabrication

| Criterion | Result | Evidence |
|---|---|---|
| Fabrication devices are represented by configurable profiles | Met | Device, process, material and chain profiles, in layers (built-in, user folder, project), editable in Fabrication Engineering (phase 6, `LumaFabrication`, `LumaForgeFabricationGui`) |
| Material profiles are versioned | Met | Every profile (process, device, material, chain) is a JSON document with a version; a device saved again becomes its next version with the earlier ones in its history (phase 6, `fabrication.save`, `docs/lumaforge/FABRICATION_ENGINEERING.md`) |
| Process capabilities are evaluated | Met | `ProcessFeasibility` (feasible, reduced performance, experimental, not supported, insufficient data), with the relief simulated as made |
| Feasibility reports identify unsupported features | Met | Every limit with its basis and the processes that could make it instead (`ProcessFeasibility.AFailedLimitIsNotSupportedAndAlternativesAreOffered`). The overlay shows where the process changes the relief |
| Geometry export preserves required precision | Met | `MicroRelief`: a 16-bit height map with its scale, CSV in metres, level masks, and a closed solid through every sample (`TheMeshIsAClosedSolidThroughEverySample`) |
| Direct and master/replication workflows are represented | Met | Replication chains and the copy a chain makes of the master (phase 6, `replication.assess`) |
| Machine-specific execution is not assumed | Met | Jobs are prepared, preflighted and exported for review, and never run on a machine (`docs/lumaforge/FABRICATION_ENGINEERING.md` "Job") |

### Demonstrations

| Criterion | Result | Evidence |
|---|---|---|
| All nine included, each with a working simulation, documentation and feasibility | Met | §4: all nine passed, 38 of 38 criteria met; `docs/lumaforge/DEMO_STUDIO.md`; feasibility in each manifest |

### User experience

| Criterion | Result | Evidence |
|---|---|---|
| The new workflows are accessible through the main LumaForge UI | Met | The home screen's six choices (`TheHomeScreenOffersTheSixCreationChoices`); the Design menu (Experiment Workspace, Fabrication Engineering, Laboratory, Advanced Workspace) |
| Beginners can use guided workflows | Met | The nine guided steps of the diffractive designer (`TheGuidedStepsDesignSimulateAssessAndExportASurface`) |
| Advanced parameters remain accessible | Met | The Advanced Workspace (§25.2) with its nine tabs; folded advanced controls in each step |
| The Optical Playground uses actual simulations | Met | `ThePlaygroundRecomputesWhenAControlChanges`: each control change recomputes through the engine |
| The user can inspect and export generated structures | Met | The relief in 2D and 3D, its inspection, and the export (step 8, `diffractive.relief`, Fabrication Engineering's eleven artifacts) |
| Results clearly identify theoretical, simulated and measured capabilities | Met | The computed orders beside scalar theory; every view's method; *nominal*, *demonstrated* and *unknown* limits; measured against predicted with provenance |

### Verification

| Criterion | Result | Evidence |
|---|---|---|
| Relevant builds pass | Met | The t2 run builds before testing (20261207T082255-2497099); the Release ZIP build from the committed tree, validated 71 of 71 (§6) |
| Relevant automated tests pass | Met | 20261207T082255-2497099 (PASS) |
| Physics validation tests pass | Met | The engine's wave-optics suites (above, Optical engineering) in `core/unit`, which passed in run 20261207T072651-2360827; the engine is unchanged since (§2). The LumaForge physics cases (scalar-theory references, the demonstrations' criteria) in 20261207T082255-2497099 |
| Regression tests pass | Met | 20261207T082255-2497099; the example rebuilds (`LumaExampleRebuild`) |
| All nine demos run | Met | §4 (the development build), §6 (the packaged build, and offline on Ubuntu 24.04, Fedora 41 and Fedora 42) |
| Documentation is complete | Met | §5 |
| Work items and evidence are complete | Met | §1: each phase's work record and evidence passed its completion gate |
| Final engineering audit passes | Met | This document |

One release finding stands outside these criteria. The package lane's clean-machine group fails
on the Fedora desktop images, because of RESONANT's demonstration readiness check (§6,
REQ-AUTO-20261207-001). LumaForge itself passes on every image, but the ZIP is not to be
published until the lane passes.

## 8. What remains, stated

These are in `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` §10 and in each guide's "What
it does not do" section:
- Nothing has been made or measured on a bench. The process templates are generic orders of
  magnitude, and the tests' measurements are synthetic, labelled as such.
- Scalar, thin-element optics: below a few wavelengths of period the efficiencies are
  approximate. Vector (rigorous) calculations are not part of this version.
- Characterized source profiles (RES-LUMA-030) are not made from measurements.
- Registration of a measured picture is by translation only.
- Hybrid input-output phase retrieval, multi-plane and 3D hologram targets, and full-colour
  holography are not implemented.
- From the shared engine (requested of its owner): an `OpticalMedium` built from a dispersion
  model, curved and two-surface solvers, point-source refractive design, the tracer starting
  from given rays, and a thin film on a substrate.
