# WORK-000219: The laboratory importer recognises every declared quantity by its name and refuses an unknown one

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-04-the-laboratory-importer-record-req-chat-20261204-003.md
**Requirements:** RES-LAB-003, RES-LAB-019
**Evidence:** VER-000219
**Test-Suites:** core
**Test-Run:** 20261204T032712-367992

## Scope

The laboratory importer recognises every declared quantity by its name and refuses an unknown one.

Root cause: the importer read a declared quantity (`# quantity:`, `# axis quantity:`, a JSON
scalar's `quantity`) with `experiments::quantityFromString`, which accepts only the framework's
exact record names (`s-parameter`). Hand-written files state the enumerator's identifier
(`ScatteringParameter`, `Voltage`, `Displacement`), which was not recognised; the importer then
asked `byName()` (column-name keywords such as s11 or reflection: not "real") and finally took
the first quantity whose dimension fits the unit. For `[1]` that is strain, so example d's S11
files were stored as strain [m/m] and a response comparison with `em.layered-reflection`
(s-parameter [1]) was refused. Calibration and validation compare values, so they hid it. The
same fallback stored example f's "Dimensionless" scalar as strain and reported "state it in the
metadata" for files that did state their axis quantity.

## Implementation

- `src/core/experiments/ExperimentTypes.h/.cpp`: the quantity table gains each quantity's
  identifier; `quantityFromName` recognises a quantity by its canonical name or identifier, in
  any letter case, with or without spaces, hyphens and underscores; `quantityIdentifier`,
  `allQuantities`; a static_assert keeps the table complete and in the enumeration's order.
  `quantityFromString` (the framework's own records) stays exact.
- `src/core/laboratory/LabImport.cpp/.h`: `declaredQuantity` reads a declared quantity or
  `<quantity> per <quantity>`; an unknown declared quantity is an `unknown-quantity` error naming
  it and listing the known names (the import is refused unless partial acceptance is asked
  for); a declared quantity the unit does not fit is a `quantity-mismatch` warning saying what
  was taken; `byName()` recognises every quantity's own name before its keywords; an `FS` column
  is digital full scale, and a declared full-scale reading no longer reaches an assertion on the
  unparseable FS unit.
- Audit of every example data file and every test input that declares a quantity (before and
  after, by importing each file): no file is newly refused or changes kind; only d-s11,
  d-s11-repeat (strain -> s-parameter) and f-energy's scalar (strain -> dimensionless) change
  quantity, and the "state it in the metadata" notes go from files that stated it. No example or
  test relied on the fallback; Demo G (another track) is not edited.

## Tests

- `LaboratoryImport.EveryDeclaredQuantityIsRecognisedByItsNameAndAnUnknownOneIsRefused`: every
  quantity by name, identifier, spaced and upper-case spelling, and through the importer in its
  SI unit; the S11 header; unknown declared quantities (metadata, axis, JSON scalar) refused with
  the reason, kept only with partial acceptance; a declared ratio; a mismatch warning; columns
  named by a quantity.
- `LaboratoryExamples.TheDielectricReflectionIsComparedWithTheLayeredModel` (regression): example
  d's S11 files import as s-parameter [1]; the response comparison with `em.layered-reflection`
  runs on all 201 points, consistent within the stated uncertainty for the generating
  parameters (4.2, 0.02) and inconsistent for the data sheet's (4.0, 0.01). On the old importer
  it fails with "cannot compare strain [m/m] with s-parameter [1]: the quantities differ".

## Regression impact and documentation

- Affects every laboratory import (CSV, TSV, JSON) that declares a quantity; the 92 laboratory
  and experiment tests pass on the change. Files with an unknown declared quantity are now
  refused (by design); none exists among the examples or tests.
- Documentation: RES-LAB-003 (`docs/requirements/laboratory.md`), `docs/experiments/DATA_IMPORT.md`
  (the rule and the two issue codes), the Laboratory help page.

## Traceability

REQ-CHAT-20261204-003 -> RES-LAB-003, RES-LAB-019 -> WORK-000219 -> evidence (pending)

## Transitions

- 2026-12-04T08:14:57.897020+00:00 created in active by agent-dev-20261204030947-684d5f
- 2026-12-04T08:50:00.534342+00:00 active -> completed by agent-dev-20261204030947-684d5f
