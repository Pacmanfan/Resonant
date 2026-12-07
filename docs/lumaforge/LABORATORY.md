# The Laboratory

The record of what was made and measured. The **Laboratory** opens from the home screen's
**Optical Experiment**, from **Design > Laboratory...** (Ctrl+Shift+L) and from step 9 of the
diffractive designer. It works on the open project: experiments and calibration runs are kept in
the project, with the design they belong to. The same operations are available to automation
([The LumaForge service interface](API.md)).

The Laboratory is about physical parts. **Design > Experiment Workspace** is something else: the
*numerical* experiments (sweeps, robustness and colour studies) of a refractive or reflective
design ([Advanced functions](ADVANCED.md)).

## Experiments

**New experiment from the design** keeps the design as it is now and what its forward simulation
predicts:

- the design itself (a copy, its SHA-256 fingerprint and the project's revision), the light, the
  simulation's configuration and its fingerprint;
- the process, the device (and its version), the material and the calibration revision chosen in
  [Fabrication engineering](FABRICATION_ENGINEERING.md);
- the prediction: for a diffractive surface or a hologram, the designer's own forward simulation
  run when the experiment is created (its figures, its diffraction orders with their efficiencies,
  and its pictures, kept as project files); for a refractive or reflective design, the picture of
  the newest forward simulation when it is current. A Hybrid Optical Assembly's experiment has no
  prediction yet (its simulation is not kept as pictures), and says so.

Nothing shown as *predicted* comes from anywhere else than that simulation.

An experiment then collects, as it goes:

- **the making** (**Record the making**): the date it was made, the process settings as set on
  the machine, the job, the measurement conditions (for example `distance` and `pixelPitch` in
  metres, which the analyses use when they are not given), notes and its status (planned, made,
  measured, analysed, abandoned);
- **measurements**: files measured on the bench, and photographs;
- **analyses**: each measurement analysed against the prediction;
- **measured figures**: what the analyses found, each naming its analysis.

Every change makes a **new revision**; the earlier state is kept whole in the experiment's
history and can be read again. A measurement or an analysis is never replaced. A later change of
the design never touches an experiment: it keeps its own copy, and the Laboratory says when the
project's design has changed since.

**Compare** shows two experiments side by side (designs, simulations, light, process, device,
calibration, conditions, settings, measured figures) and marks what differs. **Export report...**
writes an experiment's report (Markdown or self-contained HTML) and its full record as JSON into
a folder; the report lists every measurement file with its SHA-256 and provenance, every
analysis, and the history.

## Measurements

**Import a file...** reads, into the shown experiment:

- **camera images**: PNG, PGM or PPM, JPEG, BMP and Radiance HDR, 8 or 16 bits (TIFF is not
  read). An image is reduced to one channel (luminance, red, green or blue); an 8-bit picture
  saved with a display's tone curve can be linearized (**Undo the sRGB encoding**). Saturated
  pixels are counted and reported;
- **grids of values**: CSV or TSV, the first row the top of the picture, with optional
  `# key: value` metadata lines;
- **spectra**: CSV of wavelength and value (nm unless the header says µm or m);
- **photographs** of the part or the setup: kept, not analysed.

Each file keeps its bytes unchanged in the project, its SHA-256, its original name and its
**provenance**: *measured* (on a made part) or *synthetic* (made up to try an analysis). An
analysis of a synthetic file says so in every result: it is not evidence of a made part. The
**pixel pitch** (the size of a pixel where the light was measured) turns results into lengths;
without it they stay in pixels. A file can be a frame of a **focus scan** (with its position
`z` along the axis) or a **dark frame** used for the background.

The files are the interface: a camera or an instrument integration can later deliver the same
files and values; none is needed now, and LumaForge drives no hardware.

## Analyses

Each analysis is the shared optical engine's (`optics/OpticalMeasurement`), kept in the
experiment with its settings, inputs, result, comparison and statements:

| Analysis | What it measures | Compared with |
|---|---|---|
| Picture | background, contrast (Michelson, RMS, min/max), the dominant spatial frequency, period and orientation | — |
| Diffraction orders | the spots found, assigned to the predicted orders; the grating period from their directions; each order's share of the detected power | the predicted orders' positions and efficiencies |
| Beam profile | ISO 11146 second moments: centroid, D4σ diameters along both axes and the principal axes, orientation, ellipticity | the predicted focal-plane spot, by the same definition |
| Focus | the waist along a focus scan: a parabola fitted to the squared D4σ widths, else the frame of the smallest spot | the predicted focal length |
| Reconstruction | the measured picture registered to the predicted one (phase correlation, sub-pixel), resampled to its scale when both are known: normalized correlation, RMSE, PSNR, SSIM, contrast and an error map | the predicted picture chosen |
| Spectrum | peak wavelength, FWHM, centroid | the predicted spectrum, when the design has one |
| Value by hand | any quantity with its uncertainty | the design's figure of merit (or a stated prediction) |

The background is taken from the picture's border by default (also: a fitted plane, a
percentile, a dark frame, or none). The diffraction-order analysis needs the screen's distance,
the pixel pitch and the wavelength (the experiment's light unless given); it places the axis
where the detected spots' shares best match the predicted efficiencies, so a blazed grating whose
strongest spot is not its zeroth order is assigned correctly. Give the zeroth order's position to
fix it. Shares are of the detected orders' power, not of the incident power: an absolute
efficiency also needs the incident power measured on the same camera without the element.

## Calibration

A process is characterized only by evidence measured on the machine and material. The
**Calibration** tab guides the eight steps:

1. **Choose the test structure.** Eleven artifacts, sized for the process and device: line-width,
   gap, depth-per-pass and period ladders, a level staircase, a slope wedge, a crossed grating
   (the period along both axes), a positioning grid (crosses at known distances), repeated posts
   (depth repeatability), roughness pads and a zone plate (its focal length under the reference
   wavelength). Each says what to measure on each of its steps.
2. **Generate it** and 3. **export its job**: **Prepare its job...** opens Fabrication
   Engineering's **Job** tab with the artifact as the source. The job is checked and exported
   there; nothing is run.
4. **The parameters it was made with**: as set on the machine when it ran, its date, who made it
   and how it was measured.
5. **Its measurements**: for each step, whether it came out and its measured value (µm, or
   degrees for a wall angle), with a note.
6. **The deviations**: **Record the run and analyse** keeps the run as a *calibration
   experiment* and compares each step with its nominal value: the bias, the RMS and the worst
   error, a fitted scale and offset, and what the run supports for the calibration by the
   artifact's rule (the narrowest line, gap or period from which every wider step came out; the
   depth per pass fitted through zero and its repeatability; the depth step of a staircase; the
   steepest wall within 10 %; the positioning error; the posts' depth repeatability; the
   roughest pad's Ra). The crossed grating and the zone plate report their deviations as
   statements.
7. **Update the calibration**: **Apply as the calibration's next revision** adds those values to
   the project's calibration of this device, process and material, where they become
   *demonstrated* (**In my library** writes that revision to your fabrication library folder
   instead, for every project).
8. **Keep the earlier revisions**: the calibration's revisions are listed, every earlier one
   kept.

**Load the selected run** shows a recorded run's own artifact and measurements, to correct or
complete them; **Save as the run's next revision** keeps the change as the run's next revision.
Once a value is demonstrated, the artifacts offered next are centred on it; a loaded run keeps
the artifact it was made from. **Start a new run** empties the table for the artifact offered
now.

## Automation

The operations are `experiment.create`, `.list`, `.get`, `.update`, `.compare`, `.report`,
`measurement.import`, `measurement.analyze`, `calibration.run`, `.analyze` and `.apply`
([The LumaForge service interface](API.md)). The window runs the long ones (an experiment's
prediction, an analysis, a calibration run) in the background on a copy of the project, and
records the result only if the project has not changed meanwhile.

## Limitations

- Registration is a translation (sub-pixel); rotation and magnification between the measured
  and the predicted picture are not estimated. When the scales are not both known, the measured
  picture is taken to frame the predicted one exactly.
- The diffraction-order analysis assumes a flat screen or sensor normal to the axis; the shares
  are of the detected spots above their local background.
- The beam profile is computed on one frame within an iterated integration window (three times
  the D4σ diameter); the camera's own noise and its non-linearity are not modelled.
- The focus fit assumes the frames' `z` are distances along the axis from the element.
- A spectrum is compared only when the design's prediction contains one.
- No camera, spectrometer or profilometer is driven; measurements arrive as files and values.
- The tests use **synthetic** measurements computed from the prediction (labelled synthetic);
  no part made by LumaForge's users has been measured in them.
