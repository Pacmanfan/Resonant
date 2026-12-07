# Laser Light Sculptor

A freeform PMMA plate that reshapes a laser beam (a 5 mW green laser, 532 nm, expanded to a
beam 60 mm wide) into an evenly lit square about 10 cm across on a screen 50 cm away. The beam is
brightest in its middle and fades towards its edges (a Gaussian profile); the plate spreads
the bright middle and gathers the edges so that the square is lit evenly: a flat-top beam
shaper.

**Geometric optics only.** LumaForge traces rays: it calculates where the light goes and how
bright each place is. A real laser also shows diffraction and interference (fine fringes and
speckle, especially at the square's edges), which this version does **not** calculate.

## What it shows

- **Wavelength and beam size**: step 2's laser settings (power, wavelength, beam diameter);
  the beam's Gaussian profile is part of the design.
- **Divergence**: the laser's beam quality (M²) sets how sharp the square's edges can be.
- **Irradiance distribution**: the Simulation tab's heatmap shows W/m² on the screen.
- **Beam-shaping objectives**: the uniformity and the coverage in step 5 say how flat the top
  is; the Advanced section of step 5 sets the weights that choose the best design round.

## Explore it

1. Step 5: the verdict, the uniformity of the square and the sharpness of its edges.
2. The Simulation tab: switch to **Heatmap** to read the irradiance.
3. Step 2: change the wavelength to red (650 nm); PMMA bends red light slightly less than
   green, so the plate made for green puts red a little elsewhere (**Simulate the light**).

## Change it

- Step 1: choose the **Grid of dots** pattern and calculate again: one beam into sixteen spots,
  by refraction alone. The **Ring** is a harder problem for a Gaussian beam: this version's
  design concentrates too much light on the ring's inner edge, and the verdict says so.
- Step 2: a narrower beam lights less of the plate: the surface must bend more.

## As calculated

LumaForge 0.1.0 calculated this example at design quality (standard fidelity of the optical engine) and checked it by an independent forward simulation:

- verdict: good (The designed optic reproduces your target well.)
- Similarity: 1.00 (good)
- Structural similarity: 0.78 (good)
- Signal to error: 31.8 dB (good)
- Irradiance error: 3 % (good)
- Light in the image: 92 % (good)
- Contrast: 39.6 : 1 (good)
- Edge sharpness: 0.92 (good)
- Coverage: 100 % (good)
- Evenness: 0.97 (good)
- Placement: 0.0 mm (good)
- Size and shape: 100 % x 100 % (good)
- Energy accounting: closed
- Tolerance (the similarity's drop in the worst small misalignment traced): -0.10 (fair)
- the optic: relief 9.41 mm, steepest slope 12°

Step 5 shows these with what each means, and the Comparison tab the target beside the simulated image.
