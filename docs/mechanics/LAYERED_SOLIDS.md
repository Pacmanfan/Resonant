# Layered Three-Dimensional Solids and Interfaces

**Status:** current (REQ-CHAT-20261128-004, RES-MECH-019..022, ADR-000232; curved walls of
20-node elements: REQ-CHAT-20261130-022, RES-MECH-025).
Code: `src/core/mechanics/LayeredSolid.{h,cpp}`, and in
`src/core/mechanics/StructuralModel` the 20-node element, the per-element
elasticity and the interface elements. Tests: `tests/core/test_layered_solid.cpp`.

## What it models

A layered or coated body in three dimensions:

- **Reference surface:** a plane, a cylinder, a sphere (with or without its
  pole), or a surface of revolution through a smooth (Catmull–Rom) meridian,
  parameterized by `(u, v)` in `[0, 1]^2`. The first layer lies on it, and
  every further layer is built outwards along the surface normal.
- **Layers:**
  - isotropic;
  - orthotropic, with nine 3D constants and axis 1 at an angle from the
    u direction; the axes follow the surface element by element;
  - graded: a power-law fraction of a second material through the layer or
    along u or v, mixed by the Voigt rule (an upper bound of the stiffness)
    and constant in each element.

  Thickness is constant or linear in u or v. Material fields (stiffness,
  density, a tensor conductivity) may replace a layer's description, element
  by element (`../materials/MATERIAL_FIELDS.md`, REQ-CHAT-20261128-006).
- **Mesh:** quadratic 20-node hexahedra, with `elementsU x elementsV` in the
  surface and `elementsThrough` in every layer. Curvature is resolved to
  second order in each element. Seams (a full sweep) and poles are joined by
  merging coincident nodes within a layer, and the elements are kept
  right-handed for any parameterization. A meridian of revolution that starts
  on the axis closes the surface there: the elements around it collapse into
  wedges. The singing bowl's bottom is such a surface, checked against the
  clamped circular plate (`../physics/SINGING_BOWL.md`).
- **Interfaces between consecutive layers,** each stating its model (none is
  assumed):

| Mechanical model | Representation | Parameters |
|---|---|---|
| perfect-bonding | shared nodes (a declared idealization) | - |
| finite-stiffness | spring layer, `t = diag(ks, ks, kn) [u]` | kn, ks (N/m^3) |
| sliding | normal spring, no shear | kn |
| frictional-contact | penalty contact without tension; stick, or slip at `mu p` | mu (penalties derived as 1000 E / t when not given) |

| Thermal model | Representation |
|---|---|
| perfect | shared nodes |
| contact resistance | a conductance `1 / R` between the two faces |

Any interface may carry:
- **Debonded regions,** given as `(u, v)` boxes. They carry no traction and
  have no contact; an interpenetration there is reported. A perfect bond with
  a debonded region is enforced elsewhere by a stated penalty (1000 E / t).
- **Normal and shear strengths,** for the initiation index
  `(max(t_n, 0) / N)^2 + (t_s / S)^2`. There is no damage evolution, and a
  cohesive-zone model is refused.

## Analyses

| Analysis | Method | Outputs |
|---|---|---|
| static | LDLT with iterative refinement; frictional contact by Newton's method with Coulomb return mapping and a line search | displacement field, element stresses in world and surface axes (`s_uu, s_vv, s_nn, ...`), interface tractions, openings, slips, states, initiation indices |
| modal | the existing eigensolver on `K, M` | frequencies and mode shapes |
| conduction | scalar 20-node elements, temperature / flux / convection conditions | temperatures, heat flow (from the reactions), interface jumps, layer ranges |

The structural model is an ordinary `StructuralModel`. The existing harmonic
and transient analyses apply to it too. Its outer quadratic faces are drawn
curved, with the feature edges as the outline.

Every static and modal analysis states its mesh's curved walls and warns when
its elements are too long on them (RES-MECH-025, next section).

Refusals:
- an unheld body, or a layer free to slide (a vanishing pivot);
- the modes of a frictional contact (stick or slip depends on the load);
- a settled frictional state beyond 1 % of the body's size (small-displacement
  theory no longer holds);
- an interface or layer without the model or data the analysis needs;
- orthotropic constants that do not give a positive-definite stiffness.

## Validation

| Case | Reference | Tolerance |
|---|---|---|
| cantilever strip, tip load | Timoshenko beam | 1 % |
| cantilever strip, first mode | Euler–Bernoulli | 1.5 % |
| steel / aluminium bilayer, bonded | lamination theory (narrow beam), the thin limit | 1.5 % |
| thick cylinder, internal pressure (quarter, plane strain) | Lamé: inner displacement, hoop and radial stress | 0.5 %, 2 % p, 3 % p |
| full ring (seam merged) | Lamé | 1 % |
| compound cylinder, spring interface | two-cylinder Lamé with the interface compliance | 0.5 %, 2 % |
| thick sphere with its pole (octant) | Lamé (spherical) | 1 %, 3 % p |
| revolved profile | the same cylinder | 0.5 % |
| two layers and springs, tension and simple shear | series compliance | 1e-6 (exact) |
| sliding interface | no shear; the deflection of two independent beams | 1e-9, 2 % |
| frictional contact | stick below the limit; slip at `mu p`, never above; open under tension | 0.1 % |
| debonded region | traction-free; deflection between bonded and sliding | - |
| initiation index, uniform tension | `(sigma / N)^2` | 1e-6 (springs), 1e-3 (shared nodes) |
| tapered layer | exact volume; tapered Euler–Bernoulli + shear | 1e-9, 3 % |
| graded layer (power 2, 8 elements) | EI of the continuous profile | 2 % |
| orthotropic layer at 0 and 90 deg | `sigma L / E1`, `sigma L / E2` | 1e-6 |
| two layers with a contact resistance | series conduction; convection | 1e-6 |
| coated pipe | logarithmic conduction with the resistance | 0.5 % |

Through architected matter (`MatterAnalyses.*`):
- the 3D conduction of a flat barrier equals the series model (1 %);
- the 3D modes of a bilayer lie between the narrow-beam and wide-plate
  lamination predictions.

## Curved walls: element length against the wall (RES-MECH-025)

20-node elements on a **curved** wall are too stiff in bending when their
edges along the curve are long against the wall. This is the membrane locking
of curved quadratic elements: a bent edge cannot bend without stretching its
mid-line a little, and that stretching carries the wall's far larger membrane
stiffness. It is governed by

`beta = L^2 / (R t) = 8 s / t`

where `L` is an edge's length, `R` its radius of curvature, `s` its bow out of
its chord and `t` the thickness of the wall it bends with (its layer and the
layers perfectly bonded to it). The element's length against the thickness,
`L / t`, alone does not decide it (REQ-CHAT-20261130-022).

**Measured** on a free open cylinder of bronze (0.1 m long, 6 elements along),
the lowest bending frequencies (n = 2 to 4) against Love's inextensional
modes, `w^2 = D n^2 (n^2 - 1)^2 / (rho t R^4 (n^2 + 1))`:

| R | t | around | L / t | beta | n = 2 | n = 3 | n = 4 |
|---|---|---|---|---|---|---|---|
| 0.05 m | 2 mm | 16 | 10.0 | 3.93 | +44.7 % | +51.4 % | +59.9 % |
| 0.1 m | 4 mm | 16 | 10.0 | 3.93 | +44.7 % | +51.4 % | +59.9 % |
| 0.1 m | 1 mm | 32 | 19.7 | 3.88 | +41.9 % | +43.9 % | +46.6 % |
| 0.1 m | 2 mm | 32 | 9.9 | 1.95 | +11.7 % | +12.9 % | +14.6 % |
| 0.05 m | 2 mm | 24 | 6.7 | 1.75 | +9.3 % | +11.0 % | +13.3 % |
| 0.1 m | 2 mm | 40 | 7.9 | 1.25 | +4.4 % | +5.0 % | +5.9 % |
| 0.1 m | 1 mm | 64 | 9.9 | 0.97 | +2.6 % | +2.9 % | +3.2 % |
| 0.2 m | 2 mm | 64 | 9.9 | 0.97 | +2.6 % | +2.9 % | +3.2 % |
| 0.05 m | 2 mm | 32 | 5.0 | 0.98 | +2.0 % | +2.6 % | +3.4 % |
| 0.1 m | 2 mm | 48 | 6.6 | 0.87 | +1.6 % | +2.0 % | +2.5 % |
| 0.4 m | 2 mm | 128 | 9.8 | 0.48 | +0.5 % | +0.6 % | +0.7 % |
| 0.1 m | 2 mm | 64 | 5.0 | 0.49 | -0.2 % | -0.1 % | +0.1 % |
| 0.2 m | 2 mm | 128 | 4.9 | 0.24 | -0.4 % | -0.4 % | -0.4 % |

At the same `L / t` (10) the error runs from 0.5 % to 45 % with `beta`; at the
same `beta` (about 1) it is the same at `L / t` 5 and 10. It grows as about
`3 beta^2` per cent (n = 2; n = 4 about a third more). Further findings:
- **Elements through the wall do not help.** At 32 around, one, two and three
  elements through give +11.68, +11.65 and +11.64 % (n = 2); only shorter
  elements along the curve do. The bowl at 12 x 32 and 8 x 16 differs by
  under 0.6 of a point between one and two through.
- **Elements along the axis do not matter** (3, 6 or 12 along: +12.2, +11.7,
  +11.6 %): the edges along a straight generator are not curved.
- **A flat wall does not lock.** A clamped strip of four elements along is
  1.13 % above Euler-Bernoulli at 2 mm (elements 12.5 thicknesses long) and
  1.20 % at 1 mm (25 thicknesses): the discretization's error, the same at
  twice the length against the thickness.

**The check** (`checkCurvedWall`): for every element edge, `8 s / t` from its
three nodes; the largest says where, and the volume-weighted mean of each
element's largest `beta^2` gives the estimated rise of the bending
frequencies, 3 % of it. Where the curvature is uniform (the cylinder) the
mean is the largest; where it varies, the rise follows the mean:

| Mesh | beta at most | estimated | solved |
|---|---|---|---|
| the cylinder, 32 around | 1.97 | +11.6 % | +11.7 % (n = 2) |
| the singing bowl, 24 x 64 x 2 (its default) | 0.21 | +0.10 % | +0.10 to +0.17 % (a mesh half as fine again) |
| the singing bowl, 16 x 32 | 0.82 | +1.6 % | +1.1, +1.6, +2.3 % ((2, 0) to (4, 0), against the default) |
| the singing bowl, 12 x 32 | 0.83 | +1.6 % | +1.3, +1.7, +2.3 % |
| the singing bowl, 8 x 16 | 3.30 | +26 % | +13.6, +19.8, +26.7 % |
| the hand bell, 20 x 48 x 2 graded (its reference) | 0.40 | +0.17 % | within 0.15 % of 60 x 26 |
| the hand bell, 10 x 24 x 1 (its first mesh) | 1.85 (at the shoulder, along the meridian) | +3.3 % | +2.7 % (prime), +3.6 % ((3, 0)) |
| a free hemisphere, R 0.1 m, 3 mm, 32 around x 8 along | 1.32 (curved both ways) | +5.2 % | +4.2, +4.9, +5.8 % (n = 2 to 4, against 96 x 24; two through: -0.04 %) |
| the same, 64 x 16 | 0.33 | +0.33 % | +0.27, +0.32, +0.39 % |

The estimate follows the higher modes; the lowest rises least (up to half the
estimate on the coarsest bowl). Every static and modal result states it
(`LayeredModalResult::curvedWall`, and in the hand bell's and the bowl's
assumptions). When the estimate reaches 1 % the result warns with the largest
bow (the edge, which way it runs, where), the estimate and how many times as
many elements that way bring it below 1 % (`beta^2` falls with the fourth
power of the refinement). The structure study
(`mechanics/Study`) builds trilinear hexahedra only and keeps its own warning
for them.

| User | Wall | Default mesh | Estimate |
|---|---|---|---|
| the hand bell (`coupling/HandBell`) | bell bronze, 2.5 to 4 mm | 20 along graded, 48 around, 2 through | 0.17 % |
| the singing bowl (`coupling/SingingBowl`, the Matter Fabricator Studio) | bell bronze, 3.5 to 4.5 mm | 24 x 64 x 2 | 0.10 % |
| the electric bell's resonator (`coupling/ElectricBellSpatial`) | a flat strip | 16 x 2, 2 through each layer | flat: 0 |
| layered bodies of architected matter (`MatterAnalyses`) | any | the project's | stated with the result |

## In architected matter

The analyses `layered-solid` and `layered-solid-thermal`
(`coupling/MatterAnalyses`) build the body from a stack. Graded regions become
sublayers of constant properties; each declared interface maps to its model.
The capability check refuses:
- cohesive zones;
- segmented patterns;
- in-plane orthotropic sets, which do not give the nine 3D constants.

The options:

```json
{"surface": {"kind": "plane|cylinder|sphere|revolution", "length": 0.1, "width": 0.02, "radius": 0.05,
             "sweep": 6.283, "polarStart": 0, "polarEnd": 1.571, "profile": [[0.05, 0], [0.05, 0.1]]},
 "mesh": {"elementsU": 12, "elementsV": 2, "elementsThrough": 2}, "sublayers": 4,
 "analysis": "modal|static", "modes": 4,
 "supports": {"clamped": ["u0"], "symmetry": [{"axis": "x", "value": 0}], "heldAxes": ["z"], "innerFaceClamped": false},
 "loads": {"innerPressure": 0, "outerPressure": 0, "outerTraction": [0, 0, 0], "edgeForces": [{"edge": "u1", "force": [0, 0, -1]}]},
 "debonded": {"interface-id": [[0.3, 0.7, 0.0, 1.0]]},
 "thermal": {"innerTemperature": 373.15, "outerTemperature": 293.15, "innerFlux": 0, "outerConvection": [10, 293.15]}}
```

The defaults:
- mechanical: modes with the stack clamped at `u = 0`;
- thermal: 373.15 K inside and 293.15 K outside, stated in the assumptions.

Interface strengths are optional parameters (`normalStrength`,
`shearStrength`) of an interface's mechanical model.

## Limits

- **Mechanics:** linear elasticity and small displacements. Larger static
  displacements are flagged; a frictional case is refused.
- **Friction:** holonomic (total jump, no history); the tangent is held
  symmetric (a quasi-Newton step).
- **Damage and contact:** no damage evolution, no cohesive zones, no contact in
  debonded regions.
- **Materials:** graded layers by element-constant properties (Voigt);
  orthotropic layers need all nine constants.
- **Conduction:** isotropic, or anisotropic through a conductivity field; no
  radiation; faces without a condition are
  insulated.
- **Size:** at most 60000 elements; a sparse direct solver.
- **Curved walls:** 20-node elements long on a curved wall are too stiff in
  bending; the stiffening is estimated and warned about (above), not
  corrected. The estimate rests on a cylinder's inextensional modes and is
  confirmed on a bowl and a bell; a wall curved in two directions is checked
  edge by edge.
