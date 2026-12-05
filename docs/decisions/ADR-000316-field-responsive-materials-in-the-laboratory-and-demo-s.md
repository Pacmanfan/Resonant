# ADR-000316: Field-responsive materials in the laboratory, calibrated material copies, and Demo S

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-162 (the second Prompt 36, stage 10: sections 16, 18, 20, 21 and 23)
**Requirements:** RES-FPCM-037..041 (`docs/requirements/fpcm.md`)
**Builds on:** ADR-000227 (the laboratory), ADR-000279 (field-programmable materials), ADR-000307 (programmed networks in the laboratory), ADR-000312 (the studio)

## Context

The field-programmable materials (RES-FPCM-001..036) said that their calibration status is "set by the
laboratory", but no laboratory model predicted a field-responsive material, nothing set the status, and
the studio's `setMaterial` could write any calibration profile. The request asks for characterization
(voltage- and frequency-dependent response, hysteresis, switching time, cycling, temperature),
calibration into new revisions, independent validation, uncertainty, imports, synthetic examples where
no samples exist (never claimed as validation), Demo S on the existing Demo Studio, the tests of
section 20, the documents of section 21 and the completion criteria of section 23. The audit found the
laboratory's import, comparison, calibration and validation reusable unchanged, ADR-000307's calibrated
material copies for programmed networks, and no Demo Studio action for the studio.

## Decision

1. **Three laboratory models, not a second laboratory.** `fpcm.induced-strain`, `fpcm.shunt-response`
   and `fpcm.switching` predict from the implemented mechanisms and the first-order law; their only
   parameters are the material's constants (`material:<id>.<name>`), never a shunt state's stiffness.
   A model link kind `field-responsive-material` makes a study stale when the material changes.
2. **What the mechanisms do not model is characterized, not modelled.** A loop, cycling drift and a
   temperature coefficient are measured against the linear, ageless, temperature-independent
   mechanisms and reported with the model's error; no hysteresis, ageing or temperature law is added
   (none is validated) and no model changes.
3. **Calibration makes a calibrated copy of the material.** As ADR-000307 does for programmed networks:
   `<material>-cal-<id>` with fitted parameters and its calibration profile, the original untouched.
   The copy is `validated` only by a passed validation on independent, non-synthetic data; the status
   is derived from the laboratory's records at application, so it cannot be claimed by hand, and the
   studio's `setMaterial` refuses any change to a calibration profile.
4. **Synthetic files are files.** Without samples or test equipment the studio writes labelled synthetic
   files that the laboratory imports like any other, so the same path serves a real measurement later.
5. **Demo S drives the studio itself.** Two Demo Studio actions (`run` `fpcm.evaluate`, `show` panel
   `fpcm` with a section or a dataset) call the studio's own evaluations and edits through the service;
   the control field, the state and the wave field are layers of the one visualization workspace.

## Consequences

- Field-responsive materials can be compared, calibrated and validated today against imported
  measurements; the repository holds none, so nothing is experimentally validated and the documents say so.
- The laboratory has three more models (its model count rises from 20 to 23) and one more link kind.
- Linked side-by-side views, a hysteresis or temperature law, and the MCP tool rows of the studio remain
  future work, stated in `docs/fpcm/FIDELITY_AND_LIMITATIONS.md`.
