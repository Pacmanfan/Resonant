# Choosing the light

The light is half of every design: the optic only redirects the light it receives, so what the
light is (how parallel, how large, what colours, how strong) decides how sharp, how bright and
how colourful the picture can be. Step 2 of the [guided workflow](GUIDED_WORKFLOW.md) chooses it.
This page says what each light is in the calculation and what it means for a design.

Every light is one of the shared optical engine's sources (`src/core/optics/OpticalSource.h`):
the forward simulation traces rays drawn from its positions, directions and spectrum, and every
number LumaForge shows comes from those rays. The presets and their parameters are listed by
`light.presets` in the [service interface](API.md), with units, ranges and assumptions.

## The lights

| Light | In the calculation | What it means for a design |
|---|---|---|
| **Sunlight** | the engine's `sun` source over the optic's aperture: directions uniform over the solar disc (angular radius 4.65 mrad, no limb darkening), a 5778 K blackbody spectrum from 400 to 700 nm, 1000 W/m² by default | Every point of the optic receives a cone of light about 0.53° wide, so each detail of the picture is blurred by about 9 mm per metre of projection distance. Free, bright and white; dispersion gives faint colour fringes. |
| **Laser** | the engine's `laser` source: a Gaussian beam traced as rays at one wavelength, 1/e² diameter after the beam expander (60 mm by default), beam quality M², power | The most parallel light: the sharpest pictures, in one colour. Diffraction and speckle are not simulated (see below). A bare pointer's 1 mm beam must be expanded to fill the optic. |
| **Flashlight** | the engine's `led` source: an emitting disc (the torch's head) at a distance in front of the optic, intensity ~ cos^m θ with m from the half-angle at half intensity, a phosphor-white spectrum | The light diverges from a disc a few centimetres wide: pictures are softer, and light that passes beside the optic lights the wall too. A mirror can be designed for it; a refractive plate is designed for parallel light. |
| **White LED** | the engine's `led` source: a small Lambertian disc (cos θ), a phosphor-white spectrum (a 450 nm die and a broad band near 560 nm) | Like the flashlight with a much wider beam: most of its light misses a small optic. |
| **Ambient light** | the engine's `extended` source over the aperture: uniform radiance from every direction in front of the optic (cos^m, m = 1 for an overcast sky) | Cannot be concentrated into a pattern. A passive optic cannot reduce the angular spread of the light it receives (the conservation of étendue), so the design is refused with this reason. Use it to see what a design does under a cloudy sky. |
| **Custom** | any engine source written in the engine's terms: directional, sun, point, extended, spotlight, LED or laser, with its spectrum | For a light none of the presets describes. It is checked by the engine when it is set. |

The simple settings are in the step itself: the strength or power, the laser's colour, the sun's
angle, a lamp's distance and the beam's size or spread. The Advanced section holds the rest
(the sun's angular radius, the laser's M², the torch's head diameter) and names the model.

## What the light allows

Two bounds of geometric optics are checked before any design (**Can an optic make this?** in
[Your target](TARGETS.md)):

- **Blur from the light's size.** Light arriving from a cone of half-angle α cannot be focused
  more finely than about 2 α L at a distance L. Sunlight's α = 4.65 mrad gives 9.3 mm at 1 m; a
  laser's α is micro-radians. Details smaller than this blur are washed out whatever the optic.
- **Brightness.** A clear optic only redistributes the light that crosses its aperture: the
  picture's total power is at most the power through the aperture, less the Fresnel reflections
  and absorption. The brightest part of the picture is limited by how much light can be gathered
  onto it, which the same angular size limits.

## Designs and lights

The design calculation ([Calculating the design](DESIGN.md)) needs light whose direction at each
point of the optic is known:

- a refractive optic is designed for parallel light (sunlight, a laser or a collimated custom
  beam): the incoming direction is the same everywhere;
- a mirror is also designed for a lamp (a point-like source in front of it);
- ambient light is refused, as above.

A design is calculated at one wavelength, the light's mean. The forward simulation then traces
the light's whole spectrum, so the colour fringes of dispersion appear where they would. One optic
can also be designed for up to four lights at once (several sun angles, each with its own
picture, [Advanced functions](ADVANCED.md)), and further lights can shine together with the first
in a simulation.

## What is not modelled

- **Diffraction and interference.** A laser picture is shown as the rays place the light. The
  real picture also has diffraction blur and speckle; the **Light models** tab estimates the
  blur's size (λL divided by the patch of the optic that forms each detail) but does not
  simulate it ([What LumaForge models](CAPABILITIES.md)).
- **Polarization** is recorded with a source but not carried through the optic: the Fresnel
  fractions are averaged over the two polarizations.
- **The sky's real distribution**, limb darkening of the sun, atmospheric scattering and a
  lamp's real spectrum beyond the stated models.
- **Coherence**: partially coherent sunlight (its coherence width at the optic is about 0.06 mm)
  and a laser's coherence are listed as future light models.

## Through the API

`light.presets` lists the presets; `workflow.update` with `{"stage": "light", "settings":
{"preset": "laser", "parameters": {"wavelength": 6.5e-7}}}` sets one, by parameter id in SI
units. A custom source is `{"preset": "custom", "parameters": {"source": {...}}}` in the engine's
JSON form. Further lights are `light.sources`, each a preset with its parameters.
