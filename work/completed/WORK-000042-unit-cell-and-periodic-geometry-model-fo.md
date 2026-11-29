# WORK-000042: Unit-cell and periodic geometry model for engineered wave structures

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-ii-metamaterial-design-mo-req-chat-20261128-075.md
**Requirements:** RES-META-015, RES-META-016
**Decision:** ADR-000241
**Evidence:** VER-000042
**Test-Run:** 20261128T235604-3260163
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part II (2.1 to 2.4) as step 2 of its implementation order: the engineered-wave-structure description - unit cells, lattices, periodic and graded assemblies, defects, geometry as design parameters with manufacturing bounds. Material assignment (2.5) is REQ-CHAT-20261128-076.

## Implementation

- `src/core/metastructure/WaveLattice.{h,cpp}` (new): lattices (chain, square, rectangular, triangular, hexagonal, cubic, custom), cell measure, reciprocal vectors, fractional coordinates, rotations that map the lattice onto itself, JSON.
- `src/core/metastructure/UnitCell.{h,cpp}` (new): regions (circle / sphere, rectangle, ellipse, polygon, layer, ring with an opening) with roles, material references and treatments; periodic images; embedded resonators and interfaces as data; orientation; fill and void fractions; design parameters by key with units; symmetry found from the description; validation with manufacturing limits; JSON.
- `src/core/metastructure/CellAssembly.{h,cpp}` (new): finite assemblies, missing / modified / replaced cells, gradings (linear, power, table, symmetric), graded cell lengths that keep the cells tiling, placed cells, finite against infinite-approximation, a resolved form that answers which cell, region and material a point has; JSON.
- `tools/check_layering.py`: `src/core/metastructure` includes no physics domain and no coupling.
- `docs/requirements/metamaterials.md` RES-META-015, -016; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (new); status rows.

## Tests

- `tests/core/test_metastructure_model.cpp` (new, 9 tests): `WaveLattice.ReciprocalVectorsMeasuresAndRotations`; `UnitCell.RegionsPeriodicImagesAndFillFractions`, `.SymmetryIsFoundFromTheDescriptionAndNotOverstated`, `.DesignParametersWithUnitsAndRefusals`, `.ValidationFindsWhatCannotBeBuilt`, `.RoundTripsThroughJsonWithoutLoss`; `CellAssembly.FiniteArraysDefectsAndPlacedCells`, `.GradedParametersAndGradedCellDimensions`, `.ParametersAndJson`. Fill fractions are compared with the closed-form areas and volumes.

## Regression impact and documentation

- A new module that nothing else uses yet; no existing behaviour changes. The layering check gains one rule.
- Limits stated in `IMPLEMENTATION_STATUS.md`: polygons and rings in two dimensions only; the minimum-wall check covers a region against its own periodic image; a cell length varies only along its own translation.

## Traceability

REQ-CHAT-20261128-075 -> RES-META-015, RES-META-016 -> WORK-000042 -> evidence (pending)

## Transitions

- 2026-11-29T02:55:25.366560+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-11-29T05:18:14.302110+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
