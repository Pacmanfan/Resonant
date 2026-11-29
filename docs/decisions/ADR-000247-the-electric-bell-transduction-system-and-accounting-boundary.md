# ADR-000247: One transduction system and one accounting boundary for the Electric Bell's chain

**Status:** ACCEPTED
**Date:** 2026-11-28
**Requirements:** `docs/requirements/electric_bell.md` RES-BELL-011..015
**Request:** REQ-CHAT-20261128-062 (Prompt 30, Parts III.4, III.5, IV); the accounting of RES-BELL-014, -015 is verified by REQ-CHAT-20261128-063
**Builds on:**
- ADR-000242 (the Electric Bell as a configuration of general stages);
- ADR-000233 (conversion stages in one ledger);
- ADR-000226 (unified energy accounting).

## Context

After REQ-CHAT-20261128-058..061 the chain's parts exist separately: the
source's field and the load on the face, the resonator's modes, the
piezoelectric constants, the load network. The request asks for:
- the coupled solution, two-way, in the frequency domain and in time;
- a coupling interface that later mechanisms can reuse (electromagnetic
  generators, magnetostrictive transducers and others);
- model fidelity labels, convergence checks and energy-balance monitoring;
- an energy accounting that does not count internal transfers twice.

The existing coupled engine exchanges fields between layered slabs,
cavities and lumped thermal bodies. It has no acoustic participant and no
circuit, and its participants are not modal oscillators.

## Decision

1. **A linear transduction system in `src/core/conversion`.**
   - M q̈ + D q̇ + K q + G e = f, E ė + A e = Gᵀ q̇, with the damping split
     into structural and radiated, the electrical loss into useful and
     other.
   - Piezoelectric transducers (e = voltage) and moving-coil generators
     (e = current) are built from it. The module includes no physics domain:
     it is matrices and energy.
   - The module is not a second coupled engine. It solves one class of
     lumped problems that the engine's field participants do not cover.
2. **Three solutions of the same system.**
   - A direct harmonic solve with its residual checked.
   - A fourth-order Runge-Kutta transient with the energy integrals carried
     by the same rule, and an optional nonlinear port (the rectifier).
   - A partitioned iteration between structure and circuit, as an
     independent formulation and as the coupling-convergence check.
3. **The bell's chain in `src/core/coupling/ElectricBellResponse`.**
   - It assembles the system from the acoustic load, the modes, the
     transducer and the circuit, at reduced-order or modal fidelity.
   - A spatially resolved solution of the whole chain is refused until one
     exists.
4. **One accounting boundary.**
   - The control volume is the resonator with its transducer and circuit.
     Its input is the work of the blocked pressure on the moving face.
   - The source's own power and the sound passing by are outside the
     boundary and are reported as references.
   - The chain uses the existing `ConversionStage` and ledger. The
     piezoelectric transfer joins two stages and is in neither the input nor
     the output of the whole.
5. **Ratios carry their definition.**
   - Each efficiency has a numerator, denominator, interval and boundary.
     The capture ratio is marked as not bounded by one.
6. **A failed balance is a failed verification.**
   - A result outside its tolerance is returned with `verified = false` and
     a warning. Nothing is renormalized. A harmonic solve above its residual
     tolerance and a diverging partitioned iteration are refused.

## Consequences

- A further linear transducer needs its matrices only.
- The radiation resistance is frequency dependent; a transient evaluates it
  at the source's centre frequency (narrow band), which is stated.
- The stage id of the load is `electrical-load`: the ledger reserves `load`
  for its own sink.
- The chain is not a participant pair of the coupled engine; the catalog
  keeps `acoustic.pressure-to-structure` as external.

## Alternatives rejected

- **Extending the coupled engine with an acoustic participant and a circuit
  participant.** The engine exchanges fields on grids between partitioned
  solvers; a modal resonator with a circuit is a small monolithic system,
  and a partitioned solution of it diverges at resonance for strong
  coupling, as the tests show.
- **Counting the incident intensity times the face area as the input.** A
  resonant absorber collects more than that, so the "efficiency" would
  exceed one.
- **Normalizing the energy terms so that they close.** It would hide the
  error the balance is there to show.
