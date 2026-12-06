# WORK-000289: Sculpting Light phase 3: multi-condition and spectral optics, demonstrations D and E

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-sculpting-light-phase-3-multi--req-chat-20261206-004.md
**Requirements:** RES-COPT-021, RES-COPT-022, RES-COPT-023, RES-COPT-024, RES-COPT-007, RES-COPT-019
**Decision:** ADR-000336
**Evidence:** VER-000294
**Test-Suites:** core
**Test-Run:** 20261206T172434-2694731

## Scope

Sculpting Light phase 3 (the "Sculpting Light" prompt, PART VI phase 3): multiple source
configurations and multi-condition inverse optimization; wavelength-dependent materials
and multispectral simulation; demonstration D (angular multiplexing: one geometry,
distinguishable outputs, transitions, the achievable separation documented, nothing
swapped) and demonstration E (chromatic and multispectral caustics: RGB projection,
chromatic aberration, geometries that reduce the separation, wavelength-selective
targets explored, no diffraction claim). The GUI is phase 5 (REQ-CHAT-20261206-007).

## Implementation

- `src/core/optics/MultiConditionDesign.{h,cpp}` (new): `resonant.multi-condition-design`;
  the aperture in bands along the axis the conditions' light differs along, widths by
  weight; joint correction (every round traces the assembled element under every
  condition and corrects each band from its condition's error) or `joint: false`; seams
  matched by a constant; the separation matrix, own fraction, transitions (window and a
  wide view, in the conditions' order), the resolution bound; report
  `resonant.multi-condition-report` and its pictures.
- `src/core/optics/ChromaticAnalysis.{h,cpp}` (new): per-wavelength traces under the
  design's source and a collimated beam measured on a detector 3x the screen (no
  clipping); chromatic scale, lateral colour, centroid spread, traced and predicted by
  Snell's law on a fine aperture grid with Fresnel weights; the Abbe number; a white-light
  trace in bands; studies of variants by JSON merge patch (`runChromaticStudy`).
- `src/core/optics/SpectralColour.{h,cpp}` (new): CIE 1931 colour matching (Wyman-Sloan-
  Shirley fit), XYZ to linear sRGB, gamut mapping by desaturation, colour pictures of band
  maps and monochromatic channels, white balance to the source.
- `src/core/optics/CausticDesign.{h,cpp}`: the loop split into `prepareDesign`,
  `designRound`, `correctDistribution`, `designScore` (runDesign unchanged in behaviour);
  a point source with `fillElement` is aimed at the element and its cone fitted to it.
- `src/core/optics/ImageFile.{h,cpp}`: `writeColorPng`.
- `examples/optics/d-angular-multiplexing.json`, `examples/optics/e-chromatic-caustics.json`.

## Tests

- `tests/core/test_optics_multicondition.cpp` (new): `OpticsMultiCondition.*` (D: own
  pictures, separation, bands, one geometry, ledger; transitions; resolution bound; joint
  against separate) and `OpticsMultiConditionDesign.*` (weights, three lamps, refusals).
- `tests/core/test_optics_spectral.cpp` (new): `OpticsSpectralPhysics.*` (prism against
  Schott's Sellmeier formula and Snell's law with the air's index to 1e-9 rad; colour
  matching hues, gamut, Planckian white; band powers sum to the total and spread as a
  spectrum; a mirror has no lateral colour; study refusals) and `OpticsSpectral.*` (E:
  lateral colour against the Abbe number and the prediction; screen size and deflection;
  white light).
- Existing optics suites (76 tests with the new ones) pass on the refactored loop.

## Regression impact and documentation

- `runDesign` was refactored into parts; demonstrations A-C and every earlier optics test
  pass unchanged. The core library gains three units; no app or GUI change.
- Documentation: `docs/optics/MULTI_CONDITION_AND_SPECTRAL.md` (new; method, results at
  standard fidelity, the separation limit, the wavelength-selective exploration,
  limitations); `docs/requirements/computational_optics.md` (RES-COPT-021..024);
  `docs/requirements/requirements.txt`; `docs/optics/INVERSE_DESIGN.md` (point source,
  the loop's parts, link); `docs/optics/OPTICAL_ENGINE.md` (link);
  `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` (plan row done);
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`; `examples/README.md`;
  `examples/optics/README.md`.
- Found and stated, not changed: catalogue glass indices are relative to air while the
  ambient air has n = 1.00028 (index ratio about 3e-4 low).

## Traceability

REQ-CHAT-20261206-004 -> RES-COPT-021, RES-COPT-022, RES-COPT-023, RES-COPT-024, RES-COPT-007, RES-COPT-019 -> WORK-000289 -> evidence (pending)

## Transitions

- 2026-12-06T21:56:33.912203+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T22:49:41.710126+00:00 active -> completed by agent-dev-20261204224355-fd84e4
