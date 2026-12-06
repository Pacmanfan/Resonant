# The guided workflow

A design has six steps. A step opens when the steps before it are complete, so you are never
asked something before it means anything. Each step asks one plain question, offers presets,
explains them and keeps the details in a closed **Advanced** section.

| Step | Question | Complete when |
|---|---|---|
| 1. Create your target | What do you want to create? | it has a word, a pattern or an image, and you continue |
| 2. Choose your light | What should illuminate it? | you continue |
| 3. Choose the projection | Where should the light go? | you continue |
| 4. Choose the optical design | What optical object will do it? | you continue |
| 5. Calculate and preview | Calculate the optical design. | a design has been calculated and validated by forward simulation |
| 6. Prepare your physical object | How will you make it? | physical geometry has been exported |

## 1. Target

- **Text**: a word or a short phrase. Short words in bold letters project most clearly.
- **Pattern**: a round spot, a ring, a rectangle, a line or a grid of dots.
- **Image**: PNG, JPEG, BMP or SVG. The file is kept inside the project.
- **Tone**: black and white (sharpest) or shades of gray.
- Advanced: the target's width and height on the projection surface.

## 2. Light

| Light | What it is |
|---|---|
| Sunlight | The sun: a disc about half a degree wide, white light |
| Laser | A narrow, nearly parallel beam of one colour |
| Flashlight | A small lamp with a wide beam |
| White LED | A small LED emitter |
| Ambient light | Light from many directions at once |
| Custom | A source you define |

The Advanced section names the optical engine's source model behind each preset.

## 3. Projection

Flat screen, curved surface, custom surface, beam shaping, ring or line, several regions,
custom pattern, or a reflective projection. Set the distance from the optic to the surface and
the width of the image. Units follow Preferences (millimetres by default).

## 4. Optical design

LumaForge recommends the optical object and says why. For most targets it is a single
freeform refractive surface: one shaped face of a clear plate, whose local slopes bend each
part of the beam toward the part of the target that should receive it. For a reflective
projection it is a shaped mirror. A grayscale target is noted as needing a more complex
surface.

- **Material**: transparent materials for refractive optics (PMMA, polycarbonate, N-BK7,
  fused silica, borosilicate glass, sapphire, water) and metals for mirrors (aluminium,
  stainless steel, gold), each from the optical engine's catalogue with its source.
- **Design goal**: balanced, best image, best brightness or simplest object.
- Advanced: choose the optical object yourself.

## 5. Calculate and preview

The quality level sets how much the calculation does:

| Quality | Optical engine fidelity |
|---|---|
| Preview | quick: fewer rays, a coarser target and surface |
| Design | the standard fidelity |
| Validation | the most rays and the finest grid |

This version of LumaForge does not calculate designs yet; the step says so and keeps your
configuration. When it can, every projection it shows comes from the forward simulation of
the calculated object.

## 6. Physical object

Choose how you will make the object: a direct negative mold to cast it in, or a positive
master to make a mold from. Generating and exporting the geometry comes with a later version.
