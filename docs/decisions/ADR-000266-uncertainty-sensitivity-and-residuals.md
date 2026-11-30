# ADR-000266: Uncertainty, sensitivity and residuals as datasets, kept apart by source

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-023 (Prompt 28, Part X, sections 10.5-10.7)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-057..060.

**Builds on:** ADR-000248 (uncertainty by category in the metadata, per-sample or stated).

## Context

The data model already carries uncertainty by source (measurement, model, parameter,
numerical). Part X asks to show it - bands, spatial confidence, uncertainty volumes - and to
show sensitivities and residuals; the easy errors are combining sources silently, dividing by
zero in relative quantities and comparing data on different samples or in different units.

## Decision

1. **Uncertainty is shown by category**; categories combine only when asked, by root-sum-square
   assumed uncorrelated, and say so; a dataset that states none shows none and says why.
2. **Bands, relative uncertainty and opacity** are derived datasets with a stated coverage
   factor; relative values are masked where the value is zero.
3. **Sensitivities** are central differences of two runs at parameter +- delta (or normalized,
   dimensionless, masked at zero output); influences are ranked by a stated measure.
4. **Residuals** are formed at the measured samples, the prediction read by its own
   interpolation and converted to the measurement's unit; relative residuals are masked below a
   stated floor; normalized residuals use both stated uncertainties.

## Consequences

- Correlated uncertainties are not modelled; the root-sum-square assumption is stated.
