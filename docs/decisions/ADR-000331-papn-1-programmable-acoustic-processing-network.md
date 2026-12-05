# ADR-000331: PAPN-1, a programmable acoustic processing network studied through the whole chain

**Status:** ACCEPTED
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261128-171 (Prompt 37 stage 9: section 18, the reference application)
**Requirements:** RES-PHC-094..097 (`docs/requirements/physical_computing.md`)
**Builds on:** ADR-000259 (physical computing; RAPN-1, the reference study), ADR-000294 (programmable physical computing), ADR-000304 (the Physical Computing Studio: programmed designs through the project's materials), ADR-000307 (Demonstration T: the shunted PZT-5A layer), ADR-000314 (field-programmable networks: profiles, switching)

## Context

The request asks for the first complete demonstration of programmable physical computation. It should
be a small network that can be analysed by hand, with:
- several resonators and defined couplings;
- electrically addressable material regions;
- configurable boundary conditions;
- several inputs and outputs;
- at least two configurations.

It asks for three defensible operations: a filter, an interference combination or cancellation, and
multi-channel features. At least one must show a genuine effect of the field-programmable material.

For each operation it asks for every stage: the task, the network, the encoding, the material
configuration, the control-field response, the physical response, the measurement, the decoding, the
digital reference, the comparison, and the error with its uncertainty. Nothing may be hardcoded. Where
the solver cannot couple a material mechanism, a reduced-order or sequential model may be used and
disclosed.

The audit found every stage already computed, but in separate requests:
- RAPN-1 (ADR-000259) has a reference study, but its network is not programmed: its configurations
  change necks, not materials;
- the programmed piston path of Demonstration T (ADR-000307) has one input and one output and runs one
  operation;
- `program` gives the control-field chain;
- `operation` runs on a programmed design through its materials;
- `benchmark` measures through the readout and runs the Monte Carlo spread;
- `operation-profile` and `switching` (ADR-000314) compare configurations.

Nothing ran a programmed network with several inputs and outputs through all the stages at once.

## Decision

1. **The network.** PAPN-1 (`tools/computing/make_papn1.py` -> `examples/computing/papn-1.resonant`)
   has:
   - two open Helmholtz resonators (the inputs);
   - three closed cavities (the outputs);
   - a neck from each resonator to its own cavity;
   - a rigid piston from each resonator into the shared cavity c2.

   Each piston's suspension is a programmable element: two axial strips of a region of Demonstration
   T's shunted PZT-5A material, referenced at its revision and not copied. The open and short circuits
   across the electrodes set the strips' stiffness, and so the band each piston passes into c2.

   There are four configurations:
   - open;
   - short;
   - split (piston 1 open, piston 2 short);
   - baffle-off (open, with the mouths' baffles removed).

   The first three differ only in their material state, the last only in a boundary condition. The
   microphone of c2 is listed first among the outputs. It is the output an operation reads unless it
   names another, so the benchmark and the profiles read the combining cavity.
2. **Operating points from the model.** The generator writes a sizing design first, then takes the
   operating points from its runs:
   - the filter's centre is the open state's band from input 1 into c2, rounded to the nearest hertz so
     that the time-domain test tones share a whole-period window, with its computed -3 dB width;
   - the cancellation's frequency is where the split state's two paths come closest to opposite
     (|1 + H2/H1| smallest on a 0.1 Hz grid).

   Only the piston damping (0.5 N s/m) was chosen with the cancellation in mind: at 2 N s/m the best
   residual was 0.33, and at 0.5 N s/m it is 0.07. The damping is labelled illustrative.
3. **One study through the request funnel.** `coupling::runPapnStudy` (request
   `{"kind": "study", "study": "papn-1"}`, beside `rapn-1`) composes the existing requests. It adds no
   new physics. It calls:
   - `program` for the control-field chain;
   - `operation` for each operation on each configuration;
   - `benchmark` for the Monte Carlo spread over the design's uncertainty model;
   - `operation-profile` and `switching` as independent code paths that must agree.

   The measurement is made in the study. The physical output tone passes through the design's readout
   (`computing::measure`: noise, quantization, band limit, calibration) with independent seeds, and the
   study reads its complex amplitude.
4. **Complex decoding.** The decoded value of a combination is complex, and its error is
   |decoded - reference|. Decoding only the real part would hide a residual in quadrature: in PAPN-1's
   split state that residual is almost all of the 0.036 error.
5. **What the material changes, computed.** Pairs of configurations that differ only in their
   material state are compared operation by operation. `materialChangesAnOperation` is true only when
   such a pair differs in what it realizes. Boundary-only pairs are reported apart.
6. **Sequential coupling, disclosed.** The strips' stiffness is computed quasi-statically at a material
   point and set as the suspension stiffness. The network does not act back on the material. The study
   states this among its limitations. The coupled electro-acoustic problem is not solved.

## Consequences

- Each of the three operations realizes in some configurations and not in others:
  - the filter is realized in open, split and baffle-off, and not in short, where the band falls by
    18 Hz;
  - the cancellation is realized only in split, with -22.8 dB suppression. Equal states add the two
    paths (+5.4 dB).

  The material state therefore changes the operation, and removing the baffles does not.
- The Monte Carlo answers are negative, and they are reported as computed:
  - the illustrative tolerances (piston mass 2 %, radius 1 %, strip stiffness 3 %) move the 0.8 Hz wide
    band by about ±10 Hz;
  - they break the cancellation's balance.

  A built PAPN-1 would have to be tuned and trimmed after manufacture. A capacitive shunt from the
  material's declared bank would be the natural trim, but this study does not do it.
- The lumped model of each open resonator alone differs from the plane-wave stepped duct by 12 %. The
  neck is short and wide, so the lumped end corrections dominate. The plane-wave model has only a
  baffled mouth, so the unbaffled configuration's mouths have no independent check. Both points are
  stated in the check.
- The study takes about 20 s, most of it in the benchmark's Monte Carlo (60 samples per operation and
  configuration).

## Alternatives considered

- **Extending RAPN-1 with programmable elements.** Rejected: RAPN-1's tests and documents fix its
  numbers, and its necks are not material. A second, programmed network keeps both studies honest.
- **Measuring through the benchmark's readout alone.** Rejected: the benchmark measures combinations
  only and decodes the real part. The filter's tones and the features' peaks would go unmeasured.
- **A coupled electro-acoustic model of the strips.** Out of scope: no solver couples the piezoelectric
  shunt to the lumped network dynamically. The request allows the sequential model if it is disclosed.
