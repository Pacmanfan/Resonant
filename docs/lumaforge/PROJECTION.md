# Where the light goes

Step 3 of the [guided workflow](GUIDED_WORKFLOW.md) says where the picture should appear: the
kind of surface, how far it is from the optic and how wide the picture is. The projection is
independent of the target: the same word can be projected small and near or large and far, and
LumaForge recalculates the optic for each.

## The projection surfaces

| Projection | In the calculation | Designed for in this version |
|---|---|---|
| **Flat screen** | a plane facing the optic at the projection distance | yes |
| **Reflective projection** | a mirror at the optic's place, tilted 45°: the light is turned by 90° onto a screen beside the light's path | yes |
| **Circular or rectangular beam**, **Ring or line**, **Multiple focal regions**, **Custom illumination pattern** | a flat screen with a pattern target (an evenly lit spot or rectangle, a ring or a line, separate spots each with its share of the light, or your own regions) | yes |
| **Curved surface** | a spherical cap at the projection distance (its radius in Advanced: positive for a bowl curving towards the optic, negative for a dome or a column) | simulated, not designed: the design check refuses it with the reason |
| **Custom 3D surface** | a mesh you import | not yet: this version cannot import a surface mesh |

## The geometry

LumaForge's scene, in metres, as the forward simulation traces it:

- The optic's centre is at the origin and the light travels along +z.
- A refractive optic is a plate of the design's material. Its flat face meets the light and its
  shaped face looks towards the screen. The screen faces it at z = the projection distance,
  measured from the optic's centre.
- A reflective optic is a mirror at the origin, tilted 45° about the horizontal axis, its
  reflecting face towards the light and towards +y. The screen faces it at y = the distance.
- The picture's width is the projection's size; its height follows the target's proportions.
  +y is up in the picture as a viewer facing the screen sees it.
- The screen records the light over 1.5 times the intended picture in each direction, so light
  that falls outside the picture is seen and counted.

Units follow Preferences (millimetres by default); the project and the API keep SI units.

## Distance and size

The distance and the picture's size decide how strongly the optic must bend the light:

- **The bend.** Light leaving a clear material bends at most by 90° minus the critical angle
  (about 48° for PMMA), and a surface steep enough to approach that limit loses most of its light
  to reflection. A picture much larger than its distance, or an optic much smaller than its
  picture placed close to it, needs bends near the limit: the design check says so before the
  calculation.
- **Sharpness.** The light's own angular size blurs every detail by about twice its angular
  radius times the distance (9 mm per metre for sunlight, [Choosing the light](LIGHTS.md)). A
  picture further away is larger for the same blur, so it can hold more detail; a picture nearer
  is brighter.
- **The optic's size.** The optic gathers the light it receives: a larger optic gathers more and
  can make a brighter picture, at the same blur. Its width and height are in Step 4's Advanced
  section.

Projecting at another distance than the design's (the experiment workspace's distance sweep,
[Advanced functions](ADVANCED.md)) shows how the picture changes: it is focused at the designed
distance and blurs and changes size before and after it.

## Through the API

`workflow.update` with `{"stage": "projection", "settings": {"preset": "flat-screen",
"distance": 0.5, "size": 0.12}}` (metres) sets it; `{"advanced": {"surfaceRadius": 0.6}}` gives
a curved surface's radius. `scene.get` returns the scene the engine traces, with the screen's
frame and the recorded region.
