# The Matter Fabricator Studio

**Status:** current (REQ-CHAT-20261130-018, Prompt 40 stage 8, RES-VMF-050..055, ADR-000293; architecture:
`docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` section 7).

| | |
|---|---|
| **Code** | `src/core/coupling/MatterFabricator.h/.cpp` (the workspace, the four experiments, their datasets and summaries); `src/core/services/MatterFabricatorServices.cpp` (`MatterFabricatorService`); `proto/resonant/v1/fabricator/matter_fabricator_service.proto` and `src/automation_api/Handlers.cpp` (the automation API); `src/app/MatterFabricatorController.*`, `MatterFabricatorPanel.*`, `forms/MatterFabricatorPanel.ui`, `TargetPreviewWidget.*` (the panel) |
| **Models** | `CHLADNI_PATTERNS.md`, `SINGING_BOWL.md`, `BOWL_WATER.md`, `PARTICLE_DYNAMICS.md`, `ACOUSTIC_ASSEMBLY.md` - the Studio adds no physics |
| **Tests** | `tests/core/test_matter_fabricator.cpp`, `tests/app/test_matter_fabricator_panel.cpp`, `python/tests/test_matter_fabricator_api.py`; every number below is printed by them |
| **User help** | `help/src/ui/matter-fabricator-studio.md` |
| **Examples** | `examples/fabricator/vma-1.resonant`, `examples/fabricator/studio.resonant` |

The Studio is a workspace over the models of stages 2-7: four experiments, each the run of one stated model
with the settings of its form, drawn by the viewport's visualization layers and played back. It calculates
nothing of its own, and it draws nothing a model did not calculate.

## 1. The workspace in the project (RES-VMF-050)

The project extension `matterFabricator` (format `resonant.matter-fabricator-workspace`, version 1) keeps:

- **experiments**: an id, a name, a kind and the parameters that differ from the kind's defaults
  (`matterExperimentDefaults`); a run merges them over the defaults (RFC 7386 merge patch), so a saved
  experiment keeps working when a default it did not state is improved;
- **target designs**: a line (count, length, direction), ring (count, radius, normal), square lattice
  (columns, rows, spacing, normal), grid (columns, rows, layers, spacing) or object (positions), each with a
  centre and a tolerance; `TargetDesign::target()` builds the positions with the stage 5 target builders.

An empty workspace leaves no extension. An unknown format or kind, an empty or duplicate id and a design that
cannot be built (a ring of one, an object without positions, a zero tolerance) are refused with the reason.

## 2. The four experiments (RES-VMF-051)

| Kind | Model run | Datasets (`fabricator/<kind>/...`) | Layers |
|---|---|---|---|
| `chladni` | `runChladni`: the plate's modes (`chladniPlateModes`, the plate model's own) and harmonic response; the grains moved by the computed deflection | `acceleration` (peak acceleration / g on a grid, masked off the plate), `deflection`, `outline`, `grains` (particles, "grain") | colour map (viridis), the one-g contour (where grains stop), the outline, the grains |
| `bowl` | `singingBowlModes` and `bowlWater`: the wet singing mode and the surface waves at a stated rim amplitude, or a fraction of the first onset (Faraday or steepness) | `surface` (the elevation over the drive's periods, masked to the water), `wall` (parallels and meridians of the inner surface) | colour map (blue-white-red, symmetric), the wall |
| `sculptor` | `runAssembly`: beads captured, moved into a first pattern and reconfigured into a second | `particles` (trajectories with speed, radiation force and radius), `pressure`, `potential`, `force` (on a plane, at the field program's updates), `arrays`, `targets`, `reconfigured` | pressure colour map, force glyphs, arrays, targets, particles coloured by speed |
| `assembly` | `runAssembly` on a target design of the workspace (or inline), optionally turned and scaled | as the sculptor | as the sculptor |

A mode number drives the plate at the plate model's frequency of that mode, the force scaled so that the
largest peak acceleration is the stated one (60 g by default). In the tests a 0.3 x 0.2 x 1 mm simply
supported steel plate's fifth mode is 343.17 Hz on a coarse mesh; the grid of the colour map reproduces
omega^2 |W| / g sample by sample, its largest sample within 3 g of the model's 60 g.

The bowl's surface is X_w eta_n(r) cos(n theta) cos(omega t) of the water model (`BOWL_WATER.md`), sampled on
a grid within the waterline; with the reference bowl (12 x 32 elements), 40 mm of water and 0.8 of the first
onset, the wet frequency is 344.61 Hz, the rim amplitude 22.8 um and the waterline amplitude 9.08 um.

The sculptor's and the assembly's pressure and force planes are computed from the field of the drive in
force at each frame's time (`AssemblyRun::schedule`, the fields the particles were integrated in): the test
recomputes the pressure amplitude sqrt(2 <p^2>) and the force at a sample of the hold frame with the radiation
model and finds them equal. The particles are the integrated trajectories; nothing is placed. Three beads
moved from a line into a ring are placed within 0.05 mm of both patterns; a pair of an object design within
0.04 mm.

Every dataset states its source solver and result, its precision and resolution, and declares its uncertainty
unknown. Every run's summary states the model and its fidelity, the labels, every quantity computed with its
unit and a note, the validity checks, the assumptions and **what is not calculated**: on the plate, collisions
between grains and the layer's thickness, rolling and sliding below one g, air drag and streaming, the grains'
load on the plate; in the bowl, droplets, jets and wave breaking (Level 3), the Faraday pattern above its onset,
the wall's motion in colour; in the sculptor and the assembly, acoustic streaming, transducer directivity and
crosstalk, secondary radiation forces between particles, and any consolidation (the fabrication record of
stage 6 is included: consolidation "none modelled").

`matterAssemblySettings` gives the settings a sculptor or assembly experiment hands the assembly model without
running it. The VMA-1 example's are the stage 5 reference study's cube attempt (`vma1CubeSettings`): the same
512 elements, bead, air, cube and eighth turn, start cloud and separation, draws, seed, region and program
(`MatterFabricator.TheVma1ExampleIsTheReferenceStudysCube`); that study's own test runs them and assembles
the cube (8 of 8 within 0.006 mm, turned within 0.008 mm, after 290 ms).

## 3. The service and the automation API (RES-VMF-052)

`MatterFabricatorService` gives the catalog, the workspace, a Chladni experiment's plate modes and a run by
id or inline (the summary, the datasets and layers by id, the playback span); none of them changes the
project. `SetExperiment`, `DeleteExperiment`, `SetTarget` and `DeleteTarget` are undoable changes. The
automation API's `MatterFabricatorService` offers the same (a run is synchronous: it returns when the model
has finished), and the MCP tools `get_matter_fabricator_catalog`, `get_matter_fabricator_workspace`,
`get_matter_plate_modes`, `run_matter_experiment` (read) and `set_matter_experiment`,
`delete_matter_experiment`, `set_matter_target`, `delete_matter_target` (modify).

## 4. The panel, the viewport and playback (RES-VMF-053..055)

The panel runs an experiment as a background job on a copy of the project, so the interface stays responsive
and the project can change meanwhile. When the run completes, its datasets are registered with the
visualization workspace and its layers replace the Studio's earlier layers in the one layer stack the
viewport draws (`render/LayerStackRenderer`: colour maps, contours, glyphs, particles, outlines) - there is
no second renderer, and **Panels > Visualization** lists the layers to change. The view is framed on the
run's bounds from the side it is read from: the plate from above, the field's plane face on (x-z from the
front).

A particle layer's `glyphScale` is the radius drawn (0 keeps the renderer's default, a hundredth of the
population's extent). Grains 0.3 mm across on a 300 mm plate are drawn at a three-hundredth of the plate's
larger side (1 mm radius, 7 times their size) and the layer's name says so; the assembly's beads are drawn at
their radius.

**Style** chooses how the same datasets are drawn: the Studio's layers, or one of the layer stack's presets -
engineering (colour maps with contours and labels), cinematic, analytical (`visualization/Presets.h`, the
presentation modes the architecture names) - applied to the run's fields on grids and its particles, with the
run's outlines kept on top. A preset replaces the layer stack and states what it could not show; the data do not
change.

Playback moves the scene's time from the run's start to its end over a chosen wall-clock length, looped or
stopped at the end; every layer shows the frame at or before that time, so only computed frames are shown.
The time shown is the simulated time with the field program's phase (capture, move, hold, reconfigure, ramp
down, off).

The target-design view draws a design from above and from the front at one scale, with each position's
tolerance, and lists its positions; a generated pattern can be turned into an editable object; **Show in
Viewport** draws its positions and tolerances as lines.

## 5. Limits

- The Studio runs one experiment at a time; a run is not cached in the project (a project holds settings,
  and every result is calculated when it is asked for).
- Runs through the automation API are synchronous; the VMA-1 example takes one to two minutes.
- The presentation styles are the layer stack's presets (shared with the Visualization panel), not the wave
  animation's own modes, which belong to its renderer. Demo W (stage 9) presents the experiments.
- The bowl's wall is drawn as lines of its inner surface, not as a shaded mesh; the plate is drawn flat (its
  deflection is the colour map, not a deformed surface).
