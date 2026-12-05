---
id: opt.engineered-wave-structures
title: Engineered Wave Structures
category: Optimization
order: 86
status: available
summary: Designing a structure to control a wave - unit cells, band gaps, finite structures with their energy balance, focusing lenses, effective properties, optimization and tolerances - with every number computed and every limit stated.
keywords: [metamaterial, sonic crystal, unit cell, band gap, Bloch, dispersion, transmission, focusing, graded index, lens, effective properties, retrieval, tolerance, energy balance]
related: [opt.metamaterials, opt.functional-structures]
---

Ordinary analysis asks how a wave interacts with a structure. An
**engineered wave structure** turns the question round: which structure
makes the wave do what is wanted. In Resonant such a structure is a
functional structure whose description - a unit cell, or an assembly of
cells - is stored with the analysis that computes its behaviour. Nothing is
assumed about what the structure does: band gaps, transmission, focusing and
effective properties are results of the acoustic models, each with its
fidelity and its limits.

## The workspace

There is no separate program for this work. The Functional Structures panel
is the workspace, and the rest of the application is used as it is:

| Step | Where |
|---|---|
| 1. Select a wave domain | acoustic: the analyses below. Elastic and electromagnetic structures of this kind are not available |
| 2. Create or import geometry | the unit cell and the assembly are part of the structure's description (its analysis settings) |
| 3. Define the unit cell | lattice (chain, square, rectangular, triangular, hexagonal, custom), regions, resonators |
| 4. Assign materials | references to the project's material library, at cell, region, inclusion, layer or interface level |
| 5. Configure periodicity | counts, defects, gradings, placed cells of the assembly |
| 6. Define excitation | the source and frequency settings of the transmission and focusing analyses |
| 7. Select the analysis | `acoustic.periodic-bands`, `acoustic.structure-transmission`, `acoustic.structure-focusing`, `acoustic.effective-properties`, and a model of each |
| 8. Run | Analyze in the panel, the workflow action `functional.analyze`, the services, Python or MCP |
| 9. Inspect results | metrics, curves, modes, warnings and assumptions in the panel |
| 10. Evaluate energy | the energy table and ledger of the transmission analysis |
| 11. Optimize | the Optimization Studio, with the structure's parameters as variables and the metrics as objectives |
| 12. Compare revisions | the project's revisions and the optimization candidates |

The description is edited as text (JSON) in the analysis settings. A
graphical unit-cell editor does not exist.

## The analyses

- **Band structure** (`acoustic.periodic-bands`): Bloch waves of the cell
  repeated without end; bands along a path, gaps of the whole path or along
  one direction, long-wave speed, one mode inspected. With a `defect`
  setting it also gives the states of a point defect (one rod removed) or
  the guided bands of a line defect (a row removed) inside the complete gap.
- **Transmission** (`acoustic.structure-transmission`): a plane wave through
  the finite structure in the full-wave solver; reflected, transmitted and
  remaining power as spectra, and where the pulse's energy went, with the
  residual of the energy audit.
- **Focusing** (`acoustic.structure-focusing`): the steady field of a source
  through the structure with and without it; focal position, spot size,
  concentration ratio and gain, each with its definition.
- **Effective properties** (`acoustic.effective-properties`): effective
  density, bulk modulus, impedance and sound speed where a homogenized
  description holds, with its validity range.

## Starter structures

Eight starter structures are in `examples/wave_structures`: open one and
press Analyze. Its README and `catalog.json` say, for each, the principle,
the model and its fidelity, the frequency range, the assumptions, what to
expect and what validates it.

| Structure | Example |
|---|---|
| Simple periodic medium | `a-sonic-crystal`: rods in air, a complete gap |
| Layered structure | `b-layered-stack`: a water-acrylic Bragg mirror |
| Helmholtz-resonator array | `metamaterials/b-resonator-duct` |
| Membrane-resonator array | `c-membrane-duct`: a negative bulk modulus above 400 Hz |
| Graded structure | `d-graded-stack`: a wider stop band than its uniform reference |
| Defect in a periodic structure | `e-point-defect`: a state inside the gap |
| Focusing structure | `metamaterials/f-energy-focusing-lens` (EFM-1) |
| Waveguide | `f-line-defect-guide`: guided bands inside the gap |

Only the two resonator arrays and the lens are called metamaterials. The
others are what they are: a phononic crystal, Bragg mirrors, a defect and a
waveguide.

## The guided workflow

The built-in workflow **Acoustic metamaterial: unit cell, band gap, finite
structure, focusing lens** (`acoustic.metamaterial-design`, Tools >
Workflows...) walks through a whole design on computed numbers: a cell of rods
in air and its gap, a finite slab that must stop the wave at the gap's
centre with a verified energy balance, and a graded lens that must raise the
energy density in a target region. A check fails the workflow, with the
reason, when the structure does not do what it is designed for.

## What to keep in mind

- A band gap is a property of the cell repeated without end. A finite
  structure shows it as low transmission that deepens with the number of
  cells, and what is not transmitted there is reflected, not absorbed.
- A full-wave result is as good as its grid and its record. The
  transmission analysis can check itself: a `convergence` entry in its
  settings refines the cell size or the time step and says whether the
  spectra changed by more than a tolerance; a record too short for the
  structure's narrowest resonances is reported, and lengthened when the
  duration is automatic.
- Ray and effective-index relations are starting points for a lens. The
  focus of a lens a few wavelengths wide lies short of the ray focus and is
  about a wavelength across; the computed field decides.
- Effective properties hold for wavelengths long against the cell. Negative
  retrieved values near a resonance are properties of a slab's response,
  not of any material in it.
- Everything here is two-dimensional or one-dimensional and acoustic; solids
  are treated as fluids or as rigid bodies. The limits are listed with each
  result and in `IMPLEMENTATION_STATUS.md`.

The examples are in `examples/metamaterials`.
