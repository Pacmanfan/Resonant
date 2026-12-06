# Getting started

## The home screen

LumaForge opens on its home screen:

- **Start a new design**: a blank design, with the defaults from Preferences.
- **Open an example**: the example library. Opening one gives you your own copy.
- **Open a project**: a `.lumaforge` file, or a project folder.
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
7. **Calculate and preview.** This version cannot calculate the design yet, and says so. Your
   configuration is complete and saved with the project. Choose **Simulate the light**
   (Ctrl+R) to trace your light through the unshaped optic: the **Simulation** tab on the right
   shows where it lands, the step says how much of it reaches the surface, and **Show the
   optical setup in 3D** (Ctrl+3) draws the light, the optic, the surface and the rays.
8. **Prepare your physical object** (step 6 in the list). Choose **Direct negative mold** and
   **Generate geometry**: LumaForge makes the mold and the optic as solids, checks them and
   shows them in the **Geometry** tab. Before a design is calculated this is the unshaped blank,
   and the step says so. **Export...** writes them as STL (and the other formats you tick) with
   a fabrication report.
9. Save with **File > Save** (Ctrl+S). LumaForge saves a single `.lumaforge` file.

"Things to know" on the right explains what your choices mean: for example, that sunlight
comes from a disc half a degree wide, so the image blurs with distance.

## Going further

- **Advanced Mode** (View menu, or Preferences) opens the Advanced section of every step.
- **Notes and observations** on the right of the workspace keep your notes in the project.
- **File > Record a Revision** keeps the current design so you can compare or return to it.
- **File > Duplicate Design** makes an unsaved copy with a new identity, to try a variation.
