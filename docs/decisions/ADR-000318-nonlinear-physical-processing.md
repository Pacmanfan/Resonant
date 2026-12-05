# ADR-000318: Nonlinear physical processing on the existing nonlinear dynamics, with a register of operations

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-169 (Prompt 37 stage 7: section 8)
**Requirements:** RES-PHC-088..093 (`docs/requirements/physical_computing.md`)
**Builds on:** ADR-000259 (physical computing, the nonlinear network of Prompt 36), ADR-000244 (adaptive systems: nonlinear resonance analysis), ADR-000294 (programmable physical computing), ADR-000314 (field-programmable networks)

## Context

Prompt 37 asks that nonlinear physical operations be supported only where the underlying model is
established, that nonlinear resonators, amplitude-dependent responses, coupled oscillators, threshold,
bistability, hysteresis, mode interactions and nonlinear transfer relationships be investigated, and
that each operation have a task, a physical implementation, a reference and a validation method. The
audit found:

- the nonlinear network of Prompt 36 (`coupling/ComputingNonlinear`) executes threshold and hysteretic
  memory and characterizes states, the quasi-static loop, the pulse threshold, noise, basins and chaos -
  for bistable elements only;
- the nonlinear dynamics of the adaptive systems (`oscillators/NonlinearResponse`: stepped-sine sweeps,
  jumps, hysteresis, continuation; `oscillators/Nonlinear`: the Duffing harmonic balance and backbone;
  steady states) were not reachable from physical computing;
- no record listed which nonlinear operations are offered and which are not;
- a programmed device on the nonlinear network ran through the resolved network (ADR-000304), but no
  test or document showed a material state changing a nonlinear operation.

## Decision

1. **One characterization module on the existing dynamics.** `coupling/ComputingNonlinearResponse`
   characterizes a nonlinear configuration with the sweeps, the harmonic balance, steady states and the
   Lyapunov exponent; it adds no solver. The request kind `nonlinear-response` runs it (on the resolved
   network of a programmed design), offered by the Studio's module E.
2. **The harmonic balance is the reference only where it is established**: one coordinate with a cubic
   spring. Elsewhere the sweeps are reported against the network linearized about its rest state.
3. **A register of nonlinear operations** states implemented, characterized and unsupported operations
   with their task, implementation, reference and validation or the reason. Only threshold and
   hysteretic memory are operations; the amplitude-dependent response and the nonlinear transfer are
   characterized, not offered (their result depends on the history); mixing, logic, reservoir or
   chaotic computing and stochastic resonance are unsupported and say why.
4. **Nonlinear programmable processing through the existing material chain.** Shunted strips in parallel
   with a snap-through element are a programmable linear spring of the nonlinear network; the material
   state changes its switching force, verified against the closed form.

## Consequences

- Prompt 37's nonlinear criterion is met for the operations whose models are established; the register
  keeps unsupported ones from being presented as capabilities.
- Characterizations are time integrations: a request takes seconds and runs as a job when long.
- Internal resonances, nonlinear normal modes and isolated branches are not analysed (stated).
