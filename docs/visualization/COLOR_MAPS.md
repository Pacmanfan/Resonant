# Colour maps

**Requirements:** RES-VIS-013..015 (`docs/requirements/visualization.md`). **Decision:**
ADR-000253. **Code:** `src/core/visualization/ColorMap` (maps, scales, ticks, legends),
`src/render/ScalarFieldLayer` (the per-fragment mapping), `src/app/ColorLegendWidget`.
**Tests:** `tests/core/test_visualization_scalar.cpp`, `tests/app/test_scalar_field_render.cpp`.

A colour map turns a normalized value t in [0, 1] into a colour; a colour scale turns a
value of the quantity into t. Maps are data: each says what it is for; the properties in the last column are
tested (`VisualizationScalar.ThePerceptualMapsHaveThePropertiesTheyClaim` and the
built-in-map test before it).

## The built-in maps

| Id | Kind | Design | Use for | Tested property |
|---|---|---|---|---|
| `viridis` | sequential | perceptually uniform, readable in grey and with the common colour-vision deficiencies (van der Walt and Smith, matplotlib, 2015); 11 samples, linear between them; the render layers' long-standing default | magnitudes, intensities, levels, any unsigned quantity | the render layers' samples, linear between them; clamps outside [0, 1] |
| `gray` | sequential | OKLab lightness 0.15 to 0.95 at zero chroma | printing, lightness-only figures, LIC textures | equal OKLab lightness steps of 0.08 |
| `blue-white-red` | diverging | the render layers' cool-warm endpoints (Moreland 2009), linear in sRGB | signed quantities: instantaneous values, differences, stresses | - |
| `blue-orange` | diverging | OKLab, blue (hue 255 degrees) and orange (65 degrees) arms of equal lightness to a white centre | signed quantities where red and green must stay apart | lightness symmetric about the centre and rising towards it |
| `phase-circle` | cyclic | an isoluminant OKLab circle (lightness 0.72, chroma 0.11) | phases: equal steps of phase are equal steps of hue, no phase looks brighter | lightness 0.72 and chroma 0.11 at every stop, hue steps of 10 degrees, wraps |
| `hue-wheel` | cyclic | the render layers' HSV hue wheel | compatibility with existing displays (not perceptually uniform: yellow and cyan look brighter, and its description says so) | wraps |
| `categories` | qualitative | 10 OKLab hues 36 degrees apart with alternating lightness | materials, regions, species, interface states | - |

Custom maps are JSON (`{"id", "name", "kind", "description", "stops": [[t, r, g, b], ...]}`)
and are validated: increasing stops from 0 to 1, colours in range, a cyclic map ends in
its first colour.

## Scales

| Setting | Meaning |
|---|---|
| scaling | linear: t = (v - min) / (max - min); logarithmic: t = log(v / min) / log(max / min), min > 0, v <= 0 not drawn; symmetric: linear over [-m, m] with m = max(abs(min), abs(max)), zero at the centre |
| range | automatic (the smallest and largest valid value, of one frame or all; positive only for a logarithmic scale) or fixed (values outside take the end colours, and the legend says so) |
| bands | 0: continuous; n > 1: n bands of equal width in t, each one colour |
| thresholds | values below / above are not drawn |
| opacity | the layer's opacity |
| cyclic | a cyclic map wraps t (values a period apart have the same colour, and the legend says so) |

## Legends

A legend states the quantity and unit, the map and its kind, the scaling, the range,
nice ticks (1, 2, 2.5, 5 times a power of ten; decades on a logarithmic scale) and every
note that changes how the colours are read: thresholds, masked samples and why, a fixed
range, bands, a cyclic wrap, a constant field, the opacity, the provenance and the last
derivation. The phase-and-magnitude view's legend (`phaseMagnitudeLegend`) adds the
brightness range, the phase reference and the phasor convention.

## Choosing

- A magnitude, an intensity, a level: `viridis` (or `gray` for print).
- A signed value whose zero matters: `blue-white-red` or `blue-orange` on a symmetric scale.
- A phase: `phase-circle` on (-pi, pi]; with the magnitude as brightness for phasors.
- Categories: `categories`.
- A quantity spanning decades: a logarithmic scale, or a level in dB with its reference.
