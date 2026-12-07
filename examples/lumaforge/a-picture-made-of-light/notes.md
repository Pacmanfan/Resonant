# A Picture Made of Light

A clear PMMA plate whose freeform face turns sunlight into a grey picture of the moon on a
screen 50 cm away: bright highlands, darker seas and craters, all made only by sending more
light to some places and less to others.

## What it shows

- **Grey targets**: the picture (sources/moon.png, drawn by a script so it can be made again)
  is processed as shades of grey, not black and white (step 1).
- **Redistributing light**: a passive optic cannot add light. The bright parts of the picture
  get their light from where the dark parts would have had it; the total stays what reaches
  the plate.
- **Energy constraints**: the picture can only be as bright, on average, as the sunlight on
  the plate concentrated onto the image's area.
- **Similarity, contrast and sharpness**: for a grey target, step 5 reports the error in the
  dark, middle and bright parts separately, as well as the overall similarity.
- **The limits of passive optics**: fine detail is blurred by the sun's angular size, and
  smooth shading shows the trace's sampling as a slight grain.

## Explore it

1. Step 5: the measures for the dark, middle and bright regions say where the picture is
   faithful and where not.
2. The **Comparison** tab's difference map shows where light is missing (blue) or extra (red).
3. Step 1: **Adjust the picture** shows the processing; the preview is the target.

## Change it

- Step 1: **Import** another picture (PNG, JPEG, BMP or SVG). Large smooth areas and strong
  shapes reproduce better than fine texture; try raising the contrast.
- Step 5: **Validation** quality traces eight million rays for the smoothest result.
- Step 4: the goal **Best image quality** (used here) weighs the structure more than the
  brightness.

## As calculated

LumaForge 0.1.0 calculated this example at design quality (standard fidelity of the optical engine) and checked it by an independent forward simulation:

- verdict: good (The designed optic reproduces your target well.)
- Similarity: 0.99 (good)
- Structural similarity: 0.74 (good)
- Signal to error: 27.6 dB (good)
- Irradiance error: 4 % (good)
- Light in the image: 92 % (good)
- Coverage: 100 % (good)
- Evenness: 0.93 (good)
- Placement: 0.0 mm (good)
- Size and shape: 101 % x 101 % (good)
- Error in the dark parts: 2 % (good)
- Error in the middle parts: 4 % (good)
- Error in the bright parts: 4 % (good)
- Energy accounting: closed
- Tolerance (the similarity's drop in the worst small misalignment traced): -0.11 (fair)
- the optic: relief 6.50 mm, steepest slope 16°

Step 5 shows these with what each means, and the Comparison tab the target beside the simulated image.
