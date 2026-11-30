# ADR-000268: Interactive exploration as data: probes, profiles, linked state, a timeline, comparisons and measurements

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-025 (Prompt 28, Part XII)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-065..070.

**Builds on:** ADR-000248 (sampling by the stated interpolation, units that parse).

## Context

Part XII asks for a universal probe, line profiles, linked views, one timeline, comparisons
and measurements. They must read the data, not the picture, and say what they read: which
instant, which interpolation, which unit, which source.

## Decision

1. **The probe** reads every dataset at one position and time through the data model's
   sampling: values with their labels and units, magnitude and phase of complex values, the
   instant (a recorded frame, or interpolated in time only when asked), the stated uncertainty
   and the source; no value is reported with its reason.
2. **Linked state and the timeline** are Qt-free objects: one time, frequency, selection and
   probe position with listeners; play, pause, reverse, steps to recorded instants, scrubbing,
   speed, loop and bookmarks, advanced deterministically by the playback time given.
3. **Comparisons** read the second dataset on the first's samples by its own interpolation,
   converted to the first's unit, masked where either has no value.
4. **Measurements** (distance, angle, area, enclosed volume, line, surface and volume
   integrals) are in physical units and refuse what they do not define.

## Consequences

- Point location on meshes is brute force; probes and profiles are meant for interaction, not
  for resampling whole meshes.
