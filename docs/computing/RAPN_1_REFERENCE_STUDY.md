# RAPN-1: the Reconfigurable Acoustic Physical Processing Network

**Status:** current (REQ-CHAT-20261128-150, RES-PHC-040..042, ADR-000259). Prompt 36, section 15.
Example: `examples/computing/rapn-1.resonant`. Code: `src/core/coupling/ComputingReferenceStudy.h`.

RAPN-1 is the first end-to-end study of physical computing: a small acoustic network whose
behaviour can be understood and checked, run on the application's lumped Helmholtz-network model
and read through modelled microphones. **Its dimensions are illustrative; no RAPN-1 has been built
or measured.** Every number below is computed when the study runs.

## The network

| Element | Description |
|---|---|
| resonators 1 and 4 | open Helmholtz resonators (cavity radius 30 mm, length 60 mm; necks 8 mm x 20 mm and 7 mm x 25 mm), each driven at its mouth by a loudspeaker's blocked pressure (inputs m1, m4) |
| resonators 2 and 3 | closed cavities (25 mm x 50 mm and 22 mm x 45 mm) with microphones (outputs p2, p3); cavity 1 has one too (p1) |
| necks | 1-2 (5 mm x 30 mm), 1-3 (4 mm x 35 mm, with a removable plug), 4-2 (5 mm x 30 mm) |
| configurations | A: all coupled; B: neck 1-3 plugged; C: neck 1-2 lengthened to 45 mm by a sleeve |

## The operations

1. **Band selection at cavity 2**: the transfer from mouth 1 to cavity 2 against a band-pass of
   250 Hz centre and 30 Hz width.
2. **Cancellation in cavity 2**: inputs at both mouths, the second meant to cancel the first.
3. **Features of three cavities**: the resonances, amplitudes, phase relations and channel ratios
   of the transfers from mouth 1.

## What the study reports

`runRapnStudy(design)` (also the request `{"kind": "study", "study": "rapn-1"}`):

- **table**: every operation on every configuration - headline, precision metric against its
  tolerance, whether the configuration realizes it, configuration key;
- **effect**: what changing the configuration changes (lengthening the neck lowers the band cavity
  2 selects; plugging the neck to cavity 3 silences it and removes resonances);
- **cancellation**: for each configuration, the frequency between 100 Hz and 1 kHz at which its two
  paths to cavity 2 come closest to cancelling (|1 + H24 / H21| smallest, from its transfer), and the
  cancellation run there - the operating point is chosen from the model, and the study says so;
- **checks**: each open resonator's lumped resonance against the plane-wave stepped-duct model (an
  independent model of the same resonator), the time integration against the phasor solution of the
  same model, the power balance of every harmonic run;
- **measurement**: the cancellation measured through the cavity microphones (16-bit, 2 mPa noise,
  5 kHz bandwidth), repeated: repeatability, SNR, distinguishable levels, cost inside the stated
  (illustrative) boundary;
- **answers**: which configurations realize each operation within its precision, and how deep the
  cancellation is, from the numbers above.

## Limits

- A lumped acoustic model: no higher cavity modes, no mutual radiation between the mouths, the
  resistances frozen at a reference frequency in time-domain runs.
- The loudspeakers and microphones are models; nothing is measured.
- No full-wave model of the network's geometry is compared: the independent check is per
  resonator (the plane-wave duct model), not of the coupled network.
