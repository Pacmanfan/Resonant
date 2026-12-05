# ADR-000317: Demonstration coverage as a registry assessed against the demonstrations, never against screenshots

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-054 (Prompt 29 step 22, Part XI: coverage tracking)
**Requirements:** RES-DEMO-031 (`docs/requirements/automation.md`)
**Builds on:** ADR-000215 (Demo Studio), ADR-000297 (the demonstration definition),
ADR-000310 (versioned demonstration formats)

## Context

The documentation coverage report (`tools/help/coverage.py`,
`docs/help/DOCUMENTATION_COVERAGE.md`) lists, by hand, which demonstrations
belong to which feature. Nothing checks that a listed demonstration shows the
feature: Materials was credited to Demonstration C, which never edits or shows
a material. The request asks for a persistent coverage system with a model per
capability (demonstration, status, objective, visualization techniques,
verification, documentation), five categories, a generated report, and no
claim that a feature is demonstrated because its panel is in a screenshot.

## Decision

1. **A registry kept with the demonstrations.** `demos/coverage.json`
   (`resonant.demo-coverage`, version 1, in the format registry of ADR-000310)
   lists every major capability with its evidence (the step kinds that do it),
   the demonstrations meant to show it (a partial one with its scope), what
   prepares a demonstration, its help topic and its documentation.
2. **Worked out, not declared.** `src/core/demo/Coverage` assesses the registry
   against the loaded demonstrations: a capability is demonstrated only when an
   available demonstration it lists has a step matching its evidence;
   partially when only partial ones do; prepared, not demonstrated or not
   supported otherwise. A listed demonstration without such a step is a
   problem in the report. Objectives come from the profiles, visualization
   techniques from the sequences' steps, the verification status from the
   profiles' criteria that read a step showing the capability.
3. **Screenshots are documentation, never evidence.** The help topic's and the
   registry's screenshots are reported with whether each exists and is captured
   by the screenshot manifest; they never change a category.
4. **One report, checked.** `resonant --demo-coverage <file>` writes
   `docs/demos/DEMONSTRATION_COVERAGE.md`; a core test regenerates it from the
   repository and fails when it differs or has a problem. The help's
   documentation coverage report stays as it is (help topics, examples, the
   Python API) and points here for demonstrations.
5. **New genuine screenshots** for capabilities that had none are captured by
   the existing screenshot manifest and shown in their help topics.

## Consequences

- Adding or changing a demonstration means updating the registry and the
  report; the test says so.
- The earlier report's hand-made demonstration column is superseded for
  demonstrations; its counts of help topics, screenshots, examples and Python
  API remain.
- The categories are only as good as the evidence patterns: a step that names
  a capability's run kind shows it. The registry states partial demonstrations
  with their scope in words.
