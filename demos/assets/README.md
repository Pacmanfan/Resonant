# Demonstration assets

`<id>/` holds a demonstration's kept assets (RES-DEMO-010, `docs/demos/DEMO_ASSETS.md`):
`preview.png` (the main window after a named step of a recorded run), `thumbnail.png`
(made from it), `results.json` (the run's scientific result summary) and `assets.json`, which
says for each file how it was made, from which run, and its SHA-256. Make them with
`resonant --run-demo <id> --demo-assets demos/assets`; never edit them by hand. A file in a
folder that `assets.json` does not list has no provenance and fails the tests.

## Data

Demonstrations use the versioned example projects in `examples/` and the data
files bundled with them. Data that is not a real measurement says so in its
own header and in the profile's `datasets` (with its `origin`); demonstration G
uses `examples/experiments/rlc_antenna_and_line.s2p`, which is synthetic.

Put a new data file here (beside the `<id>/` folders, never in one) only when no example holds it, label its origin
(measured, with instrument and date; or synthetic, with how it was made), and
list it in the profile's `datasets` with its `origin`, `source` and, when it
may not be passed on, `"redistributable": false` (a demonstration package then
leaves it out unless the user authorizes it). Do not store simulation caches or run output here.
