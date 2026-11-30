# Energy Accounting for Programmable Structures

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-035..037
**Decision:** ADR-000258
**Code:** `src/core/coupling/ProgrammableEnergy.h`
**Tests:** `tests/core/test_programmable_energy.cpp`
**Status:** current (stage 7 of Prompt 35)

## Boundary

Inside: the structure, its drives and switches. Outside: the electrical
supply at the drives' and switches' terminals, the heat sink, the acoustic
source and the loads (output ports, harvesting loads). Every ledger and every
economic result states it.

## Transition ledger

| Entity | Kind |
|---|---|
| `supply` | source (electrical) |
| `drive:<mechanism>` | element (electromechanical) |
| `structure` | body (mechanical): kinetic, gravitational, elastic holdings |
| `switches` | element: the stated switching energies |
| `heat` | sink (thermal) |

| Exchange | From -> to | Amount |
|---|---|---|
| `electrical:<m>` | supply -> drive | motoring power / efficiency + holding power |
| `regenerated:<m>` | drive -> supply | braking power x regeneration |
| `work:<m>` | drive -> structure | positive force x velocity |
| `braking:<m>` | structure -> drive | negative force x velocity |
| `drive loss:<m>` | drive -> heat | motoring (1/eta - 1) + braking (1 - regeneration) + holding |
| `friction`, `damping`, `impact` | structure -> heat | joint friction, connection damping, mu v^2 / 2 at engagements |
| `switching`, `switching loss` | supply -> switches -> heat | the stated switching energies |

The differencing residual of the rigid-body balance is the ledger's stated
numerical error; the framework's first-law check of the whole system closes.

## Keeping a configuration

| Mechanism | Draws |
|---|---|
| a drive whose joint is away from home and not held by an engaged rigid connection | its holding power |
| a switch whose connection is engaged (not in its first state) | its holding power |
| every actuator | its standby power |

## Operating ledger

Over an interval in one configuration of a waveguide at one frequency (steady
state): incident, reflected, transmitted per port, absorbed per resonator and
aperture, wall losses per channel (each its own mechanism, so nothing is
counted twice), and the holding and standby energy.

## Harvesting

`harvestedPower`: the configuration's lumped network along a direction under
a harmonic force on a component; the power into the load connection's damper
(standing for the electrical load) times the stated conversion efficiency.
The load as a damper is an idealization of the transducer and its electronics.

## Economics

The condition alternates between 1 and 2, each for a dwell T. Static: A
throughout. Reconfiguring: A in 1, B in 2, transitions both ways inside 2 with
no output.

    net advantage per cycle = (P_B2 - P_A2 - (h_B - h_A)) T - P_B2 (t_AB + t_BA) - E_AB - E_BA
    break-even dwell        = (E_AB + E_BA + P_B2 (t_AB + t_BA)) / (P_B2 - P_A2 - (h_B - h_A))

Reported: energy and time per transition, net energy per cycle for both
designs and over the cycles, the break-even dwell, the dwell periods that pay
one round trip, and a verdict.

## Limitations

* The rigid-body model's energy only: elastic vibration during a transition
  and the mount's ringing (a staged result) are not in the transition ledger.
* Harvesting through a lumped damper; no electrical circuit model here.
* Steady-state operating ledgers; transients of the wave field after a
  reconfiguration are not modelled.
