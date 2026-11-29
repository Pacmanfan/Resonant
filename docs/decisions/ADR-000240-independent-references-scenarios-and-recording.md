# ADR-000240: Independent references, flagship scenarios and recording infrastructure

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-011 (Prompt 27, Parts VIII.3, XI and XII)
**Requirements:**
- `docs/requirements/release_readiness.md` RES-REL-006, RES-REL-007;
- `docs/requirements/automation.md` RES-DEMO-011, RES-DEMO-012.

**Builds on:**
- ADR-000229 (the milestone's audit and phase plan);
- ADR-000215 (the demonstration system);
- ADR-000235 (one dispatch path).

## Context

**Part VIII.3** asks for:
- wider test coverage;
- at least one independently calculated reference result for every solver;
- conservation and dimensional-consistency checks.

**Part XI** asks for:
- reusable scenarios for three flagship demonstrations (an electric bell, an
  energy-focusing metamaterial, a resonant pendulum). They must support
  reproducible set-up, controlled excitation, observable quantities, exports,
  screenshots, traces and video, and keep application output apart from
  post-production;
- no synthetic data passed off as measurements;
- no stage with missing physics shown as if it worked.

**Part XII** asks every capability to be classified in five categories, and
never to describe architectural preparation as completed functionality.

**The audit found:**
- Most solvers had independent references, but nothing kept it that way: a new
  solver could arrive without one.
- Seven entries had none:
  - the through-thickness electrical analysis, which was only checked to be
    positive;
  - two RVE derivations, of electrical conductivity and of static permittivity;
  - the damage law, compared only with its own function;
  - the magnetostrictive harvester's response, checked only by its power
    balance;
  - two delegating laboratory models.
- Declared units were never checked. One, "Ohm", could not be parsed.
- The demonstration system was missing:
  - the fixed-rate frames, run-folder exports and captions that the readiness
    audit had asked for;
  - scenario files that could be checked.

## Decision

1. **A registry of independent references.** It lives in
   `tests/core/test_reference_results.cpp`.
   - Each solver, analysis, model and coupling the application offers names
     one test and the kind of its reference:
     - closed form;
     - published benchmark;
     - independent implementation;
     - delegates (a laboratory model passing a solver through);
     - record (reads a stored value);
     - none, allowed only for an experimental coupling.
   - The test reads the live catalogs. A new entry without a reference fails,
     and so does a registered test missing from the binary.
   - The seven missing references are added. The harvester's is an RK4
     integration of its equations compared with the phasor solution; the
     others are closed forms.
   - `docs/verification/REFERENCE_RESULTS.md` is generated from the registry.
2. **Dimensional consistency and conservation.**
   - Every declared unit must parse into SI dimensions. Decibels and nepers
     are accepted as logarithmic ratios.
   - Models that state a quantity must predict in its dimension, on the
     stated axis.
   - Each energy converter must close its own balance.
   - "Ohm" becomes "ohm".
3. **Scenario files.** `demos/scenarios/*.json`, `demo/Scenario`.
   - Stages carry a status (available, partial, missing) and the capabilities
     they would use.
   - Supports carry a status and how each is met.
   - The rules are stated.
   - The tests check each named capability against the catalogs, and fail
     when a missing stage names something that now exists.
   - No scenario is ready, and none claims a comparison with measurement.
4. **Recording infrastructure.**
   - Captions carry a provenance: computed, idealized, synthetic, measured or
     explanatory. They are shown in the status bar and recorded in the
     manifest.
   - `export` steps run read-only automation calls through the dispatcher and
     write the result into the run folder, with its SHA-256 in the manifest.
     Mutating methods are refused.
   - `--demo-frames` captures the window at a fixed rate. All frames share the
     window size at the start, and each is tied to its time and step in
     `frames/frames.json`.
   - The manifest states that the run folder holds only application output.
5. **Five categories** in `IMPLEMENTATION_STATUS.md`, with the milestone's
   capabilities classified.

## Consequences

- Reference coverage, unit declarations and demonstration readiness are
  enforced by tests, not by audits that go stale.
- **The one stated gap** is the experimental k(T) coupling in the coupled
  engine.
- **Partial references** remain: the damaged modes, Preisach with a Gaussian
  density, and split rings without full-wave comparison.
- **Videos:** frames are assembled outside the application. No timeline plays
  transients with their plots yet; that waits for scene animation
  (Prompts 28 and 29).
- **The flagship demonstrations are built in later phases**, when their stages
  are available: the bell in Prompt 30.
