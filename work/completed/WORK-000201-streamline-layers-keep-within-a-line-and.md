# WORK-000201: Streamline layers keep within a line and point budget whatever the dataset's size, and say what they leave out

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-03-a-streamline-layer-on-a-whole--req-chat-20261203-003.md
**Requirements:** RES-VIS-030, RES-VIS-080
**Decision:** ADR-000271
**Evidence:** VER-000203
**Test-Suites:** core, app
**Test-Run:** 20261203T212709-2179750

## Scope

REQ-CHAT-20261203-003 (BUG): a streamline layer seeded over a whole two-dimensional intensity field hung the application, and the Demo J test that tried it was killed (found while building Demo J, 87daa40, which avoids it with a dedicated flow dataset).

Root cause: no budget anywhere on the path. `render::LayerStackRenderer` seeded a streamline layer at every max(stride, 4)-th sample of the whole dataset and called `visualization::streamlines` with the default options: each line up to 20 000 steps or ten times the dataset's extent in each direction. On a closed or slowly crawling flow (an intensity field along the source line, a circulation) every line runs to those limits, so the work grows with the number of samples times the extent in cells. All of it happens inside one frame on the GUI thread (the layer is built in `sync()` at paint time). Measured at -O2 here: about 3 microseconds per point; on 1201 x 1201 samples of a circulation one line is about 34 000 points (0.1 s) and the layer seeded 90 601 of them, about 2.4 hours of work in one frame.

## Implementation

- `src/core/visualization/FlowLines.h`, `.cpp`: `FlowOptions::maximumPoints`, a point budget over the whole set (0: none, the default, so other callers are unchanged). The seeds share it evenly: each line's directions get at most their share of steps and a line cut there ends with `Termination::PointBudget` ("the line's share of the point budget"); when the seeds are more than the budget gives lines of `kMinimumPointsPerLine` (16), every n-th seed is traced, spread over the dataset. `FlowLineSet` records the seeds given, traced and cut and a `budgetNotice` (also in its notes). The total is bounded by the budget, and a cut line is exactly the beginning of the line the field gives (the same integrator steps). `seedsAcross(geometry, stride, maximum)`: seeds over a whole dataset with the stride raised until at most `maximum` seeds remain, computed from the counts before any seed is listed (a dataset of any size costs only the seeds kept), with a notice when the stride was raised.
- `src/core/visualization/Performance.h`, `.cpp`: `Budget::streamlines` (1 000 lines) and `Budget::streamlinePoints` (200 000 points, about 0.6 s of CPU at the measured rate), in the budget's JSON.
- `src/render/LayerStackRenderer.h`, `.cpp`: the streamline layer seeds through `seedsAcross` within the line budget and traces within the point budget; its notices (what it left out) are kept apart from its legend notes (`notices()`); `setBudget` gives the view its own budget and rebuilds what it bounds; a callback after each (re)build. The local seeding function is gone (replaced by `seedsAcross`).
- `src/app/VisualizationWorkspace.h`, `.cpp`: `notices()`, a `layersBuilt` signal queued after a frame that rebuilt layers (problems and notices are then current), and the Demo Studio's `layers screenshot` result carries the notices of the frame it grabbed.
- `src/app/VisualizationPanel.cpp`: the Diagnostics section lists what each drawn layer leaves out ("<layer> within the budget: ..."), refreshed on `layersBuilt` as well as on a change.

## Tests

- `tests/core/test_visualization_flow.cpp`, `VisualizationFlow.AStreamlineSetKeepsWithinItsBudgetsWhateverTheFieldsSizeAndSaysWhatItLeftOut`: a rigid rotation on 801 x 801 samples. The line budget: 201 x 201 seeds asked, at most 1 000 kept with the smallest stride that fits, stated; nothing stated without a limit or within it. The point budget: the set keeps within 200 000 points, every seed traced, the cut lines counted and ending with their reason, every point still on its seed's circle (truncated, not distorted), the notice in the notes. A budgeted line equals the first points of the unbudgeted one around the seed, point for point. More seeds than the budget gives: every 10th traced and said so. The budgets round-trip through JSON.
- `tests/app/test_layer_stack_render.cpp`, `LayerStackRender.StreamlinesOverAWholeLargeFieldKeepWithinTheBudgetAndSayWhatTheyLeaveOut`: the hang reproduced at the renderer: a streamline layer over 1201 x 1201 samples of a circulation (as it was: 90 601 lines of about 34 000 points, about 2.4 hours inside one frame, past the GUI group's 900 s timeout). Now it is drawn (2.1 s for the case here), states both budgets in its notices and notes; a tighter budget of the view's own rebuilds it and the statement follows; a field within the budget is drawn whole with nothing stated.
- `tests/app/test_visualization_panel.cpp`, `VisualizationPanelTest.AStreamlineLayerThatLeavesLinesOutSaysSoInTheDiagnosticsAndTheScreenshot`: in the main window, a streamline layer added by the Demo Studio's `layers add` on a 401 x 401 circulation; the `layers screenshot` result carries the line and point notices, and the dock's Diagnostics show them after the frame (`layersBuilt`).
- t2 run 20261203T212709-2179750: PASS, 14 groups (core 1730 cases in 4 shards, app/gui 217 cases, app/gui-demos 18 cases including Demo J, the static audits and layering).
- None of the cases measures wall-clock time: the bound is the budget, counted in lines and points.

## Regression impact and documentation

- Only streamline layers change. A layer within the budget is drawn as before (the seeds and every line unchanged). Above it, the picture has fewer lines or shorter ones, and the diagnostics, the legend notes and a screenshot step say so. Demo J's flow layer (stride 16 on its dedicated flow dataset) has far fewer seeds than the line budget; if a line of it reaches its share of the points it is drawn shorter and stated. Its choices are unchanged.
- `visualization::streamlines` without a budget is unchanged (the default `maximumPoints` is 0). The other callers of flow lines (pathlines, streaklines, tracers) are untouched.
- Docs: RES-VIS-030 (the point budget, `seedsAcross`) and RES-VIS-080 (the streamline budgets, the notices in the diagnostics and the screenshot result) in `docs/requirements/visualization.md`; `docs/visualization/PERFORMANCE.md` (budgets); the streamline row of `docs/visualization/TECHNIQUES.md`; the dock's help (Diagnostics). No ADR: ADR-000271 (budgets with stated decimation) is extended to streamlines as it decided for particles, glyphs and voxels.

## Traceability

REQ-CHAT-20261203-003 -> RES-VIS-030, RES-VIS-080 -> WORK-000201 -> evidence (pending)

## Transitions

- 2026-12-04T02:24:57.631287+00:00 created in active by agent-dev-20261203210017-7d90fb
- 2026-12-04T02:42:25.396249+00:00 active -> completed by agent-dev-20261203210017-7d90fb
