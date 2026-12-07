# The guided workflow

A design has six steps. A step opens when the steps before it are complete, so you are never
asked something before it means anything; step 6 opens with steps 1 to 4, so you can try the
fabrication workflow on the unshaped blank before a design exists. Each step asks one plain question, offers presets,
explains them and keeps the details in a closed **Advanced** section.

| Step | Question | Complete when |
|---|---|---|
| 1. Create your target | What do you want to create? | it has a word, a pattern, an image or a custom definition, and you continue |
| 2. Choose your light | What should illuminate it? | you continue |
| 3. Choose the projection | Where should the light go? | you continue |
| 4. Choose the optical design | What optical object will do it? | you continue |
| 5. Calculate and preview | Calculate the optical design. | a design has been calculated and validated by forward simulation |
| 6. Prepare your physical object | How will you make it? | geometry of a designed optic has been exported (an export of the blank is kept but does not complete it) |

## 1. Target

- **Text**: a word or a short phrase. Short words in bold letters project most clearly.
- **Pattern**: a round spot, a ring, a rectangle, a line, a grid of dots, two bright regions,
  a soft glow or a gradient (the last two are shades of gray).
- **Image**: PNG, JPEG, BMP or SVG, read by the optical engine. The file is kept inside the
  project unchanged, and the target takes the picture's proportions.
- **Tone**: black and white (sharpest) or shades of gray; **Swap light and dark** inverts.
- **Can an optic make this?** checks the target against your light, distance and image size
  (energy and blur) and offers adjustments.
- **Adjust the picture** (closed until you open it): grey conversion, crop, rotate, mirror,
  shape (aspect ratio), detail (resolution), brightness, contrast, gamma and the
  black-and-white threshold, recorded as steps.
- Advanced: the target's width and height, how an image fills the target, the letters'
  weight, and a custom definition (shapes, spots or values in metres).

The preview on the right shows the processed target as the design will aim for it.
[Your target](TARGETS.md) explains each of these.

## 2. Light

| Light | What it is |
|---|---|
| Sunlight | The sun: a disc about half a degree wide, white light |
| Laser | A narrow, nearly parallel beam of one colour |
| Flashlight | A small lamp with a wide beam |
| White LED | A small LED emitter |
| Ambient light | Light from many directions at once |
| Custom | A source you define |

Each preset is one of the optical engine's sources with stated parameters. The simple ones
are in the step itself: the strength or power, the colour (a laser's wavelength), the
direction (the sun's angle), the distance of a lamp, and the beam's size or spread. The
Advanced section names the model and holds the rest:

| Light | Engine source | Parameters (defaults) |
|---|---|---|
| Sunlight | the sun: directions over the solar disc, 5778 K blackbody spectrum (400 to 700 nm) | strength 1000 W/m², angle from straight on 0°, the disc's angular radius 4.65 mrad |
| Laser | a Gaussian beam at one wavelength | power 5 mW, wavelength 532 nm, beam diameter after the beam expander 60 mm, M² 1.2 |
| Flashlight | an emitting disc with a narrow cos^m beam, white-LED spectrum | output 0.5 W, distance 300 mm, head 25 mm, beam half-angle 10° |
| White LED | a small Lambertian disc, white-LED spectrum | output 0.3 W, distance 100 mm, emitter 3 mm |
| Ambient light | diffuse light from every direction in front of the optic | strength 100 W/m², directionality 1 |
| Custom | any engine source, written in the engine's own terms | — |

Sunlight, the laser and ambient light are limited to the optic's aperture, as if the optic
sat in an opaque holder. The flashlight's and the LED's light that passes beside the optic is
traced as well, as it would light the wall.

## 3. Projection

Flat screen, curved surface, custom surface, beam shaping, ring or line, several regions,
custom pattern, or a reflective projection. Set the distance from the optic's centre to the
surface and the width of the image (which is the target's width); its height follows the
target's proportions. Units follow Preferences (millimetres by default).

- A curved surface is a spherical cap; its radius is in the Advanced section (positive: a bowl
  curving towards the optic; negative: a dome or column).
- A reflective projection turns the light by 90°: the mirror faces the light and the surface
  beside it.
- A custom 3D surface needs an imported mesh, which this version cannot import yet.

## 4. Optical design

LumaForge recommends the optical object and says why. For most targets it is a single
freeform refractive surface: one shaped face of a clear plate, whose local slopes bend each
part of the beam toward the part of the target that should receive it. For a reflective
projection it is a shaped mirror. A grayscale target is noted as needing a more complex
surface.

- **Material**: transparent materials for refractive optics (PMMA, polycarbonate, N-BK7,
  fused silica, borosilicate glass, sapphire, water) and metals for mirrors (aluminium,
  stainless steel, gold), each from the optical engine's catalogue with its source; or **Your
  own material**, by its refractive index and absorption (no dispersion).
- **Design goal**: balanced, best image, best brightness or simplest object.
- Advanced: choose the optical object yourself, and set the optic's width, its height (**As the
  image** follows the target's proportions; a square plate for a wide word gathers more light
  and can spread it more evenly) and the thickness of the blank. With sunlight, **Also show a
  second picture when the sun is at another angle**: one optic designed for two sun angles,
  each showing its own word ([Advanced functions](ADVANCED.md)).

## 5. Calculate and preview

The quality level sets how much the calculation does:

| Quality | Optical engine fidelity |
|---|---|
| Preview | quick: 100 000 rays, a 64 × 64 grid, 2 design rounds; a few seconds |
| Design | the standard fidelity: 1 000 000 rays, 128 × 128, 3 rounds |
| Validation | the most rays and the finest grid: 8 000 000 rays, 256 × 256, 4 rounds |

**Before calculating** says whether the design can be calculated, and if not, why, with
buttons for the changes that help (for example *Use sunlight* instead of ambient light, or a
further projection surface when the image needs bends the optic cannot give). It also states
the largest bend and the steepest slope the optic needs.

**Calculate the design** calculates the optic's surface from your target in the background,
with the progress, the stage, the time to go and Cancel. After each round the **Comparison**
tab shows its surface and its traced image, marked *Preliminary*. The design is then checked by
an independent forward simulation, and the step shows **Your design**: the verdict, the key
measures with what each means (all of them in Advanced mode), the optical object (the shaped
face, relief, slope, thickness), the tolerance to small changes, suggestions with buttons and
the limitations. **Refine** calculates again with two more rounds. The **Comparison** tab shows
your target, the simulated image, the difference and the surface relief. Step 5 is complete
when a design validated by forward simulation matches the current configuration. Advanced:
the method and the objectives (the weights that choose the best round, smoothing, the slope
limit, the rounds, the least light in dark parts), which start from the goal of step 4. See
[Calculating the design](DESIGN.md).

**Check the light.** *Simulate the light* (also Design > Simulate the Light, Ctrl+R) traces
your light through the optic with the optical engine, in the background, with progress and
Cancel. Until a design exists the optic is an unshaped blank, so the result shows where the
light goes before a design: the starting point a design improves on. After a design it is the
designed optic (a design's own check is kept as a simulation too). The result is kept in the
project:

- the **Simulation** tab beside your target shows the irradiance on the projection surface,
  *As seen* (brightness scaled to the brightest point) or as a *Heatmap* in W/m² with its
  scale; the dashed outline is where your image should appear;
- the step lists how much of the light reaches the surface, where the rest goes (reflected,
  absorbed, beside the surface) and how uncertain the brightest parts are;
- when you change the setup, the projection says it is from an earlier setup until you
  simulate again;
- *Show the optical setup in 3D* (Design > Optical Setup in 3D, Ctrl+Shift+D) draws the light, the
  optic, the projection surface and the simulated ray paths, coloured by wavelength.

Every picture comes from the forward simulation; the target is never drawn onto the surface.

## 6. Physical object

Choose how you will make the object: a **direct negative mold** to cast it in, or a **positive
master** to make a mold from. **Generate geometry** derives the solids from the optic in the
background and lists what will be made, how to make it, the geometric quality of the mesh and,
separately, the optical surface quality (how closely the faces follow the design). The
**Geometry** tab shows the solids. Tick the formats (STL, OBJ, PLY, 3MF, STEP) and choose
**Export...** to write them, with a fabrication report, into a folder; the export is recorded in
the project.

Until a design exists the optic is the unshaped blank: the step says that its geometry does not
form your image.

Advanced: the geometry resolution, the material shrinkage, the mold's wall and floor, the
pouring and venting channels, the cover posts, the master's support base, registration keys
and mold box. See [Making the physical object](FABRICATION.md).
