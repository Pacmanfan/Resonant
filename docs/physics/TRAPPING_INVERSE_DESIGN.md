# Inverse design of trapping fields

**Status:** current (REQ-CHAT-20261130-017, Prompt 40 stage 7, RES-VMF-047..049, ADR-000293; architecture:
`docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` section 5).

| | |
|---|---|
| **Code** | `src/core/coupling/TrappingOptimization.h` (adapter `acoustic.trapping`, registered in `coupling/OptimizationRegistry`), on the designed drives of `ACOUSTIC_ASSEMBLY.md` (`designDrive`) and the assembly of stage 5 (`runAssembly`) |
| **Framework** | the optimization framework: `docs/optimization/DOMAIN_OPTIMIZATION_ADAPTERS.md` |
| **Tests** | `tests/core/test_trapping_optimization.cpp`; every number below is printed by them |

The question is **"what drive of the arrays traps the particles at the targets, and assembles them
there?"** It is asked of the existing optimization framework, through an adapter. No second optimizer is
written.

## 1. What is designed, and what never is (RES-VMF-047)

The adapter's **variables** are what the rig can set:

- `array/<i>/amplitude`: each array's element amplitude, in Pa at 1 m, up to the elements' rated drive;
- `frequency`: only where the configuration gives a frequency range.

The **element phases** are designed for the targets inside every evaluation, by `designDrive`: the
Gor'kov force balance with the buoyant weight and the eigenvalues of the trap stiffness, with an
analytic gradient and limited-memory BFGS. There are hundreds of phases, and the framework's optimizers
have no gradient, so the phases are not variables of the outer search. Each candidate is therefore a
complete drive that the arrays could be programmed with, and it is returned in the evaluation's details.

**No variable is a position.** The optimizer never places a particle or a trap:

- the `trapping.gorkov` model finds the traps in the computed field;
- the `trapping.assembly` model integrates the particles from their start through the program.

An unknown binding is not a design.

| Model | Fidelity | Computes |
|---|---|---|
| `trapping.gorkov` | analytical | the designed drive and the traps of its field at the targets (from Gor'kov's potential): position error, equilibrium offset, weakest stiffness eigenvalue, smallest holding ratio and depth, side traps within a quarter wavelength of the targets' box, peak pressure, radiated power (mutual radiation included) |
| `trapping.assembly` | reduced | the above, and the particles integrated through capture, move and hold, with the drive designed at every update (`runAssembly`): position errors at the end of the hold, the assembly time, particles placed and lost, collisions, control energy, the holding field's stiffness |

The validity of the radiation model is checked over each target and the points an eighth of a
wavelength around it, where the trapped particle moves. At the trap itself, the gradient force is only
the weight it balances.

The check (`TrappingOptimization.TheAdapterDesignsTheDriveAndNeverAssignsAPosition`) uses the template's
configuration: two expanded polystyrene beads of 1 mm at (-3, 0, 1) mm and (3, 0, -1) mm, between the
reference levitator's opposed 6 x 6 arrays at 40 kHz (1.5 Pa nominal, 3 Pa rated).

- **Variables:** only the two amplitudes are offered.
- **At 1.5 Pa:** each target holds its bead. The trap is within 0.0001 mm of its target, and the
  equilibrium offset is 0.0002 mm. The weakest stiffness is 4.28e-4 N/m and the smallest holding ratio
  24. There is no side trap. The radiated power is 2.06 W, the same as recomputed from the drive in the
  details. The drive is phase-only, at the bound amplitude. One evaluation takes 0.07 s.
- **At twice the amplitude:** the power is 3.96 times higher and the stiffness 4.24 times. Both go as
  the amplitude squared, but the phases are designed again.
- **Frequency:** it is offered only with a frequency range. At 42 kHz the traps hold, and the weakest
  stiffness is 5.68e-4 N/m.

## 2. Multiobjective runs (RES-VMF-048)

Runs use NSGA-II on any of the adapter's quantities. The position error, stability, collisions and
energy can each be objectives or constraints. The template `acoustic.trapping.amplitudes` sets up the
first trade:

- **objectives:** the least radiated power against the stiffest weakest trap;
- **variables:** both amplitudes;
- **model:** `trapping.gorkov`, with `trapping.assembly` as the validation model.

The check (`TrappingOptimization.MultiobjectiveRunsTradeTheDriveAgainstStiffnessAndAssembly`) runs the
template for 32 candidates (population 8, seed 5). The Pareto front has 18 designs:

- they run from 1.62 W (stiffness 3.59e-4 N/m, holding ratio 19) to 5.61 W (1.27e-3 N/m, holding ratio
  68);
- along the front, more power buys a stiffer weakest trap every time;
- the assembly model places both beads at both ends of the front: within 0.022 mm at 1.57 Pa and
  0.0055 mm at 2.62 Pa, with no collision.

**The assembly itself as an objective.** One bead moves from (4, 1, -2) mm to the origin, over
capture 20 ms, move 50 ms and hold 50 ms. NSGA-II minimises the assembly time against the control
energy, under the constraint that the position error is within the 0.5 mm tolerance (16 candidates).
The front:

| Amplitudes (Pa) | Assembly time | Control energy | Error at the end of the hold |
|---|---|---|---|
| 0.77, 1.17 | 80 ms | 0.117 J | 0.22 mm |
| 0.91, 1.15 | 61 ms | 0.128 J | 0.20 mm |
| 0.94, 1.16 | 60 ms | 0.134 J | 0.28 mm |
| 1.50, 1.50 | 47 ms | 0.268 J | 0.24 mm |
| 2.37, 0.80 | 44 ms | 0.370 J | 0.039 mm |

A faster assembly costs more energy. In air the bead is underdamped (the drag's response time is
80 ms), so at the end of a short hold it still oscillates in its trap, within the tolerance.

## 3. Infeasible targets and their binding limit (RES-VMF-049)

Before any search, `trappingFeasibility` checks the targets. Each violated limit is reported with the
targets it concerns, its value, its bound and a statement:

| Limit | When | Check |
|---|---|---|
| resolution | two targets closer than half the shortest wavelength the frequency can take (the spacing of a standing wave's nodes) | targets 2 mm apart: "closer than half the shortest wavelength (4.29 mm ...): one field cannot hold both" |
| region | a target less than half a wavelength in front of an array, or beside its aperture | a target 2 mm in front of the top array |
| validity | the particle outside the radiation model's validity at a frequency the problem can take | a bead of 4 mm: "k a = 1.46 exceeds 0.4" |
| trap force | the buoyant weight above the largest holding force of a trap designed at the target alone, at the elements' rated amplitude; with the amplitude it would need (the force goes as its square) | a silica bead of 1 mm, 1.5 Pa rated: "the buoyant weight 1.129e-05 N exceeds the largest holding force 8.299e-06 N ...; it would need about 1.75 Pa at 1 m"; at 3 Pa rated it is feasible |

The trap-force limit is necessary, not sufficient: several traps share one drive. The evaluation then
finds whether the shared drive holds every particle.

The adapter requires two constraints of every problem: the targets are feasible, and every target holds
its particle. So:

- no candidate for infeasible targets is reported as feasible. A sweep over the amplitudes for the
  targets 2 mm apart finds no feasible candidate and no best;
- no drive that drops a particle is reported as feasible.

## 4. Limits

- **Variables.** The phases are designed inside each evaluation, at the bound amplitudes. Per-element
  amplitudes are not variables, and only two opposed arrays are configured.
- **Model.** The model is that of stages 4b and 5:
  - free-field point sources, with no transducer directivity or crosstalk;
  - Gor'kov's force on small spheres (Level 2);
  - the radiated acoustic power, not the electrical input.
- **Cost.** The assembly model integrates the particles: it costs seconds per candidate, against
  hundredths for `trapping.gorkov`.
- **Evidence.** A design is a prediction. It has not been built or measured.
