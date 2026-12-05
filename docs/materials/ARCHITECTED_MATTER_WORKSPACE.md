# The Architected Matter Workspace

**Status:** current (REQ-CHAT-20261128-111, RES-FAM-055). Code:
`src/core/coupling/ArchitectureWorkspace.{h,cpp}`, the Matter panel's Workspace
and History tabs (`src/app/MatterPanel`). Tests:
`tests/core/test_architecture_workspace.cpp`, `tests/app/test_matter_panel.cpp`.

The work on an architecture spans parts of the application that already
exist. The workspace is a reading of the project, per architecture: what has
been done, what has a finding to look at, and where each part is done. It
keeps nothing of its own.

## The guided workflow

| Step | Done when the project holds | Where |
|---|---|---|
| 1. Select a material architecture family | a feature of a family, or a region's composition | Matter panel, Regions; `EvaluateArchitecture families` |
| 2. Define or import geometry | features, stacks or references to lower levels | Matter panel, Stack; editor |
| 3. Assign constituent materials | regions with a library material or a composition (attention: an unknown material) | editor, Regions |
| 4. Define interfaces | interfaces | Matter panel, Stack; editor, Interfaces |
| 5. Configure spatial property fields | property fields, material fields or orientations | editor, Material Fields |
| 6. Select manufacturing process | a process | Matter panel, Manufacture; editor, Processes |
| 7. Evaluate manufacturability | a feasible report (attention: violated or not assessed questions) | Matter panel, Manufacture |
| 8. Select physical analyses | a stack (stack analyses) or a feature (cell analyses) | Matter panel, Analyze |
| 9. Run multiscale calculations | transfers of homogenized cells (attention: stale); not applicable without a feature or a microstructure | Material Scales dock; `EvaluateArchitecture homogenize, transfer` |
| 10. Optimize the architecture | an optimization problem with the adapter `matter` bound to it | Optimization Studio dock |
| 11. Import experimental measurements | datasets of laboratory studies that link it | Laboratory dock |
| 12. Calibrate supported parameters | kept calibrations of those studies | Laboratory dock |
| 13. Validate against independent measurements | validations of those calibrations (attention: one failed) | Laboratory dock |
| 14. Save a new material revision | a revision record (calibrated, optimized, derived, as-built), or a revision derived from it | Matter panel, History; `DeriveArchitectureRevision` |

The fifteen parts of the work (architecture, geometry hierarchy, constituent
materials, interfaces, grading and orientation fields, physical properties,
manufacturing process, solver selection, multiscale analysis, optimization,
experimental data, calibration, validation, visualization, revision history)
are listed the same way.

In the Matter panel, the Workspace tab shows both lists. **Go to the selected
step** opens the tab or the dock where it is done. The History tab lists the
revision records and the revisions derived from the architecture. Through the
API: `MatterService.EvaluateArchitecture` with the operation `workspace`.

## Comparing architectures

`CompareArchitectures` (the Compare tab) puts architectures side by side. The
analyses' metrics (laminate, modes, thermal, harvester) and the manufacturing
status come first. The workspace adds:

| Aspect | Rows |
|---|---|
| geometry | regions, features by kind, families, stacks, layers, stack thickness, stated volume fractions |
| constituent properties | each region's constituents' density, Young's modulus and thermal conductivity, from the library |
| effective properties | each region's density, Young's modulus and thermal conductivity as the analyses read them |
| mass | the first stack's density times thickness, summed (kg/m^2) |
| uncertainty | stated values with and without an uncertainty, the largest relative one |
| experimental agreement | the laboratory's studies, calibrations and validations of the architecture, and how the validations ended |

A value that cannot be formed is named under `notFormed`; no single score is
formed.

## Limits

- The guide reads what the project holds. It does not judge whether a step
  was done well, apart from the findings it names.
- The workflow engine runs the guided review (`matter.architecture-review`:
  where the steps stand, manufacturability, a feature's cell homogenized, a
  report) and saves derived revisions (`matter.revise`). The laboratory steps
  are done in the Laboratory: a workflow does not hold the measurement store
  of a saved project, so the fourteen steps are not scripted end to end.
- Mass is per area of the first stack. The mass of a lattice-filled region
  is not formed, because its extent is not given as a volume.
