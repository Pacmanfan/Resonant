# Demonstration authoring

**Requirement:** RES-DEMO-028. **Decision:** ADR-000311. **Request:**
REQ-CHAT-20261128-044 (Prompt 29 step 12, sections 9.1 and 9.3).
**Sources:** `src/core/demo/DemoAuthoring` (the checked edits),
`src/core/demo/DemoValidation` (the check before a run),
`src/app/PresentationEditor` with `forms/PresentationEditor.ui` (the
workspace), `DemoController` (the environment, refusing, the manifest),
`DemoStudioPanel` (**Author...**, **Check**). **Tests:**
`tests/core/test_demo_authoring.cpp`, `tests/app/test_demo_authoring.cpp`.

**Demo Studio > Author...** opens the authoring workspace of the selected
demonstration. It is the presentation timeline (`PRESENTATION_SEQUENCES.md`)
with every part of the demonstration around it. The workspace edits the
demonstration's two files, its profile and its sequence. There is no third
representation. Every edit is checked as the file would be and refused with
the reason in the status line.

## The step bar

| Control | What it does |
|---|---|
| **Step** + **Add Step** | inserts a step of the chosen action after the selected one. It starts with the parameters the action needs. Where only the author knows (an object's name, a workflow), a placeholder is filled in, which the check reports until it is replaced |
| **Duplicate** | copies the selected step after itself, with a new id (`orbit-2` copies as `orbit-3`) and its own screenshot, export file or marker name |
| **Remove** | removes the selected step. Refused while another step reads its result (a number shown, a verification) |
| **New Demonstration...** | a new profile and a sequence of one step, with an id of lower-case letters, digits and hyphens |
| **Component** + **Use** | inserts a step that uses a reusable component after the selected one; the parameters without a default are left in `with` to fill in under Content (RES-DEMO-029, `REUSABLE_COMPONENTS.md`) |
| **Save as Component...** | saves the selected step as a camera sequence, visualization preset, presentation sequence or data display, or its annotations as an annotation set, among your components |

## The tabs

| Tab | Edits |
|---|---|
| **Timing** | the step's duration (a fixed pace), pace, place, scene transition, when its narration begins and when each annotation shows (RES-DEMO-025) |
| **Content** | the step's id, description, time limit, whether a run goes on when it fails, caption and provenance, narration, parameters (JSON), expected state (JSON) and annotations (a JSON list). A renamed step takes along what reads it: verification steps, numbers shown, the profile's checks |
| **Camera** | the keyframes of a camera step. **Add Key from View** records the viewport's camera (target, yaw, pitch, distance, field of view) at a time. The default time is 2 s after the last key, so the first key is reached from wherever the camera is. **Set Key from View**, **Remove Key** and **View Key** (or a double click: the viewport goes to the key). The step becomes a keyframe track (`CAMERA_CHOREOGRAPHY.md`) |
| **Visualization** | a visualization step's domain, quantity and animation. **Use Workspace Layers** writes the visualization workspace's layers, as they are, into the selected `layers` step (or a new one): an `ensemble` that replaces the stack (`VISUALIZATION_CHOREOGRAPHY.md`) |
| **Notes** | the presenter notes: free text, talking points, explanation, key results, warnings, the suggested narration duration. They are never shown to the audience or spoken |
| **Demonstration** | the profile's name, status, description, audience, domain, objective, learning objectives, limitations, duration, and its initial configuration: project, first workspace, initial camera and visualization (JSON), simulation configuration (JSON), time limit. **Save Profile As...** |
| **Recording** | the recording profile and presentation package that Demo Studio preselects (`VIDEO_PRODUCTION_GUIDE.md`) |
| **Validation** | **Check**: the report below, one row per problem |

Recording markers are `marker` steps. **Save Sequence As...** writes the
sequence. **Play** checks the demonstration and runs it as edited.

## Checked before a run

The check walks the sequence in order, against what this installation and
this machine provide. It knows which project is open, what an earlier step
may have changed, which layers the workspace holds after a `clear`, which
states were saved, and what earlier steps prepared or wrote.

| Part | What is checked |
|---|---|
| physics | every calculation's engine is provided: the kind of each `run`, workflows (they exist), Python (it runs), measured data, the wave experiment, the bell, the pendulum; the profile's capabilities and requirements |
| datasets | the profile's data files (`data`) and the files its steps import exist |
| geometry | every project it opens exists and can be read; the objects its steps select, expect, calculate on and annotate are in that project's scene |
| visualization | visualization domains and quantities, the profile's initial visualization, `layers` operations, the layers they name, saved states compared or restored |
| dependencies | numbers shown, verifications, computed sounds and a presentation's operations after `prepare` come after the step that makes what they read; the profile's checks read existing steps and written files |
| camera | shots, keyframes and paths are valid; bookmarks exist (bundled, the user's, the sequence's own); the objects they frame are in the scene |
| recording | the recording profiles exist; a frame rate; an encoder (ffmpeg) for a video; supplied sounds and voice-overs exist; a voice without a synthesizer |
| output | the output folder is, or can be made, a writable folder (the operating system is asked whether this user may create files there, so root and access lists count, not only the permission bits); free space for a recording; files written twice |
| components | checked first: every use of a reusable component expands (the component exists, fits there, gets its parameters); a component of this user's is a warning, as another installation needs it too. The other parts check the steps the uses became |

**Error** means the run would fail, or could not record or write.
**Warning** means it may not show what was meant. Examples: an object a
project action or a workflow may create; a layer the workspace must already
hold; a narration shown but not spoken.

The summary reads "Ready: 57 checks, no problems." or "Not ready: 57 checks,
2 errors, 0 warnings. geometry: pick: the object to select 'the-tower' is not
in the project ...".

**Where it is used.**
- Demo Studio's **Check** shows the report for the recording options chosen
  there.
- **Run**, a tour's stops and `--run-demo` do not start a demonstration with
  errors. Each error is named in the status line and the log.
- The workspace's **Play** refuses one and opens **Validation**.
- Every run records its report in its manifest (`validation`: `ok`,
  `errors`, `warnings`, what each part checked, and the problems).
- The engine's `start()` of a sequence of its own (automation, tests) records
  the report and leaves refusing to its caller.

## Limitations

- The camera's safety (solids, rates, the subject in view) is checked when a
  shot is planned during the run, against the scene as it is then.
- Datasets the run produces (the layers' datasets of its results) cannot be
  checked before it runs.
- Objects created by a project action, a workflow or Python are warnings.
- Every physics engine is compiled into Resonant, so the engine check finds
  unknown calculations, a missing Python and missing workflows.
- A step's content is edited as the JSON of the sequence file, not with a
  form per action.
- Reusable components are used and saved here; they are written and
  described in `REUSABLE_COMPONENTS.md` (RES-DEMO-029).
