# ADR-000307: Programmed networks in the laboratory, calibration into new revisions, and Demo T

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-172 (Prompt 37 stage 10: sections 17, 19, 22, 23 and 25)
**Requirements:** RES-PHC-078..081 (`docs/requirements/physical_computing.md`)
**Builds on:** ADR-000259 (physical computing), ADR-000294 (programmable physical computing), ADR-000304 (the Studio's modules)

## Context

Prompt 36 (REQ-CHAT-20261128-151) brought physical computing networks into the Experimental
Laboratory: excitation signals, synthetic acquisition, the laboratory model
`computing.network-transfer`, transfer estimation and the experimental workflow. Prompt 37 asks the
same of programmable networks and adds: calibration must create new material or network revisions,
never silently modify the original models; validation only on unconsumed data; every data label kept
apart. It also asks for Demo T on PAPN-1. The audit found:

- the laboratory model, the synthetic acquisition and the workflow built their networks without the
  project's field-programmable materials, so a programmed configuration was refused by all three;
- the laboratory's parameters of a programmed device would have included the stiffness its material
  state determines (an assigned programmed parameter, which RES-PHC-054 forbids);
- applying a calibration of `computing.network-transfer` was refused ("nothing in the project holds
  the parameters"), so the estimates stayed in the calibration record;
- PAPN-1 (REQ-CHAT-20261128-171) does not exist, nor do the field-programmable computation and
  nonlinear stages (REQ-CHAT-20261128-166, -169).

## Decision

1. **The laboratory model reads the project's materials.** For a programmed configuration the
   prediction is `programmedTransfer` on the design with the trial values applied; its parameters are
   the network parameters that no material state determines and the material parameters of the
   mechanism that programs it (`material:<material>.<name>`: Young's modulus, d31, eps33^T). A
   programmed element's parameter is refused as a laboratory parameter. The synthetic acquisition and
   the workflow use the network the material state programs.
2. **Calibration applied makes new revisions beside the originals.** `calibratedComputingRevision`
   adds, for network parameters, a calibrated configuration of the same device; for material
   parameters, a calibrated copy of each material (fitted parameters with their standard errors and
   the calibration as their source), a region of it, a device made of those regions and a
   configuration of that device with the measured material states. The design becomes a new
   revision chained to the previous key; the original configuration, device and materials are left
   as they are. The laboratory's existing guarantees (kept bytes, unchanged datasets, validation only
   on unconsumed data) are unchanged.
3. **Demo T on a small programmable acoustic network, not on PAPN-1.** Two cavities joined by a
   piston whose suspension is two shunted strips is the smallest acoustic network in which a material
   state chooses the operation; it is a separate example and says so. When PAPN-1 exists, Demo T can
   move to it. A filter's signal test becomes a view (`tones`), so that measurement, decoding and the
   digital reference are shown from the result's own numbers.
4. **The milestone's status is stated, not claimed.** What section 25 asks and what is missing
   (PAPN-1, stages 166 and 169, the MCP tools of the Studio's three methods while their file is held)
   is written in the requirement, the status and the fidelity documentation.

## Consequences

- Programmed networks are measured (synthetically), identified, calibrated and validated in the
  laboratory exactly as unprogrammed ones; the repository holds no measurement of a programmed
  network, so none is imported and nothing is experimentally validated.
- A calibrated revision is a new device and configuration in the design; the user chooses it
  explicitly. The fpcm workspace gains calibrated material copies and regions.
- Demo T runs in the Demo Studio test with every other demonstration.
