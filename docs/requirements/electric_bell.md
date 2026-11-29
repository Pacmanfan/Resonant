# The Electric Bell — coupled acoustic, mechanical, piezoelectric and electrical conversion

**Owner of:** `RES-BELL-001..003`
**Source:** REQ-CHAT-20261128-057 (Prompt 30, "The Electric Bell"; its parts are REQ-CHAT-20261128-058..073)
**Refines:** `energy_conversion.md` (RES-CONV-001 stages and ledgers, RES-CONV-002 piezoelectric continua, RES-CONV-006 the duct chain), `architected_matter.md` RES-FAM-012 (the lumped cantilever), `coupled_engine.md` RES-CEME-013 (coupling models)
**Decisions:** ADR-000242
**Documents:** `docs/physics/ELECTRIC_BELL.md`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

The Electric Bell follows energy along one path:

acoustic source → acoustic field → mechanical resonator → piezoelectric
transducer → electrical circuit → useful electrical output.

It extends the existing conversion stages, ledger, piezoelectric models and
coupling catalog. It adds no second ledger and no separate multiphysics
framework.

### RES-BELL-001 — The audit before the model

Before anything is implemented, an architecture report states, from the code:
- the physical models, couplings, geometry representations, material
  properties, accounting interfaces and visualization data sources that
  exist and are reused;
- the models and couplings that are missing;
- the numerical limitations of what exists;
- the prerequisite milestones that are incomplete, and the compatible
  foundation each later step may add.

The report is `docs/physics/ELECTRIC_BELL.md`, "Audit". A later step that
finds the report wrong corrects it.
*Verification:* review; `DemoScenarios.*` keeps the scenario's readiness in
step with the catalogs.

### RES-BELL-002 — A parameterized system

The system is one definition holding every part in SI units:
1. the acoustic source: model (monopole, dipole, plane wave), waveform
   (harmonic, tone burst, sweep), frequency, amplitude, phase, duration,
   position and direction;
2. the propagation region: the fluid's density, speed of sound, attenuation
   and ambient pressure, with air as the reference;
3. the mechanical resonator: a layered cantilever with its dimensions, each
   layer's thickness, modulus, Poisson ratio, density and loss factor, a tip
   mass and a damping ratio;
4. its mounting: a rigid baffle or a small sealed housing, which decides the
   pressure its face meets;
5. the piezoelectric transducer layers: d31, permittivity and poling;
6. their electrodes: the span along the length;
7. the connection of two layers: series or parallel;
8. the load: open, short, resistive, capacitive, resistive-capacitive;
9. optionally a rectifier with a storage capacitor.

The definition has one JSON form that it survives unchanged. Every numeric
parameter is read and changed by its path, and a change returns a new
definition: geometry and physical parameters change without rewriting the
model.

What the models cannot represent is refused with the reason:
- a source whose own dynamics would be modelled (the source is prescribed,
  and the definition says so);
- a resonator open to the sound on both faces;
- a source behind the shielded face or nearer than the resonator is long;
- a beam too thick for bending theory;
- incomplete circuits and unknown models.
*Verification:* `ElectricBell.TheReferenceSystemIsValidAndSurvivesItsJsonForm`, `-ParametersAreReadAndChangedByPath`, `-WhatTheModelsCannotRepresentIsRefused`.

### RES-BELL-003 — A reference configuration and its fidelity label

A reference configuration exists that is simple enough to check by hand:
a monopole in air, half a metre in front of a baffled brass / PZT-5A
unimorph cantilever driving a resistor. Its drive frequency is the
unimorph's short-circuit resonance and its load is matched to the
transducer's capacitance; both follow from the definition.

From the definition alone the system reports the resonator's lumped
properties (mass, stiffness, damping, coupling, capacitance, short- and
open-circuit frequencies), its areas, the acoustic geometry, its
assumptions and the pathways outside its accounting boundary.

Every result names its model fidelity: reduced-order, modal, spatially
resolved, or fully coupled spatial multiphysics. Each of the first three
states what it does not solve. The last is used only when every domain and
every coupling is resolved in space.
*Verification:* `ElectricBell.TheReferenceResonatorMatchesTheBeamClosedForm`, `-TheFidelityLabelsAreDistinctAndOnlyTheLastClaimsEverything`.
