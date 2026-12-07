# The Advanced Workspace

The diffractive element in detail. The guided steps of the
[diffractive designer](DIFFRACTIVE_DESIGNER.md) leave these things out. The **Advanced Workspace**
opens from **Design > Advanced Workspace...** (Ctrl+Shift+W) and from the designer's
**Advanced...** button. It works on the open diffractive surface or hologram.

Every picture and number in it comes from a model operation of the service, computed by the
optical engine's wave optics on a copy of the design, in the background. The window draws what
the operation returns and computes no optics of its own. The same operations are available to
automation ([The LumaForge service interface](API.md)).

## Parameters

Every value of the design as the project keeps it, by its path (`source.wavelength`,
`target.focalLength`, `structure.period`, ...). Numbers, words and yes/no values can be edited;
pictures, phase maps and the design key are shown but cannot be edited. **Apply to the design** sends the whole
design through `diffractive.set`. A value the model refuses is refused with the reason, and the
design stays as it was. **Revert** shows the design's values again.

## Element

The element plane (`diffractive.element`), sampled exactly as the designer's simulation samples
it:

- the light arriving (a plane wave or a Gaussian beam);
- the element's phase, wrapped to −π..π at the wavelength;
- its amplitude transmission (an opaque mask's zeros, the aperture's edge);
- the phase of the light leaving;
- the relief that makes this phase.

The summary gives the grid, the phase's range, the share of the light that passes, and the
relief's inspection (depth, levels, narrowest feature and gap, steepest wall).

Beside the pictures, the relief is shown **in 3D**. This is the fabrication library's own solid
of the relief, the same triangles a mesh export writes. It is drawn from at most 200 samples a
side, and its heights are multiplied so that the depth shows beside the width; the summary
states the factor. Drag to turn it; scroll to zoom.

An inverse design (a beam shaper, a picture, a hologram, two pictures) has no element until it
has been designed. Calculate it first: step 5, or **Optimization** below.

## Frequencies

The angular spectrum of the light leaving the element (`diffractive.spectrum`, the engine's
`directionSpectrum`), over direction cosines sin θx and sin θy:

- the far field (logarithmic) and its cut along x;
- the twelve strongest directions, each with its share of the power;
- the share of the light that is evanescent (|sin θ| > 1: it does not leave the surface);
- the share at the grid's band edge. If this is large, the element is sampled too coarsely for
  what it diffracts.

A periodic tile is not padded, so its directions fall exactly on its orders. An aperture is
padded twice; the padding can be changed.

## Propagation

The light leaving the element, carried to a plane with your own numerical settings
(`diffractive.propagate`):

| Control | What it sets |
| --- | --- |
| Distance | the plane's distance from the element (negative: back-propagated) |
| Method | *as the engine recommends*, angular spectrum, Fresnel transfer function, Fresnel single transform, Fraunhofer |
| Padding | the computational grid as a multiple of the element's (*as needed*: the engine's choice) |
| Largest grid | 1, 4 or 16 million samples |
| Compute even when a check fails | the result is computed and marked **unreliable** |
| Into a lens's focal plane | an ideal thin lens of the focal length given, by its Fourier transform |
| Show the whole window | otherwise the pictures show the centred part beyond which the irradiance stays below 10⁻⁴ of the peak; the numbers are always the whole window's |

The engine checks every request: the sampling of the input and of the propagation kernel, the
band limit, the power that wraps round the window's edge, the paraxial placement error and the
memory. The table lists each check with its numbers. A request that fails a check is refused with
the failed check and what fixes it, unless you accept an unreliable result. The summary gives the
Fresnel number, the grid, the memory, the time and the power balance, and the method the engine
recommends and why.

## Focal region

The irradiance along the axis and in the x-z plane (`diffractive.focalRegion`, the engine's
`axialScan` and `crossSection`), between two distances. For a focusing element the range starts
at half to one and a half focal lengths. The summary gives the brightest point on the axis and
the designed focal length. A finite aperture's focus lies slightly before the geometric focal
length (the focal shift); the scan shows where it actually is.

## Material

A material's refractive index n and extinction k over a wavelength range, from the optical
engine's reference catalogue (`materials.dispersion`), with the source of its data and the range
over which the data hold. The summary gives the relief depth of one wave of phase:
λ/(n − n₀) in transmission, λ/2n₀ in reflection. Values outside the data's range are
extrapolated, and the summary says so.

## Fabrication limits

The relief against the process chosen in step 6 or in
[Fabrication engineering](FABRICATION_ENGINEERING.md) (`fabrication.feasibility`). Each limit is
listed with its result and why, and the summary gives the figure of merit as designed and as
made. **Fabrication Engineering...** opens the full workspace.

The designer's feasibility step and Fabrication Engineering also show **where the process
changes the relief**: a signed map of the relief as made minus as designed, in nm. Each shown
cell keeps the largest change of its block, and the share of the samples changed by more than
0.1 nm is stated.

## Optimization

For the inverse designs (a beam shaper, a picture, a hologram, two pictures), the inverse
design's settings:

| Setting | Values |
| --- | --- |
| Algorithm | both in turn (recommended), iterative Fourier transform (Gerchberg-Saxton), adjoint gradient |
| Iterations | 5..2000; *the default* keeps each design's own (a beam shaper 80, a hologram 60, two pictures 120 to 160) |
| Element cells | 64, 128 or 256 a side |
| Starting phase | smooth (less speckle) or random (a diffuse element) |
| Random seed | the random start's seed |

**Design again** designs the element with these settings. It then validates the element by an
independent forward propagation, as step 5 does, and applies it to the project. The pictures show
the convergence (the algorithm's own error, iteration by iteration), the light asked for and the
light computed. If the project changes while the design runs, nothing is applied. The iterations
are kept in the design (`target.iterations`, [The project format](PROJECT_FORMAT.md)) and are part
of its fingerprint. A structure computed directly from its goal (a grating, a lens, a splitter, a
vortex plate) has nothing to optimize.

## Measurements

The measured figures of this design's experiments in the [Laboratory](LABORATORY.md): each
experiment, the figure, the measured value with its spread, the predicted value where the
prediction has the same figure, and the analysis that measured it. **Laboratory...** opens
it.

## What it does not do

- It does not compute optics of its own. Every result is an operation of the model on the
  optical engine.
- A structural colour (a grating patch or a thin film over the light's spectrum and the viewing
  angles) has no single element field. Its colour is the designer's step 5.
- The 3D relief is a picture, scaled in height. The exports of `diffractive.relief` and
  Fabrication Engineering write it at its true size.
