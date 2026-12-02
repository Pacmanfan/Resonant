# Chladni patterns: grains on a vibrating plate

**Status:** current. **Requirements:** RES-VMF-015..019 (`docs/requirements/matter_fabricator.md`).
**Decision:** ADR-000293. **Request:** REQ-CHAT-20261130-010 (Prompt 40, stage 2b).
**Architecture:** `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` section 4.2.
**Code:** `coupling/ChladniPlate`; tests `tests/core/test_chladni.cpp`.

The first demonstration of vibration organizing matter: grains spread over a plate collect
along its nodal lines when the plate vibrates. Every stage is computed; nothing places a
grain on a line.

## The chain and its fidelity

| Stage | Model | Level |
|---|---|---|
| the plate | thin Kirchhoff plate of any outline, triangular elements, edge conditions and point supports (`docs/mechanics/PLATE_OUTLINES.md`) | 1 |
| its response | direct harmonic analysis at the drive frequency, a point force normal to the plate, the material's loss factor or a stated one | 1 |
| the deflection field | the complex deflection `W(x)` from the elements' own interpolation, on a regular grid (bilinear between samples: the signed phasor is interpolated, so a nodal line's zero is kept) | 1 |
| the grains | time-averaged hop-diffusion transport (below) | 2 |
| energy | the plate's steady-state balance; the grains' take-off energy, one-way | 1 / 2 |

The drive can be given as a force or as a target peak acceleration at the strongest antinode
(the response is linear: the force that gives it is reported).

## The grain transport model (Level 2, reduced-order)

With `omega = 2 pi f` and the local peak acceleration ratio `Gamma(x) = omega^2 |W(x)| / g`:

- where `Gamma <= 1` the grain keeps contact with the plate and does not move;
- where `Gamma > 1` a completely inelastic grain leaves the plate when the plate's downward
  acceleration reaches `g`, with the plate's velocity at that phase,
  `v_t = omega |W| sqrt(1 - 1/Gamma^2)`; it flies ballistically for `t_f = 2 v_t / g` and lands
  a horizontal hop `l = 2 e v_t^2 / g` away in a uniformly random direction, `e` being the
  stated ratio of horizontal to vertical take-off speed (from the grains' irregular shape and
  their collisions; not calibrated);
- one hop lasts `tau = max(t_f, 1/f)`; each grain keeps its own clock and makes as many hops as
  fit in the time;
- a grain that would land beyond a free edge falls off and is counted as lost; a rim returns it
  to its take-off point.

In the continuum limit this is Ito diffusion, `dn/dt = nabla^2 (D n)` with
`D = l^2 / (4 tau)`: the stationary density is proportional to `1/D`, so grains leave strongly
vibrating regions and gather where `D` is small. Since `l` grows as `Gamma^2 - 1`, `D` falls to
zero at the edge of the quiet band (`Gamma <= 1`): grains gather along that edge and enter the
band only by an overshooting hop. A line of grains is therefore the quiet band's edges, merged
into one line when the drive is strong and the band narrow (at 60 g at the antinodes, a few
millimetres). The pattern is measured in a stated **nodal band** (`|W|` at most 10 % of the
largest deflection; its area share is what a uniform layer would put there); the grains at rest
(`Gamma <= 1`) are counted apart.

Above `Gamma = sqrt(1 + pi^2) = 3.30` a flight lasts longer than one period and an inelastic
grain's take-offs follow the plate's phase chaotically; the hop then stands for a mean hop of
the take-off speed's scale. Where the grains collect does not depend on this or on `e`; the
time the pattern takes does.

**Neglected** (stated with every result): grain-grain collisions and the layer's thickness;
rolling and sliding below one g (which in reality also carry grains into the quiet band); the
deterministic drift from the local plate slope; air drag; the air streaming that carries light
powders to the antinodes instead (inverse Chladni patterns); the grains' load on the plate.

## Energy

The force's mean input power and the plate's damping dissipation are computed from the
harmonic solution and are equal in the steady state (their difference is the solver's own
residual). Each hop takes `1/2 m v_t^2 (1 + e^2)` from the plate, dissipated at landing. The
grains' load is not fed back into the plate's response (one-way): the largest grain power over
the run against the input power is the **coupling error**. The ledger (`multiphysics`) holds
the plate's input, dissipation and transfer to the grains and the grains' dissipation; its
system residual is the coupling error, and it balances only within the stated bound (1 % by
default). Above it the result is flagged outside the model (heavy or many grains change the
plate's response).

## Outputs

Frames of every grain's position on the plate's upper surface, its state (hopping, at rest,
lost) and its local peak acceleration; per frame the collected fraction (nodal band), the
fraction at rest and the grain power; the deflection grid; `Gamma_max`; the areas of the quiet
and nodal bands; lost grains; the ledger; the assumptions and validity notes. The grains are a
`ParticleDataset` (simulated, representation "grain").

## Validation

| Check | Result |
|---|---|
| no motion below one g | no hop, no energy, every grain at rest |
| the hop's ballistic formulae | take-off speed, flight time, duration, length and energy against the closed forms, to round-off |
| free diffusion | `<r^2> / (4 t) = l^2 / (4 tau)` within 4 % (6000 grains) |
| the stationary density of Ito diffusion | two plateaus of `Gamma` 6 and 9 in a rimmed strip: `n_low / n_high = D_high / D_low` within 15 % |
| emergence on an analytical mode | the simply supported square's (1, 2) mode at 60 g: a uniform start, below 60 % collected after 1 s, above 90 % after 20 s (4 times the band's area share), on the nodal line |
| a computed mode | the simply supported 0.3 x 0.2 m plate's (2, 1) mode: the computed deflection correlates with the Navier mode above 0.995; 97.8 % of the grains end in the nodal band (area share 19.4 %), at a mean 1.7 mm from the computed nodal line |
| energy | input = dissipation to 1e-8; coupling error 0.04 % for 0.3 mm sand; 2 mm grains exceed the bound, the result is flagged and the ledger does not close |
| geometry | a disc and a square of equal area at the same frequency give different quiet regions (overlap below 50 %) |
| reorganization | after the (2, 1) mode, driving the (1, 2) mode moves the collected grains from the line x = 0 to the line y = 0 |
| reproducibility | the same seed gives the same grains; free edges lose grains and count them; a rim keeps them |

## Limitations

The transport is a reduced-order, time-averaged model of grains, not a resolution of their
impacts, friction and collisions (discrete elements: Level 3); its time scale rests on the
uncalibrated `e`; nothing is compared with a measurement. The grains do not load the plate.
The deflection is the steady state: the transient build-up of the plate's vibration after
switch-on is not modelled (a lightly damped plate reaches it within about `1 / (pi f eta)`
seconds, short against the pattern's formation).
