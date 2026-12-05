# ADR-000329: Demonstration K shows architected matter through the Matter panel, and the comparison judges what can be made

**Status:** ACCEPTED
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261128-050
**Requirements:** RES-FAM-056 (new); RES-FAM-055 (the comparison of architectures), amended
**Builds on:** ADR-000315 (the internal architecture in the visualization engine), ADR-000317 (demonstration coverage), ADR-000320 (demonstration assets)

## Context

Demonstration K was the one bundled demonstration letter without a
demonstration; the coverage registry listed architected matter as "held for
the owner's decision". The owner's instruction of 2026-12-05 is to process
every ticket. The physics it needs exists: architectures with regions,
stacks, interfaces and graded fields; the three-dimensional layered solid and
its conduction; the voxel model of a feature's cell and its homogenization;
the full manufacturability report; the comparison of architectures.

Building the comparison of AP-1 and its alternatives found two defects:

- `MatterService.CompareArchitectures` and the Matter panel's Manufacture tab
  judged an architecture by its layers alone (`CheckManufacturability`). A
  lattice whose struts the process cannot make was reported feasible.
- The comparison's effective properties and mass per area evaluated a graded
  region at its mid-plane (`resolve(..., 0.5, ...)`): for AP-1, a core of
  solid fraction 0.06 instead of its mean 0.09.

## Decision

- **The demonstration is made of the panel's own operations.** A `run` step's
  `matter.*` kinds drive the Matter panel (`DemoController::runMatter`):
  `matter.analyze` (Analyze tab), `matter.view` (the 3D material view),
  `matter.visualize` (the internal architecture or a stack's field registered
  in the visualization workspace; `clearView` takes the body out of the
  viewport first, since the body and the cell are both drawn in the
  architecture's frame), `matter.manufacturability` (Manufacture tab),
  `matter.compare` (Compare tab) and `matter.evaluate` (an evaluation; in the
  Explore tab it is written out). Nothing in the demonstration computes: a
  refusal of the service fails the step with its reason.
- **The example is generated, not hand-written.** `tools/demo/make_architected_panel.py`
  writes AP-1 from the multimaterial example and derives the alternatives as
  revisions through the automation API, so their history says where they come
  from.
- **The comparison and the Manufacture tab read the full report**
  (`matter::manufacturabilityReport`: feature size, support, orientation,
  access, deviation and layers). The comparison gains
  `manufacturing.violations` and `manufacturing.unassessed`; the tab lists
  violated findings, then those not assessed, then those satisfied, then the
  layer notes.
- **A graded region is averaged through its thickness** in the comparison's
  effective properties and mass per area: the mean of `matter::resolve` at 64
  midpoints.
- **What is not shown is said.** The flagship specification of the same
  demonstration (REQ-CHAT-20261128-112) adds an experimental correlation, a
  unit-cell zoom, a resolved-against-homogenized component and an
  optimization. AP-1 has no measured counterpart and the panel analyses do not
  resolve the struts; the profile's `remaining` names them.

## Alternatives considered

- **A demonstration that calls the services directly** (as an automation
  script). Rejected: the presenter would not see the panel that a user uses,
  and the demonstration would not exercise it.
- **Keep the comparison's layer-only feasibility and add a separate column.**
  Rejected: a "feasible" next to an unbuildable lattice is wrong, whatever
  else the table holds.
- **Colour the panel's own 3D view on a chosen range.** The visualization
  workspace already draws a stack's field as a dataset with a fixed range;
  the demonstration uses it for the graded core, whose range is a small part
  of the panel's.

## Consequences

- An architecture that was "feasible" in a comparison because its layers were
  can now be "infeasible" for its internal geometry. The existing examples'
  comparisons are unchanged (their tests pass).
- The mass per area of a graded architecture changes to its true mean.
- The Matter panel offers the through-thickness response with the interfaces
  in its Analyze tab, writes an evaluation out in its Explore tab, and no
  longer ends the application when a stack's field is opened in the
  visualization workspace (its report has no levels: null was read as an
  object).
- Covered by `ArchitectedMatterDemo.*` (core and app),
  `MatterPanelTest.AStacksFieldGoesToTheVisualizationWorkspace`,
  `MatterServices.*`, `MatterExamples.*`, `DemoNarration.*`, `DemoAssets.*`.
