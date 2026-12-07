# Many Places at Once

One freeform PMMA plate sends a green laser beam (532 nm, 60 mm wide) to three separate spots
on a screen 50 cm away, and shares the light between them 1 : 2 : 3: the left spot gets a
sixth of it, the top one a third, the right one half.

## What it shows

- **Several separate regions from one optic**: each part of the beam is sent to one of the
  spots; the plate's face is divided, invisibly, into the parts that feed each spot.
- **Sharing the energy**: the target asks for different powers (step 1's Advanced definition:
  three Gaussian spots with powers 1, 2 and 3). Step 5's **Light shared between the spots**
  reports each spot's share of the light in the image, achieved against asked.
- **Where the rest goes**: **Light in the spots** says how much of the image's light lands on
  the spots at all. A design keeps a faint least level everywhere in the target (its *floor*,
  normally 2 % of the brightest level) so that every part of the image is reachable; with
  three small spots on a large dark screen that floor alone would take about half of the
  light. This example sets it to 0.2 % (step 4, Advanced: `floor`), and the spots hold most
  of the light.
- **Alignment**: the spots are small, so step 5's **Tolerance** is poor: with the laser turned
  by half a degree they move about 5 mm, a large part of their width. Hold the laser and the
  plate firmly.
- **The light's paths**: **Show the optical setup in 3D** (Ctrl+3) draws the rays leaving the
  plate and converging on the three spots.

The spots are on the screen: they are where the light lands on that surface. Away from the
screen the rays cross and spread again; this is not an image floating in space, and LumaForge
does not claim one.

## Explore it

1. Step 5: the shares, the similarity and the regional errors.
2. The Simulation tab's **Heatmap**: the spots' irradiance in W/m².
3. The 3D view of the setup.

## Change it

- Step 1, Advanced: edit the definition. Move a spot, change its power or its radius, or add a
  fourth one (`{"position": [x, y], "power": p, "radius": r}`, in metres from the image's
  centre), then calculate again.
- Step 3: change the distance; the spots stay where they are asked to be only at the distance
  the plate was designed for.

## As calculated

LumaForge 0.1.0 calculated this example at design quality (standard fidelity of the optical engine) and checked it by an independent forward simulation:

- verdict: good (The designed optic reproduces your target well.)
- Similarity: 1.00 (good)
- Structural similarity: 0.99 (good)
- Signal to error: 46.3 dB (good)
- Irradiance error: 0 % (good)
- Light in the image: 92 % (good)
- Coverage: 100 % (good)
- Evenness: 0.99 (good)
- Placement: 0.0 mm (good)
- Size and shape: 99 % x 99 % (good)
- Error in the dark parts: 0 % (good)
- Error in the middle parts: 1 % (good)
- Error in the bright parts: 1 % (good)
- Light shared between the spots: 17 / 33 / 49 % (good)
- Light in the spots: 86 % (good)
- Energy accounting: closed
- Tolerance (the similarity's drop in the worst small misalignment traced): -0.28 (poor)
- the optic: relief 12.01 mm, steepest slope 11°

Step 5 shows these with what each means, and the Comparison tab the target beside the simulated image.
