# The Demo Studio

The Demo Studio shows what computational optical design can do, one demonstration at a time.
Open it from the home screen (**Explore the Demo Studio**) or from **Help > Demo Studio**.

Every picture and number in it is computed by the wave optics of the optical engine (see
[the science](SCIENCE.md) and the engine's `docs/optics/WAVE_OPTICS.md`) and checked against an
independent reference: the grating equation, the scalar theory of gratings, the focal length a
zone plate is designed for, the Airy pattern of a lens, the Hankel transform of a vortex, and the
target shape or picture against an independent propagation of the designed element. Nothing is
drawn by hand: a hologram's reconstruction is the propagated light of its relief, never the
picture it was designed for.

## Using it

1. Choose a demonstration in the list on the left. Its objective and **How it works** explain
   what it shows.
2. Change its settings under **What to compute**. The settings a first look does not need are
   under **Advanced settings**.
3. Press **Run the demonstration**. The calculation runs in the background; the window stays
   usable.
4. Read the result:
   - **The views**: the computed light, each with the calculation that made it and its scale
     (hover over a view for the details).
   - **Acceptance criteria**: what the demonstration must show, the measured value and the
     accepted range. A demonstration passes only when every criterion is met.
   - **Measurements**: the numbers the calculation found, beside the ideal value of scalar theory
     where there is one.
   - **Model, limitations and manufacturing**: the model and its approximations, what the
     demonstration leaves out, the finest feature a maker would have to produce, its
     feasibility, and whether anything has been made. The feasibility of A to F and H is assessed
     against every generic process template (nominal values, nothing demonstrated): the relief
     checked against each process's limits and simulated as that process would make it, and the
     processes listed as feasible, feasible with reduced performance, experimental or not
     supported (`fabrication` in the run manifest holds each process's classification and the
     ideal and as-made figures). In this version every demonstration is **simulated only**.
5. **Export the run...** writes the run into a folder: `manifest.json` (the settings, values,
   criteria, model and limitations), `views.json` (every view's numbers) and the pictures.

## The demonstrations

| | Demonstration | What it shows | In this version |
|---|---|---|---|
| A | **Rainbow Signature** | White light reflected by a grating fans out into colours: each wavelength leaves where the grating equation sends it. | computed |
| B | **Light Splitter** | A binary phase grating divides a laser beam into two, three or four equal beams, seen in a lens's focal plane. | computed |
| C | **Flat Lens** | A Fresnel zone plate focuses light like a lens: the focus found in the propagated light, the spot against the Airy pattern, the weaker foci at f/3 and f/5. | computed |
| D | **Hidden Message** | A phase hologram whose light writes a message (your text, a symbol or an image) under its design condition; at another wavelength the message scales, with the light at an angle it moves, and the element itself shows nothing of it. | computed |
| E | **Holographic Portrait** | A phase hologram designed by Gerchberg-Saxton reconstructs a grayscale picture one metre away (or in a lens's focal plane); an element without it shows no picture. | computed |
| F | **Vortex Beam** | A spiral phase plate gives a laser beam a dark core: the light's phase winds around the axis as many times as the plate's charge. | computed |
| G | **Two Images, One Surface** | One phase relief shows one picture with the light from one side and another with the light from the other (or at two wavelengths, or in two planes); the same relief propagated under each condition. | computed |
| H | **Sculpted Light** | An inverse-designed phase element shapes a laser beam into a ring, a top hat, a rectangle, a line or a grid of spots in a lens's focal plane. | computed |
| I | **Structural Color** | Colour made by a microscopic grating, not a pigment: it changes as you move, where the matched pigment's does not; a soap film beside it. | computed |

### A · Rainbow Signature

The reflected field of the grating is computed at 31 wavelengths from 400 to 700 nm, each
weighted by its share of the light's spectrum and by the metal's reflectance; its angular
spectrum gives the power leaving in each direction. **Where each colour goes** maps the
direction against the wavelength; **The colour seen in each direction** sums the wavelengths
with the CIE 1931 colour-matching functions.

Criteria: every order's direction within a quarter of the angular resolution of the grating
equation; every order's share within 0.01 of the profile's scalar efficiency. The period's ratio
to the wavelength is stated: below about five wavelengths the scalar efficiencies are
approximate (the directions stay exact).

### B · Light Splitter

A Gaussian laser beam crosses a binary phase grating (a delay of π for two beams, 2.008 rad for
three equal beams, two crossed gratings for four) and an ideal lens. The beams' places and powers
are measured in the computed focal plane.

Criteria: each beam within one sample of x = fλm/d; each beam's power within 0.01 of the binary
grating's scalar efficiency; the beams' uniformity (max − min)/(max + min) at most 0.02.
Arbitrary arrangements of spots need an optimized phase: that is the inverse design of
demonstration H.

### C · Flat Lens

A zone plate (binary phase, binary amplitude, multilevel or kinoform) is lit by a plane wave.
Its field is propagated by the angular spectrum along the axis, through the focal region and to
the focal plane.

Criteria: the brightest point on the axis within 1 % of the design focal length; the focal
spot's first dark ring within 5 % of the Airy radius 1.22 λf/D. The plate is sampled at three
samples across its outermost zone, each the mean of the transmission over its area; this softens
the zone edges a little and moves some light from the higher orders into the focus (the focused
share sits above the ideal plate's value; the focus's place and size do not depend on it).

### D · Hidden Message

The message is placed above the axis in a lens's focal plane (the text 0.6 × 0.2 of the window,
a symbol or an image 0.3 × 0.3). A **text** message takes up to 12 characters; an **image**
message is a picture file, thresholded to black and white (**Choose...**). The engine's
Gerchberg-Saxton algorithm designs a phase hologram of 128 × 128 cells over 6 mm, starting from a
smooth phase. The relief (8 levels by default, in the chosen material) is then propagated
independently: each cell a flat pixel, the window padded, the engine's lens transform.

The same relief is propagated twice more:
- **at another wavelength**: its phase is scaled by its relief's optical path at that
  wavelength. The message is scaled by λ/λ_d, and the wrong phase depth leaves light on the axis;
- **with the light at another angle**: the message moves by f sin θ.

What the views show:
- the message;
- the designed phase (a seemingly random pattern) and its relief;
- the reconstruction;
- the reconstruction at the other wavelength and at the other angle;
- the error;
- where the energy went;
- the sensitivities to the wavelength, the distance and the relief's depth.

Criteria:
- The reconstruction correlates with the message above 0.85.
- More than half of the light reaches the message.
- At the other wavelength, the message's scale is within 2 % of λ/λ_d. The scale is measured
  from the centroid of the light brighter than a quarter of the peak above the axis.
- At the other angle, the message moves by f sin θ within 1 % of the window.
- The element's own pattern correlates with the message below 0.1: the message is hidden.
- The energy is accounted for to 10⁻⁶ of the incident light.

The defaults reach a correlation of 0.91 and an efficiency of 0.77, with a scale error of 0.3 %,
in about ten seconds. The message is seen only in coherent light: in white light, or from a
broad source, it blurs into colours. A message cannot be hidden invisibly in every simple
grating: this element is a hologram designed for the message and the conditions shown.

### E · Holographic Portrait

A grayscale picture is reconstructed by a phase hologram. The picture can be:
- the built-in portrait (a face drawn by LumaForge from fixed numbers, the same everywhere);
- the full moon;
- a star or the lens logo;
- a picture file of your own (**Choose...**).

The engine's Gerchberg-Saxton algorithm designs the hologram (128 × 128 cells over 6 mm by
default; the adjoint gradient or both in turn under **Advanced settings**). It is reconstructed
by an independent Fresnel propagation to the chosen distance (default 1 m), or in a lens's focal
plane. As a control, an element without the hologram is propagated the same way. The distance
sweep finds where the picture is sharpest.

Criteria:
- The reconstruction correlates with the picture above 0.8.
- More than 60 % of the light reaches the picture.
- The control correlates with the picture below 0.3.
- The picture is sharpest within half a depth of focus of its distance.
- The energy is accounted for to 10⁻⁶ of the incident light.

The portrait at 1 m reaches a correlation of 0.92 and an efficiency of 0.85; in a lens's focal
plane, 0.96. The reconstruction is grainy: coherent light makes speckle (contrast about 0.3).

A Fresnel hologram's cells must carry the spatial frequencies of the light. The light runs from
each point of the element to each point of the picture. So the picture forms no nearer than
N dx²/λ / (1 − 2s), where s is how far the picture reaches from the axis as a share of its
window: 0.81 m for the defaults. Above 128 cells a side, the pixels fail the engine's paraxial
check at every distance: use the lens plane. A laser
marking a surface, a fibre laser among them, does not reproduce an arbitrary phase relief. The
feasibility assessment says which processes can make this relief and how much of the picture
survives.

### F · Vortex Beam

A Gaussian laser beam crosses a spiral phase plate of charge l (φ = lθ, continuous or on L levels)
and an ideal lens. The focal plane is computed by the engine's lens transform, with the window
padded until the focused beam spans enough samples.

What the views show:
- **The focal plane**: the ring and its dark core.
- **The phase in the focal plane**: the phase winding around the core, masked where the light is
  too weak to carry a phase.
- **The radial profile**: the computed profile with the Hankel-transform reference.
- **The winding**: the unwrapped phase along the bright ring.
- **The azimuthal spectrum**: the share of the light each charge carries.

Criteria:
- The summed phase steps on the bright ring equal the charge within 0.05 of a turn.
- The irradiance on the axis is below 1 % of the ring's.
- The ring's radius is within 3 % of the reference.
- The profile is within 0.05 of the peak wherever it is brighter than a fifth of the peak.

The reference is the Hankel transform of the Gaussian, |∫ e^{−r²/w²} J_|l|(kρr/f) r dr|². For a
plate on L levels, the reference also includes the staircase's other charges l(1 + qL) with their
shares sinc²(q + 1/L). The share of the light in the charge l is measured as the **purity**, beside
sinc²(1/L). A binary plate (2 levels) sends equal light into l and −l and makes no single vortex;
the demonstration refuses it.

### H · Sculpted Light

A Gaussian laser beam meets a phase element of N × N cells before a lens. The element's phase is
found by inverse design: the iterative Fourier transform and the adjoint gradient in turn, or one
of them (advanced). Each cell of the finished element then becomes a flat pixel, and the light is
propagated independently by the engine's lens transform on a padded window.

What the views show:
- the incident light;
- the designed phase and its relief;
- the requested light and the computed light;
- their difference (blue below the target, red above);
- the algorithm's convergence;
- where the energy went.

Criteria:
- More than 60 % of the light lands in the shape.
- The light's correlation with the target exceeds 0.95.
- The independently propagated RMS error fell at least twofold from the starting phase's.
- The light in the window and beyond it add up to the incident light within 10⁻⁶.

On a few phase levels some filled shapes cannot reach a correlation of 0.95. With 4 levels the
line and the rectangle fall to about 0.93 and 0.91: the demonstration then reports that criterion
as failed. That is the cost of the levels, stated beside the continuous phase's result.

### G · Two Images, One Surface

One phase element of 64 × 64 cells (1 mm, 8 levels by default) is designed for two conditions
at once:
- **angle**: two plane waves 1.2° apart, each picture in a lens's focal plane;
- **wavelength**: 633 nm and a second wavelength;
- **distance**: two planes at 100 mm and 200 mm, without a lens.

The design is a joint iterative Fourier transform, refined by a gradient on both pictures. The
kept relief (the phase on its levels) is then propagated once under each condition by the
engine, independently of the design. Each condition's picture is also designed alone and
propagated the same way, so the cost of sharing the surface is measured, not assumed.

What the views show:
- the two pictures asked for;
- the element's phase and its relief: one surface for both conditions;
- the same element's light under each condition (an independent propagation) and its
  difference from that condition's picture;
- the light in each picture, the shared element against one designed for that condition
  alone;
- the convergence of the joint error over both conditions.

Criteria:
- One structure: the kept relief, propagated again under each condition, gives the reported
  outputs (to 10⁻⁹ in correlation).
- Under each condition the output shows its picture: correlation above 0.7, by an independent
  propagation.
- Each output resembles its own picture more than the other's, by at least 0.2 in correlation.
- The compromise is measured: each condition's picture is also designed alone.
- The light is accounted for under both conditions, to 10⁻⁶ of the incident light.

On 64 cells the pictures are grainy (speckle): the correlation reached is about 0.8 under each
condition, the lone designs about 0.85 to 0.9. Polarization is not a condition a scalar thin
element can tell apart, so it is not offered.

### I · Structural Color

A reflective grating (a sinusoidal relief 120 nm deep with a 1.2 µm period, aluminium-coated by
default) under sunlight at 30°, seen from 0°. Its colour is computed from its spectral
response: at each wavelength, the light the grating equation sends towards the viewer, with the
scalar thin-element efficiencies, over the source's and viewer's discs of directions. The
response is integrated with the light's spectrum and the CIE 1931 functions.

What the views show:
- **the surface**: twelve patches (periods 0.8, 1.0, 1.2 and 1.5 µm; grooves at 0°, 25° and
  90°), under the design angles, seen from 6° further, with the light 15° further, and with the
  surface turned;
- **the main patch**: its colour against the pigment that matches it, its spectral response,
  the light's spectrum, and its hue as the viewer moves;
- **a transmissive sheet** (a PMMA relief lit from behind) showing the grating equation's colour
  in transmission;
- **a soap film**: its colour from the angles (thin-film interference by the layered-media
  solution), with the pigment below it, and its reflectance spectrum.

Criteria:
- The colour comes from the calculated spectrum: integrated again, it gives the colour shown to
  10⁻⁹.
- The main patch's colour lies where the grating equation puts the first order (within 5 % of
  the wavelength).
- The structure's hue turns by more than 20° as the viewer moves.
- The matched pigment's hue does not change with the viewing angle.
- The grating's efficiencies agree with the wave engine's sampled grating at 550 nm within 0.01.
- The transmissive sheet shows the grating equation's colour too (within 5 %).

The colours are white-balanced sRGB: a screen cannot show a spectral colour's full saturation,
nor a glint's real brightness. The film is free-standing between air half-spaces; a film on a
substrate is not modelled.

## From a script

The same calculations are available without the window:

```sh
lumaforge --run-demo flat-lens --demo-output runs/flat-lens
lumaforge --run-demo light-splitter --demo-parameters '{"pattern": "three"}'
lumaforge --run-demo hidden-message --demo-parameters '{"text": "HELLO", "alternateWavelength": 450}'
lumaforge --run-demo all
```

`--run-demo` prints each criterion and `DEMO <id> PASSED` or `FAILED`, writes the run into the
folder (default `lumaforge-demo-runs/<id>`), and exits with 0 when every run passed, 1 when one
failed and 2 when one could not be computed. Through automation, `demos.list` lists the
demonstrations and `demos.run` computes one ([Automation](API.md)).

## The videos

Each demonstration is also a narrated video (RES-LUMA-040, ADR-000339). The nine are published
with Resonant's: the gallery at <https://pacmanfan.github.io/Resonant/> plays them, and
[`docs/demos/DEMO_VIDEOS.md`](../demos/DEMO_VIDEOS.md) lists them.

LumaForge records a video itself:

```sh
lumaforge --record-demo flat-lens --demo-output videos
lumaforge --record-demo C --demo-output videos --recording-profile preview --demo-voice off
```

`--record-demo` takes a demonstration's id or letter. It needs `ffmpeg` and `ffprobe`, and a
display (a virtual one will do: `xvfb-run -a lumaforge --record-demo ...`). It prints the run
folder, what voice spoke, the video's file and `video checked: h264 1920 x 1080, 30 fps, ... s,
sound aac`; it exits with 0 when the video was written and checked, 1 when the recording failed
(`LUMAFORGE RECORDING FAILED: <why>`) and 2 for a bad command line.

**What the video shows.** The Demo Studio window itself, on a stage of the video's size, with the
narration under it. The recorder chooses the demonstration, presses **Run the demonstration**
and scrolls to each part in turn, with a frame around the part being described. It adds a title
card and that frame; everything else is the window, and the calculation in the video is the one
whose results the video then shows. The calculation is shown for as long as it takes.

**What is said.** Each demonstration has a `presentation.json` beside its `demo.json`: the steps
of its video (the title, **How it works**, the settings, the run, views, the acceptance criteria,
the model and limitations) and one narration line for each. No number in a line is typed. A line
holds placeholders (`{measurement:efficiency|percent}`, `{value:focalLength|fixed1}`,
`{parameter:wavelength|integer}`, `{criteria}`), which are filled from the run, and a step before
the run may only name settings. LumaForge refuses a presentation that types a digit or states a
result before the run.

The voice has to exist before the recording starts. So the demonstration is calculated once
beforehand, with the window's settings, and the lines are filled from that calculation. The run
in the video is then compared with it: if any line would read differently, the recording fails
and names the step, and no video is written.

**The voice.** `--demo-voice auto` (the default) speaks each line with the configured voice
command (`RESONANT_NARRATION_COMMAND`, named by `RESONANT_NARRATION_ENGINE`, as for Resonant's
recordings), or with `espeak-ng` when none is configured; without either, or with `off`, the
video has no sound and the narration is shown only. The run manifest says which voice spoke each
step. It is generated speech in every case.

A line the voice command has spoken is kept (in `RESONANT_NARRATION_CACHE`, or LumaForge's cache
folder; one clip per engine and line) and used again by the next recording that says the same
line, so a recording made again sounds the same and only new or changed lines are synthesized
(the manifest marks the kept clips; a clip's file name is the SHA-256 of the engine's name, a
line break and the line). A synthesized voice can misread a line, and the neural voice speaks a
line differently each time: check the kept clips (the videos' were transcribed and compared with
their lines), put a better take of a misread line in the clip's place, and reword a line that no
take gets right. A number with a zero right after the decimal point is avoided in the narrations
(a voice was heard to say "0.7" for "0.07"): such a value is written as a percentage.

**What a recording writes**, in `<output>/lumaforge-<letter>-<id>-<UTC time>/`:

| File | Content |
|---|---|
| `lumaforge-<letter>-<id>.mp4` | the video (`standard`: H.264 1920 x 1080 at 30 frames a second, AAC sound) |
| `narration.srt` | the narration as subtitles on the video's clock |
| `run-manifest.json` | each step with its line as spoken, its start and its voice; the run's settings, values and criteria; the video with its check (`video.validated`) and SHA-256 |
| `demo-run/` | the run that was recorded, as **Export the run...** writes it |
| `package/thumbnail.png` | the still picture: a computed view of the run |
| `narration/`, `frames/` | the speech clips and the captured pictures |

`tools/demo/record_videos.py` records the nine with Resonant's demonstrations
(`--lumaforge <application>`, ids `lumaforge-a-rainbow-signature` to
`lumaforge-i-structural-color`) and lists them in the same index.
