# WORK-000178: Presets and multidimensional encodings: engineering, cinematic, analytical and material-science personalities

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xiv-visualization-persona-req-chat-20261128-027.md
**Requirements:** RES-VIS-074, RES-VIS-075, RES-VIS-076, RES-VIS-077
**Decision:** ADR-000270
**Evidence:** VER-000169
**Test-Suites:** core
**Test-Run:** 20261130T193100-232469 20261130T191450-68683

## Scope

Prompt 28, Parts XIV and XV (step 16 of 21): engineering, cinematic, analytical and
material-science visualization personalities and user-defined presets on the same
infrastructure; quantities mapped to hue, brightness, opacity, size, orientation, length,
texture, animation speed, trail persistence and deformation, several at once, each with a
legend; colour-blind-friendly and cyclic maps; numbers available through probes.

## Implementation

- `src/core/visualization/Presets`: `Channel`, `Encoding` (JSON), `supports`,
  `checkEncoding`, `legendsOf`, `builtInPresets`, `applyPreset` (a layer stack of the
  same techniques for the datasets given, with what could not be shown), `savePreset` /
  `loadPreset` (`resonant.vis-preset`).

## Tests

- `tests/core/test_visualization_presets.cpp` (2): personalities build layers from the same
  techniques (and list what they could not show); encodings are checked and every one has a
  legend; custom presets round-trip.

## Regression impact and documentation

- New files only (core, tests).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-074..077), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-027 -> RES-VIS-074, RES-VIS-075, RES-VIS-076, RES-VIS-077 -> WORK-000178 -> evidence (pending)

## Transitions

- 2026-12-01T00:30:34.623516+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-12-01T00:32:02.864653+00:00 active -> completed by agent-dev-20261129101237-91b41e
