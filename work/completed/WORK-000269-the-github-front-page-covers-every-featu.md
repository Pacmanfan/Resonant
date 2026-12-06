# WORK-000269: The GitHub front page covers every feature and demonstration

**Status:** completed
**Type:** documentation
**Request:** requests/processing/2026-12-05-update-the-github-main-page-an-req-chat-20261205-003.md
**Requirements:** REQ-DEVOPS-011
**Evidence:** VER-000274
**Test-Suites:** scripts

## Scope

The owner asked (chat, 2026-12-06 UTC) to "update the github main page and text for Resonant to include
new features". The main page is the root `README.md` (REQ-DEVOPS-011: a short orientation under
`docs/README.md`, at most 80 lines, checked by `scripts/tests/test_root_readme.py`). The repository's
About description and topics on GitHub were empty.

## Implementation

- `README.md` rewritten within the 80 lines:
  - "What you can explore" now covers everything added since 0.1.0: matter by design (architected and
    graded materials, metamaterial lenses, reconfiguring structures, field-programmable materials, the
    Matter Fabricator Studio); energy you can follow (the energy ledger, coupled physics, the Electric
    Bell, the energy harvester); systems that adapt, compute and cooperate; the Living Wave Engine; the
    laboratory (CSV and Touchstone import, calibration, authorized outputs); scripting, plugins and the
    automation API.
  - "Twenty-three demonstrations": a gallery of the 23 demonstrations' thumbnails
    (`demos/assets/<id>/thumbnail.png`), each linking to its entry in `docs/demos/DEMO_CATALOG.md`,
    and pointers to the catalog and to the recorded videos (`docs/demos/DEMO_VIDEOS.md`).
  - "Get started": the release ZIP, and a CMake build that ends by recording a demonstration as a video.
  - "How it grows": the development-control system, now with agent coordination and its panels.
- The GitHub About text, drafted in `tmp/github_about.json` (description of 300 characters and 15
  topics). Setting it needs the owner's GitHub credential; the permission classifier refused reading
  it, and the owner was asked for an explicit yes.

## Tests

- `python3 -m unittest scripts.tests.test_root_readme`: 5 tests pass (80 lines; the pointers and topics;
  bash blocks; every code-span path exists).
- A check of every image, link and catalog anchor in the README: 23 images, no missing path or anchor.

## Regression impact and documentation

- Documentation only; no code changes.

## Traceability

REQ-CHAT-20261205-003 -> REQ-DEVOPS-011 -> WORK-000269 -> evidence (pending)

## Transitions

- 2026-12-06T06:24:57.241476+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T06:50:10.830135+00:00 active -> completed by agent-dev-20261204224355-fd84e4
