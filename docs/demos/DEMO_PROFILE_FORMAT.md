# Demonstration profile format (resonant.demo-profile, version 2)

One file per demonstration in `demos/profiles/<id>.json`. Version 1 profiles
are still read, through the migration to version 2 (`DEMO_VERSIONING.md`).

| Field | Meaning |
|---|---|
| `format`, `version` | `resonant.demo-profile`, 2 |
| `profileVersion` | the demonstration's own revision (a text, required); raise it when the demonstration changes |
| `id`, `name`, `description` | identity |
| `audience`, `domain` | who it is for; acoustic, mechanical, electromagnetic, cross-domain, optimization, experimental, automation |
| `status` | `available`, `partial` (then `remaining` says what is missing), `planned` (cannot be run) |
| `project` | the example project (relative to the resource root) |
| `workspace` | the initial panel |
| `requires` | capabilities (`python`) |
| `datasets` | the datasets it uses, each with its origin and terms (below; version 1: `data`, texts) |
| `sequence` | the sequence file |
| `expected` | expected observations, in words |
| `camera`, `visualization` | the initial view, applied when the run starts (below) |
| `screenshots` | screenshots of the help it corresponds to |
| `notes` | the presenter notes file |
| `durationMinutes` | estimated duration |
| `completion` | completion criteria |
| `limitations`, `remaining` | assumptions and limits; what a partial demonstration lacks |
| `story` | the seven answers: `problem`, `configure`, `calculate`, `meaning`, `inspect`, `value`, `assumptions` |

## Datasets (RES-DEMO-030, format 2)

```json
"datasets": [
  {"file": "examples/experiments/rlc_antenna_and_line.s2p", "origin": "synthetic"},
  {"file": "examples/computing/data/rapn-1-full-wave-A.json", "origin": "computed",
   "source": "a recorded run of configuration A by the acoustic FDTD solver"}
]
```

| Field | Meaning |
|---|---|
| `file` | relative to the resource root; or `description` for data that is not a file |
| `origin` | `measured`, `synthetic` (generated, never a measurement), `computed` (by Resonant, recorded), `supplied` (given material), `unstated` (a version 1 profile did not say) |
| `source` | how it was measured or made: instrument and date, generator, publication |
| `licence` | its terms; empty: those of the resources it comes with |
| `redistributable` | `false`: a demonstration package leaves it out unless the user authorizes it (`DEMO_PACKAGES.md`) |

A bundled profile written in format 2 states every dataset's origin, and its
files exist (`DemoVersioning.EveryBundledProfileIsCurrentAndItsDatasetsSayWhereTheyComeFrom`).

## The definition (RES-DEMO-022)

These fields are optional; a profile without them is read as before.
Demonstration D (`demos/profiles/demo-d-mechanical-resonance.json`) gives all of them, as do A-H since
REQ-CHAT-20261128-047.

| Field | Meaning |
|---|---|
| `objective` | the scientific objective, one sentence |
| `learningObjectives` | what the audience learns, a list |
| `capabilities` | the physics it needs, from the vocabulary below; when given, every calculation of the sequence must be listed |
| `simulation` | the initial simulation configuration, as an object that describes it (models, analyses, supports, projects) |
| `geometry`, `materials` | what the scene contains and what it is made of, in words, a list each |
| `timing` | `{"budgetSeconds": 600}`: the time limit of an unattended run (0 to 86400; 0 or absent: none); a run that exceeds it is stopped and recorded as failed |
| `verification` | numerical verification criteria (below) |
| `export` | `{"recordingProfile": "standard", "package": false}`: the recording profile (`preview`, `standard`, `high-quality`, `presentation`, `high-resolution`) and presentation package that Demo Studio preselects; your choices in Demo Studio, and command-line options, are what a run uses |

**Capabilities**: the `run` kinds (`acoustics.field`, `acoustics.focus`,
`full-wave`, `mechanics.modal`, `mechanics.harmonic`, `mechanics.transient`,
`mechanics.static`, `em.analyse`, `em.pattern`, `em.array`, `optimization`,
`experiment`, `computing.request`, `adaptive.study`, the laboratory's
`laboratory.import`, `laboratory.compare`, `laboratory.calibrate`,
`laboratory.validate`, `laboratory.apply`, `laboratory.preserve` and
`laboratory.report`) and the calculating
step actions (`workflow`, `python`, `experiment-data`, `wave-experiment` for
`animate` `prepare`, `electric-bell` for `bell` `prepare`, `resonant-pendulum` for
`pendulum` `prepare`).

**Initial view**: `camera` takes the `camera` step's parameters (`preset`,
`yaw`, `pitch`, `distance`, `zoom`, `target`, `grid`, `axes`);
`visualization` maps a domain to a quantity, for example
`{"acoustics": "decibels"}` (acoustics: magnitude, phase, instantaneous,
intensity, decibels; mechanics: displacement, normal, x, y, z, velocity,
acceleration, von-mises; em: magnitude, phase, instantaneous, decibels). They
are applied after the first `open-project` step, or before the first step of
a sequence that opens no project, and recorded in the manifest
(`definition.initialView`).

**Numerical verification criteria** check numbers the run computed:

```json
{"id": "first-bending-mode", "description": "first natural frequency against the Euler-Bernoulli cantilever, 16.33 Hz, within 3 %",
 "step": "modal", "pointer": "/frequenciesHz/0", "unit": "Hz", "min": 15.84, "max": 16.82}
```

- The number is read from the result that an earlier step recorded (`step`),
  or from a JSON file that an `export` step wrote into the run folder (`file`,
  a plain name). A criterion has exactly one of the two.
- `pointer` is a JSON pointer to a number. The range has `min`, `max` or
  both. `unit` and `description` are what the reader is told.
- Ids are unique within a profile.
- The criteria are evaluated after the last step. A criterion that fails, or
  that finds no number, fails the run with the reason. The run manifest lists
  each result (`verification`: id, value, passed, message).
- A `verify` step checks one criterion at its place in the sequence
  (`DEMO_SEQUENCE_FORMAT.md`).
- Where a step records numbers: the mechanics `run` step records
  `frequenciesHz` (the modal frequencies); `export` writes the automation
  contract's answer, for example `ResultsService/ListResults` with each
  field result's `frequency_hz` and `max_magnitude`.
- A range is derived from an independent calculation, stated in the
  description, never from the run it checks.

## Validation

`DemoProfile::validate`:

- an id, a name and a `profileVersion`, a known status, a sequence unless the
  profile is planned, `remaining` when it is partial;
- datasets with a file or a description, a known origin and known fields;
- `problem`, `calculate` and `assumptions` in the story;
- known capabilities and recording profiles;
- no empty entries in the lists;
- the initial camera and visualization checked like their steps;
- a time budget within 0 to 86400 s;
- criteria with one source, a JSON pointer, a range and a unique id.

When the library loads, `checkDefinition` matches the profile against its
sequence: the declared capabilities, a criterion's step, and a criterion's
file (some `export` step must write it). `tests/core/test_demo.cpp` loads
every bundled profile. It checks that the profile's project, notes,
screenshots and every project a step opens exist.
