# WORK-000253: PAPN-1, the programmable acoustic processing network through the whole chain

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-18-reference-application-progr-req-chat-20261128-171.md
**Requirements:** RES-PHC-094, RES-PHC-095, RES-PHC-096, RES-PHC-097
**Decision:** ADR-000331
**Evidence:** VER-000258
**Test-Suites:** core
**Test-Run:** 20261205T030546-2415260 (t2, all suites, PASS)

## Scope

REQ-CHAT-20261128-171 (Prompt 37 section 18) asks for PAPN-1, the first complete demonstration of
programmable physical computation. It should be a small, analysable acoustic network with several
resonators, defined couplings, electrically addressable material regions, configurable boundary
conditions, several inputs and outputs, and at least two configurations. It asks for three defensible
operations: filtering, an interference combination or cancellation, and multi-channel features. At
least one must show a genuine effect of the field-programmable material.

Each operation goes through every stage: task, network, encoding, material configuration, control-field
response, physical response, measurement, decoding, digital reference, comparison, and error with
uncertainty. Nothing may be hardcoded, and the limits of the material coupling must be disclosed.

Delivered:
- the design and its generator;
- the study `papn-1` through the request funnel;
- RES-PHC-094..097 and ADR-000331;
- tests and documentation.

Not delivered: a demonstration sequence in Demo Studio (not asked for), and a coupled
electro-acoustic model of the strips (the request allows a disclosed sequential model).

## Implementation

- `tools/computing/make_papn1.py` writes `examples/computing/papn-1.resonant` from Demonstration T's
  material project (the shunted PZT-5A layer, referenced at its revision).
  - The network: two open resonators (inputs m1, m2), three cavities (outputs; q2, the combining
    cavity, listed first so that operations, the benchmark and the profiles read it), necks r1-c1 and
    r2-c3, and pistons r1-c2 and r2-c2. Each piston's suspension is a programmable element on its own
    region.
  - The configurations: open, short, split (material only) and baffle-off (boundary only).
  - The operating points are taken from a sizing pass of the model:
    - the filter is centred on the open band to the nearest hertz (296 Hz), with its computed -3 dB
      width (0.79 Hz);
    - the cancellation runs at the split state's best |1 + H2/H1| (286.2 Hz, residual 0.072).
  - The piston damping (0.5 N s/m) was chosen for the depth of that residual and is labelled
    illustrative.
- `src/core/coupling/ComputingReferenceStudy.{h,cpp}`: `runPapnStudy(design, materials, job)`.
  - It composes the requests `program`, `operation`, `benchmark`, `operation-profile` and `switching`
    through `runComputingRequest`, so the material states are resolved as everywhere else.
  - It measures the output tone through the design's readout (`computing::measure`, independent seeds,
    rectangular tone read over whole periods).
  - It decodes:
    - the filter's tones over the peak gain;
    - a combination as a complex value;
    - the features as peaks with measured amplitudes.
  - It compares material-only and boundary-only pairs, checks the profiles' agreement and switching,
    compares the baffled resonator against the plane-wave duct, and answers whether each realized
    operation survives the Monte Carlo tolerances.
- `src/core/coupling/ComputingRequests.{h,cpp}`: the study kind accepts `papn-1` beside `rapn-1`, and
  the catalog text and header list it.

## Tests

`tests/core/test_computing_reference_study.cpp` adds four tests:
- `PapnIsASmallProgrammedNetworkWithBoundaryAndMaterialConfigurations`: the network's elements, the
  programmable elements, the material-only and boundary-only pairs, and the refusal without materials;
- `PapnRunsEveryOperationThroughTheWholeChainOnEveryConfiguration`: all eleven stages on 12 chains; the
  control field ends in positive element values; the tones are measured, decoded and compared; the
  cancellation's complex error and its agreement with the model within the readout's uncertainty; every
  feature peak within 5 % of a mode;
- `PapnsMaterialStateChangesWhatTheNetworkComputes`:
  - short lowers the band and loses the filter, and its elements are softer;
  - split cancels by more than 10 dB while equal states add;
  - the boundary changes no realization;
  - the profiles agree, and switching is reproducible;
- `PapnsChecksAndAnswersComeFromTheRuns`: time integration below 2 %, power balance below 1e-9, the
  resonator check below 20 %, the manufacturing answers, the same table on a second run and through
  the request funnel, and an unknown study refused.

Local run, build/debug in the worktree: `ComputingReferenceStudy.*` 5/5 pass (45 s).

Study numbers on 2026-12-05:
- the filter is realized in open, split and baffle-off (relative RMS 0.12, 0.17, 0.12) and not in short
  (the band at 277.86 Hz, relative RMS 1.30);
- the cancellation is realized only in split: -22.8 dB, decoded error 0.036 +/- 0.024 against the
  model's 0.036;
- materialChangesAnOperation is true;
- the Monte Carlo 95 % interval of the band centre is 20.2 Hz wide against a band 0.79 Hz wide, and the
  cancellation's error reaches 4.87 against 0.1; both are answered "no";
- the lumped and plane-wave resonator models differ by 12.4 %.

## Regression impact and documentation

Regression impact: the study kind's dispatch only (`rapn-1` unchanged); no existing model changed.

Documentation:
- new: `docs/computing/PAPN_1.md`, ADR-000331, DECISIONS.md and decisions.txt;
- requirements: RES-PHC-094..097 and their index line; RES-PHC-080 and -081 amended (PAPN-1 delivered;
  the remaining unmet criterion is the Studio's three methods as MCP tools);
- `IMPLEMENTATION_STATUS.md`: a PAPN-1 row and the Prompt 37 status;
- `FIDELITY_AND_LIMITATIONS.md` completion criteria, `DEMO_T.md`, Demo T's profile limitation and
  remaining list (DEMO_CATALOG.md regenerated);
- both architecture documents, `API_AND_MCP.md`, `docs/README.md`, `examples/README.md`;
- the help page `core-concepts/physical-computing.md` and the help coverage (`tools/help/coverage.py`,
  `DOCUMENTATION_COVERAGE.md` regenerated).

ADR-000307 is left as written: it records the context at its own date.

## Traceability

REQ-CHAT-20261128-171 -> RES-PHC-094, RES-PHC-095, RES-PHC-096, RES-PHC-097 -> WORK-000253 -> evidence (pending)

## Transitions

- 2026-12-05T07:31:13.257093+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T08:14:41.787755+00:00 active -> completed by agent-dev-20261204224355-fd84e4
