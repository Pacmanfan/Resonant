# The Solar Signature

A clear PMMA plate that draws a sun symbol, 30 cm wide, on a wall 1 m away when the sun
shines straight through it. The sun is modelled as what it is: a disc half a degree wide in
the sky, not a point.

## What it shows

- **An extended source**: every point of the plate sends light over the sun's half degree,
  so each point of the symbol is spread over about 9 mm at 1 m. Step 1's check (**Can an
  optic make this?**) says so before any design.
- **Source direction**: the design is calculated for the sun straight behind the plate.
- **Sensitivity to the sun's position**: step 5's **Tolerance** traces the designed plate with
  the sun turned by half a degree and the wall 5 % nearer and further, and says how far the
  symbol moves and how much the similarity drops.
- **Blur and contrast**: the rays and the edges' sharpness in step 5.

## Explore it

1. Step 5: read **Tolerance**: the sun moves by half a degree in about two minutes.
2. Step 2: open the light's settings and change **Sun's angle from straight on** to 10°.
   Step 5 says the design is from an earlier configuration; **Simulate the light** (Ctrl+R)
   shows what the same plate does with the sun at 10°: the symbol moves and stretches.
3. **Calculate the design** again for the new angle: the plate is reshaped for it.

## Change it

- Step 3: bring the wall closer for a sharper, smaller-blur symbol.
- Step 1: import your own signature or logo as an SVG.

## As calculated

LumaForge 0.1.0 calculated this example at design quality (standard fidelity of the optical engine) and checked it by an independent forward simulation:

- verdict: good (The designed optic reproduces your target well.)
- Similarity: 0.96 (good)
- Structural similarity: 0.82 (good)
- Signal to error: 20.0 dB (fair)
- Irradiance error: 10 % (good)
- Light in the image: 91 % (good)
- Contrast: 14.6 : 1 (good)
- Edge sharpness: 0.51 (good)
- Coverage: 98 % (good)
- Evenness: 0.85 (good)
- Placement: 0.0 mm (good)
- Size and shape: 102 % x 105 % (fair)
- Energy accounting: closed
- Tolerance (the similarity's drop in the worst small misalignment traced): -0.28 (poor)
- the optic: relief 2.55 mm, steepest slope 13°

Step 5 shows these with what each means, and the Comparison tab the target beside the simulated image.
