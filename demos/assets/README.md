# Demonstration assets

Demonstrations use the versioned example projects in `examples/` and the data
files bundled with them. Data that is not a real measurement says so in its
own header and in the profile's `datasets` (with its `origin`); demonstration G
uses `examples/experiments/rlc_antenna_and_line.s2p`, which is synthetic.

Put a new asset here only when no example holds it, label its origin
(measured, with instrument and date; or synthetic, with how it was made), and
list it in the profile's `datasets` with its `origin`, `source` and, when it
may not be passed on, `"redistributable": false` (a demonstration package then
leaves it out unless the user authorizes it). Do not store simulation caches or run output here.
