# WORK-000292: LumaForge logo variations of concepts 1, 3, 4 and 9

**Status:** completed
**Type:** DOCUMENTATION
**Request:** requests/processing/2026-12-06-logo-follow-up-i-like-the-3-wi-req-chat-20261206-031.md
**Requirements:** RES-LUMA-002
**Evidence:** VER-000296
**Test-Run:** 20261206T174930-2840692

## Scope

The owner's follow-up to the ten concepts (REQ-CHAT-20261206-030, WORK-000291): concepts 1, 3, 4
and 9 are liked, the anvil of 3 must look more like an anvil, and more variations of each were
asked for. Five variations of each, for the owner to choose from; none is adopted.

## Implementation

- `docs/lumaforge/branding/variations/`: twenty variations, each as the mark on dark, the mark for
  a light ground and the 256 px icon (60 SVG files), and `README.md` describing them.
- The anvil now has a real anvil's side profile: horn, step, face, heel, waist and feet.
- The crystal paths are traced with Snell's law and total internal reflection: one reflection in
  the hexagon (n = 1.6, rotated by 60 degrees, a symmetry of the hexagon, so the light enters at
  the upper left), two in the brilliant cut (diamond proportions, n = 2.42) and two in the
  right-angle prism (n = 1.5). The spectral hexagon's dispersion is exaggerated, and the README
  says so.
- The off-axis zone plate is the real pattern (circles about a centre outside the aperture,
  r_n^2 = r_0^2 + k n), cut to the aperture as polygons, not with an SVG clip path, which Qt's SVG
  renderer ignores.
- The owner sees the variations on the private design canvas's second page.

## Tests

- No code changes. Every variation was rendered with Qt's SVG renderer at 125, 64, 32 and 16 px
  and inspected on dark and light grounds. The traced reflection counts were checked by
  re-running the tracer: brilliant cut 2, prism 2, hexagon 1 at all six spectral indices.
- The t2 run of the request (documentation scope) is linked below.

## Regression impact and documentation

- Documentation and artwork only. `docs/lumaforge/branding/variations/README.md` links back to the
  concepts; `scripts/doc_integrity.py` passes.

## Traceability

REQ-CHAT-20261206-031 -> RES-LUMA-002 -> WORK-000292 -> evidence (pending)

## Transitions

- 2026-12-06T22:37:39.632890+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T22:51:26.760909+00:00 active -> completed by agent-dev-20261204224355-fd84e4
