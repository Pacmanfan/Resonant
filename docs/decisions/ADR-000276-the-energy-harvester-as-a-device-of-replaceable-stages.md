# ADR-000276: The energy harvester as a device of replaceable stages over the Electric Bell's models

**Status:** ACCEPTED
**Date:** 2026-11-29
**Requirements:** `docs/requirements/energy_harvester.md` RES-REH-001..008
**Request:** REQ-CHAT-20261128-114 (Prompt 33, sections 1-3, 20, 21, 23 stage 1); its stages REQ-CHAT-20261128-115..122 build on this decision
**Builds on:**
- ADR-000242 (the Electric Bell as a configuration of general stages);
- ADR-000247 (one transduction system and one accounting boundary for the bell's chain);
- ADR-000233 (conversion stages in one ledger);
- ADR-000244 (adaptive resonant systems; REH-1A).

## Context

Prompt 33 asks for a resonant acoustic energy harvester, REH-1. It must be
configurable, reproducible and comparable across designs. Its stages are:
- an incident source;
- collection;
- an optional metamaterial or focusing structure;
- a mechanical resonator of an architected material;
- a piezoelectric transducer;
- a load;
- optional conditioning;
- a measurement and accounting boundary.

Each stage must be replaceable without rebuilding the device. The prompt forbids
parallel versions of what exists.

The audit (`docs/architecture/ENERGY_HARVESTER_ARCHITECTURE.md`) found that the
Electric Bell already computes most of the chain, from the prescribed source to
the load. It does so with a ledger, efficiency ratios, sweeps, revisions,
optimization, a spatial model and a visualization scene. The struck hand bell
added a Helmholtz resonator coupled two-way to the cantilever.

What is missing is the device around those models:
- a collection stage chosen independently of the resonator;
- slots for structures and architected layers;
- a control volume defined before any efficiency;
- the basis of every parameter;
- a fidelity per stage.

## Decision

1. **One device definition, `coupling/EnergyHarvester`, of nine stages.** Stages
   1, 4, 6, 7 and 8 are held as one `ElectricBellSystem`: the source and medium,
   the layered cantilever, the transducer layers and connection, and the load
   network with the rectifier into storage. Every bell solver therefore applies
   to the device unchanged, and no second model of these stages exists. Stage 2
   is the device's `collector`:
   - the bell's two mountings;
   - or a Helmholtz resonator (`manipulators/Helmholtz`) with the cantilever in
     its cavity's back wall, solved by the cavity chain of `coupling/HandBell`.

   Stages 3 (structure), 5 (layer architecture) and 9 (boundary) are the device's
   own definitions.
2. **Stages are replaced through their JSON forms.** `withHarvesterStage` writes
   one stage's form into the device's form and reads it back through the one
   validation. A replacement is therefore checked against the other stages
   exactly as a loaded device is, and a refused one leaves the original
   untouched. Kinds that are not implemented are refused by name. The JSON form
   gains kinds in later stages without changing its version.
3. **The control volume is part of the definition.**
   - The inflow surface is the aperture (the neck's mouth or the exposed face) or
     the face.
   - The capture and overall efficiencies are referred either to the available
     power of a compact aperture or to the incident power on its physical area.
   - The available power is the simple source's absorption limit, I λ²/2π in a
     wall and I λ²/4π over a housing. Efficiencies referred to it are bounded by
     one. Ratios referred to the physical area are not called efficiencies.
4. **The incident intensity is the active intensity.** p_rms² / (ρc) is reported
   beside it and is called the intensity only for a plane progressive wave.
5. **Every parameter states its basis.** The basis is assumed, literature,
   measured or derived, with its source. The reference device REH-1 states one
   for every numeric parameter, and none is measured.
6. **One fidelity vocabulary.** It is the prompt's: analytical, reduced-order,
   homogenized, spatially resolved, fully coupled, partially coupled,
   experimental, calibrated, independently validated.
   - Each stage carries a label, its coupling with the next stage, and what it
     leaves out.
   - The device as a whole is partially coupled while its source is prescribed.
   - A device without measurements is unvalidated against experiment.
7. **Devices and revisions live in the project's extension `energyHarvester`.**
   It follows the Electric Bell's workspace: revisions are never overwritten, and
   results are recomputed rather than stored.

## Consequences

- The coupled solution (REQ-CHAT-20261128-115) extends the bell's harmonic and
  transient solutions and the cavity chain. It adds no new oscillator, transducer
  or circuit model. The cavity chain's steady solution must gain a ledger.
- Acoustic structures and architected layers (REQ-CHAT-20261128-116) are new
  kinds of stages 3 and 5. Arrays (REQ-CHAT-20261128-117) are a new part of the
  definition.
- REH-1A (ADR-000244) stays base-excited. It is a different device: the adaptive
  plant's environment is a base acceleration, not the acoustic field.
- The bell's `BellFidelity` labels remain the labels of bell results. The
  harvester's vocabulary describes device results, and a bell result inside one
  keeps its own label.

## Alternatives considered

- **Extend `ElectricBellSystem` itself with a collector, structures and arrays.**
  Rejected: every bell code path (solvers, spatial model, studies, the
  demonstration) would have to handle stages that do not concern it. The bell
  stays one configuration of the general stages.
- **A new harvester model from the acoustic field to the load.** Rejected: it
  would duplicate the bell's chain, its ledger and its tests.
- **Efficiencies referred to the physical aperture only.** Rejected: a resonant
  collector takes more than I × A from the wave, so such a "capture efficiency"
  exceeds one without anything being wrong. The available power is the bound
  that physics gives.
