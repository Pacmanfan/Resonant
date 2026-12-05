# Coupled Nonlinear Resonators and Energy Transfer

**Status:** current (REQ-CHAT-20261128-125, RES-ADS-010, RES-ADS-011, ADR-000244). Builds
on `docs/physics/COUPLED_RESONATORS.md` (linear networks) and
`docs/physics/NONLINEAR_DYNAMICS.md`. Computed on lumped models; nothing is measured.

## The model

Resonators are coordinates of one nonlinear network. They are coupled when something
joins them: a spring, a damper, a nonlinear element (a cubic spring between two
coordinates gives a coupling force that grows with the cube of the relative
displacement), or an off-diagonal mass term. For two Duffing resonators,

    m1 x1'' + c1 x1' + k1 x1 + α1 x1³ + kc (x1 − x2) = F1(t)
    m2 x2'' + c2 x2' + k2 x2 + α2 x2³ + kc (x2 − x1) = F2(t)

is a network with two cubic elements to ground and one coupling spring. Shared supports
are further coordinates. Beams and membranes enter through their modal mass and
stiffness (`mechanics/LumpedResonators`, RES-RSN-005 and -008); the nonlinear elements
then act on those modal coordinates.

**Independent systems are refused.** `oscillators::connected` follows every chain of
connections; the `coupled-resonators` study does not accept two resonators without one.
Simulating resonators side by side does not make them an array.

## Whose energy

| Quantity | Definition |
|---|---|
| A resonator's energy | its kinetic energy, its own grounded linear stiffness and its grounded conservative elements |
| Coupling energy | every spring and conservative element between two coordinates (and the off-diagonal kinetic term of a full mass matrix): the coupling's, counted once |
| Dissipation | by linear mechanism and by dissipative element |
| External work | ∫ F · v dt of the applied forces |

`external work = Δ(resonators + coupling) + dissipation` holds to the residual reported
(`energyResidual`); each conservative element's work equals the change of its own
stored energy (`elementEnergyResidual`).

## Transfer

From the ledger of a transient (`oscillators::energyTransfer`): the largest fraction of
the energy put into the network that arrives on the target resonator, when it first
peaks, what the source holds at that moment, the mean period of the exchange, the
coupling's largest share, and `localized` when the transfer stays below one half.

## Reference cases

| Case | Reference | Agreement |
|---|---|---|
| Two identical linear resonators | complete exchange in half a beat, T = 2π/(ω_a − ω_s) | transfer time within 2 %, period within 1 % |
| Detuned resonators | coupled-mode theory, 4κ²/(4κ² + Δω²) (an approximation) | within 0.04 |
| Vanishing coupling | nothing arrives | below 1e-9 |
| Two coupled Duffing resonators | the self-trapping threshold of the dimer (below) | complete transfer at 0.6 A_c and 0.93 A_c, localized at 1.1 A_c |
| Two pendulums on a torsional spring | ω = sqrt(g/L) and sqrt(g/L + 2κ/(mL²)) | 1e-9 |

Demonstration N (`docs/demos/RESONANT_PENDULUM_DEMO.md`) shows this pair as an
apparatus: two steel pendulums on a steel torsion rod, its release, beat,
resonance and damping animated from these networks with their ledgers.

**Self-trapping.** With `x_j = Re(a_j e^{iωt})` and slowly varying amplitudes (weak
coupling, weak nonlinearity), two identical unit-mass Duffing resonators obey

    i a_j' = (kc / 2ω) a_k − (3α / 8ω) |a_j|² a_j

the discrete self-trapping dimer. Energy started on one site moves completely to the
other when `χ = 3αA²/8ω` is below `4V = 2kc/ω` and stays on the first site above it
(Kenkre and Campbell, Phys. Rev. B 34, 4959, 1986): the threshold amplitude is

    A_c² = 16 kc / (3 α)

The time integration of the full equations shows the transition at that amplitude, the
exchange slowing towards it, and no localization without the cubic terms. This is
energy localization by amplitude: the excited resonator detunes itself from its partner.

## Modes of a nonlinear network

`oscillators::linearized` replaces each element by its tangent stiffness (or tangent
damping) about a stated position; `naturalModes` then gives frequencies, shapes,
participation and the splitting. These are small-amplitude modes about that position and
are labelled so in the results. At finite amplitude the frequencies move along the
backbone (`NONLINEAR_RESONANCE.md`).

## Not provided

Dedicated analyses of internal resonance (1:2, 1:3), of synchronization, and nonlinear
normal modes; distributed nonlinear coupling of continua (contact between finite-element
bodies); coupling energy for dissipative couplings (a damper between two coordinates
dissipates; it stores nothing). These effects appear in transients of suitable networks
but no result names or quantifies them.

## Study

    {"kind": "coupled-resonators",
     "model": {"type": "network",
               "coordinates": [{"name": "a", "mass": 1}, {"name": "b", "mass": 1}],
               "springs": [{"name": "ka", "from": "a", "stiffness": 1}, {"name": "kb", "from": "b", "stiffness": 1},
                           {"name": "kc", "from": "a", "to": "b", "stiffness": 0.02}],
               "elements": [{"kind": "polynomial-stiffness", "name": "cubic a", "from": "a", "parameters": {"cubic": 0.1}},
                            {"kind": "polynomial-stiffness", "name": "cubic b", "from": "b", "parameters": {"cubic": 0.1}}]},
     "initial": {"displacement": [0.5, 0]}, "duration": 950, "samples": 2000}

returns `series.resonatorEnergy`, `series.couplingEnergy`, `series.externalWork`,
`series.dissipated`, `transfer`, `modes` and the residuals. With the initial displacement
1.4 the same study reports `localized: true`.

Tests: `tests/core/test_energy_transfer.cpp`.
