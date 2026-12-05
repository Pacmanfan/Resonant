# Numerical Integrity of Physical Computation

**Status:** current (REQ-CHAT-20261128-168, RES-PHC-069..071, ADR-000302). Prompt 37, section 21.
Code: `src/core/coupling/ComputingIntegrity.h`. Requirements: `docs/requirements/physical_computing.md`.

Every result of physical computing comes from a model. `checkNumericalIntegrity` checks the model
of one configuration and reports, for each check, what it computed, its value, its limit and its
status. The request kind `integrity` runs it through the service, the automation API, MCP and the
Physical Computing Studio; a benchmark adds it for each of its configurations when asked
(`"integrity": true`).

## Statuses

| Status | Meaning |
|---|---|
| verified | computed, and within the stated limit |
| failed | computed, and outside the limit: the result is not to be trusted there |
| assumed | the model's stated assumption, not checked by a computation (the free field's absence of walls) |
| not-applicable | the model has nothing to check here, and the reason is given |
| not-evaluated | the check could not be computed, and the reason is given |

Nothing is reported verified that was not computed.

## The checks

| Check | Lumped networks (mechanical, Helmholtz) | Free field | FDTD | Limit |
|---|---|---|---|---|
| solver convergence | a tone at the first input integrated by RK4 at 1/200 of the shortest period and at half that step: the change of the steady amplitude | not applicable (a closed form) | not applicable here (the full-wave check states its grid study) | 1e-6 relative |
| time-step stability | omega_max dt against 2.785, RK4's limit on the imaginary axis | not applicable | not applicable here | half the limit |
| frequency resolution | the analysis grid's largest spacing against the narrowest half-power bandwidth (decay / pi) | not applicable | not applicable | 3 points per bandwidth |
| boundary condition | mechanical: not applicable; Helmholtz: k D at the highest frequency, D the largest cavity (cube root of its volume) or neck | assumed: no reflecting surface | assumed: absorbing boundaries, their residual reflection not quantified here | k D 0.5 |
| mesh discretization | not applicable | not applicable | cells per wavelength at the highest frequency | 10 |
| numerical dispersion | not applicable | not applicable | the Yee scheme's axial phase-velocity error at that resolution (Courant number 0.95 / sqrt 3) | 1 % |
| energy conservation | the harmonic power balance and the integrated ledger's residual | not applicable (its radiated power is the supplied power by construction) | not evaluated here (the full-wave check) | 1e-6 |
| phase accuracy | the steady tone in time against the frequency-domain phasor of the same (frozen-resistance) network | not applicable | not applicable here | 1e-3 rad and 1e-3 in amplitude |
| coupling stability | no growing mode, the stiffness matrix positive semidefinite | not applicable | not applicable | - |
| transient settling | ln(1 / tolerance) / the slowest decay rate; an undamped mode never settles | not applicable | not applicable | stated |
| sampling and aliasing | the highest frequency the model carries (its modes and the analysis) against half the sample rate (the request's, or the device's readouts') | the same | the same | below 1 |
| material-state validity | a programmed configuration: resolved stage by stage; its quasi-static strips' highest frequency against their first longitudinal resonance | - | - | one third |

The time-domain checks need a settled steady tone: a network with an undamped or a growing mode,
or one whose slowest mode needs more than the check's duration (60 s by default) to settle, is not
evaluated there, and the reason is given.

## Claims a record permits

The integrity states, for the configuration's computation record:

- **computed, not measured** - the record's class and label say computed; a computed transfer
  function is never presented as a measured one;
- **linear, not a validation of nonlinear operation** - a linear model represents linear operation
  only; nonlinear operations are refused by the linear backends (RES-PHC-031), never approximated;
- **omitted effects disclosed** - a reduced-order model lists what it omits
  (`FIDELITY_AND_LIMITATIONS.md`);
- **realizable material configuration** - a programmed configuration exists only when every
  material state was resolved by an implemented mechanism of a current material revision; one its
  materials cannot produce is refused before any result exists;
- **record valid** - the record claims only what its class allows (RES-PHC-004).

## One fidelity label

`fidelityLabel(record)` gives the same label wherever a record is shown: its computation class, its
data label and, where a model computed it, the model's fidelity - for example "reduced-order
computation; simulated data; model fidelity ReducedOrder". Other modules keep their own fidelity
words for their own purposes; how they map onto the computing classes is in
`FIDELITY_AND_LIMITATIONS.md`.

## Limitations

- The checks examine the model at one tone and one grid; they do not prove a result correct at
  every operating point.
- The FDTD's energy balance and grid convergence are the full-wave check's (`RAPN_1_FULL_WAVE.md`,
  two cell sizes), not repeated here.
- Nothing here is a measurement: the checks are of numerical models.
