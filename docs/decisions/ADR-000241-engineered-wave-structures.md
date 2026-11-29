# ADR-000241: Engineered wave structures: one periodic description, physics by domain

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-074 (Prompt 31, Parts I, XII and XIV)
**Requirements:** `docs/requirements/metamaterials.md` RES-META-013, RES-META-014.

**Builds on:**
- ADR-000223 (metamaterials as functional structures with effective-medium analyses);
- ADR-000221 (functional structures; analyses registered in coupling);
- ADR-000209 (the acoustic FDTD solver as a scene-independent core);
- ADR-000226 (accounting adapters in coupling);
- ADR-000214 (optimization adapters in coupling).

## Context

Prompt 31 asks for structures designed to control a wave: unit cells, periodic
and graded assemblies, dispersion and band gaps, propagation through finite
structures, focusing with defined metrics, effective properties, inverse
design and a flagship demonstration. It forbids a second geometry engine,
material database, optimization engine or visualization framework, and asks
that separate pieces of work do not create competing periodic-geometry or
dispersion architectures.

The audit (`docs/architecture/ENGINEERED_WAVE_STRUCTURE_AUDIT.md`) found:

- periodicity exists only inside individual one-dimensional or lumped models;
- the acoustic FDTD grid already takes one material per cell, so an engineered
  structure needs a rasterization, not a new solver;
- nothing computes Bloch waves of an acoustic continuum;
- a full-wave run records its total energy but no flux and no ledger.

## Decision

1. **One description.** A new domain-independent module,
   `src/core/metastructure`, owns the unit cell (lattice vectors, regions,
   inclusions, symmetry), the lattice kinds, finite assemblies with defects
   and grading, design parameters with bounds, reciprocal lattices and paths,
   and band structures with their gaps. It includes no physics domain and no
   coupling; the layering check enforces it.
2. **Physics by domain.** Each wave domain implements its own equations on
   that description. The acoustic domain is first: Bloch waves of the
   heterogeneous acoustic equation (a plane-wave expansion in two dimensions,
   the layered transfer matrix in one), slab reflection and transmission,
   retrieval and focusing metrics in `src/core/acoustics`; the rasterization
   of an assembly into the FDTD grid and the recording of energy flux and
   regional energy in `src/core/fdtd`. An elastic or electromagnetic domain
   later implements the same description with its own constitutive relations;
   it is not routed through the acoustic solver.
3. **Integration where the domains meet.** Analyses of functional structures,
   optimization quantities and the full-wave ledger adapter are registered in
   `src/core/coupling`, as the existing ones are. Structures stay functional
   structures of the project: services, Python, MCP, studies and the panel
   apply unchanged.
4. **Requirements.** Prompt 31 extends `docs/requirements/metamaterials.md`
   (RES-META-013 and later); it does not open a second requirement document.
5. **Fidelity.** Every result names its fidelity in the six classes of
   RES-META-014.
6. **Display.** The existing field planes, recorded instants and analysis
   plots are used; additions go through the Prompt 28 visualization data
   model. No second visualization system.

## Alternatives rejected

- **Periodic geometry inside the acoustic domain.** An elastic domain would
  then include acoustics (forbidden by ADR-000205) or copy it.
- **A new "metamaterial solver".** The FDTD solver already solves the
  heterogeneous acoustic equations; a second one would duplicate it without
  adding physics.
- **Bloch-periodic faces in the FDTD solver for band structures.** Possible,
  but it yields bands only through spectral peak picking of transient runs,
  with resolution set by the run length. The plane-wave expansion gives the
  eigenvalues directly with a convergence measure, and the FDTD solver then
  serves as the independent check on finite structures.

## Consequences

- A new layering rule and a new library directory in both build systems.
- Band structures are limited to what the plane-wave expansion represents:
  fluid-like constituents, two dimensions, no shear waves. Rigid inclusions
  are approached by a large density contrast, which converges slowly; the
  convergence is reported.
- Elastic and electromagnetic band structures of continua remain missing and
  are stated as such.
