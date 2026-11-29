# WORK-000060: The Electric Bell: the piezoelectric constitutive model, tabulated ceramics and electrodes

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-2-4-piezoelectric-transducer-i-req-chat-20261128-060.md
**Requirements:** RES-BELL-009
**Decision:** ADR-000242
**Evidence:** VER-000061
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T053034-1926248

## Scope

Prompt 30 (the Electric Bell), step 4 of 17: Parts II.4 (the piezoelectric
transducer's constitutive model) and II.5 (the electrode configuration).

## Implementation

- **`src/core/mechanics/PiezoelectricMaterials.{h,cpp}`** (new).
  - A catalog of ceramics as full stress-charge tensors with provenance:
    PZT-5A (the existing constants), PZT-5H and PZT-4 converted from their
    strain-charge data by the existing conversion.
  - `beamReduction`: the uniaxial reduction of a bending layer
    (1/s11E, d31/s11E, eps33T - d31^2/s11E, k31^2); refused for a material
    that is not transversely isotropic about its poling axis.
- **`src/core/coupling/ElectricBell.{h,cpp}`:** `withTransducerMaterial`, a
  copy whose transducer and layer take their constants from the catalog.

## Tests

- `tests/core/test_piezo_materials.cpp` (new), six cases:
  - the converted tensors against the separately published stress-charge
    tables of the same ceramics, and the tensor's orientation;
  - the two constitutive forms on an arbitrary strain and field;
  - the reduction against a condensation of the stress-free strains written
    out in the test;
  - the transducer's constants from the chosen material;
  - reciprocity of the direct and converse effects; open against short
    circuit with the energy of both states;
  - poling and connection of a bimorph: adding and cancelling.
- The t2 run is linked below.

## Regression impact and documentation

- New files and one new function; no existing model changes.
- `docs/physics/ELECTRIC_BELL.md` ("The piezoelectric transducer"),
  `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- Linear piezoelectricity without dielectric or piezoelectric loss.
- A narrow beam: no plane-strain reduction for a wide layer.
- Handbook constants; batches differ by 10-20 %.

## Traceability

REQ-CHAT-20261128-060 -> RES-BELL-009 -> WORK-000060 -> evidence (pending)

## Transitions

- 2026-11-29T09:51:19.989393+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T10:42:42.433062+00:00 active -> completed by agent-dev-20261128212938-380e63
