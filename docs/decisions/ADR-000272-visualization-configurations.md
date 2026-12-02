# ADR-000272: Visualization configurations: one versioned, migrated document that reproduces a view

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-029 (Prompt 28, Part XVII)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-081..083.

**Builds on:** the layer stack (`resonant.vis-layers`), presets and encodings
(`resonant.vis-preset`), transfer functions.

## Context

Part XVII asks for every visualization to be serializable and reproducible: datasets,
quantities, techniques, colour maps, transfer functions, the layer stack, the camera, probes,
slices, time, playback, display options and rendering parameters, versioned and migrated.

## Decision

1. **One document** (`resonant.vis-configuration`, version 2) holds the dataset references (id,
   source solver and result, quantity and unit - never the data), the layer stack, encodings and
   transfer functions by layer, the camera, probes, slices, playback with bookmarks, display
   options and rendering parameters.
2. **Reproducible:** reading a document back gives the same document; a dataset the registry
   lacks, or whose source differs, is listed as missing rather than replaced.
3. **Versioned and migrated:** version 1 documents are migrated and the migration is recorded;
   newer versions are refused.

## Consequences

- A configuration refers to results by their stated source: re-running the simulation is the
  user's step, and a changed source is reported.
