# WORK-000171: Grains on a vibrating plate: Chladni patterns from the computed deflection

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-30-grains-on-a-vibrating-plate-pr-req-chat-20261130-010.md
**Requirements:** RES-VMF-015, RES-VMF-016, RES-VMF-017, RES-VMF-018, RES-VMF-019
**Decision:** ADR-000293
**Evidence:** VER-000174
**Test-Run:** 20261202T113744-3694662, 20261202T112345-3537188

## Scope

Prompt 40 stage 2b (REQ-CHAT-20261130-010, part of REQ-CHAT-20261129-004): Chladni patterns - grains moved by the computed plate deflection with a Level 2 hop-diffusion model, the plate-grain ledger and the grains as a particle dataset.

## Implementation

- `coupling/ChladniPlate` (new): the plate's harmonic response (target peak acceleration or force), the deflection on a grid from the elements' interpolation, the grain transport (reproducible generator, hops, rim or free edges), frames with collected (nodal band), at-rest and grain power, the ledger with the one-way coupling error, validity notes, `chladniGrains` (ParticleDataset, representation grain).
- Docs: `docs/physics/CHLADNI_PATTERNS.md` (new), RES-VMF-015..019, registry entry `coupling.chladni`, `REFERENCE_RESULTS.md`, status rows, architecture status.

## Tests

- `tests/core/test_chladni.cpp` (11 tests): no motion below one g, ballistic hop formulae and free diffusion, the Ito stationary density 1/D, progressive emergence on an analytical mode, seed reproducibility and edges, grains on the computed (2,1) nodal line (97.8 % in the band, 1.7 mm), energy balance and coupling error (heavy grains flagged), outline dependence, reorganization, the dataset, refusals.

## Regression impact and documentation

- A new module in coupling, read by nothing else yet (the studio and Demo W are stages 8 and 9).

## Traceability

REQ-CHAT-20261130-010 -> RES-VMF-015, RES-VMF-016, RES-VMF-017, RES-VMF-018, RES-VMF-019 -> WORK-000171 -> VER-000174

## Transitions

- 2026-12-01T00:05:12.232662+00:00 created in active by agent-dev-20261130145216-3b60d4
- 2026-12-02T16:40:12.146535+00:00 active -> completed by agent-dev-20261130145216-3b60d4
