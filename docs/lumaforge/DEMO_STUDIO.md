# The Demo Studio

The Demo Studio shows what computational optical design can do, one demonstration at a time.
Open it from the home screen (**Explore the Demo Studio**) or from **Help > Demo Studio**.

Every picture and number in it is computed by the wave optics of the optical engine (see
[the science](SCIENCE.md) and the engine's `docs/optics/WAVE_OPTICS.md`) and checked against an
independent reference: the grating equation, the scalar theory of gratings, the focal length a
zone plate is designed for, the Airy pattern of a lens, the Hankel transform of a vortex, and the
target shape against an independent propagation of the designed element. Nothing is drawn by
hand.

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
     feasibility, and whether anything has been made. The feasibility of A, B, C, F and H is assessed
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
| D | Hidden Message | A hologram that reveals a message under its design condition. | arrives with holography (REQ-CHAT-20261206-025) |
| E | Holographic Portrait | A phase hologram reconstructing a grayscale image. | arrives with holography (REQ-CHAT-20261206-025) |
| F | **Vortex Beam** | A spiral phase plate gives a laser beam a dark core: the light's phase winds around the axis as many times as the plate's charge. | computed |
| G | Two Images, One Surface | One structure, two images under two conditions. | arrives with multi-condition design (REQ-CHAT-20261206-026) |
| H | **Sculpted Light** | An inverse-designed phase element shapes a laser beam into a ring, a top hat, a rectangle, a line or a grid of spots in a lens's focal plane. | computed |
| I | Structural Color | Colour made by structure, not pigment. | arrives with multi-condition design (REQ-CHAT-20261206-026) |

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

## From a script

The same calculations are available without the window:

```sh
lumaforge --run-demo flat-lens --demo-output runs/flat-lens
lumaforge --run-demo light-splitter --demo-parameters '{"pattern": "three"}'
lumaforge --run-demo all
```

`--run-demo` prints each criterion and `DEMO <id> PASSED` or `FAILED`, writes the run into the
folder (default `lumaforge-demo-runs/<id>`), and exits with 0 when every run passed, 1 when one
failed and 2 when one could not be computed. Through automation, `demos.list` lists the
demonstrations and `demos.run` computes one ([Automation](API.md)).
