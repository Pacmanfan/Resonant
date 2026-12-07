# Calculating the design

Step 5 calculates the optical object from your target. This page says what happens when you
choose **Calculate the design**, what the results mean and where the calculation stops.

## Before the calculation

The step first checks whether the design can be calculated (**Before calculating**). The check
is quick and uses no rays: it looks at the target, the light, the projection and the optic.

- **Cannot be calculated** (with its reason, and buttons for the changes that help):
  - there is no target, or it is dark everywhere;
  - ambient light: it reaches each point of the optic from every direction, so no surface can
    concentrate it into a pattern (use sunlight or a laser);
  - a refractive optic with a lamp: this version designs refractive optics for parallel light
    (sunlight, a laser or a collimated beam); a mirror works with a lamp;
  - a curved projection surface, or an optic of two shaped faces or several parts: this
    version designs one shaped surface aimed at a flat surface;
  - the image is too large or too close: the optic would have to bend the light more than it
    can. Light leaving a clear material bends at most by 90° minus the critical angle (about
    48° for PMMA); a mirror folded at 45° sends light at most about 45° from its fold.
- **Limits** (it can be calculated; the step says what to expect): parts of the image need
  bends close to the limit, the surface would be steep (harder to make and polish), or the
  target is beyond what the light and the distance can draw sharply ([Your target](TARGETS.md)).

The step also states the largest bend the optic needs and its steepest slope.

## The calculation

The calculation is the shared optical engine's inverse design, run in rounds:

1. **The problem.** Your target (processed as in step 1), your light, the optic's blank and the
   projection surface, exactly as the forward simulation sees them.
2. **The starting point.** The unshaped optic is traced.
3. **Rounds.** Each round maps the light arriving on the optic onto the target by optimal
   transport (where each part of the beam should go), shapes the surface whose slopes send it
   there (Snell's law for a clear optic, the law of reflection for a mirror), and traces the
   shaped optic. Where the traced image has too little or too much light, the next round asks
   for correspondingly more or less. The round your goal rates best is kept.
4. **The independent check.** The designed optic is put into the project and traced again by
   the forward simulation with other rays, over the whole projection surface. Every number and
   picture of the result comes from this trace.
5. **Tolerance.** The designed optic is traced with the light turned by half a degree (or a
   lamp moved by 2 mm) and with the projection surface 5 % nearer and further.

While it runs, step 5 shows the progress, the stage in words, the time so far and the time to
go, and after each round its similarity and how much light reached the image. The
**Comparison** tab shows each round's surface and its traced image, marked *Preliminary*.
**Cancel** stops it and leaves the project as it was.

The quality level sets the sampling: Preview (100 000 rays, a 64 × 64 grid, 2 rounds, a few
seconds), Design (1 000 000 rays, 128 × 128, 3 rounds, about 15 s) and Validation (8 000 000
rays, 256 × 256, 4 rounds). **Refine** runs two more rounds than the quality's.

## The result

**Your design** says how well the optic reproduces your target, then the measures, each with
what it means:

| Measure | What it says |
|---|---|
| Similarity | whether the pattern matches, whatever the brightness (1 the same pattern, 0 none of it); the unshaped optic's score is given for comparison |
| Structural similarity | whether local shapes, edges and textures match; it notices blur and noise |
| Light in the image | how much of the light reaching the optic lands in the image |
| Contrast (black-and-white targets) | how much brighter the lit areas are than the dark ones |
| Edge sharpness (black-and-white) | how steep the edges are compared with the target's, and their width in mm |
| Dark, middle and bright regions (grey targets) | the error in each band of brightness |
| Light shared between the spots (a custom target of spots) | each spot's share of the light that reaches the spots, achieved against asked, in the order the spots are defined |
| Light in the spots (a custom target of spots) | of the light in the image, the share within three radii of the spots |
| Coverage | how much of the target's lit area receives at least half its light |
| Uniformity | how evenly the lit areas are lit, relative to the target |
| Placement and size | how far the image's centre is from where it should be, and its size against the target's |
| PSNR and irradiance error | the typical error, as a ratio in dB and as a share of the target's peak |
| Energy | the light accounted for: on the surface, reflected, absorbed, missed |
| Tolerance | the worst drop of similarity when the light or the distance changes a little |

No single measure decides. The verdict is *good* only when the similarity, the structure (a
black-and-white target's structural similarity, a grey target's regional errors) and the light
agree. The key measures are always shown; Advanced mode lists all of them.

**The optical object** gives the optic's size, which face is shaped (for a plate, the exit
face; the light enters the flat face), the relief, the steepest slope and the thinnest and
thickest points. **Tolerance** lists the traced changes. **To improve it** suggests what helps
(one more refinement, a higher quality, a simpler target, another distance), with a button
where a setting helps.

The **Comparison** tab shows four panels: your target; the simulated image (the independent
trace, scaled to the target's total light); the difference (blue: too little light, red: too
much); and the surface relief. A changed configuration marks the design as from an earlier
setup until it is calculated again; the optic stays as designed.

## Advanced

- **Method**: the inverse-design method. This version has one, optimal-transport caustic
  design; others (gradient-based, evolutionary, adjoint) plug into the same interface and are
  judged by the same forward simulation.
- **Objectives**: the weights with which the best round is chosen (similarity, structural
  similarity, irradiance error, light in the image), the surface's smoothing, the slope limit,
  the number of correction rounds, and the **least light in dark parts**: the floor every part
  of the target is raised to (2 % of its brightest level unless you set it) so that every part
  of the image is reachable. A lower floor keeps dark areas darker; for a few small spots on a
  large dark area it keeps the light on the spots (the example Many Places at Once uses
  0.2 %). They start from the goal of step 4 (best image, best brightness, simplest object or
  balanced); a value you set replaces the goal's until you choose **Use the goal's settings**.

## Limits of this version

- Geometric optics: no diffraction or interference ([What LumaForge models](CAPABILITIES.md)).
- One wavelength designs the surface (the light's mean); other colours are bent slightly
  differently by the material and are traced as such.
- The optic is assumed made and placed exactly; the tolerance traces show what small errors do.
- One shaped surface (a plate's exit face or a mirror) aimed at a flat surface; refractive
  designs need parallel light. Several lights share the surface's aperture
  ([Advanced functions](ADVANCED.md)); curved surfaces and two-surface optics are planned.
- The experiment workspace's robustness and colour analyses go beyond the tolerance traces
  ([Advanced functions](ADVANCED.md)).
- A design is validated at its quality's sampling; Validation quality has the least noise.
- Step 6 makes plates; a designed mirror is calculated and simulated but cannot be made there yet.
