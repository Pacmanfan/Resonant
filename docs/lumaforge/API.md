# The LumaForge service interface

Every window of LumaForge works through one service, `LumaForgeService`
(`src/lumaforge/model/LumaForgeService.h`). Its operations take and return JSON by name, so a
script or an automation client can do everything the windows do. The automation transport
(a local endpoint and a Python client) comes with a later version; the operations are the
contract.

A call returns `{"ok": true, "result": ...}` or
`{"ok": false, "error": {"code": ..., "message": ...}}`. The codes are `invalid-argument`,
`not-found`, `failed-precondition`, `unavailable` and `io`.

| Operation | Arguments | Result |
|---|---|---|
| `service.describe` | | name, version, API version and the operations |
| `choices.list` | | the workflow's choices (light, projection, architecture, goal, quality, pattern, fabrication, material, target kind) |
| `capabilities.get` | | the physics capability matrix and what this version can calculate |
| `project.new` | `name?` | a new design from the preferences' defaults |
| `project.open` | `path` | open a `.lumaforge` file or a project folder (one inside the example library opens as an untitled copy) |
| `project.save` | `path?`, `folder?` | save (without a path: where it was saved) |
| `project.duplicate` | `name?` | an unsaved copy with a new id |
| `project.close` | | close the project |
| `project.get` | | the project document, notes, path and modified state |
| `project.rename` | `name` | rename |
| `project.setNotes` | `text` | replace the notes |
| `target.importImage` | `path` | import a PNG, JPEG, BMP or SVG as the target |
| `workflow.status` | | each step's state, the current step, the next step, the recommendation and the notes |
| `workflow.update` | `stage`, `settings` | change a step's settings (`stage` is 1 to 6 or a step id) |
| `workflow.confirm` | `stage` | confirm steps 1 to 4 |
| `examples.list` | | the example catalogue |
| `examples.open` | `id` | an untitled copy of an example |
| `revisions.list` | | the revisions |
| `revisions.create` | `summary?` | record the design as a revision |
| `revisions.revert` | `id` | restore a revision's design |
| `revisions.compare` | `from`, `to?` | the differences, field by field |

Example:

```json
{"operation": "workflow.update", "arguments": {"stage": "target", "settings": {"kind": "text", "text": "LUMA"}}}
```
