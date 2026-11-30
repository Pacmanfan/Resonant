# ADR-000262: Tensor fields: invariants as named derivations, glyphs from the eigensystem

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-019 (Prompt 28, Part VII)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-038..041.

**Builds on:** ADR-000248 (symmetric tensors with their storage order and shear convention).

## Context

Stress, strain, permittivity, permeability, elasticity and conductivity are tensors. Part VII
asks for principal values and directions, invariants, ellipsoids and axes, directional
dependence, and for stress (Pa) and strain (dimensionless) never to be confused.

## Decision

1. **Invariants are named derivations** (`invariant(k)`, `deviatorNorm`, with `trace`,
   `vonMises`, `principalValue`, `principalDirection`), each refusing what it does not define.
2. **Glyphs from the eigensystem** (`tensorGlyphs`): ellipsoids or principal axes with
   half-axes |lambda| x a stated scale, eigenvectors by decreasing principal value, signs kept
   for the colour (tension against compression on a diverging map).
3. **Directional dependence** as a surface r(n) = n^T T n (or Young's modulus of a 6 x 6
   stiffness in its Voigt order), with the order stated.
4. **One instanced layer** (`render::TensorGlyphLayer`): the surface colour is n^T T n at
   that point of the glyph.

## Consequences

- Repeated principal values have no unique direction; directions are masked there.
- Non-symmetric tensors are refused by the glyphs.
