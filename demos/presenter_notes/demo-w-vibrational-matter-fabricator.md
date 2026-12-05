# W. The Vibrational Matter Fabricator - presenter notes

**Before you start.** Every result is calculated when the demonstration runs: opening the project starts five
runs in the background (two plates, the bowl at two singing modes, the VMA-1 assembly). The plates are ready in
seconds, the bowl in about a minute and the assembly in one to two minutes; Act I is played while the rest
calculates, and a step that needs a run that is not finished waits for it.

**Act I - Geometry emerges from sound.** The colour is the plate's peak acceleration in units of g from the plate
model; the dark band is where it stays below one g, where grains stop. The grains start evenly spread and are moved
by the computed deflection only (a reduced hop-diffusion model): nothing places them on a line. The panel gives
the mode, its frequency, the steel's properties and the share of grains in the nodal band. The second plate has
another outline and another mode: the pattern changes with both.

**Act II - Water responds to vibration.** The wall's colour is its radial displacement in the singing mode (the
shell model); the water's colour is its surface elevation (the reduced capillary-gravity model driven by that
wall). At the waterline the two are the same motion. The drive is 0.8 of the first nonlinear onset, so the waves
are linear. Droplets, jets and breaking waves are not calculated; say so if asked - the onset is calculated, the
droplets are not.

**Act III - Sound assembles matter.** VMA-1, the reference study: two 16 x 16 arrays at 40 kHz, eight 1 mm
expanded polystyrene beads from a disordered cloud. The drive is designed at every update; the beads follow the
computed radiation force with drag, gravity and contact. The panel's numbers are measured from the trajectories.
When the field is off the beads fall: the arrangement is temporary, and no consolidation is modelled.

**If a run fails.** The step fails with the model's reason; the other acts still work.
