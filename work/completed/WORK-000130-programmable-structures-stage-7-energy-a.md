# WORK-000130: Programmable structures stage 7: energy accounting of reconfiguration

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-14-energy-accounting-for-progr-req-chat-20261128-139.md
**Requirements:** RES-PGM-035, RES-PGM-036, RES-PGM-037
**Decision:** ADR-000258
**Evidence:** VER-000145
**Test-Suites:** core, layering, audits
**Test-Run:** 20261130T034938-1314240

## Scope

REQ-CHAT-20261128-139, stage 7 of 10 of Prompt 35: energy accounting of programmable structures
(section 14): the transition's ledger in the unified accounting framework, the cost of keeping a
configuration, operating ledgers of a waveguide, harvesting configurations and the economics of
reconfiguring.

## Implementation

- `src/core/coupling/ProgrammableEnergy.{h,cpp}`: the transition ledger with its boundary (supply,
  drives, switches, heat sink, loads; kinetic, gravitational and elastic energy before and after;
  the residual), checked by accounting::evaluate; the holding and standby cost of a state; the
  operating ledger of a waveguide configuration (incident, reflected, transmitted per port,
  absorbed by resonators, apertures and walls, holding and standby); harvested power of a load
  connection; reconfiguration economics against staying (net energy per cycle, break-even dwell).
- Description: a compliant connection state may be a pure dashpot (a load).

## Tests

- Core: `ProgrammableEnergy.*` (4 cases: the transition ledger's first law with friction F_c d and
  the stated switching energy; holding costs of latched and held states; the waveguide's operating
  ledger; a reconfigurable harvester judged on net useful energy).
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- New coupling module; a relaxed design rule (a compliant state needs a stiffness or a damping).
- Documentation: RES-PGM-035..037, `docs/programmable/RECONFIGURATION_ENERGY.md`,
  `docs/requirements/requirements.txt`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Stated actuator powers; the harvester's conversion is a stated efficiency on a damper; no
  thermal model of the losses.

## Traceability

REQ-CHAT-20261128-139 -> RES-PGM-035, RES-PGM-036, RES-PGM-037 -> WORK-000130 -> evidence (pending)

## Transitions

- 2026-11-30T07:26:41.462381+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-30T08:59:04.963709+00:00 active -> completed by agent-dev-20261129104852-c8369e
