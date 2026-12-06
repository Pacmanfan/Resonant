# WORK-000288: LumaForge phase 3: the target and the guided design workflow

**Status:** active
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-3-the-target-a-req-chat-20261206-015.md
**Requirements:** RES-LUMA-009, RES-LUMA-005, RES-LUMA-010, RES-LUMA-004
**Decision:** ADR-000337
**Evidence:** pending
**Test-Suites:** lumaforge, core, layering

## Scope

Phase 3 of LumaForge (the prompt's Phase 3, Stages 1 to 4 and section 7; plan in
`docs/architecture/LUMAFORGE_ARCHITECTURE.md` §9): target import (PNG, JPEG, SVG), text,
pattern and geometric targets through the optical engine's target distributions, the recorded
processing pipeline (crop, resize, rotate, invert, brightness, contrast, gamma, threshold,
grayscale conversion, aspect ratio, dimensions), binary and grayscale targets, the
achievable-target assessment, and the stage 1 to 4 controls a first-time user needs.

Status: in progress. The engine's target distributions, image and font readers
(REQ-CHAT-20261206-003: TargetDistribution, ImageFile, StrokeFont, SvgShapes) are not on
master yet; LumaForge must read targets through them (RES-LUMA-009), so the parts that turn a
target into pixels wait for REQ-003. Done so far, Qt-free and independent of it:

- `src/lumaforge/model/TargetProcessing.{h,cpp}`: the recorded pipeline on a colour picture
  (the engine's ColorImage layout: linear RGB, row 0 at the bottom) or a grey raster; exact
  quarter turns and mirrors, bilinear rotation onto a grown canvas, area-weighted resizing,
  crop and aspect (crop or pad), the tone steps, binary thresholding at one half unless a
  threshold step is recorded; every step validated with the step and the problem named.
- `src/lumaforge/model/TargetAssessment.{h,cpp}`: the achievable-target assessment: the
  light's angular size from the engine source of the project's light (sun disc, laser
  divergence, an emitter seen from the optic, an extended source's half-intensity width); the
  blur at the distance; the finest strokes and gaps of the target and the share lost to the
  blur; the energy bound (aperture over image area, concentrated by peak over mean); entirely
  dark and uniform targets; grey targets as relative irradiance; adjustments as workflow
  updates (larger image, closer, smaller image, sunlight or a laser, invert).

Remaining (after REQ-003 lands): the engine's target distribution from the project's target
(text, pattern, image, SVG) with the processing applied, the processed-target preview, the
assessment in step 1, the processing controls, the stage 2 to 4 simple controls, service
operations, documentation, the window tests.

## Implementation

- `src/lumaforge/model/TargetProcessing.{h,cpp}` (new).
- `src/lumaforge/model/TargetAssessment.{h,cpp}` (new).

## Tests

- `tests/lumaforge/test_lumaforge_target.cpp` (new, `LumaTarget`, model group): each step
  against its definition (quarter turns, mirrors, an odd angle keeping the light, crop, area
  resizing keeping the mean, aspect crop and pad, tone steps, binary and grey targets, the
  order of the steps, the grey channels) and the refusals; the light's angular size for
  sunlight, a laser and ambient light; the assessment of fine and coarse bars under sunlight
  and a laser, ambient light, a dark, a uniform and a grey target, and the energy bound.

## Regression impact and documentation

- New model files only; nothing calls them yet. Documentation follows with the remaining
  work.

## Traceability

REQ-CHAT-20261206-015 -> RES-LUMA-009, RES-LUMA-005, RES-LUMA-010, RES-LUMA-004 -> WORK-000288 -> evidence (pending)

## Transitions

- 2026-12-06T21:23:16.869800+00:00 created in active by agent-dev-20261206131719-ff86ad
