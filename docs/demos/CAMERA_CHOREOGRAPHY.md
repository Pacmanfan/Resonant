# Camera choreography

**Requirement:** RES-DEMO-024. **Decision:** ADR-000305. **Request:**
REQ-CHAT-20261128-036 (Prompt 29 step 4, the cinematic camera system).
**Sources:** `src/core/demo/CameraChoreography` (planning, paths, bookmarks,
safety), `src/app/CameraDirector` (playing a shot), `DemoController` (the
`camera` step), `DemoStudioPanel` (bookmarks). **Tests:**
`tests/core/test_demo_camera.cpp`, `tests/app/test_demo_camera.cpp`.

A demonstration's camera moves are planned and played by one choreography.
Only the viewport's camera moves; no scientific data is changed. A shot is a
function of time, so a recording on the frame clock (RES-DEMO-019) shows the
same camera at the same frame every time.

## The camera

The viewport's orbit camera: world Z is up; `target` is the focal point;
`yaw` is the eye's azimuth about Z from +X towards +Y; `pitch` is its
elevation; `distance` is from the eye to the target. Angles are in degrees
in JSON. `fov` is the vertical field of view (default 45 degrees). `near` is
the near clipping distance in metres; the default is 1 % of the distance.
`position` sets the eye directly, and the yaw, pitch and distance follow from
it and the target. There is no roll.

## The `camera` step

A step that gives only the classic pose (`preset`, `yaw`, `pitch`,
`distance`, `zoom` as a factor of the distance, `target`, `grid`, `axes`) is
applied at once, as it always was: it is a cut. Any other parameter makes the
step a **shot**. A shot is planned when the step starts, checked for safety,
played, and the step ends when it has played.

| Parameter | Meaning |
|---|---|
| `op` | move, orbit, pan, zoom, dolly, focus, bookmark, keyframes, path, fly, track (inferred when left out: `keys` → keyframes, `path` → path, `through` → fly, `targets` → track, `bookmark` → bookmark, `object`/`region`/`feature` → focus, else move) |
| `seconds` | the shot's duration; moves default to 2 s; orbit, path, fly and track need it |
| `transition` | `blend` (default: about the targets, the yaw the short way, the distance geometrically), `fly` (eye and target in straight lines) or `cut` |
| `easing` | `smooth` (default; starts and ends at rest), `ease-in-out`, `ease-in`, `ease-out`, `linear` |
| `lead` | path, fly, track: seconds of an eased lead-in from the camera to the path's start |
| `safety` | the safety rules of this shot (below) |
| pose fields | `bookmark`, `preset`, `object`, `region`, `feature` + `level`, `fill`, `fov`, `yaw`, `pitch`, `distance`, `zoom`, `target`, `position`, `near` |

The pose fields are applied in that order, each on what the previous ones
gave. A `bookmark` gives a direction and framing. `object`, `region` or
`feature` set the focal target and frame it, keeping the direction. The
remaining fields override.

### Operations

| `op` | Parameters | What the camera does |
|---|---|---|
| `move` | pose fields | goes to the pose |
| `focus` | `object` (name or id), `region` (a reference or `{min, max}`), or `feature`: `peak` (the maximum of the field the viewport shows) or `above` with `level` (where the field is at or above that fraction of its peak); `fill` (fraction of the view's height, default 0.9) | turns to and frames the subject |
| `bookmark` | `bookmark`; optional `object` (another subject from the same direction), `fov`, `fill` | goes to the bookmark |
| `orbit` | `degrees` (default 360; negative turns clockwise), `around` (a point or reference; default the target), `pitch`, `distance` and `fov` at the end | goes round the centre, looking at it |
| `pan` | `by` [right, up] in fractions of the view's height, or `offset` [x, y, z] in metres | moves eye and target together |
| `zoom` | `factor` (2 magnifies twice: tan(fov/2) halves) or `fov` | changes the lens, not the position |
| `dolly` | `factor` (2 goes halfway closer) or `distance` | moves along the line of sight |
| `keyframes` | `keys`: [{`time`, pose fields, `transition`, `easing`}], times increasing | through every key at its time; the shot lasts until the last key |
| `path` | `path` (below) | follows the path |
| `fly` | `through` (at least two points), `look` (`ahead`, a point or a reference) | a fly-through along a spline |
| `track` | `targets` (points) or `object` | the target follows the points (or goes to the object); the eye keeps its offset |

### Paths

| `kind` | Fields |
|---|---|
| `circular` | `centre`, `radius`, `height` (of the eye above the centre), `start` (azimuth, degrees), `sweep` (degrees, default 360); unspecified values come from the camera as it is |
| `elliptical` | as circular, with `radii` [a, b] and `rotation` (the a axis's azimuth) |
| `linear` | `from` (default: the eye), `to`; `focus` or `targets` [at the start, at the end] |
| `spline` | `points`: a centripetal Catmull-Rom spline through every point, at an even speed |
| `waypoints` | `points`: user-defined straight stretches at an even speed |
| `follow` | `targets` or `object`: the target's path; `offset` [x, y, z] is the eye's place relative to it (default: as it is) |

Every path may have `focus`: a point, a reference (an object, the scene, the
selection or the field), or `ahead` to look along the way it goes. The
default is the centre for circles and ellipses, and the camera's target
otherwise. `fov` blends to a new lens. `relativeTo` (an object, `scene` or
`selection`) makes it **geometry-relative**: positions are about that
subject's centre, and lengths are in its bounding radius. For example,
`{"kind": "circular", "relativeTo": "ex-me-beam", "radius": 3, "height": 1}`
circles any beam at three times its size.

### Never abrupt unless asked

A shot starts where the camera is. When a path's start, or a key at time 0,
is somewhere else, the shot is refused. Give it a `lead` (an eased lead-in)
or ask for `transition: cut`. A cut is the only movement exempt from the rate
limits.

## Bookmarks

`demos/cameras/bookmarks.json` (`resonant.camera-bookmarks`, version 1) holds
the views every demonstration can use. Each one frames a **subject** from a
direction, so it works in any project:

| Id | Subject | Direction |
|---|---|---|
| `overview` | the scene | yaw -60, pitch 25 |
| `front` | the scene | yaw -90, pitch 0 |
| `side` | the scene | yaw 0, pitch 0 |
| `top` | the scene | yaw -90, pitch 89 |
| `isometric` | the scene | yaw -45, pitch 35.264 |
| `close-up` | the selection (fill 1.3) | yaw -60, pitch 25 |
| `field` | where the field shown is above half its peak | yaw -90, pitch 30 |

`fill` is the fraction of the view's height that the subject's bounding
sphere fills (0.9 frames it like Frame All). A sequence may define its own
bookmarks (`"bookmarks": [...]`, with the same fields). A relative bookmark
has `subject`, `yaw`, `pitch`, `fill` and `fov`. An absolute bookmark has
`camera` with `target`, `distance`, `yaw`, `pitch`, `fov` and `near`. When
two bookmarks share an id, a later one wins: bundled first, then the user's,
then the sequence's own. A bundled sequence that names an unknown bookmark is
reported when the library loads.

In **Demo Studio**, the **Camera** row offers every bookmark. **Go** moves the
viewport there, eased over two seconds and held by the safety rules. **Save
View...** stores the viewport's camera under a name as one of your own, in
`camera-bookmarks.json` in your data folder. Your saved views can then be used
in every demonstration.

## Safety

Before a shot plays, it is sampled at least 60 times a second (and at least
33 times). While it plays, it is held to the same rules.

| Rule | Default | Field |
|---|---|---|
| the eye stays out of solids (objects with a shape of their own; calculation regions and markers are not solids), by a parity test against the drawn surface | every solid | `avoid`: names or ids |
| the eye keeps a clearance from a solid's surface, and at least 1.5 times the near plane | 1 % of the scene's radius | `clearance` |
| no extreme zoom: distance limits | 0.5 % to 50 times the scene's radius | `minDistance`, `maxDistance` |
| field of view limits | 5 to 120 degrees | `minFov`, `maxFov` |
| the subject stays in view, its centre inside the view less a margin, and it fills at least a minimum | the shot's focus; 5 % margin; 2 % | `subject` (a reference or [x, y, z]), `margin`, `minFill` |
| no disorienting turn: the view's direction, and the scene sweeping across it as the eye moves | 90 degrees/s | `maxTurnRate` |
| no disorienting zoom: the framing (distance and lens) | 8 times in a second (2.079 e-folds/s) | `maxZoomRate` |

`mode` sets what happens when a rule is broken:

- `correct` (the default) holds the zoom and the lens at their limits. It
  pulls the eye back along its line of sight to the nearest place that is
  clear of every solid; the boundary is found by bisection, so a camera that
  moves in on a structure stops smoothly at its clearance. A lost subject, a
  turn or zoom faster than the limit (pulling the eye through a solid to its
  far side is such a jump), or an implicit start cut refuses the shot.
- `check` refuses the shot on any broken rule.
- `off` checks none of these rules. It must be asked for.

In every mode, `off` included, a shot that gives a camera that is not a
number (a NaN or an infinity in its target, distance, yaw, pitch, field of
view or near plane) at any sample is refused: "the camera is not a number at
t s". The director never applies such a camera either (the viewport keeps
the one it had), nor do the presentation controllers' camera eases
(`render::CameraPose`); a recording never writes one (that frame has no `camera`
and the recording lists the error), and a bookmark cannot save one.

The limits never pull the camera away from where the shot starts. A refused
shot fails its step with the reasons. The step's result keeps the safety
report: samples, corrections, violations, the fastest turn and zoom, and the
closest approach to a solid.

## What a run records

A shot step's result has `shot` (the operation, duration, segments, start and
end cameras, the subject and the safety settings) and `safety` (the report).
The reproduction record's camera after each step, and each frame's camera on
the frame clock, include the field of view. **Back** shows a shot's end
camera again without moving. The recording's frame estimate counts a shot's
seconds.

## Limitations

- There is no roll, and pitch is held within ±89 degrees.
- Visibility is a frustum test of the subject's centre and its apparent size.
  A subject hidden behind another object is not detected (there is no
  occlusion test).
- The parity test assumes closed surfaces. An open sheet has no inside, but
  its clearance is still kept.
- A field feature is read from the field the viewport shows (acoustic,
  electromagnetic or full-wave grids). Large grids are read at a stride that
  keeps about 200 000 samples. The visualization workspace's layers are not
  read yet.
- The three presentation controllers (the Living Wave Engine, the Electric
  Bell, the Resonant Pendulum) keep their own one-segment camera eases.
  Demonstrations A-H move by eased shots (REQ-CHAT-20261128-047,
  `DEMOS_A_TO_H_UPGRADE.md`): D orbits its beam, C its reflector, E its dipole.
