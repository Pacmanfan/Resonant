# WORK-000121: Tensor fields: invariants, tensor glyphs and material anisotropy

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vii-tensor-visualization--req-chat-20261128-019.md
**Requirements:** RES-VIS-038, RES-VIS-039, RES-VIS-040, RES-VIS-041
**Decision:** ADR-000262
**Evidence:** VER-000115
**Test-Suites:** core, app
**Test-Run:** 20261130T015903-172515 20261130T014100-17703

## Scope

Prompt 28, Part VII (step 8 of 21): stress, strain, permittivity, permeability,
elasticity and conductivity tensors: principal values and directions, invariants, tensor
glyphs (ellipsoids and principal axes), directional dependence and material anisotropy -
with stress (Pa) and strain (dimensionless) never confused and the signs kept.

## Implementation

- `src/core/visualization/DerivedQuantities`: `invariant(k)` (I1, I2, I3 in the unit to
  the k-th power) and `deviatorNorm`, named derivations.
- `src/core/visualization/TensorGlyphs`: `tensorGlyphs` (ellipsoids or principal axes from
  the eigensystem, a stated scale, signed values), `directionalSurface` (n^T K n),
  `youngsModulusSurface` (1 / (a^T S a) of a stiffness in a stated Voigt order).
- `src/render/TensorGlyphLayer`: one instanced draw of icospheres or axis cylinders,
  coloured by n^T T n through a diverging map symmetric about zero.

## Tests

- `tests/core/test_visualization_tensors.cpp` (4): invariants of a diagonal tensor and
  their invariance under rotation; glyph axes follow the eigenvectors and keep the signs;
  the directional conductivity peaks at its principal values; the directional Young's
  modulus of isotropic and cubic solids.
- `tests/app/test_tensor_glyph_render.cpp` (1, the real OpenGL pipeline): an ellipsoid
  follows its axes and the signs of its principal values.

## Regression impact and documentation

- `DerivedQuantities` gains two derivations; the existing ones are unchanged.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-038..041), the ADR,
  `docs/visualization/TECHNIQUES.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`,
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-019 -> RES-VIS-038, RES-VIS-039, RES-VIS-040, RES-VIS-041 -> WORK-000121 -> evidence (pending)

## Transitions

- 2026-11-30T06:59:01.721137+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T06:59:13.594487+00:00 active -> completed by agent-dev-20261129101237-91b41e
