# WORK-000215: The cinematic camera's orbit test read its camera poses through a dangling Eigen expression; no camera pose with a NaN is applied or recorded

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-04-the-cinematic-camera-s-orbit-s-req-chat-20261204-001.md
**Requirements:** RES-DEMO-024
**Decision:** ADR-000305
**Evidence:** VER-000214
**Test-Suites:** app, core
**Test-Run:** 20261204T013801-3907078 20261204T023203-4192952 20261204T031327-272629 20261204T034045-425681

## Scope

REQ-CHAT-20261204-001 (BUG): `DemoCameraTest.AShotPlaysFrameByFrameOnTheFrameClockAndEndsWhereItWasPlanned` (`tests/app/test_demo_camera.cpp`, from REQ-CHAT-20261128-036) failed in the CMake tree (Debug, `-g0 -O1`) on every frame of the orbit: the eye's distance from the subject NaN, and the turned angle -31.5 degrees at the first frame instead of the eased 0.104 degrees. It passed in the qmake tree (`-O2`).

Root cause, in the test, not in the camera: its helper `eyeOf` was a lambda without a return type that returned `Vec3(target) + d * Vec3(direction)`. With `auto` return type deduction, that is Eigen's unevaluated expression of the sum, which refers to the two `Vec3` temporaries of the lambda's body. They are destroyed when the lambda returns, so `const Vec3 eye = eyeOf(...)` evaluated the expression from dead stack memory: undefined behaviour. What it read depended on what the compiler had put in those stack slots by then. In the CMake build (`-O1`) they were reused, hence NaN and -31.5 degrees. In the qmake build (`-O2`) they still held the right values, so it passed by luck.

The production camera code was correct in every build: `CameraChoreography`, `CameraDirector`, render::Camera's near clip, the viewport and DemoController's camera step. The defect was the test's dangling Eigen expression alone. The failing CMake binary (the lead's CMake build of master, run alone under xvfb-run) was rerun under gdb, with its run folder copied out before the test removed it. Its `frames/frames.json` holds the orbit exactly as planned: the target at the beam's centre (0, 0, 0), the distance 0.7272099302913675 on every frame (to the last bit or one ulp), the pitch 25 degrees, and the yaw going from -60 to +30 degrees along the quintic easing (-59.8958, -59.2296, -57.6049, ... 29.8958, 30.0). Every recorded number is finite.

The same pattern, compiled alone (a scratch copy of the lambda), gives garbage at `-O0`, `-O1` and `-O2`, and AddressSanitizer reports `stack-use-after-scope` inside Eigen's evaluation of the returned expression. A scan of `src/`, `tests/` and `python/` (a scratch script) found no other use of the pattern. It looked at every lambda without a trailing return type, its header on one line or several, for a `return` whose top-level expression combines Eigen operands, and at `auto` functions and `auto` locals bound to Eigen arithmetic. Run on HEAD's copy of the test, it flags the original `eyeOf`. In the tree it flags only one other lambda, a scalar ternary in `BellPresentationController.cpp` (`... : 0.0`), which is not an Eigen expression. Every other Eigen-returning lambda wraps its result in `Vec3(...)` or returns a scalar, a bool or `.normalized()` (a plain vector). The `auto` locals are all bound to function results.

As asked, every place a camera pose is applied or recorded now refuses one that is not a number (a NaN or an infinity).

## Implementation

- `tests/app/test_demo_camera.cpp`: `eyeOf` returns `Vec3` (`-> Vec3`), so the sum is evaluated inside the lambda while its vectors live. Each recorded frame's camera is checked to be present with finite numbers. The overview's single frame is an `ASSERT` (its `.back()` is read next).
- `src/core/demo/CameraChoreography`: `CameraState::finite()`. `checkShot` refuses a shot that gives a camera that is not a number at any sample ("the camera is not a number at t s"), in every safety mode, `off` included (`off` still checks none of the safety rules). Rates are measured between finite samples only. A bookmark whose saved camera is not a number does not validate, so it is never saved or loaded.
- `src/app/CameraDirector`: `apply()` returns false and leaves the camera as it was for a state that is not finite. `show()` keeps the viewport's last camera when a shot that was never checked gives such a state, logs it once, and counts it (`refusedCameras()`).
- `src/render/CameraPath`: `CameraPose::finite()`. `applyTo()` returns false and leaves the camera as it was for a non-finite pose. That covers the camera eases of the Living Wave Engine, the bell, the pendulum and the visualization workspace.
- `src/app/DemoController.cpp`: `cameraPose()` is null for a camera that is not a number. A recorded frame then carries no `camera`, and the recording lists the error ("frame N: the camera is not a number ..."). Such a pose is never added to the reproduction record's keyframes. A profile's initial view and a shot shown again by Back fail rather than apply such a camera.

## Tests

- `DemoCameraTest.AShotPlaysFrameByFrameOnTheFrameClockAndEndsWhereItWasPlanned`: fixed as above, and checks every frame's camera is finite.
- New `DemoCameraTest.ACameraThatIsNotANumberIsNeverAppliedPlayedOrRecorded` (app):
  - `CameraDirector::apply` and `render::CameraPose::applyTo` refuse a NaN or an infinity in each field and leave the camera.
  - An unchecked shot that gives NaN is refused by `checkShot` and never moves the viewport when the director plays it.
  - With the viewport's camera made NaN, a frame-clocked recording's orbit step fails with "not a number", the camera is left as it was, no frame records a pose, and the recording reports the error.
  - A cut to a bookmark gives the camera a number again.
- New `DemoCamera.AShotWhoseCameraIsNotANumberIsRefusedInEverySafetyMode` (core):
  - `CameraState::finite()` for each field.
  - An orbit from a NaN camera is refused in the modes correct, check and off.
  - The same orbit from a finite camera is finite at 401 times.
  - A cut to a bookmark recovers.
  - A bookmark with a NaN camera does not validate.
- t2 run 20261204T013801-3907078 (qmake tree, `--build --jobs 2`): PASS. 14 of 14 groups: core/unit 1781 cases, app/gui 242, app/gui-demos 18, audits, layering. The three camera cases above ran in it.
- After the request's commit (aaccc25), master was merged into the track three times. Each merge kept both sides' manifest rows. The last two merges also merged other requests' changes to `src/app/DemoController.cpp` automatically, with this request's guards kept. Every merge was followed by a t2 on the merged tree (`--build --jobs 2`), each PASS with 14 of 14 groups: 20261204T023203-4192952 (with the Distributed Physical Systems Studio; core/unit 1797, app/gui 247, app/gui-demos 18), 20261204T031327-272629 (with the demonstration authoring workspace; core/unit 1802, app/gui 249, app/gui-demos 18), 20261204T034045-425681 (with the per-demonstration Demo Studio cases, the FPM Studio and the reusable demonstration components; core/unit 1816, app/gui 257, app/gui-demos 37). The last of them covers the code published.
- The CMake tree (`build/cmake-verify`, Debug, `-g0 -O1`, where the case failed): rebuilt with this change and run under `xvfb-run -a -s '-screen 0 1920x1080x24'` with a private HOME, XDG_RUNTIME_DIR and TMPDIR. The failing case alone: PASS. `DemoCameraTest.*`: 5 of 5 PASS. `Demo*`: 33 of 33 PASS (DemoCameraTest, DemoStudioTest including every demonstration, DemoWalkthroughTest).
- Sanitizers (scratch, not committed): `CameraChoreography.cpp` and `tests/core/test_demo_camera.cpp` compiled with `-O1 -fsanitize=address,undefined -fsanitize-address-use-after-scope` and linked against the CMake tree's core library. All 10 `DemoCamera.*` cases pass with no AddressSanitizer or UBSan report (`detect_stack_use_after_return=1`). The original `eyeOf` pattern, compiled alone the same way, is reported as `stack-use-after-scope` in Eigen's evaluation of the returned expression.

## Regression impact and documentation

- Behaviour changes only for a camera that is not a number, which no correct path produces. It used to be applied (drawing nothing) and written to JSON as `null`, a frame index that a reader then failed on. It is now refused, and the recording says so. `checkShot` in mode `off` still checks none of the safety rules; it only refuses a camera that is not a number.
- Docs: RES-DEMO-024 in `docs/requirements/automation.md` ("Always a number"). `docs/demos/CAMERA_CHOREOGRAPHY.md` (Safety). No ADR: ADR-000305's design stands, and this adds a guard to it.

## Traceability

REQ-CHAT-20261204-001 -> RES-DEMO-024 (ADR-000305) -> WORK-000215 -> VER-000214

## Transitions

- 2026-12-04T06:20:20.918635+00:00 created in active by agent-dev-20261204011430-858dc6
- 2026-12-04T07:02:54.988026+00:00 active -> completed by agent-dev-20261204011430-858dc6
