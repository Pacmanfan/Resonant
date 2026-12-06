# WORK-000267: The documentation covers every feature and demonstration added since the first release

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-update-all-documentation-to-co-req-chat-20261205-001.md
**Requirements:** RES-HELP-012, RES-HELP-009, RES-DEMO-031
**Evidence:** VER-000273
**Test-Suites:** core, app
**Test-Run:** 20261205T230803-2576332

## Scope

The owner asked (chat, 2026-12-06 UTC) to "update all documentation to cover all new features and
demonstrations". Fifteen demonstrations (I-W) and most of the matter, energy, adaptive, programmable,
computing, distributed and fabricator work came after the 0.1.0 ZIP (642f1cf). Found at intake:

- the help's Demo Studio topic listed 8 of the 23 demonstrations; its start page and introduction named
  only acoustics, mechanics, electromagnetics, optimization and experiments; the introduction still said
  there was no binary installer (the Linux ZIP exists);
- the coupled energy-matter engine had no help topic; the demonstration coverage registry named no help
  topic for it, for field-programmable materials and distributed systems (both have one), and called
  scientific animation "not part of the application yet" although it is implemented and tested
  (RES-DEMO-027);
- the documentation coverage report listed 44 features without the Living Wave Engine, the Electric Bell,
  the energy harvester, the visualization workspace or the coupled engine, did not credit Demo W to the
  Matter Fabricator Studio, and stated its gaps as a fixed list that had gone stale;
- the changelog had only 0.1.0; `demos/README.md` named no demonstration; `docs/README.md` did not name
  the harvester demonstration's document; `examples/README.md` left out `visualization/`;
- the newer feature pages had no screenshot.

## Implementation

- Help (`help/src`): the start page gains "Matter, energy and systems" and new workflows; the
  introduction gains the laboratory and a table of the newer areas, three newer example projects and the
  Linux ZIP; the Demo Studio topic lists all 23 demonstrations with the page that explains each (and which
  of them give a full definition); new topic `concepts.coupled-physics` (experimental: no panel yet; the
  couplings and their status, the physical system, running it through the automation API, what a result
  carries, limits).
- Screenshots: eight new manifest entries made from the demonstrations' own steps up to the step their
  preview shows (I, J, N, V, W at 1920 x 1080, where the presentation's titles and readouts sit side by
  side; K, U, O in their panels), captured with `--capture-screenshots` and reviewed (no private data;
  captions say only what is visible). A ninth for S was dropped: its wave and plot were not visible.
  They illustrate the Electric Bell, metamaterials, the resonant pendulum, the Living Wave Engine, the
  Matter Fabricator Studio, architected matter, distributed systems and the energy harvester.
- `tools/help/coverage.py`: five more features (49), partial demonstrations credited as the registry
  does, gaps computed from the rows; `--check` also fails when a demonstration is missing from the Demo
  Studio topic's list, its row links nowhere or hides that it is partial, and when a registry capability
  names no help topic or an unknown one. Reports regenerated: 49 features, screenshots 32/49 (was 25/44);
  59 capabilities, 0 not supported (scientific animation now "not demonstrated").
- `demos/coverage.json`: help topics for the coupled engine, field-programmable materials, distributed
  systems; scientific animation supported, with its document.
- `docs/release/CHANGELOG.md` "Unreleased (since 0.1.0)"; `demos/README.md` the list of demonstrations
  with each one's document; `docs/README.md`, `examples/README.md`, `IMPLEMENTATION_STATUS.md` (148 topics,
  39 screenshots, the coverage tool's checks).
- RES-HELP-012 amended (and its index row).

## Tests

- `ApiReference.test_the_coverage_check_finds_a_demonstration_the_help_does_not_list` (new): the
  bundled page passes; with W removed, C's link broken and G's "(partial)" dropped the check names exactly
  those three; the registry check names a capability without a topic and one with an unknown topic. The
  committed page fails the check for all 23 demonstrations, the committed registry for four capabilities.
- `HelpBrowserIndex.test_the_browser_search_ranks_topics` failed in t2 run 20261205T225050-2513140 once the
  new pages made more than 30 topics say "array": it took the hits for "phased array" to be a subset of the
  hits for "array", but the index page lists only the 30 best. It now checks the rule itself against
  `search.json` (every hit has "phased" and a word starting "array"; as many hits as match, up to 30).
- `ApiReference.test_the_documentation_coverage_report_is_current`, `Help.TheStrictBuildOfTheHelpSourcesPasses`
  (148 topics, 652 links, 56 images, 0 errors, 0 warnings), `DemoCoverage.TheBundledCoverageHasNoProblemAndItsReportIsCurrent`.

## Regression impact and documentation

- Documentation, the coverage tool and the coverage registry only; no application code changed. The
  registry change moves scientific animation from "not currently supported" to "not demonstrated".
- Found, for the video request (REQ-CHAT-20261205-002): Demonstration I's model line runs under its
  readout box even at 1920 x 1080.

## Traceability

REQ-CHAT-20261205-001 -> RES-HELP-012, RES-HELP-009, RES-DEMO-031 -> WORK-000267 -> evidence (pending)

## Transitions

- 2026-12-06T03:12:48.871465+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T04:21:22.226279+00:00 active -> completed by agent-dev-20261204224355-fd84e4
