# Physical computing: validation procedures

**Status:** current (REQ-CHAT-20261128-152, ADR-000259). How every implemented kind of physical
computing is checked; each check is a test named in `docs/verification/REFERENCE_RESULTS.md`
(the registry test fails when an implemented kind has no row).

## Levels

1. **Closed forms** - an encoding's round trip, a single resonator's transfer, a free-field
   interference minimum at a half-wavelength path difference, the noncoherent orthogonal symbol
   error probability (Proakis 4.5-43), Schroeder multitones and band-limited noise against their
   formulas.
2. **Independent models of one system** - the lumped Helmholtz resonator against the plane-wave
   stepped duct; the free-field superposition against the FDTD grid; the lumped Helmholtz
   network against the full-wave model of its own geometry (`RAPN_1_FULL_WAVE.md`; with programmed
   pistons, `PAPN_1_FULL_WAVE.md`); the time
   integration against the phasor solution of the same model.
3. **Conservation** - the power balance of every harmonic run (supplied = dissipated by
   mechanism), the energy ledger of transients and reconfigurations.
4. **Digital references** - every operation's physical result against the digital computation of
   the same operation, with the error metric of the operation's precision.
5. **Measurement through the readout** - repeated measurements with independent noise against
   the propagated deviation; calibration from a reference record; distinguishable levels from
   the repeatability.
6. **The laboratory** - comparison, calibration (identifiability reported) and validation on data
   the calibration did not consume, with every dataset and result labelled
   (`EXPERIMENTAL_VALIDATION.md`).

7. **Numerical integrity** - each configuration's model checked for convergence, time step,
   frequency resolution, boundary, mesh, dispersion, energy, phase, stability, settling, sampling
   and material state, each with its status (`NUMERICAL_INTEGRITY.md`, REQ-CHAT-20261128-168).

## Programmed networks in the laboratory

A programmed device is identified through its material state (`EXPERIMENTAL_VALIDATION.md`): the
laboratory estimates the material's parameters (never the stiffness a state determines), on one run;
validates on another; and keeps the calibration as new revisions beside the originals. A calibrated
revision is a prediction of the calibrated model until a validation on unconsumed data passes.

## For a new device or operation

- add the kind to the catalog as `specified`, with its stage;
- implement it on an existing solver, with a closed form or an independent model as its
  reference and, where energy flows, its balance;
- mark it `implemented` with its reference text and add its registry row and test;
- state what the model omits in its computation record.

## Grid convergence of full-wave runs

A full-wave result is stated with two cell sizes: the change of each reported number between them
is its grid uncertainty (`fullWaveGridStudy`). The demonstration's 2 mm run is for display; the
stated agreement uses the recorded 1 mm reference.
