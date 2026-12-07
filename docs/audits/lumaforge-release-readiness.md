# LumaForge release readiness (phase 8)

**Request:** REQ-CHAT-20261206-020 (LumaForge phase 8, from REQ-CHAT-20261206-012).
**Work:** WORK-000298. **Decision:** ADR-000337. **Requirements:** RES-LUMA-001..023
(`docs/requirements/lumaforge.md`).
**Date:** 2026-12-07 (UTC). **Version:** LumaForge 0.1.0.

This is the phase 8 audit: the example verification, the performance, architecture and
usability audits, the packaging and independent launch, and the prompt's acceptance criteria
(section 25) one by one, each with its evidence or its stated limitation. The full regression
run and its classification are in the phase's verification record (`evidence/`, linked from
WORK-000298).

## 1. Example verification

All eight finished examples were rebuilt from their recipes by the optical engine and checked
against their versioned expectations through the automation transport (`lumaforge --serve`,
`examples.check {id, rebuild: true}`), on 2026-12-07 between 02:21 and 02:26 UTC. The
tolerances are 0.02 for similarity and the light in the image and 0.03 for structural
similarity; the verdict must match.

| Example | Similarity | Structural similarity | Light in the image | Unshaped optic's similarity | Verdict | Rebuild | Check |
|---|---|---|---|---|---|---|---|
| Light Writes a Word | 0.936 | 0.849 | 92.0 % | 0.086 | good | 10.1 s | PASS |
| A Picture Made of Light | 0.989 | 0.742 | 92.0 % | 0.342 | good | 10.5 s | PASS |
| The Solar Signature | 0.959 | 0.823 | 91.2 % | 0.620 | good | 10.6 s | PASS |
| Laser Light Sculptor | 0.999 | 0.783 | 92.3 % | 0.383 | good | 12.2 s | PASS |
| The Reflective Signature | 0.952 | 0.641 | 89.9 % | 0.716 | good | 7.0 s | PASS |
| One Object, Two Images | 0.924 | 0.638 | 48.3 % | 0.000 | good | 52.7 s | PASS |
| Chromatic Light | 0.933 | 0.763 | 89.3 % | −0.212 | good | 17.7 s | PASS |
| Many Places at Once | 0.996 | 0.986 | 92.3 % | −0.034 | good | 15.6 s | PASS |

Every rebuild reproduced its stored metrics to the digits shown: the engine's traces are
deterministic for a given seed, whatever the number of threads. Every design improves on its
unshaped optic, judged by an independent forward simulation. *One Object, Two Images* puts
48 % of the light in each picture because each sun angle's picture uses its share of the
optic's aperture (a multi-condition design); its similarity is that of each picture under its
own light. The same checks run in every t2 run (`LumaExampleLibrary` for the stored examples,
`LumaExampleRebuild` for the rebuilds).

## 2. Performance

Measured through the automation transport against the development (debug-configuration)
build on a 16-core machine shared with other work (load average 11 to 15 during the run), so
the times are upper bounds. A text target (LUMA, sunlight, 50 cm, PMMA):

| Quality | Forward simulation | Design (all rounds, with the independent validation and tolerance traces) | Mold geometry | Similarity | Structural similarity |
|---|---|---|---|---|---|
| Preview (100 000 rays, 64 × 64, 2 rounds) | 0.1 s | 1.3 s | 0.1 s | 0.958 | 0.882 |
| Design (1 000 000 rays, 128 × 128, 3 rounds) | 1.4 s | 14.8 s | 1.1 s | 0.959 | 0.912 |
| Validation (8 000 000 rays, 256 × 256, 4 rounds) | 16.8 s | 93.7 s | 3.5 s | 0.948 | 0.887 |

- Preview answers in about a second, so the workflow can be explored interactively; Design is
  the normal level at about 15 s; Validation is the slow, careful level, as the quality
  descriptions say. The Validation score is a little lower because it also samples the
  sun's full extent and spectrum: it is the more demanding check, not a worse design.
- The window never waits for a calculation: simulations, designs, studies and geometry run as
  background jobs with progress and Cancel (RES-LUMA-017, tested in the GUI groups).
- An automation call runs to its end before it replies (documented in the contract); a client
  that needs to stay responsive calls from its own thread.
- The example rebuilds take 7 to 18 s each at design quality; the multi-condition example
  takes 53 s (two lights, each round checked under both).

No regression of earlier phases' times was found; the lumaforge test groups run in about the
times the manifest expects.

## 3. Architecture

- **One engine.** LumaForge includes the shared optical engine's headers (sixteen of them:
  the tracer, scene, sources, media and catalogue, target distributions, caustic and
  multi-condition design, chromatic analysis, image metrics and irradiance quality, fidelity
  presets, jobs, image files, SVG shapes and the assembly) and implements no tracer, material
  catalogue, source model, target reader or solver: a search of `src/lumaforge` for the laws
  and models themselves (refraction, Fresnel, Snell, Sellmeier, Beer-Lambert, the critical angle)
  finds none outside explanatory text.
- **One service.** Every window works through `LumaProjectController`, which calls
  `LumaForgeService`; the automation transport calls the same service (headless) or the same
  controller (with the window). There is no GUI-only path.
- **Dependencies in one direction.** `tools/check_layering.py`: PASS. LumaForge includes nothing
  from the RESONANT application (`src/app`) or the drivers; its model has no Qt or OpenGL; only
  its transport (`src/lumaforge/automation`, no Qt) includes the application services and the
  automation API; nothing outside LumaForge includes LumaForge.
- **Shared additions** stay general: `optics/OpticalAssembly`, `optics/IrradianceQuality`,
  `src/core/archive`, `src/core/fabrication` and the dispatcher's registration groups are
  used by LumaForge and usable by any RESONANT tool.
- **Size.** `src/lumaforge` has about 17 000 lines (model 9 600, application 6 800, transport
  460, executable 250) and fifteen Qt Designer forms; the windows build no layouts by hand.
- **Both build systems** build LumaForge with its transport: qmake (`build/debug`) and CMake
  (`build/cmake-debug`, the `LumaAutomation` cases pass there too).

## 4. Usability

The screens were reviewed as the GUI tests leave them (each test can save its window,
`LUMAFORGE_SCREENSHOT_DIR`): the home screen and the example library, the six steps, the
feasibility check, the calculation and its result, the comparison, the physical object, and
the experiment workspace.

What holds:
- A new design starts at step 1 with a word, the light, the projection and the optic already
  chosen sensibly; each step has a question as its title, a plain explanation and a **Continue**
  that says what comes next. The left column summarizes every choice in words.
- Advanced settings are closed until asked for (Advanced Mode or the step's Advanced section),
  and tested as closed.
- Problems are explained before they cost time: **Can an optic make this?** in step 1 and
  **Before calculating** in step 5 give the reason in words and a button for each change that
  helps.
- Results are labelled for what they are: the target preview is "not a simulation", rounds are
  *Preliminary*, a result from an earlier setup is marked, a schematic is "not to scale", and the
  status bar always says "Geometric optics".
- The result leads with one sentence, then the measures, each with its meaning and rating.

Found and fixed in this phase:
- At the default window width the preview's fourth tab (Geometry) pushed the first one out of
  sight behind scroll arrows. The preview's tabs are now tighter and all four fit (tested).
- The example library said "9 example(s)"; it now says "9 examples".
- The guide window listed the new pages alphabetically after the first six; it now follows the
  guide's reading order.

Left as they are, with the reason:
- A status-bar message stays for a few seconds after the action that caused it, by design; it
  is not a state.
- The 3D views need OpenGL 4.5; the workflow and the 2D views work without them (a risk stated
  in the architecture).

## 5. Packaging and independent launch

The Linux bundle (ADR-000230) now carries LumaForge as its own program: `bin/lumaforge` and
`share/lumaforge/{examples,docs}` are installed in the bundle layout, the `./lumaforge`
launcher starts it with the bundle's Qt and libraries and never starts Resonant, `package.py`
requires these files, and `validate_bundle.py` runs `./lumaforge --version`,
`./lumaforge --smoke-test` under a virtual display and the automation server with the bundled
Python client (an example opened and checked).

What ran in this phase:
- **The launcher in a folder laid out as the bundle** (`bin/lumaforge`, `bin/qt.conf`,
  `resonant-runtime.json`, the X11 platform plugin, `share/lumaforge`): `--version` without a
  display printed `LumaForge 0.1.0 (RESONANT core 0.1.0)`; a window without a display was
  refused with the reason; `--smoke-test` under a virtual display, started through a symbolic
  link from another folder, found the package's own examples and guide and printed
  `LUMAFORGE READY 0.1.0`; a missing `catalog.json` was reported as an incomplete package.
- **The validator's LumaForge probe** (`validate_bundle.LUMAFORGE_PROBE`) against that folder:
  LumaForge answered with 55 operations, opened Light Writes a Word with its design and checked it
  against its expectation (no problems), and removed its socket on exit.
- **The Linux ZIP and the package lane**: see section 7.

## 6. Acceptance criteria (prompt section 25)

| Criterion | Evidence | Status |
|---|---|---|
| **Application** | | |
| LumaForge is a standalone application | its own executable, window, settings identity, projects, examples and guide (`LumaForgeGui`, `LumaForgeLaunch`); the `./lumaforge` launcher | met |
| It launches without the main RESONANT application | `LumaForgeLaunch` starts the built executable as its own process; `tools/check_layering.py` forbids `src/app`; the bundle check (section 5) | met |
| It uses shared RESONANT libraries appropriately | the optical engine, `archive`, `fabrication`, the renderer and the automation server (section 3) | met |
| It has its own identity and project management | the LumaForge theme and identity, `.lumaforge` projects with revisions (`LumaProjectPackage`, `LumaForgeGui`) | met |
| It has a polished home screen and guided workflow | section 4; `LumaForgeGui`, `LumaForgeTargetGui`, `LumaForgeDesignGui` | met |
| **Ease of use** | | |
| A new user can create a basic design without understanding optical engineering | [Getting started](../lumaforge/GETTING_STARTED.md); `LumaForgeTargetGui` (steps 1 to 4 through the widgets, every Advanced section closed) and `LumaForgeDesignGui` (a design calculated through the widgets) | met |
| Advanced settings are hidden or minimized by default | the Advanced sections and Advanced Mode, tested closed | met |
| The guided workflow provides understandable feedback | the step summaries, the feasibility check with its reasons and fixes, the result's sentence and rated measures (section 4) | met |
| The application explains important physical limitations | the capability matrix (Help > About, `LumaCapabilities`), [What LumaForge models](../lumaforge/CAPABILITIES.md), [How LumaForge calculates](../lumaforge/SCIENCE.md), the limits in each step | met |
| **Optical functionality** | | |
| Image and text targets work | `LumaTarget` (text, PNG, SVG through the engine) | met |
| Binary and grayscale targets work | `LumaTarget`; *A Picture Made of Light* (grey) | met |
| Sunlight, laser, flashlight/LED and ambient sources are available | `light.presets`, `LumaSources`; [Choosing the light](../lumaforge/LIGHTS.md) | met (ambient light is simulated, and a design for it is refused with the physical reason) |
| Projection configuration is independent of the target | step 3 and `projection.*` settings, the distance sweep; [Where the light goes](../lumaforge/PROJECTION.md) | met |
| The optical engine performs actual forward simulation | `LumaSimulation`; the engine's `OpticsTracer`, `OpticsInterface` | met |
| Inverse design generates actual optical geometry | `LumaDesign`; the engine's `OpticsInverse` | met |
| Forward simulation independently validates inverse-design results | `LumaDesign` (a separate trace with other rays, reproduced by a fresh simulation); section 1 | met |
| **Geometry** | | |
| Optical assemblies are represented independently of the GUI | `optics/OpticalAssembly` in the core (`OpticalAssembly` tests); the model has no Qt | met |
| Positive geometry can be generated | `FabricationWorkflows`, `LumaFabrication` | met |
| Negative mold geometry can be generated | `FabricationWorkflows`, `LumaFabrication` | met |
| Both fabrication workflows are available | step 6 (`LumaForgeFabricationGui`) and `fabrication.*` | met (plates; a designed mirror is simulated but not yet made in step 6) |
| Exported geometry passes applicable mesh validation | `FabricationValidation`, `FabricationExport` (each file read back), `LumaFabrication` | met |
| **Examples** | | |
| At least five complete, reproducible examples ship with the application | eight, rebuilt and checked (section 1), in the bundle's `share/lumaforge/examples` | met |
| Examples can be opened, inspected, simulated, modified and saved as new projects | `LumaForgeExamplesGui` | met |
| Examples use the actual optical engine | each made by `ExampleBuilder` through `LumaForgeService` on the engine; rebuilt in section 1 | met |
| **Engineering** | | |
| Core physics has unit tests | `OpticsInterface` (reflection, Snell's law, total internal reflection, Fresnel at normal and oblique incidence, Brewster's angle, metals), `OpticsMaterials` (indices at the d line, absorption), `OpticsSources` (each source's distribution), `OpticsSurfaces` (ray intersections), `OpticalAssembly` (frames, compilation, a plate against Fresnel), `OpticsTracer` (the inverse-square and cosine laws, the ledger, a lens's focal length), `LumaTarget` (target processing), `Fabrication*` (geometry), `LumaProjectPackage` (serialization) | met |
| Inverse-design behaviour has regression tests | `OpticsInverse`, `OpticsMultiConditionDesign`, `LumaDesign`, `LumaConditions`, `LumaExampleRebuild` | met |
| Project serialization is tested | `LumaProjectPackage` (round trip, folder form, checksums, migration) | met |
| Automation interfaces are documented and tested | [The service interface](../lumaforge/API.md); `LumaAutomation` (in process, the executable, Python), the dispatcher's groups in `AutomationApi` | met |
| Documentation distinguishes modeled physics from future capabilities | [What LumaForge models](../lumaforge/CAPABILITIES.md), [How LumaForge calculates](../lumaforge/SCIENCE.md) (established physics, approximations, assumptions, not implemented) | met |
| Build, test, audit and verification evidence is available | each phase's verification record; this audit; WORK-000298's t2 run | met |

## 7. The Linux ZIP

Built on 2026-12-07 (UTC) by `tools/release/build_linux_zip.sh --jobs 8` from the committed tree at
the phase's interim commit `7fd7aa5a`, in a separate worktree (no uncommitted change, so the name
carries no `-dirty`):

| Item | Value |
|---|---|
| Artifact | `RESONANT-Linux-x86_64-0.1.0.zip`, 209 260 785 bytes |
| SHA-256 | `4f7b11ffbe3a655cd9ffe203d7e43c2b89d21540f5b56a61b62e560010fee123` |
| Validation | the build's own bundle validation (`validation.json`, the same checks as the `package` lane's `validate`): **62 passed, 0 failed** in 2043.8 s, on a machine loaded by other agents' test runs |

The LumaForge checks in that validation, all PASS:

* `lumaforge --version`: "LumaForge 0.1.0 (RESONANT core 0.1.0)".
* LumaForge starts on its own (`--smoke-test`): the examples found at
  `<package>/share/lumaforge/examples`, the guide at `<package>/share/lumaforge/docs`, "LUMAFORGE
  READY 0.1.0".
* LumaForge automation server (`--serve`): 55 operations listed; an example opened, its design
  calculated and checked against its expectation; the socket removed on exit.

The package-wide checks passed with LumaForge inside: the read-only package, nothing written into
the package, user data outside it, relocated and renamed, started through a link, and the 23
demonstrations of RESONANT.

Not run in this phase: the `clean-machine` lane (the `resonant-clean/*` containers) and a second,
separate run of the `package` lane's `validate` on this ZIP. The ZIP was not published:
publication also needs the owner's licensing decision (`docs/release/LICENSING_DECISION.md`) and
the LGPL corresponding sources beside it.
