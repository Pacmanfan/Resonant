# Hybrid optical assemblies

A Hybrid Optical Assembly puts conventional optics and a diffractive plate on one axis: a light,
a grating plate and lenses, and a screen. LumaForge does not simulate it with a model of its own.
The shared optical engine's hybrid coordinator couples the engine's rays and waves, and each
coupling states what it carries across and where it stops being valid.

Start one from the home screen (**Hybrid Optical Assembly**) or with **File > New Hybrid Optical
Assembly**. A new assembly is a red laser (633 nm) through a binary π grating of 40 µm at 50 mm
and a lens of 100 mm focal length at 60 mm. The screen sits in the lens's back focal plane,
where the grating's orders are spots.

## The assembly

The left of the workspace holds the assembly, in three parts.

1. **The light**:
   - a laser, with its wavelength, its power and its beam radius (1/e²) at its waist;
   - or a broadband light: sunlight (with the sun's disc), a white LED or a halogen lamp,
     collimated, with its beam diameter (each a spectrum from the engine).

   Every light has a **direction**, its angle to the axis.
2. **The components, along the axis**: the diffractive plate and the lenses, in order. Select one
   to edit it; **Add a lens** puts a converging lens behind the last component, and **Remove**
   removes the selected lens (the assembly keeps its plate). Each component has a name, a
   position on the axis, a diameter and a material:
   - **the diffractive plate** is a linear grating: its period, groove direction, profile
     (binary, sinusoidal, blazed or a multilevel staircase with its levels), phase depth at its
     design wavelength, and tilt. Its relief is the diffractive designer's own, so the component
     lists what making it takes: the relief's depth, smallest feature, aspect ratio and levels;
   - **a lens** is a converging biconvex lens of the glass you choose: its focal length and
     centre thickness. Its surfaces' radii follow from the glass's index.
3. **The screen and the simulation**: the screen's position, size and cells, and how the assembly
   is simulated. The route is chosen from the light (recommended), or set to rays or wave. The
   page says which route will run and why, or why the assembly cannot be simulated as it is.

**Simulate the assembly** runs in the background. A change to the assembly asks for a new
simulation.

## The two routes

**Rays (coupling 1).** Each order of the plate's grating, at each of the light's wavelengths,
becomes one of the engine's sources:
- its direction from the vector grating equation;
- its power from the order's efficiency and the light's spectrum.

The engine's tracer carries those sources through the real, thick lenses after the plate to the
screen. The rays keep power and direction, not phase: orders that overlap on the screen add
their powers and do not interfere. A lens's focus is the ray picture's, not a diffraction-limited
spot. This route takes any light, a laser or broadband. White light spreads each order into a
spectrum: the screen shows **the colours across the screen**, each 20 nm band through the CIE
1931 functions.

**Wave (coupling 2).** A laser's Gaussian beam is carried to the plate by the ABCD law, through
any lenses before it. The beam's field is multiplied by the plate's sampled transmission and
propagated by the wave engine to the screen, through ideal thin lenses with their clear
apertures. Phase and interference are kept. This route takes a laser along the axis only: an
incoherent source carries no phase to keep. For a laser, the ray route runs as well and its spots
are compared with the wave route's. The two differ by the real lenses' aberrations and principal
planes.

## What you see

- The summary: how many order spots were found on the screen, and how far each lies from where
  the paraxial grating equation puts it (a ray through ideal thin lenses).
- **The screen**, on a logarithmic scale over three decades so that the weak orders show beside
  the strong ones, and **across the screen**, the power in each column.
- For the ray route: **the light in each order** behind the plate and, in broadband light, the
  colours across the screen.
- For the wave route: **the laser's beam at the plate**, **the phase leaving the plate** and a
  cut through the screen.
- **Where each order lands**: each order at each wavelength, its predicted and simulated
  position and their difference.
- **Each component: its model and what making it takes.**
- **The couplings and their limits**: what each coupling transferred and assumed, and every
  check of the propagation.

## What it does not do yet

- One diffractive plate per assembly: a linear grating, in transmission. Lenses are converging.
- On the ray route, the light must meet the plate collimated. A lens before the plate, a point
  source or a second plate would need the engine's tracer to start from given rays, which it
  does not yet offer. Each is refused with that reason; with a laser, the wave route takes a lens
  before the plate.
- The wave route's lenses are ideal thin lenses (paraxial phase, no aberration), and it refuses a
  lens whose phase the grid cannot sample. A tilted light or plate goes through the ray route.
- Polarization is not carried: the scalar thin-element efficiencies are for unpolarized light.

## Automation

A hybrid project is `project.new {kind: "hybrid"}`. Then:
- `hybrid.get` and `hybrid.set` read and write the assembly;
- `hybrid.simulate {assembly?, preview?, values?}` runs the same simulation as the window;
- `hybrid.requirements` gives the plate's fabrication requirements.

See [The service interface](API.md).
