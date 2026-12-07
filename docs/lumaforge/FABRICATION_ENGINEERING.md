# Fabrication engineering

What a machine can make of a diffractive design, before it is made. **Design > Fabrication
Engineering...** (or **Fabrication Engineering...** on the diffractive designer's step 6) opens
a window on the open design with five tabs: **Device**, **Feasibility**, **Replication**,
**Job** and **Calibration**. The same operations are available to automation
([The LumaForge service interface](API.md)).

LumaForge prepares, checks and exports fabrication jobs. **It never runs a machine.** Running a
job needs a validated device integration with its interlocks, its enclosure and its emergency
stop; none is part of LumaForge. Never operate a laser open-beam.

## Where every limit comes from

Every limit of a process carries its basis:

- **nominal**: an order of magnitude of the process family, or a value stated for a device
  from its documentation; nothing has been made to check it;
- **demonstrated**: measured on this device, with this process, on this material (a
  calibration record);
- **unknown**: nobody has stated it. An unknown limit is never filled with another machine's
  value; a check that needs it reports *unknown* and the design is classified **insufficient
  characterization data** unless another limit already fails.

The library holds four kinds of profile, each a JSON document with a version:

| Profile | What it says | Built in |
|---|---|---|
| **Process** | a process family's limits: smallest feature and gap, deepest and shallowest relief, depth step, steepest wall, working area, levels, positioning, depth repeatability, roughness, heat-affected zone, its type and output formats | ten generic family templates (fiber, UV, CO2 and ultrashort-pulse lasers, photolithography, greyscale lithography, two-photon, diamond turning, resin printing, replication casting) |
| **Device** | one machine: its kind and process, its parameters (for a laser: wavelength, average power, pulse duration, repetition rate, pulse energy, spot diameter, scan speed, hatch spacing, focus offset, passes), its working area and coordinates, the job formats it reads, its materials and its safety notes | the 20 W 1064 nm fiber laser marker (wavelength and maximum power stated, nothing else), and empty profiles of a UV laser, a photolithography line and a two-photon printer to fill in |
| **Material** | the part's material: its optics (a reference to the engine's catalogue, or its own dispersion), its thermal and mechanical values, the processes and roles (master, mold, cast) it suits, its cure shrinkage | PMMA, polycarbonate, fused silica, N-BK7, borosilicate, stainless steel, aluminium, PDMS, polyurethane casting resin, UV-curing resin, photopolymer resin |
| **Replication chain** | how copies are made: a master or a negative mold, then molds and casts, each step with its material, shrinkage across and in depth, corner rounding, smallest feature, aspect ratio and draft | PDMS mold into polyurethane, PDMS mold into UV resin, epoxy into epoxy (rigid, needs draft), a negative mold cast directly in silicone |

A profile comes from three places, a later one replacing an earlier one of the same id:
the built-in ones, then **your library folder** (every project; `devices/`, `processes/`,
`materials/`, `chains/` and `calibrations/` under LumaForge's data folder, or the folder named by
`LUMAFORGE_FABRICATION_DIR`; one JSON file per profile), then **the project's own copies**
(saved with the design). The window marks a device that is not built in with *(user)* or
*(project)*. A file in the library folder that cannot be read is listed with the reason
(`fabrication.library`), never used silently.

## Process, device and material

Above the tabs, choose the **process**, the **device** that runs it (only devices of that
process are offered; *No device* judges the family's nominal values), the **material** and the
**replication** chain. The choice is kept in the project.

The line below says how the process **resolves** on the device: the family's name on the
device's, and whether it is characterized. A device decides some limits itself: its spot
diameter sets the smallest feature and gap a laser makes, and its positioning accuracy and its
working area are its own. Those are replaced by the device's stated values and become
**unknown** when it states none: the 20 W fiber laser does not state its spot, so its smallest
feature is unknown, not the family's 30 µm. The Device tab lists every such statement.

A calibration is applied only to the device, process and **material** it was measured on. A
calibration of stainless steel is never used for aluminium: the window says so.

## Device

The device's parameters with their unit, basis and source. Type a value in the **Setting**
column (in the unit shown: µm, nm, ns, kHz, µJ, mm/s) to state what the machine's documentation
gives, say what changed, and **Save as a new version**: the project keeps the device as its next
version with the earlier versions in its history. **Save to my library** writes it to your
library folder for every project. A setting shown as *≤ 20* is a stated maximum; the setting
itself stays yours to state. Below: the limits of the process as this device runs it, each with
its value, basis and source.

## Feasibility

**Assess** judges the design's relief against the process as resolved and simulates it **as
made** with the same forward model, on the same grid, as the design: steps narrower than the
process resolves closed, a continuous relief averaged over the smallest feature and rounded to
the depth step, walls no steeper than the process cuts, the depth clipped. The result:

- the classification: **feasible**, **feasible with reduced performance**, **experimental**
  (beyond what is demonstrated, within the nominal), **not supported by the selected process**
  or **insufficient characterization data**;
- the design resolution (the narrowest feature the relief needs), the process resolution
  (nominal) and the demonstrated resolution (measured);
- every check: what the relief needs, the limit, its basis and the result. The secondary
  limits (shallowest step, depth repeatability (a tenth of the depth), positioning (a fifth of
  the narrowest feature), heat-affected zone (half the narrowest gap), roughness, material) are
  judged where the profile states them and listed as not stated otherwise. **Roughness the
  optics tolerates** sets the roughness check (Ra);
- the reasons, the processes of the library that would make it, and what the process changes;
- the relief as designed and as made, side by side.

**Optimize for this process** makes **fabrication-aware variants**: fewer phase levels (16, 8,
4, 2 as the process allows) and, for a grating or a beam splitter, a period 1.5 and 2 times
larger (smaller angles). Each is simulated as designed and as made and classified; the best
figure as made among those the process makes is marked ★. A variant never replaces the design:
change the design to adopt one. An inverse-designed element (a shaped beam, a hologram) with
larger cells is designed again; two-picture and structural-colour designs have no variant.

## Replication

**Assess replication** makes the master with the process (precompensated for the chain's
shrinkage unless unticked: the part is made larger and deeper so the copy comes out right),
copies it through the chain and simulates the copy against the design:

- the **stages**: the part made, each mold (the relief inverted) and the cast, with what each
  changes (shrinkage, rounding, detail lost below a material's smallest feature);
- the **warnings**, each with where it applies and in how many places: a feature too tall for
  its width to demold (aspect ratio), walls steeper than the rigid material's draft, detail
  lost, a positive mold (a chain that ends in a mold, not a cast);
- the classification: **replicable**, **replicable, with warnings** or **not replicable**;
- the copy's figure beside the design's. The copy's heights are simulated on the master's
  grid; its lateral scale moves no figure of a thin element in scalar optics, only the angles
  and the size of the pattern, which are stated (at the design wavelength, the first order's
  new angle).

## Job

A job is the relief as the device makes it: **layers** (one per level), **passes** (the layer's
depth over the depth per pass, from the calibration or set here; unknown otherwise), a
**raster hatch** (lines along x, the next layer across with **Cross-hatch**, aligned with the
relief's cells), the length of the lines and the **marking time** (unknown without a scan speed).
**Make** chooses the design's relief or a calibration artifact. A periodic structure is a tile
of whole periods: the job covers one tile, to be stepped and repeated.

The **preflight** checks the job against the device, each item *pass*, *fail*, *unknown*,
*warning* or *info*: the process, the job format, the working area, the levels, the device
parameters a job needs (for a laser its spot, scan speed, power, pulse duration and repetition
rate), the hatch overlap and the smallest feature against the spot, the depth per pass, the
positioning accuracy, the material, the calibration, the device's safety notes and its machine
integration. The job is **ready** only with no failure and nothing
unknown; a job that is not ready can still be exported for review.

**Export job...** writes the job to a folder in its format: `lumaforge-job-json` (every layer
and hatch line), `svg-hatch` (the hatch per layer, in millimetres), `png-layers` (one mask per
layer), `png-height-map` (16-bit, with its scale), `csv-height-grid`, `stl` or `3mf` (a solid),
always with the job's JSON (`<name>.job.json`) beside. Nothing is sent to a machine.

## Calibration

A process is characterized only by evidence. The **artifacts** are test structures sized for the
process and device: a **line-width ladder** (the narrowest line that stands complete), a **gap
ladder** (the narrowest gap that stays open), a **depth-per-pass ladder** (pads of 1 to 16
passes), a **level staircase** (the depth step and its repeatability), a **period ladder**
(the finest period that diffracts), a **slope wedge** (the steepest wall), a **crossed grating**
(the period along both axes), a **positioning grid** (crosses at known distances), **repeated
posts** (the depth's repeatability), **roughness pads** and a **zone plate** (its focal length
under a reference wavelength). Each says what to measure on each of its steps. Make one as a job
(**Job > Make**), measure it, and enter each value with its quantity, the artifact it was
measured on and the method. **Record as a new revision** keeps the measurements in the
project's calibration of the device, process and material (each record is a revision; the
earlier ones are kept). Several measurements of one quantity are combined conservatively: the
largest smallest feature, gap, shallowest step, depth step, repeatability, positioning,
roughness and heat-affected zone; the smallest deepest relief and steepest wall; the mean depth
per pass and spot.

A recorded value becomes **demonstrated** for that device, process and material: the
classification can then be **feasible** or **experimental** rather than unknown. A measured spot
diameter sets the device's spot and, until they are measured themselves, the nominal smallest
feature and gap.

The [Laboratory](LABORATORY.md)'s **Calibration** tab guides a whole run: the artifact, its job
(prepared here), the parameters as made, each step's measurement, the deviations from the
nominal steps and what they support by the artifact's rule, applied as the calibration's next
revision. Comparing a made part with the prediction (its measured images analysed) is the
Laboratory's too.

## Limitations

- Feasibility judges reliefs. A mask (an amplitude structure, a complex or amplitude hologram)
  is not judged, prepared or exported as a relief.
- The as-made relief is a geometric model of the process's limits (feature closing, averaging,
  depth rounding, wall slope, depth clipping), not a simulation of ablation, exposure or
  curing. Roughness and the heat-affected zone are checked against the stated limits; they do
  not change the simulated relief.
- Replication shrinkage is uniform (the material's figure across and in depth); rounding is a
  moving average over the material's corner radius; neither models flow, bubbles or a release
  layer.
- A job's hatch is a raster aligned with the relief's cells; contours, path ordering, laser
  modulation and the machine's own job format are not generated.
- No job is ever executed.
