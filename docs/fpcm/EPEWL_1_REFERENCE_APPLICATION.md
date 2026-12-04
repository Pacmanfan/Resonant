# EPEWL-1, the Electrically Programmable Elastic-Wave Lens

**Requirements:** `docs/requirements/fpcm.md` RES-FPCM-033..036 (stage 9 of the second Prompt 36,
REQ-CHAT-20261128-161)
**Decision:** none new; the studio's architecture (ADR-000312) carries it
**Code:** `src/core/coupling/FpcmLens.{h,cpp}` (the lens law, the focus, the prestress assessment, the
study); `evaluateFpcm` operations `lens` and `lensStudy` (`src/core/coupling/FpcmOperations.cpp`); the
job in `src/core/services/FpcmServices.cpp`; **Lens study EPEWL-1 (job)** in the studio's Simulation
section (`src/app/FpcmPanel.cpp`)
**Tests:** `tests/core/test_fpcm_lens.cpp` (`FpcmLens`, 3 cases), `tests/app/test_fpcm_panel.cpp`
(`FpcmPanelTest.TheLensStudyRunsAsAJob`)
**Example:** `examples/fpcm/epewl-1.resonant`
**Status:** current. Illustrative values, nothing measured: every number below is a **simulation**
of the stated models, calculated by the application when the study runs.

## What it is

A 1 mm aluminium plate carries a region of 14 x 12 addressable PZT-5A patches (10 mm cells, 0.5 mm
thick). Each cell's electrodes are closed by a programmable passive shunt - a short, a capacitance or
an open circuit - and that is the electrical control. A gradient of the cells' shunts across the
region is a gradient of the flexural wavenumber: a gradient-index lens for a plane flexural wave
launched by a line force in front of the region, at 20 kHz.

## The mechanism, and why this one

| Mechanism (implemented) | What a flexural wave sees in the plate model | Used |
|---|---|---|
| Shunt-dependent stiffness (RES-FPCM-009, -020) | the patch's effective dilatational stiffness, from short (c^E) to open; an **effective** change | yes |
| Induced strain and prestress (RES-FPCM-008) | free plate: no net membrane force, nothing; restrained plate: a membrane resultant N, which the plate solver cannot carry (no geometric stiffness) | investigated, estimated in closed form |

No intrinsic stiffness changes: the material's c^E, its mass and its shear stiffness are the same in
every configuration. The study computes the voltage-driven alternative's effect and states why it is
not used (below).

## The lens law

A profile across the region - its axis as an offset from the region's centre line, its half-aperture
`a` and the share `c` of the achievable range - gives every cell the target wavenumber

    k(y) = k_short - c (k_short - k_open) min(1, ((y - axis) / a)^2)

(slowest on the axis, fastest at the half-aperture). Each cell's shunt capacitance is found by
bisection on the plate solver's own laminate so that `(m'' omega^2 / Re D11)^(1/4)` meets the
target (to 1e-6; the test re-derives every cell's laminate by classical lamination theory). The law
is the design rule; the focus is not assigned - the field is solved and the focus is found in it.

## The study

The plate is laid out around the region: a 45 mm absorbing border, the line source 12.5 mm in front
of a 25 mm gap, the region (140 mm along, 120 mm across), a 200 mm focal zone, the border - 455 x 210
mm, 15 288 Kirchhoff plate elements, 8.8 elements per substrate wavelength.

| Request item | What the study calculates |
|---|---|
| 1. Baseline material configuration | every patch short (the material's c^E): its property maps and field |
| 2. Applied electrical control | each cell's shunt from the lens law (profile `on-axis`: axis on the centre line, a = 60 mm) |
| 3. Material-state distribution | the commanded state snapshot (state variables `shunt`, `shuntValue`) at the material's revision |
| 4. Constitutive-property distribution | the property maps (the shunted modulus and its loss factor, cell-constant) and each cell's laminate D11 and wavenumber |
| 5. Elastic-wave field | the plate's harmonic field (direct solution, complex stiffness), its energy density |
| 6. Quantitative comparison | against the baseline on the same plate: the focus's gain at its node, the energy in a window of a quarter substrate wavelength, width, centroid, cuts |
| 7. A second electrical configuration | profile `shifted`: the axis 30 mm across |
| 8. A different calculated response | how far the focus moved against the axis, and the fields' RMS difference over the focal zone |
| 9. Control-energy accounting | the shunts' own loss factor per cell (zero for reactive shunts: no holding power); the voltage-driven cell's solved `1/2 sum V Q` and cycle cost |
| 10. Material and solver limitations | listed in every result (below) |

## The numbers, as calculated when this page was written

Recomputed by every run (`lensStudy`); the tests check the physics, not these digits.

- Baseline: the largest energy density behind the region lies at (222.5, 105.0) mm, just behind
  the uniform region of shorted patches.
- `on-axis` (168 cells on capacitances between 0.45 and 336 nF; the free patch capacitance is about
  3 nF): the focus at (277.5, 105.0) mm, 67.5 mm behind the region on its axis, **1.85 times** the
  baseline's energy density at that point; the +-5.5 mm window holds 1.89 times the baseline's energy;
  transverse width at half maximum 43 mm.
- `shifted` (126 cells on capacitances, 42 open): the focus at (300.0, 125.0) mm, 1.73 times the
  baseline's. **Moving the axis by +30 mm moved the focus by +20 mm across and +22.5 mm along**; the two
  fields differ by 57 % (RMS over the focal zone). The focal location is adjustable through the control
  configuration.
- Control energy of the shunts: zero loss factor in every patch layer - a reactive shunt takes no
  time-averaged power from the wave and needs none to hold; input and dissipated power agree to 1e-6
  in every field. The energy to switch a shunt is the switch's and is not modelled.
- The voltage-driven alternative (one 10 mm cell, 150 V, the top of the validated range; mean solved
  field 3.0e5 V/m): restrained prestress 4.8 MPa, a membrane resultant of 2.4 kN/m in a plate held in
  plane, a flexural wavenumber change of **-0.041 %** against **-3.9 %** between short and open shunts
  (94 times smaller); zero in a free plate. Charging the cell takes 2.05e-5 J (0.205 J/m^2), held
  without power by an ideal dielectric; a full cycle through a resistive drive costs 0.41 J/m^2.

## Limitations

- The contrast is bounded by the mechanism: about 4 % in the flexural wavenumber between short and
  open one-sided patches (the planar coupling of PZT-5A, diluted by the substrate). The lens is weak: a
  modest focal gain (under 2) and a long focal zone, with an aperture of only a few wavelengths.
- The profile is sampled by 10 mm cells, 2.4 per laminate wavelength: each cell is a cell-constant
  laminate with abrupt steps.
- Ideal shunts: exact, lossless capacitances, shorts and opens. A programmable capacitor bank has finite
  steps, losses and switch capacitance; switching energy is not modelled. Negative capacitances (active
  circuits), which would widen the range, are refused.
- No geometric stiffness in the plate model: the prestress mechanism is estimated in closed form for a
  uniform restrained laminate, not solved; buckling under compression and the shell coupling of a
  static curvature are not assessed.
- Kirchhoff plate elements (no shear deformation or rotary inertia), patch cells as equivalent
  isotropic plates, perfect bonding, no electrode mass; the absorbing border reflects a little, so
  configurations are compared on the same plate and frequency only.
- Nothing is measured: the materials' calibration status is `uncalibrated`, and every result is a
  prediction of the model, not a validated device. Laboratory experiments for field-responsive
  materials are REQ-CHAT-20261128-162.
- No MCP tool rows yet (RES-FPCM-032): the Python client and every protobuf client reach `lensStudy`
  through EvaluateFpcm and StartFpcmJob.

## Running it

- **Studio:** open `examples/fpcm/epewl-1.resonant`, **Panels > Field-Programmable Materials**,
  select the region `epewl-lens`, **Simulation > Lens study EPEWL-1 (job)**. Any region of shunted
  patches works: the plate is laid out around it, and a workspace without the design's voltage-driven
  cell says that the prestress mechanism is not investigated.
- **Automation:** `{"operation": "lensStudy", "design": {...}}` through EvaluateFpcm or StartFpcmJob;
  the design's fields (`region`, `drivenRegion`, `drivenVoltages`, `frequency`, `substrate`, `gap`,
  `focalLength`, `window`, `profiles` with `axisOffset`, `halfAperture`, `contrast`) change the reference
  design, and the catalog's `referenceApplications` holds it whole. One profile's cells:
  `{"operation": "lens", ...}`; as a configuration: `{"region", "frequency", "lens": {"plate", "axisOffset",
  "halfAperture", "contrast"}}`, which `saveState` keeps as a commanded state.
