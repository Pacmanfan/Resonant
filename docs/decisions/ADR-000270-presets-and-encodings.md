# ADR-000270: Presets and encodings: personalities as layer stacks, every channel checked and with a legend

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-027 (Prompt 28, Parts XIV and XV)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-074..077.

**Builds on:** the layer stack (RES-VIS-071..073), colour maps (RES-VIS-013).

## Context

Parts XIV and XV ask for engineering, cinematic, analytical and material-science
personalities, custom presets, and quantities mapped to colour, brightness, opacity, size,
orientation, length, texture, animation speed, trail persistence and deformation - with legends
for every encoding and colour-blind-friendly defaults.

## Decision

1. **A personality is a function from datasets to a layer stack** of the same techniques
   (`applyPreset`); it lists what it could not show and never adds a renderer or changes data.
2. **Custom presets** save and load as `resonant.vis-preset`.
3. **Encodings are checked** (`checkEncoding`): each channel against the technique and the data
   (orientation and deformation need a real vector; a phase on hue needs a cyclic map).
4. **Every encoding has a legend entry** (`legendsOf`): the channel, quantity, unit, map kind
   and scaling.

## Consequences

- A preset is a starting point: the stack it builds is edited like any other.
