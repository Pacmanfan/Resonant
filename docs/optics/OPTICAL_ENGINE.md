# The optical engine

**Status:** current (REQ-CHAT-20261206-002, Sculpting Light phase 1). Requirements
`RES-COPT-003`, `RES-COPT-006`, `RES-COPT-007`, `RES-COPT-011..015`
(`docs/requirements/computational_optics.md`); decision ADR-000336; the architecture
and plan in `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md`. Inverse design,
which validates every design with this tracer, is in `docs/optics/INVERSE_DESIGN.md`
(phase 2). Several illuminations, wavelength-dependent analysis and colour are in
`docs/optics/MULTI_CONDITION_AND_SPECTRAL.md` (phase 3). Wave optics (propagation of
fields, diffraction, interference, gratings and zone plates) is in `docs/optics/WAVE_OPTICS.md`
(REQ-CHAT-20261206-022).

The engine traces light from stated sources through refracting and reflecting
surfaces onto targets, and accounts for every watt. It is the domain `src/core/optics`:
no Qt, no OpenGL and no other physics domain (`tools/check_layering.py`). In this phase
it is a library with its tests. The application, Demo Studio and the automation
interface reach it through `OpticsService` (REQ-CHAT-20261206-006,
`docs/optics/API_AND_AUTOMATION.md`): a scene document like those below runs there as a
`forward` operation.

## The model

Geometric optics of incoherent light. Every result carries this statement
(`geometricOpticsStatement()`):

> Geometric optics of incoherent light: rays with Fresnel reflection and refraction
> (unpolarized), total internal reflection, absorption in media (Beer-Lambert) and at
> metal surfaces. Not modelled: diffraction, interference, polarization transport,
> scattering, fluorescence and coherence.

| Event | Law | Where |
|---|---|---|
| reflection | r = d − 2 (d·n) n | `optics/Interface` |
| refraction | Snell's law in vector form, t = η d + (η c − √(1 − η²(1 − c²))) n | `optics/Interface` |
| total internal reflection | when η²(1 − c²) > 1 | `optics/Interface` |
| Fresnel | r_s, r_p with complex indices; unpolarized R = (\|r_s\|² + \|r_p\|²)/2 | `optics/Interface` |
| absorption in a medium | P e^(−αL), α = 4πk/λ | `optics/Tracer` |
| a metal | reflected R, the rest absorbed at the surface (a medium is opaque when α > 10⁶ /m) | `optics/Tracer` |

Light is unpolarized at every event: s and p are not carried separately.

## Materials

`OpticalMedium` is what a ray sees: n(λ) + i k(λ) and the range it holds for. It comes
from one of three places:
- **The reference catalogue** (`optics/OpticalMaterialData`). Published dispersion
  data from refractiveindex.info (CC0), each with its source:

  | Id | Model | Source |
  |---|---|---|
  | `air` | dispersion formula of air | Ciddor 1996 (15 °C, 101 325 Pa) |
  | `water` | Sellmeier | Daimon and Masumura 2007 (20 °C) |
  | `fused-silica` | Sellmeier | Malitson 1965 |
  | `borosilicate` | Sellmeier, k table | SCHOTT BOROFLOAT 33 data sheet (2021), Sellmeier fit by M. Polyanskiy |
  | `n-bk7` | Sellmeier, k table | SCHOTT N-BK7 data sheet (Zemax catalogue 2017) |
  | `pmma` | Sellmeier | Sultanova, Kasarova and Nikolov 2009 |
  | `polycarbonate` | Sellmeier | Sultanova, Kasarova and Nikolov 2009 |
  | `sapphire` | Sellmeier (ordinary ray) | Malitson and Dodge 1972 |
  | `aluminium` | n-k table | Rakić 1995 |
  | `stainless-steel` | n-k table | Karlsson and Ribbing 1982 (austenitic, polished, without oxide) |
  | `gold` | n-k table | Johnson and Christy 1972 |

- **A library material's `Optical` property set.** It holds `refractiveIndex` and
  `extinctionCoefficient`, each a table over frequency with provenance and its validity
  range. `applyOpticalProperties()` writes a catalogue entry into a material
  (provenance `database`). The Materials dialog edits it like any other domain.
- **Constants** in a scene: `{"id": "glass", "n": 1.5, "k": 0}`.

## Sources

Every source has a power (W), a spectrum and an angular distribution. A ray carries
the source's power divided by the number of rays it emits. Each source can be
multispectral: its spectrum is lines, `rgb` (630, 532 and 465 nm), a Gaussian band, a
table, a black body or a phosphor-white LED.

| Kind | Positions | Directions |
|---|---|---|
| `directional` | uniform over a rectangle or disc, or Gaussian (1/e² radius) | the axis |
| `sun` | uniform over an aperture | uniform over the solar disc, 4.65 mrad (no limb darkening) |
| `point` | the point | uniform in a cone (isotropic by default) |
| `extended` | uniform over a rectangle or disc | cos^m, Lambertian at m = 1 |
| `spotlight` | the point | cos^m within a cone |
| `led` | uniform over a small disc | cos^m; white-LED spectrum by default |
| `laser` | Gaussian with the waist w₀ | Gaussian, half-angle M²λ/(πw₀); coherence not modelled |

## Surfaces and elements

| Surface | Intersection |
|---|---|
| `plane` (rectangle or disc; a rectangle can be bounded across by two Catmull-Rom profiles) | exact |
| `sphere` (a cap of signed radius) | exact, the near hemisphere |
| `height-field` | a march through the bounds of the interpolated surface, then bisection; Catmull-Rom bicubic (continuous slopes). Catmull-Rom overshoots: between nodes the surface can rise above the highest node by up to 9/32 of the node range (the negative weights, 1/8 per axis), so the march spans the node range widened by that much (kept with the field when it is set) |
| `mesh` | Möller–Trumbore under a bounding-volume hierarchy |

Elements are compiled into boundaries. A boundary is a surface with a medium on its
front (+normal) side and one on its back side.

| Element | Boundaries |
|---|---|
| `plate` | a front and a back face, each flat or a freeform height field along its own outward normal, and four flat edges, each clipped to the curves where the faces meet it (the faces' own edge nodes, Catmull-Rom between them), so the plate is closed |
| `lens` | two spherical faces, radius > 0 convex; no edge surface, so keep the light inside the aperture |
| `mirror` | a surface with a metal coating (aluminium by default); its back absorbs unless it is two-sided |
| `surface` | any surface between two named media |
| `absorber` | a surface that absorbs everything that reaches it |

Targets are planes, sphere caps, height fields or meshes. Planes, caps and height
fields record on an nx × ny grid; a mesh records per triangle. A matte target
absorbs what it receives; a detector lets the light pass.

## The tracer

`trace(scene)` is non-sequential: a ray goes to the nearest surface, whatever order the
elements are in. At each boundary it splits into a reflected and a transmitted branch
with the Fresnel fractions. A branch is followed until one of these happens:
- it reaches a matte target;
- it escapes;
- its power falls below `minRelativePower` of its emitted ray's power;
- it passes `maxDepth` events.

The power of a dropped branch is counted as truncated. Sources emit into the ambient
medium.

**Determinism.** A ray's samples depend only on the seed and the ray's index: a Halton
sequence, rotated by the seed. The rays are traced in a fixed number of blocks (at most
64, set by the ray count). Each block has its own sums, and the blocks are merged in
order. The result is bit-identical for any number of threads, and is tested at 1
and 8 threads.

**The ledger** (`optics/EnergyLedger`) follows every emitted watt to where it ends:
- on each target;
- absorbed in each medium;
- absorbed at each surface;
- escaped forward or backward of the emitted direction;
- truncated;
- lost, when a ray is not where a boundary says it is (inconsistent geometry).

It closes to the emitted power to rounding. Interface flows give each boundary's
incident, reflected, transmitted and absorbed power, summed over events.

**Irradiance** (`optics/Irradiance`) is the power per cell divided by the cell's area
on the surface (W/m²). Each cell carries the sum of squared ray powers, so its relative
standard error is √(Σw²)/Σw. The summary gives the error of the brightest tenth of the
cells. Wavelength bands keep a spectral split of the same power.

**Volumes** (`optics/Fluence`, REQ-CHAT-20261206-005, RES-COPT-026) are axis-aligned boxes
of voxels. Every ray segment that crosses one adds its power times its length in each
voxel it passes (the track-length estimator), walked voxel by voxel (Amanatides and Woo).
In an absorbing medium the power decays along the segment, and the integral
P₀(e^(−αs₀) − e^(−αs₁))/α is added. Each voxel gives:
- the fluence rate Φ = Σ P·L / V (W/m²): the power crossing a small sphere there, per area
  of its cross-section;
- the energy density u = Σ P·L·n / (c·V) (J/m³): light travels at c/n, so a watt
  crossing a medium of index n holds n times more energy per length;
- its relative error, √(Σ(P·L)²)/Σ P·L.

These are the light present in the volume, time-averaged, for incoherent light. They are
not the irradiance on a surface, which counts the power crossing a unit area of that
surface. A collimated beam's fluence rate equals its irradiance on a plane across it; in
general they differ. Slices along x, y and z and maximum projections are views of the
voxels. A volume is not a three-dimensional image: a concentration of rays in it is
reported as such (RES-COPT-003).

**Probes** are points with a radius. A probe receives the power of every ray branch that
passes within its radius, once per branch, at the branch's closest approach. Probes
measure focal spots precisely where voxels are coarse.

Volumes and probes are deterministic like the rest of the trace: each block keeps its
own sums.

**Every result states** (`TraceResult::summary`):
- the model statement;
- the fidelity, the ray count and the seed;
- the threads and the blocks;
- each source's model;
- each medium's index at the mean wavelength, with its source;
- each target's irradiance summary and its uncertainty;
- each volume's summary (its peak, total energy and the quantities' meaning) and each
  probe's power;
- the ledger.

`OpticsTraceJob` runs a trace on the job manager, cancellable and with progress.

## Fidelity

| Preset | Rays | Target grid | Design grid | Design iterations |
|---|---|---|---|---|
| preview | 10⁵ | 64² | 65² | 20 |
| standard | 10⁶ | 128² | 129² | 40 |
| high | 8 × 10⁶ | 256² | 257² | 80 |

No preset changes the physics. A scene may set its own ray count and grid instead.

## The scene format

`resonant.optical-scene`, version 1:

```json
{
  "format": "resonant.optical-scene", "version": 1,
  "ambient": "air",
  "media": [{"id": "glass", "reference": "n-bk7"}],
  "elements": [{"type": "plate", "id": "slab", "medium": "pmma", "center": [0, 0, 0.05],
                "normal": [0, 0, 1], "width": 0.1, "height": 0.1, "thickness": 0.01,
                "front": {"shape": "height-field", "nx": 129, "ny": 129, "heights": [...]}}],
  "sources": [{"id": "sun", "kind": "sun", "power": 10, "spectrum": {"kind": "blackbody", "temperature": 5778},
               "position": [0, 0, -0.1], "direction": [0, 0, 1], "aperture": {"shape": "rectangle", "width": 0.1}}],
  "targets": [{"id": "screen", "surface": {"shape": "plane", "center": [0, 0, 0.5], "normal": [0, 0, -1],
               "width": 0.3, "height": 0.3}, "nx": 128, "ny": 128}],
  "volumes": [{"id": "focus", "center": [0, 0, 0.45], "size": [0.05, 0.05, 0.1], "cells": [50, 50, 100]}],
  "probes": [{"id": "spot", "position": [0, 0, 0.45], "radius": 0.002}],
  "settings": {"fidelity": "standard", "seed": 1, "maxDepth": 32, "minRelativePower": 1e-4}
}
```

## Verification

| Test | Against |
|---|---|
| `OpticsInterface.*` | reflection; Snell; the critical angle; Fresnel at normal and oblique incidence (R + T = 1 per polarization); Brewster; metals R = ((n−1)² + k²)/((n+1)² + k²) |
| `OpticsMaterials.*` | the d-line indices of N-BK7 (1.5168), fused silica (1.4585), water (1.3330), BOROFLOAT 33, sapphire, PMMA, polycarbonate and air; α = 4πk/λ; a library material through `fromMaterial` |
| `OpticsSurfaces.*` | sphere and height-field hits against a brute-force march; slopes against finite differences; the hierarchy against every triangle; JSON round trips |
| `OpticsSources.*` | each kind's moments: aperture variance, the Gaussian radius, the solar disc, ⟨cos⟩ = (m+1)/(m+2), the laser's divergence; spectra sampled by power |
| `OpticsSpatialVolume.*` | a collimated beam's fluence rate P/A and energy density P/(A c) in every voxel, n times the energy in a medium of index n; a biconvex lens's energy-density peak at f = R/(2(n − 1)); probes against P π r²/A, the same rays at two probes on one line, nothing outside the beam, any number of threads |
| `OpticsConvergence.TheIrradianceConvergesToTheClosedFormAsTheRaysIncrease` | a lamp's cos³θ/h² cell averages: the error falls as N^-0.76 (quasi-random emission, faster than Monte Carlo's N^-0.5) to 0.4% at 3.2 million rays, and each cell's stated error is larger than the error made (`docs/optics/VERIFICATION.md`) |
| `OpticsTracer.*` | a uniform beam's irradiance; a point source's cos³θ/h² law and solid angle; a slab's T = 2n/(n²+1); Beer-Lambert in the ledger; total internal reflection; a plano-convex lens's back focal length; bit-identical results at 1 and 8 threads; refused scenes; the stated model; the job |

## Limitations

- Geometric optics only (above). An irradiance map is a concentration of rays, not an
  image. Diffraction by thin elements is computed by the wave optics of
  `docs/optics/WAVE_OPTICS.md`, not by this tracer.
- A lens has no edge surface. Light leaving it through the open side is counted as
  lost. A plate is closed; its edges are flat.
- Sources emit into the ambient medium.
- The sun has no limb darkening.
- The engine is reached only through `OpticsService` (RES-COPT-031): the Optical Engineering
  workspace, the automation interface, the Python client and the MCP tools all run it there
  (`docs/optics/API_AND_AUTOMATION.md`).
