# Reusable demonstration components

**Requirement:** RES-DEMO-029. **Decision:** ADR-000313. **Request:**
REQ-CHAT-20261128-045 (Prompt 29 step 13, section 9.2); REQ-CHAT-20261204-005
(components of an imported package; component files read through the
versioning migrations).
**Sources:** `src/core/demo/DemoComponents` (the format, parameters,
expansion, the timeline of uses), `demos/components/` (the bundled
components), `src/core/demo/Recording` (recording profiles added by
components), `DemoController` (the library, expansion before a run, saving the
user's), `PresentationEditor` (using and saving components), `DemoValidation`
(the components part), `Package` (the import's check of a package's
components). **Tests:** `tests/core/test_demo_components.cpp`,
`tests/app/test_demo_components.cpp`, `tests/core/test_demo_package.cpp`,
`tests/app/test_demo_packages.cpp`.

A component is a part of a demonstration written once and used by many:
a camera sequence, a visualization preset, a presentation sequence, an
annotation set, a recording profile or a scientific data display. A
demonstration names it; it never copies it.

## The file (resonant.demo-component, version 1)

`demos/components/<id>.json` (bundled) or `components/<id>.json` in the
user's data folder (the user's replace bundled ones with the same id), or
`demos/components/` in an imported package (below). A component file is read
through the versioning migrations (`DEMO_VERSIONING.md`): an older version is
read as the current one, in memory; a file without a version, older than the
oldest supported or written by a newer Resonant is refused with the reason, and
a folder reports it by its file name.

```json
{"format": "resonant.demo-component", "version": 1,
 "id": "orbit-reveal", "kind": "camera-sequence", "name": "Orbit reveal",
 "description": "Frames a subject, then goes round it.",
 "parameters": {"subject": {"description": "the object to frame", "default": "scene"},
                "seconds": {"default": 6}},
 "steps": [{"id": "frame", "action": "camera", "params": {"op": "focus", "object": "${subject}", "seconds": 2}},
           {"id": "orbit", "action": "camera", "params": {"op": "orbit", "degrees": 120, "seconds": "${seconds}"}}]}
```

| `kind` | Body | Used as |
|---|---|---|
| `camera-sequence` | `steps`, camera steps only | a `use` step |
| `visualization-preset` | `action` (`layers` or `visualization`) and its `params` | a `use` step (one step) |
| `presentation-sequence` | `steps` of any action (not `use`) | a `use` step |
| `data-display` | `steps` that show a result, typically with `value` annotations reading an earlier step | a `use` step |
| `annotation-set` | `annotations` | an annotation `{"kind": "set", "set": "<id>", "with": {...}}` |
| `recording-profile` | `profile`: width, height, fps, encoder {crf, bitrateKbps, preset, audioKbps}, antialiasing, renderQuality, clock, composition | a recording profile id, offered after the built-in ones |

**Parameters.** `${name}` in the body. A string that is exactly `${name}`
takes the value as given (a number stays a number); inside a longer string
it takes its text. A parameter without a default must be given. A name the
component does not declare is refused. Every component is checked when it is
read, with its defaults in place (else a parameter's `example`, else a
placeholder text): its steps as a sequence file's, its annotations as a
step's, its recording profile as a recording profile.

## Using one

```json
{"id": "reveal", "action": "use", "params": {"component": "orbit-reveal", "with": {"subject": "ex-me-beam"}}}
```

Before a demonstration is checked, laid out on the timeline or run, every
`use` step is replaced by the component's steps. Their ids are
`<use id>.<step id>` (`reveal.frame`, `reveal.orbit`), and every annotation of
kind `set` is replaced by the set's annotations. The use step's own
narration, caption, description, notes, annotations and transition go with
the first step it becomes, its pace with the last. The expanded sequence is
checked like any other: a data display's number read before it is
calculated, a missing parameter or component, or a component of a kind that
does not fit is refused with the use step named.

A run records every use in its reproduction record
(`reproduction.components`): the step, the component, its kind, origin
(bundled, user, package), version, SHA-256, parameters and the steps it
became.

## The bundled components

| Id | Kind | What it is |
|---|---|---|
| `orbit-reveal` | camera-sequence | frame a subject, then orbit it |
| `acoustic-pressure` | visualization-preset | the acoustic field's pressure (a quantity) |
| `mode-shape` | visualization-preset | a structure's computed motion, animated |
| `section-opening` | presentation-sequence | a recording marker with a title, the overview held for the narration |
| `field-scale-legend` | annotation-set | a diverging scale's legend with its title |
| `square-1080` | recording-profile | 1080 x 1080 for posts and slides |
| `computed-number` | data-display | a panel and the number an earlier step computed, as a callout |

## In the authoring workspace

The step bar's **Component** list and **Use** insert a `use` step after the
selected step; its parameters are written under **Content** (`with`). On the
timeline a use lasts as long as the steps it becomes, and their camera moves,
calculations, annotations and narration are drawn in their lanes. **Save as
Component...** saves the selected step as a camera sequence, visualization
preset, presentation sequence or data display, or its annotations as an
annotation set, among the user's components. The Recording tab and Demo
Studio offer the components' recording profiles.

## In a demonstration package

A package (`DEMO_PACKAGES.md`) carries the components its demonstration uses,
in `demos/components/`: the demonstration's own, Resonant's, or the author's
(with the authorization). When it is imported, its own components are loaded
with it, after the bundled and the user's, and its `use` steps and `set`
annotations resolve to them. A package's component replaces a bundled or user
component of the same id for that demonstration only; every other
demonstration keeps the library as it was. Its runs record these uses with the
origin `package`, and the authoring workspace offers them while it is open
there. The import refuses a package whose component does not read (for
example, one written by a newer Resonant).

## Checked before a run

The validation's ninth part, **components**: the uses expand (each one
named when it cannot), and a component of this user's is a warning, since
another installation needs it too. The other parts then check the steps the
uses became.

## Limitations

- A component's steps cannot use other components (one level).
- A `use` step's steps are the component's as it is when the demonstration
  is checked or run. Editing a component changes every demonstration that
  uses it.
- Recording profiles of components are added when the library loads. Before
  that (for example `--recording-profile` on the command line) only the
  built-in ones are known. A package's own recording-profile components are not
  offered among the recording profiles: those come from the bundled and the
  user's components.
- The component format has one version so far, so no older component file
  exists yet; when the format changes, its migration step runs whenever a
  component is read.
