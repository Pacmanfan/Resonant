# PAPN-1: the Programmable Acoustic Physical Processing Network

**Status:** current. Request: REQ-CHAT-20261128-171 (Prompt 37, section 18). Requirements:
RES-PHC-094..097. Decision: ADR-000331.

Example: `examples/computing/papn-1.resonant`, written by `tools/computing/make_papn1.py`. Code:
`coupling::runPapnStudy` in `src/core/coupling/ComputingReferenceStudy.h`.

PAPN-1 is the first complete study of programmable physical computation. It is a small acoustic
network whose programmable elements are regions of a field-programmable material, so the material
state of a configuration sets parameters of the network and so the operation it performs.

It runs on the application's material model, its lumped Helmholtz-network model and its readout model.
**Its dimensions, damping and material spread are illustrative. No PAPN-1 has been built or
measured.** Every number below comes from a run of the study, not from the document.

## The network

| Element | Description |
|---|---|
| r1, r2 | Open Helmholtz resonators: cavity radius 20 mm, length 30 mm; neck 12 mm x 5 mm with a flanged mouth. Each is driven at its mouth by a loudspeaker's blocked pressure (inputs m1, m2). |
| c1, c2, c3 | Closed cavities of 150, 100 and 80 cm³, each read by a microphone (outputs q1, q2, q3). q2 is listed first: it is the output an operation reads unless it names another. |
| n1, n3 | Necks from r1 to c1 (4 mm x 30 mm) and from r2 to c3 (4 mm x 25 mm). |
| p1, p2 | Rigid pistons from r1 and from r2 into c2: mass 0.1 kg, radius 10 mm, damping 0.5 N s/m (illustrative). |
| p1-strips, p2-strips | The programmable elements: each piston's suspension is two axial strips (20 x 1 x 0.05 mm) of a region of the shunted PZT-5A layer of Demonstration T, referenced at its revision. The circuit across the electrodes sets the strip's effective modulus Y_eff = Y^E / (1 - k31² C^T / (C^T + C_s)), and so its stiffness k = Y_eff w t / L. |

The network has four configurations:

| Configuration | Material state | Boundary |
|---|---|---|
| open | every strip open-circuited (the suspensions at their stiffest) | flanged mouths |
| short | every strip short-circuited (the suspensions at their softest) | flanged mouths |
| split | piston 1's strips open, piston 2's short | flanged mouths |
| baffle-off | every strip open | the mouths' baffles removed (unflanged radiation) |

Open, short and split differ only in their material state. Baffle-off differs from open only in a
boundary condition.

## The operations

1. **Band selection** (`frequency-selective-filter`): a band-pass from input 1 into c2. Its centre and
   width come from the model: the open state's band, rounded to the nearest hertz so that the
   time-domain test tones share a whole-period window (296 Hz), with its computed -3 dB width (0.79 Hz).
   The precision is the relative RMS of the normalized response against the second-order band-pass,
   with a tolerance of 0.2.
2. **Cancellation** (`cancellation`): the values a and b, encoded as the amplitudes of loudspeakers 1
   and 2, are combined in c2 with the requested weights {1, -1}. The frequency comes from the model:
   where the split state's two paths into c2 come closest to opposite (286.2 Hz). The precision is the
   absolute error of the decoded value, with a tolerance of 0.1.
3. **Features** (`feature-extraction`): the resonances of the three cavities' responses to input 1,
   with their amplitudes, phases and the channels' relations.

## The study

The study is `runPapnStudy(design, &materials)`, also available as the request
`{"kind": "study", "study": "papn-1"}`. It is computed with the project's field-programmable
materials and is refused without them. From Python:

```python
import json, resonant
from resonant_api.client import connect
path = "examples/computing/papn-1.resonant"
design = json.load(open(path))["extensions"]["physical-computing"]["designs"][0]
api = connect(project=resonant.project.open(path))
study = api.PhysicalComputingService.RunPhysicalComputing(spec={"kind": "study", "study": "papn-1", "design": design})
```

For every operation on every configuration, `chains` gives each stage:

| Stage | What it holds |
|---|---|
| `task` | The operation: kind, representations, parameters, precision. |
| `network` | The device, the configuration's boundary (node and coupling parameters, couplings removed), its configuration key, and the output read. |
| `inputEncoding` | Filter: the test signal at loudspeaker 1. Cancellation: each encoding with the drive it gives its channel. Features: the swept tone at loudspeaker 1. |
| `materialConfiguration` | The shunt across each region's cells. |
| `controlField` | The `program` chain for each element and cell: control input (the shunt), electric field (none: a passive shunt), constitutive response (Y_eff and its relation), strip geometry and stiffness, and the element value the network uses. |
| `physicalResponse` | Filter: peak, peak gain, -3 dB edges and width. Cancellation: the output phasor, the realized weights and the interference term. Features: the channels and their relations. |
| `measured` | The output tone read through the design's readout (`mics`: noise 2 mPa RMS, 16 bits, 5 kHz band) in 60 repeats with independent seeds. Filter: at each test tone. Cancellation: at the carrier. Features: at every peak of every channel. |
| `decoded` | Filter: each tone's measured amplitude over the response's peak gain. Cancellation: the complex value on input 1's scale. Features: each peak's frequency and measured amplitude. |
| `reference` | Filter: the digital second-order band-pass. Cancellation: a - b on the encoded values. Features: the damped natural frequencies of the model's eigenvalues. |
| `comparison` | The precision metric against its tolerance (`realizes`), the centre and width errors, each tone's error, the suppression, and each peak against its nearest mode. |
| `uncertainty` | The readout's U = 2 sigma over the repeats, and the manufacturing spread: the 95 % interval of the headline over 60 Monte Carlo samples of the design's uncertainty model (piston mass 2 %, radius 1 %, strip stiffness 3 %, all illustrative; the strips' spread stands for the material's). |

Beside the chains, the study reports:
- **`materialEffect`**: the pairs of configurations that differ only in their material state, with
  whether each realizes each operation. `materialChangesAnOperation` is true when such a pair differs.
- **`boundaryEffect`**: the pairs that differ only in the boundary.
- **`profiles`**: each operation's `operation-profile`, an independent code path. It must agree with
  the chains on which configurations realize the operation.
- **`switching`**: open, short, open, split, open, baffle-off, open. Each visit must give the same key,
  modes and transfer.
- **`checks`**:
  - each open resonator alone (baffled mouth): the lumped model against the plane-wave stepped duct;
  - the time integration against the phasor solution;
  - the power balance;
  - the profiles' agreement;
  - switching.
- **`answers`**:
  - the realizing configurations;
  - whether the material state changes an operation;
  - whether each realized operation survives the manufacturing tolerances.

## What it shows (a run on 2026-12-05)

| Configuration | Element stiffness (N/m) | Filter: peak, relative RMS | Realizes the filter | Cancellation: suppression, decoded error | Realizes the cancellation |
|---|---|---|---|---|---|
| open | 345 191, 345 191 | 295.81 Hz, 0.12 | yes | +5.4 dB, 0.93 | no |
| short | 304 549, 304 549 | 277.86 Hz, 1.30 | no | +5.4 dB, 0.93 | no |
| split | 345 191, 304 549 | 295.75 Hz, 0.17 | yes | -22.8 dB, 0.036 ± 0.024 | yes |
| baffle-off | 345 191, 345 191 | 295.81 Hz, 0.12 | yes | +5.5 dB, 0.94 | no |

- **The material state changes the operation.** Shorting every strip lowers each element's stiffness
  by 12 %. The band falls by 18 Hz, out of the filter's precision. Splitting the states makes the two
  paths into c2 nearly opposite: the realized weight of b is 1.003 at -175.9°, and the cancellation is
  realized. With equal states the paths add. The profiles agree, and switching reproduces every
  configuration bit for bit.
- **The boundary moves the response, not the operation.** Removing the baffles shifts the band by
  1 mHz and changes no realization.
- **The measurement agrees with the model.**
  - At the filter's centre the decoded gain is 0.895 ± 0.0007, against a reference of 1. The band peaks
    0.19 Hz below the requested centre, inside a band 0.8 Hz wide.
  - The cancellation's decoded error, 0.036 ± 0.024, matches the model's 0.036.
  - Every feature peak lies within 1.4 % of a mode of the model.
  - The weakest peaks (about 0.1 mPa per Pa in c3) are read with an SNR of only 5-9 dB.
- **The tolerances are not survived.** The 95 % interval of the band centre is 20 Hz wide, against a
  band 0.79 Hz wide. The cancellation's error reaches 4.9 against a tolerance of 0.1. A built PAPN-1
  would need tuning and trimming after manufacture, for example by a capacitive shunt from the
  material's bank. The study does not do this.
- **The independent model of each open resonator differs by 12 %:** lumped 1535 Hz, plane-wave duct
  1366 Hz. The neck is short and wide (length 0.42 of its radius, radius 0.6 of the cavity's), so the
  lumped end corrections dominate. The plane-wave model has no unbaffled mouth, so baffle-off has no
  independent check of its mouths.

## Limits

- **Sequential material coupling.** The strips' stiffness is computed quasi-statically at a material
  point (the 31 mode, a linear passive shunt) and set as the suspension stiffness. The network does not
  act back on the material, and no electro-acoustic problem is solved together. Switching between
  shunts is idealized.
- **Lumped acoustics.** There are no higher cavity modes and no mutual radiation between the mouths.
  The resistances are frozen in the time-domain runs. The pistons are rigid. The study is lumped. Its
  geometry is computed separately in the full-wave solver, in the open and short states
  (REQ-CHAT-20261130-008, `PAPN_1_FULL_WAVE.md`). There the combining cavity c2 follows the lumped
  network to a relative RMS of 2 %, and the open-to-short ratio of its peak pressure agrees to 0.3 %.
  Cavity c3, behind a neck four cells across, is not resolved well enough on that 2 mm grid to state an
  agreement.
- **Modelled transducers.** The loudspeakers and microphones are models. The feature frequencies come
  from the response on a 2001-point grid, not from an identification through the readout.
- **Illustrative values.** The dimensions, the damping and the spreads are illustrative. The piston
  damping was chosen low enough for a deep cancellation (at 2 N s/m the best residual was 0.33).

See also:
- `PAPN_1_FULL_WAVE.md`: PAPN-1's own geometry in the full-wave solver;
- `RAPN_1_REFERENCE_STUDY.md`: the unprogrammed reference network;
- `DEMO_T.md`: the programmed piston path and its material;
- `FIELD_PROGRAMMABLE_NETWORKS.md`: profiles and switching;
- `FIDELITY_AND_LIMITATIONS.md`.
