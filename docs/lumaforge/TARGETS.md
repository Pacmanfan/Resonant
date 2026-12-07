# Your target

The target is what the light should draw: a desired distribution of light on the projection
surface, bright where the light should go and dark where it should not. It is not a picture
to be printed. A clear optic only moves the light it receives, so what it can draw depends on
the light, the distance and the size of the image as much as on the picture itself.

## Kinds of target

| Kind | How you make it | Read or drawn by |
|---|---|---|
| Text | Type a word or a short phrase. Under **Advanced** choose the letters' weight (light, regular, bold, black). | the optical engine's stroke font |
| Pattern | Choose a ready-made shape: a round spot, a ring, a rectangle, a line, a grid of dots, two bright regions, a soft glow or a gradient. | the optical engine's shapes |
| Image | **Import an image...**: PNG, JPEG, BMP or SVG (a logo, a symbol, a drawing, a photograph). The file is kept inside the project unchanged. | the optical engine's image and SVG readers |
| Custom definition | Under **Advanced**, give shapes, Gaussian spots or a grid of values in metres on the target, as an optical engine target specification. Several shapes make several bright regions. | the optical engine's shapes, points or values |

A file the optical engine cannot read is refused when you import it, with the reason. A
photograph is read in linear light (its sRGB encoding undone); a picture brighter than white
(HDR) is taken relative to its brightest point. A large picture is averaged down to at most
1024 pixels a side for the preview and the assessment.

A custom definition looks like this (a disc and a ring, metres, the target's centre at 0, 0):

```json
{"kind": "shapes", "shapes": [
  {"type": "disc", "center": [-0.05, 0], "radius": 0.03},
  {"type": "ring", "center": [0.05, 0], "radius": 0.04, "width": 0.01}]}
```

The shapes are rectangle, disc, ring, polygon, line, gaussian, linear-gradient,
radial-gradient and checker; `{"kind": "points", "points": [{"position": [x, y], "power": 1,
"radius": r}]}` places Gaussian spots, and `{"kind": "values", "nx", "ny", "values"}` gives the
distribution cell by cell (the bottom row first).

## Black and white, or shades of gray

- **Black and white** (the default, and the sharpest): every point is lit or dark. The target
  is cut at half brightness unless you move the threshold.
- **Shades of gray**: the target is a relative irradiance. A passive optic redistributes the
  light it receives, so the levels are reproduced relative to one another, not as absolute
  brightness. Choosing the soft glow or the gradient pattern selects shades of gray.

**Swap light and dark** inverts the target: what was dark becomes lit. A logo drawn in black
on white usually needs it.

## Adjust the picture

The adjustments are recorded steps: the imported file is never changed, and **Undo all
adjustments** returns to it. They apply in this order:

| Adjustment | What it does |
|---|---|
| Grey from | how a colour picture becomes grey: brightness as the eye sees it (the default), the average of red, green and blue, or one channel |
| Crop | cuts a share of the picture from each edge |
| Rotate | turns the picture; **Turn left** and **Turn right** are exact quarter turns, other angles grow the picture so that nothing is cut |
| Mirror | left to right, or top to bottom |
| Shape | gives the picture another aspect ratio, by cropping it or by adding dark edges |
| Detail | the number of pixels across: fewer pixels average fine detail away |
| Swap light and dark | inverts |
| Brightness | adds or removes light everywhere |
| Contrast | spreads the levels apart or brings them together around mid-gray |
| Gamma | above 1 darkens the middle tones, below 1 lightens them |
| Black-and-white threshold | where a black-and-white target is cut (black and white targets only) |

Steps recorded through the service interface in another order are shown as such; changing a
control replaces them with the controls' settings.

## Size and proportions

The target's width is the width of the projected image (step 3). Its height follows the
target's proportions: an imported picture sets them from its own shape, and **Advanced** lets
you change the width and the height. An image keeps its shape on the target, centred with dark
edges, unless you choose **Stretch to fill the target** under **Advanced**.

## The preview

The preview on the right shows the processed target: what the optical engine read or drew,
after your adjustments, on the grid the design uses. It is your input, not a simulation; what
the light actually does is shown only by the forward simulation (step 5). The design
calculation uses this same grid ([Calculating the design](DESIGN.md)).

## Can an optic make this?

Under the target, LumaForge checks what a passive optic can and cannot reproduce with your
light, distance and image size, by geometric optics:

- **Energy.** A clear optic only redirects the light through its aperture. The image's mean
  brightness is at most the light on the optic times the optic's area over the image's area,
  and its brightest part at most that times the ratio of the peak to the mean. An image much
  larger than the optic is dim.
- **Blur.** Every point of the optic sends light over the source's angular size: the sun's
  disc (about half a degree), a lamp's emitter seen from the optic, a laser's divergence. At a
  distance this spreads each point of the image over about the distance times that angle.
  Strokes and gaps narrower than that blur together.
- **Dark and uniform targets.** A target dark everywhere is impossible (the light has to land
  somewhere); a uniform one only spreads the light.

The answer is **Yes**, **Partly** (with what will not come out as drawn) or **Not with this
setup**, with adjustments you can apply with one click: invert the target, make the image
larger or smaller, bring the projection closer, or use sunlight or a laser. The design
calculation (step 5) gives the full answer by forward simulation.
