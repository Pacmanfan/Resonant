# One Object, Two Images

One clear PMMA plate, 10 cm square, that writes **SUN** on a screen 50 cm away when the sun
stands 12° above the optic's axis, and **MOON** when the sun stands 12° below it. Nothing is
swapped between the two pictures: the same shaped face is traced under each light.

LumaForge designs the plate for both lights at once (the optical engine's multi-condition
design). The plate's aperture is shared in two bands, one for each light. Each band is shaped
so that its own sunlight lands in the picture. When the sun comes from the other angle, that
band's light is bent about 22 cm aside and misses the picture. Every design round traces the one
assembled surface under both lights and corrects the bands together.

**What it costs.** Each picture is formed by about half of the plate, so it gets about half of
the light and fewer surface details than a design for one light. The pictures separate only
as far as the two light directions differ. Closer angles let one picture show through the
other.

## What it shows

- **Multi-condition optimization**: step 5 lists the similarity of the picture under each light
  and the **separation of the pictures**: how much more each picture resembles its own target
  than the other one.
- **Shared apertures**: the Comparison tab's **Picture under** choice shows each light's
  picture beside its own target.
- **Cross-talk**: the analysis states how much of each picture comes from its own band.

## Explore it

1. Step 5: the verdict, then each light's picture and the separation.
2. The Comparison tab: switch **Picture under** between *Your light* and *The sun 12° below*.
3. Design > Experiment Workspace > Sweep: sweep the **Sun's angle** from 15° down to -15°. As
   the sun moves, SUN slides away and fades; MOON is compared with SUN's target, so its points
   score low there. The Comparison tab shows MOON under its own light.

## Change it

- Step 4 (Advanced): the second sun angle and its word. Bring the angles closer together and
  calculate again: the separation falls.
- Step 1: another first word.

## Limits

Geometric optics: the sun's disc (4.65 mrad) blurs every edge. The two bands meet at a seam,
which the fabrication step makes like any other part of the surface.

## As calculated

LumaForge 0.1.0 calculated this example at design quality (standard fidelity of the optical engine) and checked it by an independent forward simulation:

- verdict: good (The designed optic reproduces your target well.)
- Similarity: 0.92 (good)
- Structural similarity: 0.64 (good)
- Signal to error: 15.4 dB (fair)
- Irradiance error: 17 % (fair)
- Light in the image: 48 % (fair)
- Contrast: 10.5 : 1 (good)
- Edge sharpness: 0.52 (good)
- Coverage: 96 % (good)
- Evenness: 0.73 (good)
- Placement: 1.2 mm (good)
- Size and shape: 99 % x 101 % (good)
- Energy accounting: closed
- The picture under your light: 0.92 (good)
- The picture under the sun 12° below: 0.94 (good)
- Separation of the pictures: 0.63 (good)
- Tolerance (the similarity's drop in the worst small misalignment traced): -0.26 (poor)
- the optic: relief 32.42 mm, steepest slope 45°

Step 5 shows these with what each means, and the Comparison tab the target beside the simulated image.
