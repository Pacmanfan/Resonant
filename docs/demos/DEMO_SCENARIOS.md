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
| Electric bell | bell excitation → acoustic field → Helmholtz resonance → piezoelectric cantilever → electrical output | partly ready | the struck hand bell, its modes, its sound from its own surface, the Helmholtz resonator and the chain they drive are computed (REQ-CHAT-20261129-006, -009), not yet in the demonstration. Demonstration I (`demo-i-electric-bell`, REQ-CHAT-20261128-070) presents the chain that is solved, with its ledger, and says what is missing |
| Energy-focusing metamaterial | geometry → wave interaction → focusing → energy redistribution | ready | - (Demonstration J, `demo-j-energy-focusing-metamaterial`, REQ-CHAT-20261128-049: a graded rod lens resolved in the full-wave solver in two and three dimensions, its power balance around the structure; `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`) |
| Resonant pendulum | drive → coupled oscillation → resonance → energy transfer → dissipation | ready | - (Demonstration N, `demo-n-resonant-pendulum`, REQ-CHAT-20261128-053: two pendulums on a torsion rod, animated from their calculated motion with its plots) |

The electric bell's available stages are:
- the Helmholtz resonance: `acoustic.helmholtz`, `acoustic.helmholtz-gain` and
  example `resonance/a-helmholtz-resonator`;
- the piezoelectric cantilever: `harvester`, `piezoelectric-solid` and example
  `matter/b-energy-converter`;
- the electrical output into a load.

The bell's modes and its radiated sound are available since
REQ-CHAT-20261129-006: a hand bell, an illustrative bronze shell of
revolution, struck by its clapper, rings in its finite-element modes and
radiates from its own surface through the full-wave solver; its sound on the
resonator's face drives the coupled chain (REQ-CHAT-20261128-062), accounted
for in the one ledger (REQ-CHAT-20261128-063) from the strike to the load. These are Prompt 30's work. Prompts 28 and 29
(visualization and Demo Studio) provide the timeline and the animation.

The Helmholtz resonance is available since REQ-CHAT-20261129-009: the lumped
resonator, its mouth in the wall and the cantilever in its cavity's back wall,
lies between the struck bell's sound and the cantilever. Demonstration I (`docs/demos/ELECTRIC_BELL_DEMO.md`) is built on
the stages that are available: the prescribed source's field and the blocked
pressure on the face, the piezoelectric cantilever, the electrical output and the
ledger, with the missing stages stated on screen. It runs about three and a half
minutes at the pace the owner chose, longer than the scenario's planned 60 to 90
seconds.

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
