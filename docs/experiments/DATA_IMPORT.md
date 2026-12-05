# Importing Measurement Files

**Status:** current (REQ-CHAT-20261126-023, RES-LAB-003, -004; Touchstone: REQ-CHAT-20261204-007, ADR-000334), `laboratory/LabImport`.

## Formats

| Format | Layout |
|---|---|
| CSV, TSV | `# key: value` metadata lines, a header `name [unit]`, rows of numbers |
| JSON | `{"format": "resonant.dataset", "metadata": {...}, "quantity", "unit", "axis": {"name", "unit", "values"}, "values" or "real" and "imag"}`, or `{"scalars": [{"name", "quantity", "unit", "value", "uncertainty"}]}` |
| WAV | PCM 8/16/24/32-bit or 32-bit float. Each channel becomes a time series in digital full scale (uncalibrated) |
| Touchstone | `.s1p`, `.s2p`, ... `.sNp`, versions 1.1 and 2.0: `! key: value` comment lines, the option line `# <unit> S <RI, MA or DB> R <ohm>`, the network data. One s-parameter dataset per S-parameter (see below) |

NetCDF, TDMS, external HDF5 files and images are not imported.

The first column decides the kind of dataset:

- **`time [s]`:** a time series. Each other column is a channel. A column
  `<name> uncertainty [unit]` holds that channel's standard uncertainties.
- **`frequency [Hz]`:** a frequency response. The columns are `real` and
  `imag`, or `magnitude` and `phase` (deg or rad), with optional `coherence` and
  `uncertainty` columns. Without a phase column, the phase is marked not
  measured, and it is then never compared.
- **`x, y, z [m]`:** spatial points, followed by a value and an optional phase.
  The frame is taken from the `frame` metadata line.
- **any other quantity with its unit** (`voltage [V]`, `load [ohm]`,
  `depth [mm]`): a sweep, with values over the swept quantity. The axis is
  converted to SI and its quantity is kept in `acquisition.axis`; state it with
  `# axis quantity:` when the unit is ambiguous. The axis must increase, and a
  file that does not is refused rather than sorted. A `frequency [Hz]` column
  followed by plain amplitudes (no `real`/`imag` or `magnitude`) is a sweep over
  frequency. See `MEASUREMENT_DOMAINS.md`.

Metadata keys: `quantity`, `axis quantity` (a sweep's axis), `provenance`
(measured or synthetic), `instrument`, `sensor`, `domain`, `frame`,
`uncertainty` (a percentage or an absolute value), `sample rate`.

## Touchstone

Vector network analysers write their measurements as Touchstone files
(REQ-CHAT-20261204-007, ADR-000334). The laboratory reads them with the
experiment framework's reader (`experiments/Touchstone`), the one the RF
experiments use:

- **What it reads:** versions 1.1 and 2.0, any number of ports. The frequency
  is in Hz, kHz, MHz or GHz. The numbers are real and imaginary parts (RI),
  magnitude and angle in degrees (MA), or dB and angle (DB). Each port has a
  reference impedance (`R` on the option line, or `[Reference]` in version 2).
- **What it makes:** one dataset per S-parameter, an s-parameter [1] over
  frequency in Hz, named `S11`, `S12`, `S21`, `S22` (a two-port file gives four;
  version 1 writes them S11, S21, S12, S22). The phase counts as measured.
- **What the record keeps:** the file's version, number format, frequency unit
  and every port's reference impedance (`acquisition.touchstone`). The import
  step states the conversion: the frequency to Hz, and magnitude and angle, or dB
  and angle, to real and imaginary parts.
- **Metadata:** `! key: value` comment lines, with the same keys as a table's
  `#` lines (in Touchstone `#` is the option line). A Touchstone file states no
  uncertainty: give it as `! uncertainty: 0.0042`, an absolute value in the
  s-parameter's unit 1, or a percentage.
- **The report** states the reference impedance as information: the
  S-parameters are normalized to it, and a comparison assumes the same
  reference. A declared `quantity` other than an s-parameter is a warning.
- **Refused, with the reader's reason:** Y, Z, H and G parameters (not
  converted), mixed-mode data, noise parameters, triangular matrices, and
  frequencies that do not increase. A refused file creates no dataset.

The format is chosen from the file name (`.s2p` in any letter case), or named:
`touchstone`, or the extension (`s2p`).

## Units and conversions

Units are parsed by `foundation/Dimensions`, and the quantity follows from the
dimension:

- a quantity stated in the metadata or named by the column wins when the unit
  fits it. Every quantity is recognised by its name (`s-parameter`) or its
  identifier (`ScatteringParameter`), in any letter case, and a ratio is
  written `<quantity> per <quantity>`. An unknown stated quantity is an error,
  never replaced silently by the unit's quantity; a stated quantity the unit
  does not fit is a warning naming what was taken instead;
- an assumed quantity is reported;
- ratios such as m/N become a quantity per a quantity (Displacement per Force);
- W/m² is a heat flux unless the column or metadata names an irradiance.

Values are stored in SI. A conversion (for example kHz to Hz, mm/N to m/N, or deg to
rad) is recorded in the record's `acquisition.importSteps`, because a raw record has
no processing history. degC is converted to K by adding 273.15, and that is
recorded too.

## The import report

Every issue has a severity, a code, a message, and its row and column:

| Code | |
|---|---|
| missing-unit, unknown-unit | a column without a unit, or one that is not a unit of a measured quantity (error) |
| unknown-quantity | a declared quantity that is not a quantity, with the known names (error) |
| quantity-mismatch | a declared quantity the column's unit does not fit, with what was taken instead (warning) |
| malformed-row | the wrong number of fields, or a field that is not a number (error) |
| missing-value, not-finite | an empty field, NaN or infinity: kept as read (warning) |
| non-monotonic-time, duplicate-time | the axis does not increase (error) |
| inconsistent-sampling, sampling-mismatch | the time step varies, or differs from the stated rate (warning) |
| missing-column | an expected column is absent (error) |
| missing-metadata, missing-frame | no provenance, instrument or frame: no claim of traceability (warning) |
| empty, unreadable | nothing to read, or not the format (error) |

An import with errors creates no dataset. With `acceptPartial`, the rows that
could be read are kept, the rows left out are recorded on the records, and the
report is kept either way. Importing the same bytes again is recognized by their
SHA-256 and refused. The original file is kept read-only next to the project.
