---
id: acoustics.living-wave-engine
title: The Living Wave Engine: animated wave experiments
category: Acoustic Engineering
order: 95
status: available
summary: Watch a computed wave cross an engineered material in three dimensions, compare it with a uniform one, and read what was measured.
keywords: [living wave engine, LWE-1, animation, volume, wave experiment, graded lens, comparison, playback, demonstration]
related: [acoustics.fdtd, ui.demo-studio, ui.viewport, sim.solver-selection]
---

**Tools > THE LIVING WAVE ENGINE** starts the flagship demonstration: an
ultrasonic burst leaves a small source, crosses a sphere built from ten graded
layers, and converges behind it. The same burst then crosses a uniform sphere
of the same mass, and the two are shown side by side and measured.

![The burst gathered at the target after crossing the graded sphere](../images/screenshots/living-wave-engine-focus.png)

Everything that moves is a time step the
[full-wave solver](fdtd.md) recorded. The sphere you see is the solver's own
material map. No wavefront is drawn and no focus is placed.

## What happens when you start it

1. The reference study opens (`examples/living_wave_engine/lwe-1.resonant`).
2. Both calculations start in the background, the graded lens first: two runs
   of about ten million cells each, a quarter of a minute each with CUDA (about
   a minute each on the processor). Meanwhile the camera glides over the
   set-up. You do not wait for a progress bar; if a result is not ready when it
   is needed, the demonstration waits for it and says so.
3. The presentation plays: the material, the source, the wave entering the
   lens, the focus, the largest pressure of the whole run, the comparison, and
   the engineering and analytical views. The narration runs while the wave
   and the camera move; the whole demonstration takes about three minutes.
4. It ends with the focus on screen and the panel open, for you to take over.

Run it again in the same session and it starts at once: the results are taken
from the session's cache of calculations with exactly the same configuration,
and the picture says *loaded from a cached computation of the same
configuration*. A first run says *computed in this run*.

## The panel

| Group | What it does |
| --- | --- |
| Calculation | **Calculate** runs every configuration that has no current result. **Preview** halves every frequency: the same geometry with half as many wavelengths across, a sixteenth of the work, and a different physical case (it is labelled). The backend can be the project's, the CPU, CUDA or the fastest available; the one that ran is shown. |
| Playback | **Show**, **Play**, **Restart**, step to the previous or next recorded instant, a time slider, and a speed. The speed changes how fast recorded instants are shown, never a result. |
| View | Three modes on the same results: *Cinematic*, *Engineering* (grid, source, probes, target region, the solver's grid, the target's recorded pressure) and *Analytical* (cross-sections and the measured comparison). The quantity: instantaneous pressure, the peak pressure of the run, or the exposure. One configuration or both side by side. The material's opacity, the field on or off, a cut through the sphere, a cross-section, and whether the camera follows the demonstration. |
| Physical parameters | Source frequency, source amplitude and the target's position. Changing one is an undoable edit of the project and makes the results **stale**. |
| Probe the field | A point of your choice: its pressure in the shown time step and its largest pressure during the run. |
| Measured | What was read from the runs, per configuration, and **Export the report**. |

## Three kinds of time

The overlay shows the **simulated time** (microseconds of the physical
experiment) and how much of it one second of **playback** shows at that
moment, with the slow-motion factor: the true rate, whatever the speed, the
demonstration's tempo or a recording. When only the camera moves it says that
simulated time stands still. The time the solver took is a third thing, shown
in the engineering mode. A frame is always one recorded instant: instants are
never blended. In a recorded video one second is one second of playback.

## Stale results

When the project changes after a calculation, the results on screen are no
longer those of the project. They stay, marked **LAST VALID RESULT**, until
you recalculate; undoing the change makes them current again.

## What the colours mean

- *Instantaneous pressure*: warm is positive, cool is negative, quiet is dark.
- *Peak pressure of the run*: the largest pressure each point saw. It is not
  an instant.
- *Exposure*: the integral of the squared pressure over the run.

The scale under the picture gives the unit and the range; values beyond it are
clipped. Both configurations always share one scale.

## Limits

The layers are idealized lossless fluids with prescribed density and speed of
sound. No microstructure that would realize them is modelled and nothing was
measured. The solver is linear acoustics: no shear waves, no losses. The
sphere is represented in steps of one cell. The picture uses every third cell
of the simulation grid. Reflected and transmitted energy are not separated.

## Your own experiment

The demonstration is an ordinary project. A project defines a wave experiment
with the extension `waveExperiment`: the region, the source, the target and
its radius, and two or more configurations, each a list of objects to show and
to hide. Open the example in a text editor to see one.
