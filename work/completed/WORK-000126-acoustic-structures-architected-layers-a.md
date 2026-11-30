# WORK-000126: Acoustic structures, architected layers and design comparisons of the energy harvester

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-4-2-acoustic-metamaterial-inte-req-chat-20261128-116.md
**Requirements:** RES-REH-017, RES-REH-018, RES-REH-019, RES-REH-020, RES-REH-021, RES-REH-022, RES-REH-023
**Decision:** ADR-000276
**Evidence:** VER-000133
**Test-Suites:** core
**Test-Run:** 20261130T025509-770799

## Scope

Prompt 33 stage 3 (sections 6, 6.1, 8, 8.1, 9): acoustic structures between
the incident wave and the collector, architected matter in the resonator's
layers, and conventional against engineered designs compared under one wave,
with the gain attributed to the stage that gives it.

## Implementation

- **`src/core/coupling/HarvesterStructures.{h,cpp}`** (new): the structure
  stage as a network of plane-wave two-ports of the existing acoustic models.
  - The elements: a duct (a layer of the medium), a horn (`manipulators/Horn`,
    the same Webster integration as `analyzeHorn`), a locally resonant duct
    (`manipulators/ResonatorDuct` cells, graded when they differ), and layered
    fluids.
  - The energy through it: the inflow at the mouth against the outflow at the
    end and each element's loss, computed where it occurs.
- **`src/core/manipulators/Horn.{h,cpp}`**: `hornTransferMatrix`, from the same
  integration as `analyzeHorn` (one helper, `websterStates`).
- **`src/core/coupling/HarvesterMaterials.{h,cpp}`** (new): architected
  layers.
  - **Graded:** the fraction field is a grading function of
    `matter/PropertyField`; the constants come from `matter::combine` (Voigt,
    Reuss, Hill, Hashin-Shtrikman bounds) over the sublayers.
  - **Lattice:** homogenized by its family's stiffness law, within scale
    separation.
  - `harvesterSystem` gives the system the cantilever's models solve.
  - A transducer layer cannot be architected; an unknown kind is refused
    before anything else.
- **`src/core/coupling/HarvesterComparison.{h,cpp}`** (new): designs compared
  under one incident wave, each at its own power resonance. For each design:
  - the outputs, the useful band, the mass and the peak stress;
  - the gain over the baseline factored into availability, collection,
    coupling, conversion and delivery (their product is the gain).

  Designs under another wave are refused.
- **`EnergyHarvesterResponse`**: the solution through a structure
  (`solveThroughStructure`), the structure's loss as a chain stage.
- **`EnergyHarvester`**:
  - `describeHarvester` takes the structure's mouth as the aperture (a
    baffled piston's available power);
  - the effective system for the resonator;
  - the structure kinds in the definition;
  - the stage's comment.
- **`CavityResonators`**: the neck's radiation can be left out when its mouth
  radiates into a structure rather than the free field.

## Tests

- `tests/core/test_harvester_designs.cpp`:
  - the two-ports against the acoustic models by hand (the horn's throat
    impedance, the duct's matrix exactly);
  - the energy through each structure;
  - REH-1 behind each structure, with every stage and join balanced;
  - the quarter-wave channel's near-matched absorption;
  - graded layers converging with their sublayers;
  - lattices labelled and refused outside their law;
  - the comparison's outputs, the mass by hand, the gain's factors
    multiplying to the gain;
  - another wave refused.
- `test_energy_harvester.cpp`: an unknown architecture kind is refused (a
  lattice is no longer one).
- t2 20261130T025509-770799 PASS (core 1430 cases, app/gui 199, audits, layering), with REQ-CHAT-20261128-117 and -118's code applied (ADR-000277: one t2 for three consecutive tickets).

## Regression impact and documentation

- New files. `Horn`'s refactoring keeps the `AcousticHorn` tests.
- Documentation:
  - `docs/requirements/energy_harvester.md` (RES-REH-017..023);
  - `docs/physics/ENERGY_HARVESTER.md` (the stage's section, the limits);
  - `requirements.txt`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Plane waves in a channel, with rigid lossless walls (apart from the side
  branches and the stated attenuation).
- Structures are solved in the frequency domain only.
- The grading is through the thickness only.
- The mass is the cantilevers'.

## Traceability

REQ-CHAT-20261128-116 -> RES-REH-017, RES-REH-018, RES-REH-019, RES-REH-020, RES-REH-021, RES-REH-022, RES-REH-023 -> WORK-000126 -> evidence (pending)

## Transitions

- 2026-11-30T07:15:11.505835+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-30T08:10:13.010308+00:00 active -> completed by agent-dev-20261128230417-d19bcd
