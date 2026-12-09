# WORK-000315: The GitHub front page names the gallery, the 0.2.0 release and LumaForge

**Status:** completed
**Type:** documentation
**Request:** requests/processing/2026-12-08-make-sure-the-page-https-pacma-req-chat-20261208-001.md
**Requirements:** REQ-DEVOPS-011
**Evidence:** VER-000321
**Test-Suites:** scripts
**Test-Run:** 20261208T202449-3127791

## Scope

The owner asked (chat, 2026-12-09 UTC): "make sure the page https://pacmanfan.github.io/Resonant/ is
linked from the main github repo. Update the main github repo page with the latest information about
resonant and lumaforge". The main page of the repository is the root `README.md` (REQ-DEVOPS-011: a short
orientation under `docs/README.md`, at most 80 lines, checked by `scripts/tests/test_root_readme.py`) and
the repository's About box on GitHub (description, website, topics).

What was there before the work:
- the About website field already was the gallery, and `README.md` linked the gallery from its
  demonstrations section, half way down the page;
- the About description and `README.md` said "23 narrated demonstrations" and "Twenty-three
  demonstrations"; LumaForge had half a line in the README and no mention in the About description;
- the README named the latest release without its version or what the ZIP holds.

## Implementation

- `README.md`, rewritten within the 80 lines (79):
  - **The gallery is linked in three places**: a line of links under the introduction ("Watch the 41
    narrated demonstrations", "Download Resonant 0.2.0 for Linux", "What is new"), the demonstrations
    section, and every one of the 41 pictures, which opens its own card in the gallery.
  - **"What you can explore"**: the Light entry now names computational optics as it is in 0.2.0 (rays
    with Fresnel losses and dispersion, wave optics for diffractive surfaces, inverse design, Sculpting
    Light); a new entry for the visualization workspace, with the Living Wave Engine in it.
  - **"LumaForge: shape light, create form"**, a new section: LumaForge 0.1.0 as the second program in
    the same download, what it does, and four entries (pictures in sunlight and laser light, diffractive
    surfaces, from a design to a part, its Demo Studio and automation), each taken from
    `docs/lumaforge/README.md`.
  - **"Forty-one demonstrations on video"** in place of "Twenty-three demonstrations": the 23 pictures of
    A to W, then the nine of Sculpting Light (the flagship presentation and Optics A to H, with the
    thumbnails under `demos/assets/`), then LumaForge's nine (their thumbnails are the gallery's, since
    the repository does not hold them). Each name leads to its description in
    `docs/demos/DEMO_CATALOG.md` or `docs/lumaforge/DEMO_STUDIO.md`.
  - **"Get started"**: the release by its version (the tag `v0.2.0`), the system it was built and verified
    on, what it needs and what is inside (the help, 121 example projects, 32 demonstrations); the build
    from source now also starts LumaForge.
  - **"Documents"**: LumaForge's guide and the release report.
  - "How it grows" keeps its text. Paragraphs are one line each, which is where the room came from.
- **The About box on GitHub** (`gh repo edit`):
  - description, 325 characters: "An exploratory studio for waves, vibration, resonance and light:
    acoustics, mechanics, RF and optics in a 3D scene; metamaterials and matter by design; energy you can
    follow. With LumaForge, which turns a target image into an optic you can make. 41 narrated
    demonstration videos; Python, gRPC and MCP automation. C++20, Qt 6.";
  - topics, 20 (GitHub's limit): the fifteen it had and `optics`, `inverse-design`, `caustics`,
    `diffractive-optics`, `holography`;
  - website: <https://pacmanfan.github.io/Resonant/>, as it was.
- The README was written by a scratch generator (kept out of the repository) that takes each
  demonstration's title from the heading of its description, so that a name and its link cannot differ.

## Tests

- `python3 -m unittest scripts.tests.test_root_readme`: 5 tests pass (79 lines; the pointers and the
  topics; the `bash` block's commands; every path in a code span exists).
- Every link of the README: 41 pictures; every relative path exists; every heading anchor exists in its
  file. The anchors with a doubled hyphen (LumaForge's "A · Rainbow Signature" gives
  `#a--rainbow-signature`) were compared with the anchors GitHub itself renders for those files.
- The t2 run 20261208T202449-3127791: PASS (the audits and `scripts/unit`, 260 s).
- `scripts/doc_integrity.py`: PASS.
- The About box was read back from GitHub after the change (description, website, 20 topics).
- The table keeps the form the page already used for its 23 pictures (a linked `<img>` and a linked
  name in each cell), which GitHub renders; LumaForge's nine pictures are served by the gallery
  (HTTP 200 and `image/png` for each of the nine).

## Regression impact and documentation

- Documentation only; no code changes. The framework's README test is the only test that reads the
  root README.
- LumaForge's nine thumbnails are loaded from the gallery (`gh-pages`), so they follow the gallery when
  it is written again.
- The README names the release by its version; the next release changes that line.

## Traceability

REQ-CHAT-20261208-001 -> REQ-DEVOPS-011 -> WORK-000315 -> VER-000321

## Transitions

- 2026-12-09T01:21:41.243812+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-09T01:29:40.585612+00:00 active -> completed by agent-dev-20261204224355-fd84e4
