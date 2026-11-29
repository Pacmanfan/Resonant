# WORK-000064: The Electric Bell: the electrical load network

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-3-3-electrical-circuit-couplin-req-chat-20261128-061.md
**Requirements:** RES-BELL-010
**Decision:** ADR-000242
**Evidence:** VER-000063
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T064707-2532610

## Scope

Prompt 30 (the Electric Bell), step 5 of 17: Part III.3, the electrical
load and its coupling to the transducer's terminals.

## Implementation

- **`src/core/conversion/LoadCircuit.{h,cpp}`** (new): open circuit, short
  circuit, a resistor, a capacitor, both in parallel, and a diode bridge
  into a storage capacitor.
  - Frequency domain: admittance, voltage across a current source with its
    capacitance, current, charge, average, peak and reactive power, stored
    energy.
  - Time domain: the port's rates, the rectifier's switching between
    blocked and conducting states, the stored energy, and a simulation of a
    load driven by a prescribed current with its energy balance.
- **`src/core/coupling/ElectricBell.{h,cpp}`:** `bellCircuit`, the
  definition's circuit as that load.

## Tests

- `tests/core/test_load_circuit.cpp` (new), three cases: the admittances and
  the matched resistor; the RC charging curve with its energy balance; the
  classical rectified voltage with and without a diode drop.
- `tests/core/test_electric_bell.cpp`: the definition's circuit kind by
  kind; the reference's voltage divider.
- `tests/core/test_reference_results.cpp`: the registry entry
  `conversion.load-circuit`.
- The t2 run is linked below.

## Regression impact and documentation

- New files; no existing model changes.
- `docs/physics/ELECTRIC_BELL.md` ("The electrical load"),
  `docs/verification/REFERENCE_RESULTS.md`, `IMPLEMENTATION_STATUS.md`, the
  requirement manifest.

## Limitations

- Ideal elements; a constant diode drop.
- No inductive load, diode capacitance or lead resistance.
- The rectifier's switching is resolved to one time step.
- The coupled solution with the structure is REQ-CHAT-20261128-062.

## Traceability

REQ-CHAT-20261128-061 -> RES-BELL-010 -> WORK-000064 -> evidence (pending)

## Transitions

- 2026-11-29T10:49:57.277286+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T11:59:44.457130+00:00 active -> completed by agent-dev-20261128212938-380e63
