# Chromatic Light

A polycarbonate plate that draws **a ring** 25 cm across in sunlight, on a screen 50 cm away.
Sunlight is white: it holds every colour from violet to red. Polycarbonate bends blue light
more than red light. Its refractive index is about 1.60 for blue and 1.58 for red, and its Abbe
number is about 30, among the lowest of clear plastics. So each colour draws its own ring, and
their edges do not quite meet. These are the colour fringes of a real optic.

LumaForge shows this by ray tracing over the spectrum. The design is traced with the
material's measured dispersion at 630 nm (red), 532 nm (green) and 450 nm (blue), and under the
white sunlight in colour bands. This is **dispersion, not diffraction**: no light waves
interfere, and the colours separate only because each one is refracted by a different index.

## What it shows

- **Dispersion**: Design > Experiment Workspace > Colour lists each colour's refractive index
  and how large its ring is against the reference colour.
- **The Abbe number**: the material's figure for how little it separates colours. PMMA (about
  53) separates them less than polycarbonate. Try both in step 4.
- **Spectral sampling**: the white picture is the sum of many narrow bands of the sunlight's
  spectrum, each traced with its own refractive index.

## Explore it

1. Design > Experiment Workspace > Colour > **Analyse the colours**: the red, green and blue
   rings together, and the ring under white light.
2. The Kept studies tab: the colour analysis kept with this example. The notes below list
   its numbers.
3. Step 4: change the material to N-BK7 glass (Abbe number about 64) and calculate again. The
   fringes shrink.

## Change it

- Step 4: another material. N-BK7 glass or PMMA separate the colours less; your own material
  (one refractive index at every wavelength) does not separate them at all.
- Step 1: a larger ring bends the light more, and its colours separate further.
- Step 3: a longer projection distance spreads the colours further apart on the screen.

## Limits

The design is made for the sunlight's mean wavelength; the other colours fall a little inside
or outside the ring. A ring of finite width and the sun's 4.65 mrad disc blur the edges more
than the colours separate them, so the fringes are a fraction of a millimetre to a few
millimetres.

## As calculated

LumaForge 0.1.0 calculated this example at design quality (standard fidelity of the optical engine) and checked it by an independent forward simulation:

- verdict: good (The designed optic reproduces your target well.)
- Similarity: 0.93 (good)
- Structural similarity: 0.76 (good)
- Signal to error: 17.5 dB (fair)
- Irradiance error: 13 % (fair)
- Light in the image: 89 % (good)
- Contrast: 21.1 : 1 (good)
- Edge sharpness: 0.58 (good)
- Coverage: 93 % (good)
- Evenness: 0.69 (fair)
- Placement: 0.1 mm (good)
- Size and shape: 99 % x 99 % (good)
- Energy accounting: closed
- Tolerance (the similarity's drop in the worst small misalignment traced): -0.16 (poor)
- the optic: relief 12.21 mm, steepest slope 19°

Step 5 shows these with what each means, and the Comparison tab the target beside the simulated image.

## The colours, as calculated

The experiment workspace's colour analysis (Design > Experiment Workspace > Colour), kept with the project:

- 630 nm: refractive index 1.5807, similarity 0.90, size 0.9899 of the reference
- 532 nm: refractive index 1.5917, similarity 0.94, size 1.0000 of the reference
- 450 nm: refractive index 1.6078, similarity 0.96, size 1.0167 of the reference
- the colours' pictures differ in size by 2.47 mm and their centres by 0.00 mm; the material's Abbe number is 27.8
- under white light the similarity is 0.94
