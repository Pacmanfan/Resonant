# ADR-000302: Digital reference, benchmarking and numerical integrity of programmable physical computing

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-168 (Prompt 37 stage 6: sections 13, 14 and 21)
**Requirements:** RES-PHC-069..071; RES-PHC-025, -029, -030 amended (`docs/requirements/physical_computing.md`)
**Builds on:** ADR-000259 (physical computing), ADR-000294 (programmable physical computing)

## Context

Prompt 36 (REQ-CHAT-20261128-147) built the benchmark: the four references, the error metrics,
noise through the readout, Monte Carlo tolerances, environmental drift, distinguishable levels and
cost inside a stated boundary. Prompt 37's stage 6 asks for the same of programmable computing and
adds numerical integrity. The audit found:

- the references were named, but their provenance (what computes or holds each) was not recorded,
  and the design's declared references were validated but never reported;
- a digital comparison was made whenever the physical boundary had no missing figure - including an
  empty boundary, so a passive network's energy alone could be compared with a complete digital
  system, against the methodology's own rule;
- the benchmark had no path for programmed (material-state) devices;
- no explicit numerical-integrity checks existed (the full-wave grid study and the RAPN-1 study's
  checks were the nearest), and the fidelity vocabularies of several modules were not related.

## Decision

1. **Extend the benchmark, do not duplicate it.** `runBenchmark` gains the references' provenance,
   the output's dynamic range, an optional integrity section and an overload taking the materials'
   workspace for programmed devices (resolved first by `resolveMaterialConfiguration`).
2. **Equivalent boundaries or no comparison.** The digital system's figures state the components
   they cover; the comparison is made only when the physical boundary is complete and covers the
   same components besides the computing element on each side. A physical boundary that counts the
   passive network alone is never compared. The comparison gives ratios of stated figures, never a
   verdict. (The existing test's digital figures gained their boundary.)
3. **Numerical integrity as its own module.** `coupling/ComputingIntegrity` checks a configuration's
   model with the existing solvers - the time integrator against the phasor solution, the modes,
   the power balance, the FDTD dispersion relation - and reports each of section 21's twelve checks
   as verified, failed, assumed, not applicable or not evaluated, with the reason; it is the request
   kind `integrity`. It adds no solver.
4. **One label.** `fidelityLabel` writes a computation record's class, data label and model fidelity
   the same way everywhere; the other modules' fidelity words are mapped in
   `FIDELITY_AND_LIMITATIONS.md`, not changed.
5. **Claims follow the record.** The integrity states that a computed result is not a measurement,
   that a linear model validates no nonlinear operation, that a reduced-order model lists its
   omissions and that only realizable material configurations exist.

## Consequences

- No experimental reference exists for any operation today; every benchmark says so and none is
  invented.
- Benchmarks that relied on an unstated digital boundary no longer compare; they say why.
- Programmed devices are benchmarked through the core function; the service's requests carry no
  materials' workspace yet, so a programmed configuration requested there is refused with the reason.
