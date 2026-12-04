# The Energy Ledger: Demonstration M

*Where a microwave beam's energy goes when it heats food, and how every joule is accounted for.*

Demonstration M of Demo Studio is `demo-m-energy-ledger`. It runs on the example
`examples/accounting/e-microwave-absorption.resonant`.
- **Requirement:** `docs/requirements/accounting.md` RES-ACC-017. The accounting
  itself is RES-ACC-001..016.
- **Decision:** ADR-000301.
- **Request:** REQ-CHAT-20261128-052.
- **The accounting:** `docs/architecture/ACCOUNTING_ARCHITECTURE.md`,
  `docs/physics/CONSERVATION_MONITORING.md`.

The demonstration is **simulation-based**. Every number on the screen is
calculated in the run, and nothing is measured. No caption or narration states
a number. When a narration makes a qualitative claim, its step checks it; for
example, "slower inside the food" is checked against the computed energy
velocities.

## The system

A food layer 15 mm thick lies in a plane 2.45 GHz wave of 10 kW/m²; 0.02 m²
of it is in the beam. Its permittivity and loss tangent are homogenized values
of a water and starch mixture (an example). The wave arrives from below (from
-z), and the layer is cooled by convection on both faces.
- **The wave:** the exact transfer-matrix solution (`em.layered.transfer-matrix`).
- **The heat:** the coupled engine's conduction (`thermal.conduction.fv`).
- **The coupling:** one way, the absorbed power is the heat source
  (`em.absorption-to-heat`).

The project holds two accounting studies:
- `st-heating`: five minutes of heating, step by step;
- `st-steady`: the steady state, in which each participant's own balance is
  audited.

## The nine steps

| Step | Shown | From |
|---|---|---|
| 1. The system | the layer edge-on, the studies | the project |
| 2. The inputs | the heating's flow diagram: the incident wave the only input | `AccountingService.Run` (`st-heating`) |
| 3. Stored energy | the electromagnetic energy density on the plane through the layer; the stored heat over time | `coupling::energyScene`; the heating's series |
| 4. Energy transfer | the Poynting vector as arrows; tracers moving at the energy velocity S / w, played slowed down by billions | `energyScene`, `EnergyFlowPresenter` |
| 5. Conversion | the power converted to heat per volume | `energyScene` |
| 6. Dissipation | the steady temperature and the conducted heat flux towards both faces | `energyScene` (the coupled run) |
| 7. The ledger | the flow diagram, every band as wide as its amount | the Accounting panel |
| 8. Input against output | the input against the output plus the stored energy, over time | the heating's series |
| 9. Residuals | the conservation checks; every junction of the steady state, and the local checks in space | `accountingJunctions`, `energyScene` |

The claims the narration makes, and the checks that hold them:

| Narration | Checked |
|---|---|
| the incident wave is the only input | the ledger's input contributions |
| about as much energy inside the food as in front of it, very little behind it | the mean energy densities' ratios (between 0.5 and 2; below 0.1) |
| the energy moves slower inside the food, at the speed of light behind it | the mean energy velocities' ratios (below 0.9; 1 within 1e-6) |
| only a trickle leaves the far side | the transmitted fraction (below 0.1) |
| slowed down billions of times | the playback's slow-down (at least 1e9) |
| heat flows towards both faces and leaves by convection | the heat flux's sign at each face; the convected power |
| the two curves lie on top of each other; nothing is missing | the energy check verified |
| every junction within its tolerance | every row of the Junctions tab |

The profile also checks two numbers:
- the heating's energy residual;
- the energy velocity behind the food, against the speed of light.

## The energy in space

`coupling::energyScene` puts the system on the vertical plane through the
layer: across its width, and through its depth with half a free-space
wavelength in front of it and a quarter behind it. The faces fall on
samples. The datasets:
- **Energy density.** `energy/em-density` (J/m³) is the time-averaged electric
  and magnetic energy, (ε0 ε' |E|² + μ0 μ' |H|²) / 4. In front of the food the
  incident and reflected waves stand, yet this total is uniform: the electric
  and magnetic energies exchange places.
- **Converted power.** `energy/converted-density` (W/m³) is
  (ω ε0 ε'' + σ) |E|² / 2, the heat source.
- **Poynting vector.** `energy/poynting` (W/m²) is the net flow of the wave's
  energy.
- **Energy velocity.** `energy/velocity` (m/s) is S / w. In front of the food
  it is c (1 - R) / (1 + R); behind it, c.
- **Temperature and heat flux.** `energy/temperature` (K) and `energy/heat-flux`
  (W/m², -k dT/dz) come from the coupled run, and exist inside the food only.
- **Tracers.** `energy/tracers` move along the Poynting vector at the energy
  velocity. One loop is the slowest crossing, about two nanoseconds, played in
  six seconds.

The local checks of the junctions that space resolves are reported apart from
the global ledger (RES-ACC-012). Each must lie within its relative tolerance
of 1e-6:
- **Wave to slab.** What the wave brings, less what is reflected and
  transmitted, against the Poynting vector's drop across the slab.
- **Wave to material.** That drop against the volume integral of the
  converted density (Simpson's rule).
- **Material to heat.** That integral against the heat source the thermal
  model received.
- **Heat to outside.** The heat source against the convection at both faces
  (at the steady state).

## Junctions

`coupling::accountingJunctions` reads an accounting result's own ledger, and
recomputes nothing:
- every internal transfer (here the wave's absorbed power into the heat), with
  what its source gave and its destination received;
- for a coupled physical system at the steady state, each participant's own
  balance.

The Accounting panel's **Junctions** tab lists them together with the local
checks of the scene shown in space. Its **Show in space** button shows a
study's energy in the viewport and plays the tracers. The history tab's
"input against output and stored" plots the input against the output plus
the stored energy.

## Steps for authors

**`show`** with `panel: accounting` calculates nothing. It takes:
- `tab`: flows, checks, breakdown, forces, history or junctions;
- `study`;
- `family`;
- `series`: for example `energy:stored` or `energy:balance`.

**`run`** with `what`:

| `what` | Parameters | Does |
|---|---|---|
| `accounting.run` | `study`, `tab`, `status` (the energy check's), `inputs` (the input mechanisms), `junctions: within` | runs the study as a job; fails on another status, other inputs or a junction outside its tolerance |
| `accounting.scene` | `study`, `map` (em-density, converted-density, temperature, none), `vectors` (poynting, heat-flux, none), `tracers`, `frame` (plane or slab: face on), `expect` (`[{pointer, min, max}]` into the result) | computes and shows the energy in space (a view without tracers stops their playback); fails when a local check or an expectation fails |
| `accounting.flow` | `loopSeconds`, `minSlowdown`, or `stop` | plays the tracers (a recording's own clock, frame by frame) or stops them |

## Limitations

- **The system.** The food layer is an illustrative example with homogenized
  dielectric values. Nothing is measured.
- **The fields.** A plane wave meets an infinitely wide layer at normal
  incidence, so the fields vary only through the depth.
- **The models.** The energy density is the non-dispersive form. The coupling
  is one way, so the heating does not change the food's permittivity.
- **Momentum.** The wave's momentum is not accounted for in this system, and
  the ledger declares it missing.
