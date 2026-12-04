# Demonstration coverage

**Requirement:** RES-DEMO-031. **Decision:** ADR-000317. **Request:**
REQ-CHAT-20261128-054 (Prompt 29 step 22, Part XI). **Sources:**
`demos/coverage.json` (the registry), `src/core/demo/Coverage` (the assessment
and the report), `resonant --demo-coverage`. **Report:**
`DEMONSTRATION_COVERAGE.md` (generated). **Tests:**
`tests/core/test_demo_coverage.cpp`.

The earlier documentation coverage report (`docs/help/DOCUMENTATION_COVERAGE.md`)
listed which features had a demonstration by hand. Coverage is now a registry
kept with the demonstrations, and each capability's standing is worked out from
the demonstrations as they are.

## The registry: `demos/coverage.json`

`resonant.demo-coverage`, version 1 (`DEMO_VERSIONING.md`). One entry per major
capability of the application:

| Field | Meaning |
|---|---|
| `id`, `name`, `domain` | the capability |
| `introduced` | `existing` (one of the 41 features of the earlier report) or `new` (added since) |
| `supported`, `unsupported` | `false` and what is missing, for a capability the application does not have yet |
| `helpTopic`, `documentation` | its in-app help topic and its main document |
| `evidence` | what a step must do to show it: `runs` (the `run` kinds), `actions` (step actions), `projectActions` (`project-action` ids), `operations` (`action:op`, for example `layers:compare`, `camera:orbit`; `camera:shot` for any camera shot), `fields` (a step with `annotations`, a `transition`, a `pace`, `narration` or `sounds`) |
| `demonstrations` | the demonstrations meant to show it; `{"id", "partial": true, "scope"}` for one that shows a part, saying which |
| `prepared` | scenario files (`demos/scenarios/*.json`) or planned profiles that prepare a demonstration |
| `screenshots` | screenshots beside those the help topic shows |
| `notes` | why it is not demonstrated, or what to know |

## The assessment

For each capability (`assessCoverage`):

- **Demonstrated**: an available demonstration it lists runs a step that
  matches its evidence. The steps are named in the report.
- **Partially demonstrated**: the only demonstrations that show it show a part
  (`partial`, with the scope), or are themselves partial.
- **Demonstration prepared**: none shows it, but a scenario file or a planned
  demonstration prepares one.
- **Not demonstrated**: the application has it; no demonstration shows it.
- **Not currently supported**: the application does not have it yet.

A demonstration that is listed but has no step matching the evidence does not
count, and the report names it as a problem. A screenshot, or a panel on screen
in a demonstration, is never evidence.

The report also gives, for each capability:

- the demonstrations' **status** and **scientific objective**;
- the **visualization techniques** their sequences use, read from their steps
  (field quantities, layer techniques, comparisons, spotlights, camera shots,
  annotations, scene transitions, animations);
- the **verification status**: *numerically checked* when one of the
  demonstration's verification criteria (RES-DEMO-022) reads a step that shows
  the capability; *checked by its steps' expected states* when such a step has
  an `expect`; otherwise *shown, not checked numerically*;
- the **screenshots** (the help topic's and the registry's), and whether every
  one exists and is captured from the application by the screenshot manifest
  (`help/screenshots/manifest.json`);
- the help topic's status and the documentation.

## The report

    resonant --demo-coverage docs/demos/DEMONSTRATION_COVERAGE.md

writes the report (no main window opens) and prints the counts and any problem;
it exits 1 when there is a problem. `DemoCoverage.TheBundledCoverageHasNoProblemAndItsReportIsCurrent`
fails when the committed report differs from the one generated from the
repository, or when the registry names a missing demonstration, help topic,
document or screenshot, or a demonstration that does not show what it is listed
for.

## Keeping it current

- A new demonstration: add its id to the capabilities it shows. If it shows a
  capability only in part, say which part.
- A new capability: add an entry with `"introduced": "new"`, its help topic,
  documentation and evidence.
- A capability that disappears or is replaced: change its entry; never leave a
  demonstration listed that no longer shows it (the test fails).
- Then regenerate the report.

The demonstration catalog (`DEMO_CATALOG.md`) is generated the same way, from the
demonstrations and their kept assets (`DEMO_ASSETS.md`): regenerate it too when a
demonstration changes.
