# ADR-000267: Energy flow from the physics' own quantities and from the accounting, never balanced away

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-024 (Prompt 28, Part XI)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-061..064.

**Builds on:** ADR-000248, the energy accounting (`accounting/Conservation`: the report's flow
graph and balance).

## Context

Part XI asks for energy flux, intensity and the Poynting vector, system energy pathways,
multiphysics conversion and conservation. Resonant already computes energy balances in one
ledger with a report (flows, breakdown, status); a visualization that recomputed or "closed"
them would contradict the accounting.

## Decision

1. **Field energy flow from the phasors:** the time-averaged Poynting vector
   S = 1/2 Re{E x H*} and acoustic intensity I = 1/2 Re{p v*} (peak phasors; RMS stated
   otherwise), the acoustic energy density, each a derived dataset in W/m^2 or J/m^3.
2. **Pathways from the accounting report** (`energyPathway`): stages (members and outside
   entities, with domains) in columns along the transfers, bands proportional to the reported
   amounts by role, what each stage receives, passes on, stores and dissipates, and the
   report's residual and status. Visualization reads the report's JSON; it computes no energy
   and never balances a residual away.

## Consequences

- A pathway is as complete as the ledger it reads; missing exchanges show as a residual.
