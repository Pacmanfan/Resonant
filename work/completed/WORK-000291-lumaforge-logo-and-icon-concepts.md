# WORK-000291: LumaForge logo and icon concepts

**Status:** completed
**Type:** DOCUMENTATION
**Request:** requests/processing/2026-12-06-come-up-with-10-different-pote-req-chat-20261206-030.md
**Requirements:** RES-LUMA-002
**Evidence:** VER-000295
**Test-Run:** 20261206T174918-2838171

## Scope

Ten candidate logo and icon concepts for LumaForge, for the owner to choose from. Branding is
part of LumaForge's own identity (RES-LUMA-002); the requirement is unchanged. No concept is
adopted here: the application keeps drawing `LumaMark` until the owner chooses.

Owner feedback (chat, 2026-12-06 22:3x UTC): concepts 1, 3, 4 and 9 are liked; 3 must look more
like an anvil; more variations of each were asked for. That follow-up is its own request,
REQ-CHAT-20261206-031.

## Implementation

- `docs/lumaforge/branding/concepts/`: for each of the ten concepts, the mark on the dark ground,
  the mark for a light ground and the 256 px application icon (30 SVG files). They use
  LumaForge's dark palette (`src/lumaforge/app/LumaTheme.cpp`).
- Three concepts draw real optics: the Caustic Cup curve is the caustic of parallel light reflected
  in a circle (half a nephroid); the Zone Plate radii follow r_n proportional to the square root of
  n; the Rainbow Grating fans the first order of a 1.6 micrometre grating by the grating equation.
- `docs/lumaforge/branding/README.md`: the concepts, the idea and the reason for each, how each
  reads at 16 px (checked by rendering every icon at 16 and 32 px), and what happens after a choice
  (the drawing replaces `LumaMark::paint`, full and compact forms).
- The concepts were also shown to the owner on a private design canvas (not in the repository).

## Tests

- No code changes. Every SVG was rendered with Qt's SVG renderer (the one the application uses)
  at 120, 64, 32 and 16 px and inspected; all ten render on dark and light grounds.
- The t2 run of the request (documentation scope) is linked below.

## Regression impact and documentation

- Documentation and artwork only; no source, test or build file changes. `scripts/doc_integrity.py`
  checks the new README's links (the embedded SVGs).

## Traceability

REQ-CHAT-20261206-030 -> RES-LUMA-002 -> WORK-000291 -> evidence (pending)

## Transitions

- 2026-12-06T22:36:40.002332+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T22:51:17.402389+00:00 active -> completed by agent-dev-20261204224355-fd84e4
