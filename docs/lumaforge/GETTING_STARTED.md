# Getting started

## The home screen

LumaForge opens on its home screen:

- **Start a new design**: a blank design, with the defaults from Preferences.
- **Open an example**: the example library. Opening one gives you your own copy, on its
  result: the calculated design beside its target, ready to inspect and change
  ([The example library](EXAMPLES.md)).
- **Open a project**: a `.lumaforge` file, or a project folder.
- **Optical Experiment**: [the Laboratory](LABORATORY.md), where what was made from a design is
  recorded, measured and analysed against its prediction.
- **Learn how it works**: this guide.

Your recent projects are listed on the right.

## Your first design

1. Choose **Start a new design**. The design workspace opens at step 1.
2. **Create your target.** Choose **Text** and type a short word, such as `LUMA`. The preview on
   the right shows your target as the design will aim for it: what the light should draw. It
   is your input, not a result. **Can an optic make this?** below says whether your light and
   distance can draw it, and offers adjustments ([Your target](TARGETS.md)).
3. Choose **Continue**. Step 1 is ticked in the list on the left and step 2 opens.
4. **Choose your light.** Sunlight is the default. Each light has a short explanation and its
   simple settings (strength, colour, direction, distance, beam size); the Advanced section
   says how the optical engine models it.
5. **Choose the projection.** Where the light lands, how far away and how wide the image is.
   The schematic on the right shows the arrangement (it is a schematic, not to scale).
6. **Choose the optical design.** LumaForge recommends an optical object and explains why
   (choose **Why?**). Pick a material; every material comes from the optical engine's
   catalogue with its published refractive index.
7. **Calculate and preview.** *Before calculating* says whether the design can be calculated
   (with sunlight and a flat screen it can). Choose **Preview** quality and **Calculate the
   design**: within seconds the optical engine calculates the optic's surface, the
   **Comparison** tab shows each round, and an independent forward simulation checks the
   result. **Your design** then says how well the optic reproduces your target, with the
   measures and what they mean, and the **Comparison** tab shows your target beside the
   simulated image, the difference and the surface relief ([Calculating the design](DESIGN.md)).
   **Simulate the light** (Ctrl+R) traces the light through the optic again, and **Show the
   optical setup in 3D** (Ctrl+Shift+D) draws the light, the optic, the surface and the rays.
8. **Prepare your physical object** (step 6 in the list). Choose **Direct negative mold** and
   **Generate geometry**: LumaForge makes the mold and the designed optic as solids, checks
   them and shows them in the **Geometry** tab. **Export...** writes them as STL (and the other formats you tick) with
   a fabrication report.
9. Save with **File > Save** (Ctrl+S). LumaForge saves a single `.lumaforge` file.

"Things to know" on the right explains what your choices mean: for example, that sunlight
comes from a disc half a degree wide, so the image blurs with distance.

## Going further

- **Advanced Mode** (View menu, or Preferences) opens the Advanced section of every step.
- **Notes and observations** on the right of the workspace keep your notes in the project.
- **File > Record a Revision** keeps the current design so you can compare or return to it.
- **File > Duplicate Design** makes an unsaved copy with a new identity, to try a variation.
