# The Optical Playground

The Optical Playground is a bench for exploring how light meets a structure. Change the
structure, the light or where you look, and the shared optical engine computes what the light
does: nothing in it is a stored picture. Open it from the home screen (**Explore Optical
Playground**), from **Help > Optical Playground** or from the diffractive workspace.

## Using it

1. **Start from** a preset: each is a working bench with a sentence on what to try.

   | Preset | What it shows |
   |---|---|
   | Split a laser beam | A binary grating of depth π: the straight beam vanishes and two equal beams appear. Change the phase depth and watch the centre spot return. |
   | Colours bend differently | A fine grating (2 µm) bends red light more than blue: change the wavelength and the first orders move as sin θ = λ/Λ. |
   | All the light into one order | A blazed (sawtooth) relief sends the light into its first order; away from its design wavelength the other orders return. |
   | A flat lens | A zone plate of about eleven zones brings the light to a focus; move the screen to see the spot grow. |
   | A grid of spots | Two gratings at right angles divide the light into a grid of beams. |

2. Choose the **light model**:
   - **Wave optics**: the structure's transmission on the lit area, the light carried to the
     screen by the engine's wave propagation, the far field, and the orders or the focus,
     computed as the diffractive designer computes them (interference and diffraction included);
   - **Geometric optics**: rays from the lit area, each bent by the structure's local grating
     equation into the orders −1, 0 and +1 and drawn where it meets the screen. Rays give the
     directions only: no interference, no efficiency. Comparing the two shows what a ray model
     can and cannot say about a diffractive structure;
   - **Hybrid optics**: rays and waves coupled by the engine's hybrid coordinator. A linear or
     blazed grating's orders, each at each of the light's wavelengths, become sources that the
     engine's tracer carries to the screen (any light, a laser or broadband; power and
     direction, no phase). Any other structure takes a laser along the axis: its field is
     propagated to the screen and returned as rays along the field's local direction. Each
     spot is compared with where the grating equation puts it.
3. Change **the structure** (the element: a linear, blazed, crossed or radial grating or a zone
   plate; the grating's period and orientation; the zone plate's focal distance; the phase depth;
   the material), **the light** (the wavelength, also on the slider; the illumination angle;
   **Coherence**: a laser, or partially coherent light, which shows **The light** (a white LED,
   sunlight or a halogen lamp) and its **Source size** in place of the wavelength) and **where
   you look** (the screen's distance, the angle the far field is centred on).
   **Advanced controls** hold the wavelength the structure is designed for and the lit area's
   diameter.
4. Every change is computed in the background: a quick preview on a coarser grid first, then the
   full calculation. A further change while it computes starts again from the preview.

## What you see

- **The incident light** on the lit area.
- **The screen** at the distance you set: the light propagated by the engine (the Fresnel single
  transform when the screen is far enough, the angular spectrum otherwise).
- **The phase** and **the relief** of the structure, and beside the relief **the surface in 3D**:
  the same heights drawn as the fabrication library's solid, scaled in height by the factor its
  caption states. Drag to turn it; scroll to zoom.
- **The orders** with their computed share of the light beside scalar theory's, **the far
  field**, or for a zone plate **the light along the axis** and **the focal plane**.
- With partially coherent light, **the screen in colour**. The light is summed as mutually
  incoherent plane waves: 5 wavelengths in the preview and 9 in the full calculation, across its
  spectrum, each over the source's disc (its centre and a ring of directions). Each wave is
  propagated coherently, and the irradiances are added and turned into a colour by the CIE 1931
  functions. The summary states the light's coherence length (λ̄²/Δλ) and coherence width
  (0.16 λ̄/ρ, for a source of angular radius ρ): a structure larger than the coherence width
  no longer interferes across itself.
- With hybrid optics, **the orders' spots** on the screen, each with its predicted position, and
  for coupling 2 **the rays** leaving the field.
- The summary: the figure of merit and its reference, and under **The model and its limits**
  every model used and its validity. Hybrid optics refuses what its couplings cannot carry:
  partially coherent light through a structure other than a grating (it has no phase to keep),
  and a tilted laser through coupling 2.

Away from the design wavelength the relief's phase is scaled by the optical path (the material's
dispersion included): that is why a π grating's centre beam returns in blue light.

## Automation

`playground.presets` lists the presets and `playground.compute {settings, preview?, values?}`
computes a bench, the same calculation as the window ([The service interface](API.md)).
