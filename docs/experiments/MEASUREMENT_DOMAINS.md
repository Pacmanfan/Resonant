# Measurement Domains, Sweeps and Energy by Domain

**Status:** current (REQ-CHAT-20261128-009, RES-LAB-019, RES-LAB-020, ADR-000238).
**Code:**
- `experiments/ExperimentTypes` (quantities, `measurementDomain`);
- `laboratory/LabImport` (sweeps);
- `coupling/LaboratoryModels` (the models);
- `coupling/LaboratoryStudies` (the sweep comparison and the quantity checks);
- `laboratory/ExperimentalEnergy` (the cross-domain report).

## Quantities by domain

| Domain | Quantities (SI) |
|---|---|
| acoustic | pressure (Pa) |
| mechanical | acceleration, velocity, displacement, force, strain, stress |
| electrical | voltage (V), current (A), charge (C), power (W), electric field, impedance, S-parameters |
| thermal | temperature (K), temperature gradient (K/m), heat flux (W/m²) |
| magnetic | magnetic field (A/m), magnetic flux density (T) |
| optical | irradiance (W/m²) |
| general | energy (J), time, frequency, angle, full scale, dimensionless |

A heat flux and an irradiance share W/m². The unit alone gives a heat flux. A
column named "irradiance", or `# quantity: irradiance`, gives an irradiance,
because light falling on a surface is not a heat flux.

## Sweeps

A sweep holds values over a swept quantity, such as a cell's current over its
voltage, a generator's voltage over its load, or temperatures over depth. The
first column names the axis with its unit:

```text
# provenance: synthetic
# axis quantity: displacement
depth [mm], temperature [degC]
0.5, 126.46
1.0, 126.13
```

- The axis is converted to SI like any value (mm to m, degC to K). Its quantity
  and unit are kept in the record's `acquisition.axis`.
- The axis must increase. A file whose axis does not is refused, so sort it
  explicitly; the original stays as it is.
- Frequency with plain amplitude columns, such as `frequency [Hz], voltage [V]`,
  is a sweep over frequency. With `real`/`imag` or `magnitude`/`phase` columns
  it is a frequency response, as before.

The comparison kind `sweep` compares a sweep, or real values over time or
frequency, with a model or another dataset:
- on the overlap of the two axes, the prediction interpolated onto the
  measured points;
- with the RMS and normalized RMS, the worst point, the correlation, and the
  fraction within the combined expanded uncertainty;
- with the best alignment shift in the axis's unit, reported and never
  applied.

## Models

| Model | Observable | Axis | Physical parameters | Assumptions |
|---|---|---|---|---|
| `acoustic.helmholtz-gain` | \|p_cavity / p_incident\| | frequency | cavity and neck dimensions, speed of sound, viscosity | lumped, flanged mouth, radiation and viscous losses |
| `resonator.lumped` (existing) | receptance, mobility, accelerance | frequency | mass, stiffness, damping | linear, viscous |
| `magnetic.magnetostrictive-harvester` | load voltage, current, power, or coil field (peak amplitudes) | frequency | d33, s^H_33, mu^T_33, damping ratio, tip mass, coil resistance | linear about the bias; points beyond the linear field limit are counted and flagged |
| `electrical.thermoelectric-generator` | voltage, current, power, heat drawn, efficiency | load, hot temperature or temperature difference | Seebeck coefficients, resistivities, conductivities, contact resistance | constant properties; junction temperatures imposed |
| `optical.photovoltaic-iv` | current or power | terminal voltage | I_0, ideality, series and shunt resistance, collection fraction | single diode; black-body spectrum scaled to the irradiance |
| `thermal.layered-conduction` | temperature or dT/dx | depth from the hot face | each layer's conductivity, each contact resistance | steady, one-dimensional, constant conductivities |
| `conversion.electric-bell` | the Electric Bell's terminal voltage, load current or power, tip displacement or velocity (peak amplitudes; the power time-averaged) | frequency | modal damping ratio, d31, eps33^T, layer moduli, tip mass | the bell's reduced-order or modal chain, the source prescribed, linear (REQ-CHAT-20261128-072) |
| `thermal.evolution-probe` (existing) | temperature | time | the regions' thermal properties | the coupled engine's slab |

Each of the new models states its quantity and axis. A comparison, calibration
or validation against a dataset of another dimension or over another axis is
refused, with both named. Fitting a current model to a voltage, or comparing a
gradient with temperatures, fails rather than producing a number.

Calibration and validation are the laboratory's own (`MODEL_CALIBRATION.md`):
- bounds, priors and identifiability as for every model;
- validation on the calibration's own datasets refused as not independent;
- a calibration on synthetic data noted as verifying the method, not the
  physics.

## Energy by domain

A measured term may name its domain: `acoustic`, `mechanical`, `electrical`,
`thermal`, `magnetic`, `optical` or `chemical`. An unknown domain is refused,
and terms without one are grouped as "unstated".

`EvaluateEnergyBalance` returns `crossDomain` beside the ledger and the
accounting report:

| Field | Meaning |
|---|---|
| `domains` | per domain: input, output, dissipated and stored, each with its standard uncertainty, and the number of direct and derived terms |
| `conversions` | for each domain with an output: the fraction of the whole input leaving as that output, with its standard uncertainty (output and input combined as uncorrelated). It is a *conversion* when the output's domain is not an input's, and a *transmission* when it is. With several input domains the fraction is of the whole input, not attributed to one domain |
| `closure`, `attribution`, `residual` | the accounting module's judgement of the same ledger, the only verdict. The residual follows its convention: the change held less the net inflow |
| `synthetic` | the terms whose datasets are synthetic in the project. The Markdown begins with that warning |
| `notes` | terms sharing a dataset, where the uncorrelated combination is approximate; terms naming no dataset (stated values, not traceable); datasets the project does not hold; unstated domains |
| `markdown` | the report as Markdown |

Example `h-thermoelectric-bench.resonant` (`examples/laboratory/README.md`) uses
everything here:
- the module's Seebeck coefficient and resistivity are calibrated from a load
  sweep and validated on a repeat;
- the temperature profile through its spreader is compared with layered
  conduction;
- its energy is broken down by domain.

The data is synthetic, generated from closed forms stated in the headers, not by
the solvers it checks.

## Limits

- The magnetic and optical models are standalone devices, not fields of an
  architecture.
- Optical measurements other than a cell's I–V curve, such as reflectance or
  transmittance spectra and beam profiles, have no model.
- Magnetic flux density can be imported and compared between datasets, but no
  model predicts it yet.
- The cross-domain report names correlated terms but does not model their
  correlation.
