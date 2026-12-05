# ADR-000334: Touchstone files are read by the experiment framework, and the laboratory imports them

**Status:** ACCEPTED
**Date:** 2026-12-05
**Requirements:** `docs/requirements/laboratory.md` RES-LAB-003, `docs/requirements/automation.md` RES-DEMO-009
**Request:** REQ-CHAT-20261204-007
**Amends:** ADR-000227 (the laboratory), ADR-000211 (the electromagnetic domain's Touchstone reader)

## Context

Vector network analysers write their measurements as Touchstone files (`.s1p`, `.s2p`, `.sNp`). The
laboratory could not import one, which left Demonstration G partial:

- The laboratory imports CSV, TSV, JSON and WAV files (`laboratory/LabImport`). A Touchstone file was read
  only by the RF experiments of the Experiments panel, through `electromagnetics/Touchstone`.
- The laboratory may not include a physics domain (ADR-000227, `tools/check_layering.py`). It could not use
  that reader without breaking the rule, and a second reader would have two places to keep correct.
- Demo G's S11 data had no comparison with the layered-reflection model, even though the importer stores
  them as an s-parameter since REQ-CHAT-20261204-003.

A Touchstone file is a data format: frequencies, complex numbers and the reference impedance they are
normalized to. Reading it needs no electromagnetics.

## Decision

- **The reader moves to the experiment framework,** as `experiments/Touchstone.{h,cpp}` in
  `resonant::experiments`, unchanged (versions 1.1 and 2.0; HZ, KHZ, MHZ, GHZ; RI, MA, DB; per-port
  reference impedances; Y, Z, H, G, mixed-mode, noise data and triangular matrices refused).
  - The experiment framework holds the measurement records and the formats they come from. The domains and
    the laboratory may both include it.
  - `electromagnetics/Touchstone.h` keeps the names the electromagnetic module and the GUI use
    (`em::parseTouchstone`, `em::NetworkParameters`, ...) as using-declarations. No caller changes.
- **The laboratory imports Touchstone files** (`format` `touchstone`, chosen from an `.sNp` name in any
  letter case, or named as `touchstone` or the extension).
  - One dataset per S-parameter: an s-parameter [1] over frequency in hertz, named `S11`, `S21`, ...
    A two-port file gives four, in the order S11, S12, S21, S22.
  - The record keeps what the file states: the version, the number format, the frequency unit and every
    port's reference impedance (`acquisition.touchstone`). Its import step states the conversion: the
    frequency to hertz, magnitude and angle or dB and angle to real and imaginary parts.
  - `! key: value` comments are the metadata, as `# key: value` lines are in a table (in Touchstone `#` is
    the option line): provenance, instrument, uncertainty, note. The provenance and uncertainty rules of
    every import apply.
  - The report states the reference impedance as information: the S-parameters are normalized to it, and
    a comparison assumes the same reference.
  - A file the reader refuses is an error that gives the reader's reason, and creates no dataset.
- **A demonstration compares with the model at stated parameters.** The laboratory's comparison already
  accepts parameters with the model. Demo Studio's `laboratory.compare` step gains `model` `stated` with
  `parameters` (ids and values). Demo G compares its S11 data with the layered-reflection model at the
  parameters the synthetic data were generated with, and at the data sheet's values, before it calibrates.

## Consequences

- One reader for the whole application; the RF experiments, the GUI's EM controller and the laboratory
  read a file the same way.
- Demo G imports its calibration run as a network analyser writes it (`examples/laboratory/data/d-s11.s1p`,
  Touchstone 1.1, GHz, dB and angle, the values of `d-s11.csv`).
  - With the data sheet's values (permittivity 4.0, loss tangent 0.01), 28 % of the 201 points lie within
    the combined uncertainty: inconsistent. With the parameters the data were generated with (4.2, 0.02),
    99.5 % do, against the 0.91 a valid model reaches at least: consistent. That is a check of the method,
    possible because the data are synthetic. The calibration on the Touchstone file recovers 4.209 and
    0.01988, the same values as on the CSV file.
  - G stays partial for one reason: the laboratory has no antenna or RLC model, so the dipole's Touchstone
    file is compared in the Experiments panel and not calibrated.
- Not included: noise parameters (refused with the reason, as before) and Y or Z parameters (refused, not
  converted). A Touchstone file has no uncertainty of its own: the importer takes the `! uncertainty:`
  metadata or none.
