# Light Writes a Word

A clear plate of PMMA (acrylic), 100 mm square, with one freeform face. In sunlight it writes
the word **LUMA**, 20 cm wide, on a white screen 50 cm away. Nothing here is drawn: LumaForge
calculated the face from the word and checked it by tracing the sunlight through it.

## What it shows

- **Text to target**: the word is drawn by the optical engine and becomes the light's target
  (step 1; the preview on the right is the processed target, not a result).
- **Inverse design**: the face's slopes are calculated so that each part of the beam lands on
  the part of the word that should receive it (step 5).
- **Forward simulation**: the designed plate is traced again, independently, over the whole
  screen; every number and the simulated image come from that trace.
- **Distance and image quality**: the sun is a disc half a degree wide, so every point of the
  word is blurred by about the distance times that angle (about 4 mm at 50 cm).
- **Alignment**: step 5's **Tolerance** traces the plate again with the sun half a degree to
  one side. The word moves about 5 mm and keeps its size, but the similarity, which compares
  the light with the target place by place, falls a long way: the plate must face the sun
  (which moves half a degree in about two minutes) to write the word where it was designed to.
- **Geometry**: step 6 makes the plate and its mold; the Geometry tab shows them.

## Explore it

1. Look at **Your design** in step 5: the verdict, then each measure with what it means.
2. Open the **Comparison** tab: your target, the simulated image, the difference (blue too
   little light, red too much) and the relief of the face.
3. **Simulate the light** (Ctrl+R) and **Show the optical setup in 3D** (Ctrl+3) to see the
   rays leave the plate.
4. In step 6, **Generate geometry** to see the plate and its mold.

## Change it

- Step 1: type another word, then **Calculate the design** in step 5. Short, bold words with
  open letters work best; thin strokes blur, and some words are harder than others: the
  verdict and the Comparison tab say how close the light comes. (LIGHT, for example, comes
  out recognizable but hazier than LUMA with this version's design method.)
- Step 3: move the screen further away: the bends get smaller, the blur larger.
- Step 4: try polycarbonate or N-BK7 glass; a higher index needs gentler slopes. The optic's
  size is in the Advanced section: this example uses a square plate (**Optic height** set to
  100 mm). A plate with the word's proportions (100 × 50 mm) is the default; for this word
  it gave a hazier image (a similarity of about 0.86 instead of about 0.94) when the example
  was made.
- Step 5: **Preview** quality calculates in seconds while you experiment.

The example itself is never changed: you work on a copy. **File > Save As** keeps it.

## As calculated

LumaForge 0.1.0 calculated this example at design quality (standard fidelity of the optical engine) and checked it by an independent forward simulation:

- verdict: good (The designed optic reproduces your target well.)
- Similarity: 0.94 (good)
- Structural similarity: 0.85 (good)
- Signal to error: 18.2 dB (fair)
- Irradiance error: 12 % (fair)
- Light in the image: 92 % (good)
- Contrast: 16.7 : 1 (good)
- Edge sharpness: 0.61 (good)
- Coverage: 95 % (good)
- Evenness: 0.72 (good)
- Placement: 1.0 mm (good)
- Size and shape: 99 % x 100 % (good)
- Energy accounting: closed
- Tolerance (the similarity's drop in the worst small misalignment traced): -0.42 (poor)
- the optic: relief 6.86 mm, steepest slope 12°

Step 5 shows these with what each means, and the Comparison tab the target beside the simulated image.
