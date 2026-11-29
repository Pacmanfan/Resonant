# Flagship Demonstration Scenarios

**Status:** current (REQ-CHAT-20261128-011, RES-DEMO-011, ADR-000240).
**Files:** `demos/scenarios/*.json` (format `resonant.demo-scenario`), `src/core/demo/Scenario`.
**Checked by:** `DemoScenarios.*`.

Three 60-90 second flagship demonstrations are planned for the next phase. They
are not built yet. A scenario file names each stage of the story and the
capability that stage would use, so that readiness is stated and checked rather
than assumed:
- **available:** the capability exists and is verified;
- **partial:** it exists in part, and the file says what is missing;
- **missing:** it does not exist, and the file says what is needed and where it is planned.

The tests check:
- every capability named by an available or partial stage, against the
  application's catalogs (architected-matter capabilities, functional analyses,
  laboratory models, couplings, material-state models, simulation solvers, the
  automation contract's methods, examples, demonstration actions);
- that a missing stage never names something that now exists, which would make
  its status stale;
- that each scenario states every support the request lists;
- that no comparison with measurement is claimed, since no measured data exists
  for these scenarios and none is synthesized.

## The scenarios

| Scenario | Chain | Readiness | Missing |
|---|---|---|---|
| Electric bell | bell excitation → acoustic field → Helmholtz resonance → piezoelectric cantilever → electrical output | not ready | the bell's geometry as a project; radiation from a curved vibrating body; the bell's shell as the source (a prescribed source drives the cantilever, and the coupled chain is solved, since REQ-CHAT-20261128-062, with its ledger since REQ-CHAT-20261128-063) |
| Energy-focusing metamaterial | geometry → wave interaction → focusing → energy redistribution | partly ready | a periodic or graded metamaterial in the full-wave solver, validated where shown; a ledger for full-wave fields |
| Resonant pendulum | drive → coupled oscillation → resonance → energy transfer → dissipation | partly ready | animation of the motion with its plots (the pendulum element with its full gravity torque exists since REQ-CHAT-20261128-123) |

The electric bell's available stages are:
- the Helmholtz resonance: `acoustic.helmholtz`, `acoustic.helmholtz-gain` and
  example `resonance/a-helmholtz-resonator`;
- the piezoelectric cantilever: `harvester`, `piezoelectric-solid` and example
  `matter/b-energy-converter`;
- the electrical output into a load.

Its partial stages are the bell's modes (a layered solid of revolution exists,
no bell does) and the radiated sound (Rayleigh covers baffled plates only). A
prescribed source driving the cantilever is available: the coupled chain is
solved (REQ-CHAT-20261128-062) and accounted for in the one ledger
(REQ-CHAT-20261128-063). These are Prompt 30's work. Prompts 28 and 29
(visualization and Demo Studio) provide the timeline and the animation.

## What the demonstration system supports for them

| Support | Status | How |
|---|---|---|
| Reproducible setup | available | profiles open example projects; the manifest records their SHA-256 and the version |
| Deterministic configuration | available | solver settings recorded; seeded randomness; every demonstration runs in the tests |
| Controlled excitation | available | steps set sources, drives and loads through application commands |
| Observable quantities | available | step results in the manifest; `export` steps |
| Synchronized visualization | partial | fixed cameras, layouts and captions per step; no timeline that plays a transient with its plots |
| Simulation against measurement | partial / missing | the laboratory compares measured data with models; no measured data exists for these scenarios |
| Energy accounting | per scenario | ledgers for the lumped and conversion stages; none for full-wave fields |
| Exported results | available | `export` steps: read-only automation calls into the run folder, with SHA-256 |
| Screenshots | available | `capture` steps with annotated copies |
| Interaction traces | partial | every step with time, outcome, caption and provenance; no input-event trace |
| Video recording | available | `--demo-frames`: frames at a fixed rate tied to their steps; assembled outside the application |

## Rules

- **Computed and measured.** Every number shown is computed in the run. A
  measurement appears only from a measured file or an acquisition, never
  synthesized to look like one.
- **Captions.** Each step's caption states its provenance: computed, idealized,
  synthetic, measured or explanatory.
- **No missing physics.** A stage without a model is not shown as if it had
  one, and a demonstration is built only when its stages are available.
- **Application output only.** The run folder holds only application output.
  Post-production graphics are added outside it.
