# The example library

LumaForge ships with finished designs you can open, study and change: **File > Open Example**
(Ctrl+E) or **Open an example** on the home screen. Each card shows a thumbnail, the name, a
description, the difficulty, the light, the kind of optic, what the example teaches and the
numbers it was calculated with.

Every finished example is a complete LumaForge project, **made by LumaForge itself**: the target,
the light, the material, the optic with its calculated surface, the projection, the design
validated by an independent forward simulation, that simulation, the quality measures, and notes
that explain the example and say how to explore and change it. The thumbnail is drawn from the
stored simulation, never from the target. Nothing in an example is a picture standing in for a
calculation.

## The examples

| Example | What it is | Light | As calculated |
|---|---|---|---|
| Starter: LUMA in sunlight | the first four steps set, nothing calculated: a starting point | sunlight | |
| **Light Writes a Word** | a PMMA plate, 100 mm square, writing **LUMA** 20 cm wide on a screen 50 cm away (the flagship) | sunlight | similarity 0.94, 92 % of the light in the image, good |
| **A Picture Made of Light** | a PMMA plate making a grey picture of the moon, 20 cm across, at 50 cm | sunlight | similarity 0.99, 92 %, good |
| **The Solar Signature** | a PMMA plate drawing a sun symbol 30 cm wide on a wall 1 m away | sunlight | similarity 0.96, 91 %, good |
| **Laser Light Sculptor** | a flat-top beam shaper: a Gaussian laser beam made into an evenly lit square about 10 cm across at 50 cm | 5 mW, 532 nm laser | similarity 1.00, 92 %, good |
| **The Reflective Signature** | an aluminium mirror, folded at 45°, forming a five-pointed star 20 cm across at 50 cm | sunlight | similarity 0.95, 90 %, good |
| **Many Places at Once** | one laser beam sent to three separate spots, the light shared 1 : 2 : 3 | 5 mW, 532 nm laser | similarity 1.00, 92 %, good; shares 17 / 33 / 49 % |
| **One Object, Two Images** | a PMMA plate 100 mm square writing **SUN** when the sun stands 12° above its axis and **MOON** when it stands 12° below, at 50 cm: one optic designed for both lights | sunlight, two angles | similarity 0.92 and 0.94 under the two lights, about 48 % of the light in each picture, separation 0.63, good |
| **Chromatic Light** | a polycarbonate plate drawing a ring 25 cm across at 50 cm, with its colour analysis: each colour draws its own ring | sunlight | similarity 0.93, 89 %, good; the colours' rings differ in size by 2.5 mm (Abbe number 28) |

The similarity is the validated simulation's normalized cross-correlation with the target; the
light in the image is the share of the light reaching the optic that lands in the image. Every
number comes from the stored design's independent forward simulation. The notes of each example
end with all its measures (**As calculated**), and step 5 shows them with what each means.

The tolerance trace (step 5's **Tolerance**: the light turned by half a degree, the surface 5 %
nearer and further) is part of each example too. The word, the sun symbol and the spots move
about 5 to 8 mm when the light turns by half a degree; the similarity, which compares the light
with the target place by place, then drops a long way (rated poor), although the image keeps
its size. Optics that make sharp, small features in sunlight or laser light must be
aligned with the light they were designed for.

### What each example shows

- **Light Writes a Word**: text to target, the inverse design, the forward simulation, the
  sun's blur with distance, the geometry of the plate. Change the word in step 1 and calculate
  again. Some words are harder than others: LIGHT, for example, comes out recognizable but
  hazier. The plate's shape matters too: with a plate of the word's proportions (100 × 50 mm)
  the similarity was about 0.86, with the square plate (**Optic height** 100 mm in step 4's
  Advanced section) about 0.94.
- **A Picture Made of Light**: grey targets as relative irradiance, the light redistributed and
  never added, the errors in the dark, middle and bright parts, and the limits of a passive
  optic (blur from the sun's size, sampling grain). Import your own picture in step 1.
- **The Solar Signature**: the sun as a disc half a degree wide, the blur it causes (about 9 mm
  at 1 m), and the sensitivity to the sun's position. Change the sun's angle in step 2 and
  **Simulate the light** to see the same plate with the sun elsewhere, then calculate again.
- **Laser Light Sculptor**: the laser's wavelength, beam diameter and divergence (M²), the beam's
  Gaussian profile spread evenly over a square. Geometric optics only: where the light goes
  is calculated; diffraction and interference (fringes, speckle) are not. A ring is a harder
  problem for a Gaussian beam: this version's design puts too much light on the ring's inner
  edge, and its verdict says so; the grid of dots works well.
- **The Reflective Signature**: the law of reflection instead of refraction, the mirror's
  reflectance (about 90 % for aluminium; the rest is absorbed and shown in the energy ledger),
  a relief of about 1 mm, the fold of the light in the 3D view.
- **Many Places at Once**: a custom target of three Gaussian spots with powers 1, 2 and 3 on
  one screen. Step 5 reports **Light shared between the spots** (achieved against asked) and
  **Light in the spots**. The target's floor (step 5's Advanced **Least light in dark parts**)
  is set to 0.2 % instead of the usual 2 %: with three small spots on a large dark screen the
  usual floor alone takes about half of the light. The spots are where the light lands on the
  screen; away from it the rays cross and spread again. This is not an image floating in
  space, and LumaForge does not claim one.

- **One Object, Two Images**: a multi-condition design ([Advanced functions](ADVANCED.md)).
  The plate's aperture is shared in two bands, each a prism shaped for its own sun angle, so
  the relief is deep (about 3 cm) and each word gets about half of the light. Step 5 lists the
  picture under each light and the **Separation of the pictures**; the Comparison tab's
  **Picture under** switches between them.
- **Chromatic Light**: dispersion. Polycarbonate (Abbe number about 30) bends blue more than
  red, so the blue ring is about 1.7 % larger than the red one. The recipe keeps the colour
  analysis with the example (**Design > Experiment Workspace > Kept studies**); **Colour**
  traces it again with the red, green and blue pictures together and the ring under white
  light.

## Opening and changing an example

An example opens as your own untitled copy (with a new project id), on its result: step 5 with
the target beside the simulated image in the **Comparison** tab. The design and the simulation
are current, so you can inspect everything at once: the parameters in each step, the optic in
the 3D view and, after **Generate geometry** in step 6, the plate and its mold.

Change anything (the target, the light, the distance, the material), and the result is marked
out of date; **Calculate the design** makes it again for your settings (**Preview** quality takes
seconds). **File > Save** asks for a new place: the example itself is never changed, and your
project remembers which example it came from.

## How the examples are made

Each finished example's entry in `examples/lumaforge/catalog.json` holds its **recipe**: the
operations that make it through the LumaForge service, exactly as a user or a script would.

```json
"recipe": {
  "steps": [
    {"stage": 1, "settings": {"kind": "text", "text": "LUMA", "weight": "bold", "mode": "binary", "width": 0.2, "height": 0.1}},
    {"stage": 2, "settings": {"preset": "sunlight"}},
    {"stage": 3, "settings": {"preset": "flat-screen", "distance": 0.5}},
    {"stage": 4, "settings": {"architecture": "recommended", "material": "pmma", "goal": "balanced", "advanced": {"opticHeight": 0.1}}},
    {"stage": 5, "settings": {"quality": "design"}}
  ],
  "design": {},
  "notes": "sources/light-writes-a-word.md"
}
```

The builder runs `project.new`, each step as `workflow.update` (a step `{"importImage": "<file>"}`
imports a picture from the library's folder), confirms steps 1 to 4, runs `design.run` with
`design` (the inverse design, its independent forward validation and the analysis), sets the
notes (the recipe's notes file followed by the calculated numbers), saves the project as a
folder and draws the thumbnail from the validated simulation. The pictures and symbols the
recipes use are in `examples/lumaforge/sources`; the moon is drawn by a script
(`make_moon.py`) so it can be made again.

To make the library again after a change of the optical engine or of a recipe:

```bash
lumaforge --build-examples examples/lumaforge                      # every finished example
lumaforge --build-examples examples/lumaforge --example laser-light-sculptor
```

It prints each example's similarity, structural similarity, light in the image, verdict and
time (about 10 to 25 s each at design quality), and records in the catalogue the folder, the
thumbnail, the status and the new **expected metrics**.

## Examples as regression tests

The expected metrics are versioned in the catalogue with their tolerances:

```json
"expected": {
  "version": 1,
  "metrics": {"ncc": 0.936, "ssim": 0.849, "efficiency": 0.920, "blankNcc": 0.086, "verdict": "good", "quality": "design"},
  "tolerance": {"ncc": 0.02, "ssim": 0.03, "efficiency": 0.02}
}
```

The tolerances are physical, not exact floating-point equality: two hundredths of similarity, three
of structural similarity, two percentage points of light. A rebuild whose metrics change gets
the next version number; one that reproduces them keeps it.

The LumaForge tests check the library in two ways (`tests/lumaforge/test_lumaforge_examples.cpp`):

- **The stored examples** (`LumaExampleLibrary`, with the model tests): each finished example
  is complete (target, light, material, a designed optic, notes with every section), its latest
  design is validated and current, its grids load, its forward simulation is current, step 5 is
  complete, its metrics are the catalogue's, and its thumbnail is the one drawn from its stored
  simulation.
- **Rebuilt from the recipe** (`LumaExampleRebuild`, the `examples` group of the t2 tier, about
  a minute): each example is made again from its recipe in a temporary folder through the
  optical engine, and its metrics and verdict must match the expectation within the
  tolerances. A change in the engine or in LumaForge that changes what an example produces
  fails here.

The window tests (`test_lumaforge_examples_gui.cpp`) open every finished example from the gallery,
and change, recalculate and save one as a new project while checking that the original is
unchanged.

The library takes about 14 MB (6 MB compressed): each project keeps its design's grids, its
forward simulation and the paths of a sample of rays. Make it again only when what the
examples produce changes.
