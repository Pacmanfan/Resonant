# The Vibrational Matter Fabricator (RES-VMF)

**Owner of:** `RES-VMF-001..019`

**Request:** REQ-CHAT-20261129-004 (Prompt 40, the Vibrational Matter Fabricator:
stage 1 - the audit, the physical capability selection, the fidelity levels and
the stage plan). The stages that follow are their own requests
(REQ-CHAT-20261130-009..019) and extend this requirement file with the
requirements of what they implement.
**Decision:** ADR-000293. **Architecture:**
`docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md`.

**Builds on:** `mechanics.md` (the structural model, modal and harmonic
analysis), `electric_bell.md` (the revolved solid of the hand bell),
`acoustics.md` (sources, arrays, the free-field evaluator), `full_wave_acoustics.md`
(FDTD), `visualization.md` (particle datasets, the visualization data model),
`automation.md` (Demo Studio), `accounting.md` and `coupled_engine.md` (energy
ledgers), `optimization.md` (adapters, algorithms), `laboratory.md`, and the
field-programmable matter engineering of Prompt 41 (REQ-CHAT-20261129-005,
ADR-000287), whose fabrication and consolidation frame this milestone implements
its acoustic part into.

These requirements govern every stage of the milestone. They state no capability
that Resonant has: what exists is listed with its status in the architecture
(sections 2 and 10). Verification of this request is by documentation review and
the documentation audits (`scripts/doc_integrity.py`, `scripts/drift_detect.py`);
each later stage is verified by its own tests and reference results.

### RES-VMF-001 — The audit before the models

Before any model of the milestone is written, the existing infrastructure is
audited from the sources and their tests, and the result is kept current in
`docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md`: what each demonstration
reuses (structural modal and harmonic analysis, the revolved solid, the acoustic
evaluator and arrays, FDTD, particle datasets, the integrators, the visualization
engine, Demo Studio, the workspace pattern, the ledgers, optimization, the
laboratory), what is missing, and the model and stage that adds it. A solver
named in an earlier roadmap is not assumed to exist.

### RES-VMF-002 — Fidelity levels, labelled on every result

Every result of the milestone carries its fidelity level: Level 1 (an existing
validated solver used directly), Level 2 (a new reduced-order model with stated
assumptions, a run-time validity check, an independent reference and an energy
balance), or Level 3 (deferred: requirements and architecture only, nothing
calculated). The label names the model and, for Level 2, what it neglects. A
Level 2 or Level 3 result is never presented as a resolved multiphysics result.

### RES-VMF-003 — Calculated, never drawn

What a view or a demonstration shows of matter moving is calculated:
grains on a plate move by a transport model driven by the computed plate
displacement and are never placed on nodal lines; particles move by integrated
trajectories from a force balance with the computed radiation force and are
never placed at their targets or moved between them without a trajectory; a
fluid surface, jet or droplet is shown only where the fluid model calculated it.
A capability that is not calculated is stated as deferred where it would appear.

### RES-VMF-004 — Validity evaluated, refusal outside it

Each Level 2 model evaluates its validity conditions for the configuration it is
given and refuses a configuration outside them with the reason, or flags the
result when the condition is a stated bound rather than a limit of the
equations. In particular the Gor'kov radiation force is computed only for small
spheres (k a and the viscous boundary layer against the radius within stated
limits) in fields where the gradient force dominates; the direction of trapping
follows from the computed potential and the contrast factors, never from an
assumption that particles go to pressure nodes.

### RES-VMF-005 — Numerical integrity and independent references

Every model of the milestone documents its governing equations, assumptions,
boundary conditions, solver, resolution, time step, coupling, convergence and
limits in a physics page, and registers an independent reference (a closed form,
a published benchmark or an independent implementation) in the reference
registry (RES-REL-006). Plate modes are checked against closed forms on more
than one outline; the radiation force against the one-dimensional standing-wave
closed form; particle trapping and convergence to targets are tested, not
assumed. Results are reproducible from their inputs and stated seeds.

### RES-VMF-006 — Energy at every junction

Each demonstration keeps an energy ledger in the existing accounting
infrastructure: the drive's input, what each stage stores, transfers and
dissipates, and the residual of the balance. A one-way coupling reports the
power its downstream stage takes against the upstream stage's power as its
coupling error and flags the result above the stated bound. A balance that does
not close beyond its numerical error is a defect of the model, not a tolerance
to widen.

### RES-VMF-007 — One fabrication architecture; temporary is not permanent

The fabrication question (particle transport, positioning, organization, contact
and packing, binding or consolidation, final material formation) is implemented
into the fabrication and consolidation frame of field-programmable matter
engineering (Prompt 41, ADR-000287): process state in `materialstate`, a
consolidated result as a matter architecture with its lineage, process kinds in
`matter/Manufacturing` only with a model. No second fabrication representation is
created. An arrangement held only by the field is labelled temporary; it is
called permanent only with a modelled retaining mechanism; its stability after
the field is removed is calculated (fall or sedimentation under gravity,
buoyancy and drag); no strength or function is claimed without a material and
mechanical model.

### RES-VMF-008 — Reuse, not a second framework

The milestone extends the existing modules (the structural model and its
analyses, the acoustic evaluator, the visualization data model and renderer
layers, the project, services and Demo Studio, the ledgers, the optimization
framework) and places cross-domain code in `src/core/coupling`; it creates no
separate application framework, renderer, ledger or optimizer
(`tools/check_layering.py`).

### RES-VMF-009 — Demo W shows what its name promises

Demo W (the Vibrational Matter Fabricator) runs through Demo Studio and plays
results calculated when it runs, as every demonstration does; storing
precomputed results with a demonstration needs the owner's decision first. No
pre-positioned particle, artificial jet or droplet, or invented metric appears;
a headline element that the models cannot calculate is stated as not calculated
in its act, and the coordinator is told before the demonstration lands.

### RES-VMF-010 — Stages as requests

The milestone is delivered in the stages of the architecture (section 9), each
its own request with its requirements added to this file, its references, tests,
evidence and documentation, and its limitations stated in
`IMPLEMENTATION_STATUS.md`.

### RES-VMF-011 — Plates of any outline (REQ-CHAT-20261130-009)
The structural model carries a three-node triangular Kirchhoff plate element (the discrete Kirchhoff
triangle) with the rectangular element's dofs, supports, eigensolver and harmonic analysis: stiffness from
the edge-constrained quadratic slopes, translational mass from the reduced cubic, exact quadrature; it passes
the constant-curvature patch test and carries no energy in rigid motions.
*Verification:* `PlateTriangle.ReproducesConstantCurvatureAndRigidMotions`, `PlateOutlines.ATriangularPlateIsDrawnWithBothFacesAndItsOutline`.

### RES-VMF-012 — Outlines, meshing and supports
A plate's outline is a disc, a rectangle, a regular polygon, an equilateral triangle or a custom polygon;
polygons must be counter-clockwise and star-shaped about their centroid, and anything else is refused with
the reason. Edge conditions free, simply supported (deflection held) or clamped, per outline or per polygon
edge; point supports pin or clamp the nearest node, with its distance reported. The deflection anywhere on the
plate comes from the element's own interpolation.
*Verification:* `PlateOutlines.OutlinesThatCannotBeMeshedAreRefusedWithTheReason`, `PlateOutlines.SupportsHoldTheirNodesAndTheSamplerInterpolatesTheDeflection`.

### RES-VMF-013 — Plate modes against closed forms
Modes of plates of several outlines agree with closed forms computed independently of the solver: Navier's
simply supported rectangle, Lame's simply supported equilateral triangle, the clamped and the free circular
plate's Bessel equations, the cantilever square's classical coefficient; frequencies converge at second order.
*Verification:* `PlateOutlines.SimplySupportedSquareMatchesNavierAndTheRectangularElement`, `-SimplySupportedEquilateralTriangleMatchesLame`, `-ClampedCircleMatchesTheBesselRoots`, `-FreeCircleMatchesTheFreeEdgeEquationAndHasThreeRigidModes`, `-ACantileverSquareMatchesTheClassicalCoefficient`, `-FrequenciesConvergeUnderRefinement`.

### RES-VMF-014 — Steady-state power of a harmonic response
The mean input power of the forces, the mean dissipation of the damping (from the same dynamic stiffness the
analysis factorizes) and the mean kinetic and strain energies of a harmonic solution are reported; input and
dissipation agree in the steady state; modal-ratio damping, which has no matrix, is refused.
*Verification:* `HarmonicPower.TheInputPowerEqualsTheDampingDissipation`.

### RES-VMF-015 — Grains moved by the computed deflection (REQ-CHAT-20261130-010)
Grains on a vibrating plate move by the Level 2 hop-diffusion model driven by the computed deflection: at rest
where the peak acceleration is at most one g, otherwise a ballistic hop with the take-off speed of the plate,
a stated horizontal ratio and a random direction; free edges lose grains (counted), a rim keeps them. The
model's closed forms hold: the hop formulae, the free diffusivity l^2 / (4 tau), the stationary density 1/D.
*Verification:* `ChladniGrains.NothingMovesWhereThePlateStaysBelowOneG`, `ChladniGrains.HopsFollowTheBallisticFormulaeAndDiffuseWithLSquaredOverFourTau`, `ChladniGrains.TheStationaryDensityIsInverselyProportionalToTheDiffusivity`, `ChladniGrains.TheSameSeedGivesTheSameGrainsAndFreeEdgesLoseThem`.

### RES-VMF-016 — The pattern emerges on the computed nodal lines
From a uniform layer the grains collect progressively in the nodal band of the computed deflection (|W| at most
a stated fraction of the largest), on the computed nodal lines; the collected fraction and the fraction at rest
are reported per frame against the band's area share; nothing places a grain on a line.
*Verification:* `ChladniGrains.GrainsCollectProgressivelyInTheQuietBandOfAnAnalyticalMode`, `ChladniPlate.GrainsCollectOnTheComputedNodalLine`.

### RES-VMF-017 — Geometry and frequency decide the pattern
The same frequency on different outlines gives different patterns; changing the driven mode reorganizes the
grains from the previous pattern.
*Verification:* `ChladniPlate.TheSameFrequencyGivesDifferentPatternsOnDifferentOutlines`, `ChladniPlate.AChangeOfModeReorganizesTheGrains`.

### RES-VMF-018 — The plate-grain ledger
The input power equals the plate's dissipation; the grains' take-off power is reported against it as the
one-way coupling error, the ledger closes only within the stated bound, and a result above it is flagged.
*Verification:* `ChladniPlate.TheEnergyBalanceClosesAndTheOneWayCouplingErrorIsReported`.

### RES-VMF-019 — Grains as data that say what they are
The grains are a simulated particle dataset (representation "grain") with their state and local peak
acceleration, the fidelity label and the model's assumptions; a run that cannot be computed is refused.
*Verification:* `ChladniPlate.TheGrainsAreAParticleDatasetThatSaysWhatTheyAre`, `ChladniPlate.WhatCannotBeComputedIsRefused`.
