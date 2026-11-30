# ADR-000265: Analytical views computed on the data model and drawn by the application's views

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-022 (Prompt 28, Part X, sections 10.1-10.4)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-052..056.

**Builds on:** ADR-000248 (sampled axes, time series), the dsp module (windows, FFT).

## Context

Part X asks for phase-space trajectories, Poincare sections, spectrograms, wavelet scalograms
and modal comparison. These are analyses whose results are themselves datasets (a
time-frequency grid, a mode-by-mode matrix) and whose resolution and normalization must be
stated, or they mislead.

## Decision

1. **Every analytical view is a derived dataset** with its frame naming its axes
   ("time-frequency: x is time (s), y frequency (Hz)"), its resolution and its derivation:
   spectrograms with the dsp module's window, frame length and overlap (one-sided peak
   amplitude at a bin centre); Morlet scalograms (omega0 = 6) with the cone of influence masked;
   MAC matrices invariant to scaling and phase.
2. **Phase portraits and Poincare sections** from recorded series on one time axis; rest points
   only as named estimates.
3. **Drawn by the application's views:** `FieldImageWidget` draws any real scalar on a planar
   grid with the axes its frame names, reading each pixel by the data's interpolation (values,
   not colours, are interpolated); phase portraits go to the existing `PlotWidget`.

## Consequences

- The image widget samples per pixel on the CPU (fine for analysis grids, not for volumes).
