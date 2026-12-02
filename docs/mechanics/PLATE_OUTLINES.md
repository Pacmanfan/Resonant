# Plates of any outline

**Status:** current. **Requirements:** RES-VMF-011..014 (`docs/requirements/matter_fabricator.md`).
**Decision:** ADR-000293. **Request:** REQ-CHAT-20261130-009 (Prompt 40, stage 2a).
**Code:** `mechanics/PlateTriangle`, `mechanics/PlateOutline`, `mechanics/HarmonicPower`;
tests `tests/core/test_plate_outlines.cpp`.

The rectangular plate element (ACM, `STRUCTURAL_MECHANICS.md`) meshes axis-aligned
rectangles only. A circle, a triangle or a custom outline is meshed with a three-node
triangular Kirchhoff element in the same structural model: the same node dofs, supports,
eigensolver and harmonic analysis. The element kind is `PlateTriangle`.

## Governing equation and element

Kirchhoff thin plate, `D nabla^4 w + rho h d^2 w / dt^2 = f`, `D = E h^3 / (12 (1 - nu^2))`;
small deflections, no transverse shear, no rotary inertia, no in-plane stretching.

**Discrete Kirchhoff triangle (DKT; Batoz, Bathe and Ho 1980).** Node dofs `w`,
`theta1 = dw/dy`, `theta2 = -dw/dx` (x, y along the model's axis1, axis2). The slopes
`(dw/dx, dw/dy)` are quadratic over the six-node triangle and constrained to the Kirchhoff
condition along the edges: at the corners they are the node's slopes; at each edge midpoint
the tangential slope is that of the edge's cubic Hermite deflection,
`3 (w_j - w_i) / (2 l) - (s_i + s_j) . t / 4`, and the normal slope the mean of the
corners'. The curvatures `(w_xx, w_yy, 2 w_xy)` are the derivatives of these slopes; the
stiffness `integral B^T D B dA` is built numerically from this definition and integrated
exactly by the three-point rule (the integrand is quadratic).

**Mass.** Translational, from a cubic deflection that matches `w` and both slopes at the
corners and whose centroid value reproduces every quadratic,
`w_c = mean(w_i) + 1/6 sum grad w_i . (c - x_i)` (the reduced cubic), integrated exactly by
a collapsed Gauss rule of 4 x 4 points (exact to degree 7). The same cubic gives the
deflection inside an element (`PlateDeflectionSampler`), so a field is sampled from the
element's own interpolation, not smoothed.

**Stress.** Bending stress at the plate surface from the curvatures at the centroid,
`sigma = -E h / (2 (1 - nu^2)) (kappa + nu kappa')`, von Mises in plane stress.

## Outlines and meshing

| Outline | Mesh |
|---|---|
| disc (radius) | rings of 6 k nodes, k = 1..n: 6 n^2 near-equilateral triangles; the edge is the inscribed polygon of 6 n sides (its area deficit, about 2 pi^2 / (3 (6 n)^2), is stated) |
| rectangle, square, regular polygon, equilateral triangle, custom polygon | a fan of triangles from the area centroid to each edge, each divided n x n |

A polygon must be counter-clockwise, without coincident vertices, and star-shaped about its
centroid (every fan triangle positive and the fan turning once): anything else is refused
with the reason (for example a U shape, whose centroid does not see every edge).

## Supports

Edge conditions per outline or per polygon edge: free; simply supported (the deflection held
at the edge nodes, rotations free: the condition that converges to the simply supported plate
on straight edges and on polygon-approximated curved edges, avoiding the polygon paradox of
also holding the tangential rotation); clamped (deflection and both rotations held). A polygon
vertex takes the stronger condition of its two edges. Point supports hold the nearest node
(a pin: the deflection; a clamp: all three dofs); the distance from the requested position is
reported.

## Harmonic power

For a harmonic solution (`e^{+j omega t}`, peak amplitudes) `harmonicPower` returns the force's
mean input power `1/2 omega sum Im(F_i conj U_i)`, the damping's mean dissipation
`1/2 omega U^H Im(Z) U` from the same dynamic stiffness `Z` the analysis factorizes, and the
mean kinetic and strain energies `1/4 omega^2 U^H M U`, `1/4 U^H K U`. In a steady state the
input equals the dissipation; their difference is the solution's balance residual. Modal-ratio
damping has no matrix and is refused.

## Validation

Independent closed forms computed in the tests (the Bessel functions of the C++ library, roots
by bisection), steel, `h = 1 mm`, `lambda^2 = omega L^2 sqrt(rho h / D)`:

Errors as fundamental / worst listed mode, at 12 and at 16 divisions (rings for the disc):

| Case | Reference | 12 divisions | 16 divisions |
|---|---|---|---|
| simply supported square, side 0.3 m, 6 modes | Navier `pi^2 (m^2 + n^2)` | -0.05 % / -0.75 % | -0.03 % / -0.43 % |
| simply supported equilateral triangle, 3 modes | Lame `16 pi^2 / 9 (m^2 + m n + n^2)` | -0.20 % / -0.43 % | -0.10 % / -0.22 % |
| clamped circle, radius 0.15 m, 6 modes | `J_n I_n' - I_n J_n' = 0`: 10.216, 21.260 (x2), 34.877 (x2), 39.771 | -0.10 % / -0.42 % | -0.06 % / -0.24 % |
| free circle, nu = 0.3, 7 modes after three rigid modes near 0 Hz | the free-edge Bessel equation: 5.358 (x2), 9.003, 12.439 (x2), 20.475 (x2) | +0.11 % / +0.19 % | +0.06 % / +0.11 % |
| cantilever square (one edge clamped) | Leissa's Ritz value 3.492 (an upper bound) | -0.62 % | -0.61 %: the element converges to 3.471 |

Further checks: second-order convergence of the clamped circle (error ratio above 2.5 per
halving of the element size); the patch test (a quadratic `w` gives the exact constant
curvature and strain energy, rigid motions carry no energy, the interpolation is exact for
quadratics, to round-off); the steady-state power balance (input equals the damping
dissipation for loss-factor and Rayleigh damping, and `P_d = 2 omega eta <V>`, to 1e-8).

## Limitations

Thin plates only (no transverse shear: thickness well below the bending wavelength); one
material and thickness per plate; no in-plane loading; outlines star-shaped about their
centroid; the edge of a disc is the inscribed polygon. The plate is not drawn by the scene's
structure study (the scene's plate idealization still builds rectangles): plates of other
outlines are built through `mechanics/PlateOutline` by the studies that use them.
