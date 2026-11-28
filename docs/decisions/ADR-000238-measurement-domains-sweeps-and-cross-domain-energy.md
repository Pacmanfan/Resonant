# ADR-000238: Measurement domains, sweeps and the cross-domain energy report

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-009 (Prompt 27, Part VII)
**Requirements:** `docs/requirements/laboratory.md` RES-LAB-019, RES-LAB-020
**Builds on:**
- ADR-000227 (the laboratory: studies, imports, comparisons, calibration, validation);
- ADR-000226 (energy accounting, measured ledgers);
- ADR-000233 (the conversion mechanisms: thermoelectric, magnetostrictive, photovoltaic);
- the Helmholtz resonator of the acoustic manipulators.

## Context

Part VII asks the laboratory to compare and calibrate measurements of
acoustic response, mechanical vibration, electrical output, temperature,
thermal gradients, magnetic response and optical response, with three
conditions:
- originals stay read-only;
- validation stays on independent data;
- synthetic data stays labelled.

It also asks for experimental energy-balance reports across domains.

**What existed:**
- comparisons by shape (scalar, frequency response, transient, field), and
  models for:
  - a lumped resonator (vibration);
  - layered electromagnetics;
  - the coupled engine's temperature over time;
  - J2 plasticity;
  - functional, matter and design metrics;
- measured energy balances judged by the accounting module;
- the import, which read time, frequency and spatial files only;
- the quantity vocabulary, which had no current, flux density, temperature
  gradient, heat flux or irradiance;
- no model for acoustic, magnetic, optical or thermoelectric measurements;
- no check, in calibration, that a model and a dataset measure the same thing;
- balances that did not say which domain a term belongs to.

## Decision

1. **Quantities and domains.**
   - New quantities: current, charge, energy, magnetic flux density,
     temperature gradient, heat flux and irradiance.
   - `measurementDomain()` names each quantity's domain: acoustic,
     mechanical, electrical, thermal, magnetic, optical or general.
   - W/m² from the unit alone is a heat flux. It is an irradiance only when
     the column or metadata names it, since light is not a heat flux.
2. **Sweeps.**
   - A new measurement kind holds values over a swept quantity: current over
     voltage, voltage over load, temperature over depth. The axis's quantity
     and SI unit are kept in `acquisition.axis`.
   - The import reads any first column whose unit names a quantity, and
     converts the axis like a value (mm to m, degC to K). It also reads real
     amplitudes over frequency, without real/imag or magnitude columns.
   - A swept axis that does not increase is refused, never sorted silently.
   - The comparison kind `sweep` compares real values over their axis on the
     overlap, like a transient, with the shift reported in the axis's unit.
3. **Models for each domain, from the existing solvers:**

   | Model | Domain | Solver |
   |---|---|---|
   | `acoustic.helmholtz-gain` | acoustic | the lumped Helmholtz pressure gain |
   | `magnetic.magnetostrictive-harvester` | magnetic | the linear rod and coil: the load's voltage, current or power, or the coil's dynamic field |
   | `electrical.thermoelectric-generator` | electrical | the couple solver, over load, hot temperature or temperature difference |
   | `optical.photovoltaic-iv` | optical | the single-diode cell with a black-body spectrum |
   | `thermal.layered-conduction` | thermal | steady 1D Fourier conduction with contact resistances: temperature or gradient over depth |

   Each exposes only physical parameters.
4. **Quantity checks.**
   - A model that states its quantity and axis (`statesQuantity`) is refused
     against a dataset of another dimension or another axis. The check runs
     in the sweep comparison, at the start of a calibration, and in a
     validation.
   - Existing models leave their quantity unstated, so their behaviour is
     unchanged.
5. **Domains on measured terms.** A measured term may name its domain
   (acoustic, mechanical, electrical, thermal, magnetic, optical, chemical).
   An unknown domain is refused.
6. **The cross-domain report** (`crossDomainReport`, in the energy-balance
   result as `crossDomain`, with Markdown) gives:
   - the terms grouped by domain, with standard uncertainties;
   - the fraction of the input leaving as each domain's output: a
     conversion when the output's domain is not an input's, otherwise a
     transmission. With several input domains it is a fraction of the whole,
     not attributed to one of them;
   - notes on terms that share a dataset, where the uncorrelated
     combination is approximate, and on terms traceable to no dataset;
   - the closure, taken from the accounting module's own judgement of the
     same ledger, so there is never a second verdict.

   The service reads the named datasets' provenance from the project:
   - terms from synthetic datasets are listed, and the report says so before
     anything else;
   - an unknown dataset is noted.
7. **Example h**, a thermoelectric bench with closed-form synthetic data and
   the generators in the headers:
   - the Seebeck coefficient and resistivity are calibrated from a load sweep
     and validated on a repeat;
   - the temperature profile is compared with layered conduction;
   - the energy balance is broken down by domain.

## Consequences

- Measurements of every domain Part VII names have a model, an import path
  and a comparison. Calibration uses the existing estimator (bounds, priors,
  identifiability), so the independent-data rule applies unchanged.
- A model fitted to the wrong quantity is refused, not silently fitted.
- The magnetic and optical models are standalone devices, the cell and the
  rod, not fields of an architecture. Optical measurements beyond a cell's
  I–V curve (reflectance spectra, beam profiles) have no model yet.
- The cross-domain report shares the accounting module's assumption of
  uncorrelated terms. It names the cases where the assumption does not hold,
  but does not model the correlation.
