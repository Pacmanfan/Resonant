# Architected-Material Engineering Audit (milestone 32)

**Status:** the Part I audit of Prompt 32 (REQ-CHAT-20261128-094, RES-FAM-028,
RES-FAM-029, ADR-000243), 2026-11-28. It records what exists, what is missing
and which request of the milestone adds each gap. It follows
`ARCHITECTED_MATTER_AUDIT.md` (the audit behind the first architecture) and
`docs/architecture/MILESTONE_27_GAP_ANALYSIS.md`.

Categories are those of `IMPLEMENTATION_STATUS.md`:
1 implemented and verified; 2 implemented with limitations; 3 prepared, not
implemented; 4 dependent on unavailable software; 5 not supported.

## 1. The architecture report

| Subject | What exists | Where |
|---|---|---|
| Material representations | library materials: one scalar property per domain and key, with provenance, source, validity, frequency table, derivation and uncertainty | `src/core/materials/Material` |
| | architectures: regions with composition, phases, microstructure, orientation and anisotropic sets; stacks; interfaces; fields; functions; processes; records; a content revision | `src/core/matter/MatterArchitecture` |
| | representations per scale (electronic to continuum) with derivations and lineage | `src/core/multiscale/Representation` |
| Geometry representations | scene objects (boxes, cylinders, plates and other kinds), triangle meshes, closed solids, STEP and STL writers | `src/core/scene`, `src/core/geometry` |
| | layered bodies on a plane, a cylinder, a sphere or a surface of revolution, meshed with 20-node hexahedra | `src/core/mechanics/LayeredSolid` |
| | voxel RVEs: layered, spheres, Voronoi grains, imported voxels | `src/core/multiscale/Microstructure` |
| | periodic unit cells of wave structures (milestone 31, in progress) | `src/core/metastructure` |
| Property tensors | tensor fields: scalar, symmetric 3x3, 6x6 Voigt stiffness, 3x6 coupling; Cartesian, cylindrical and spherical frames; Bond rotation | `src/core/materials/MaterialField` |
| | in-plane orthotropic sets, principal conductivities, piezoelectric sets | `matter::AnisotropicSet` |
| Interface models | recorded: perfect, finite stiffness, cohesive zone, frictional contact, thermal and electrical contact resistance, dielectric, charge-transfer, diffusive, reactive | `matter::interfaceModelKinds` |
| | solved in 3D: perfect bonding, finite stiffness, sliding, Coulomb friction, debonded regions, a traction criterion of damage initiation, thermal contact resistance | `mechanics/LayeredSolid` |
| | solved through the thickness: thermal and electrical contact resistance | `coupling/MatterAnalyses` |
| Homogenization | estimators with bounds: Voigt, Reuss, Hill, Hashin–Shtrikman, Maxwell Garnett, Bruggeman, Gibson–Ashby, Turner | `matter/Mixing` |
| | computational, of the steady potential problem (heat, electric conduction, permittivity) on voxel RVEs with four boundary types; size studies and realizations | `multiscale/PotentialHomogenization`, `coupling/MultiscaleDerivations` |
| | layered and resonant effective media of wave structures | `coupling/MetamaterialAnalyses` |
| Structural and thermal solvers | frames, plates, membranes, 8- and 20-node solids; modes; lamination theory; layered solids; finite-volume and 3D finite-element conduction; thermal loads | `src/core/mechanics`, `src/core/thermal` |
| Acoustic and electromagnetic models | sources and propagation, FDTD, ducts and resonators; exact layered media, antennas, cavities | `src/core/acoustics`, `src/core/electromagnetics` |
| Manufacturing descriptions | twenty process kinds in seven categories; stated constraints; the check (thickness, feature, aspect ratio, classes, substrate, temperature, tolerance, residual stress with margins); records | `matter/Manufacturing` |
| Optimization variables | layer thickness, angle, electrode coverage, material choice, interface parameters, a power-law field's exponent; manufacturing constrained, rejected or reported; Pareto sets; robust runs from process repeatability | `coupling/MatterAdapter`, `src/core/optimization` |
| Experimental data | studies linking datasets to models and revisions; imports with a report; raw data immutable; measurement domains and sweeps | `src/core/laboratory`, `src/core/experiments` |
| Calibration and validation | estimation with identifiability; validation on independent data only; application as a new revision | `laboratory/ParameterEstimation`, `laboratory/Validation` |
| Visualization | the 3D material view of a stack (region solids, boundaries, interfaces, directions, one field with unit, range and sampling) | `coupling/MatterVisualization`, `src/render` |

## 2. Prompt 32 against what exists

| Part | Already there | Missing | Request |
|---|---|---|---|
| II.1 architecture contents | regions, layers, interfaces, graded regions, coatings (layers), functional regions, orientations, voids as a constituent | inclusions, voids, channels, lattices, cellular regions, embedded resonators and reinforcements as elements with their own geometry and material | -095 |
| II.2 hierarchy | `Architecture::parent` (an alternative); a region's microstructure names a multiscale representation | named levels (constituent to assembly); an architecture referencing lower-level architectures | -096 |
| II.3 provenance | `SourcedValue` (unit, provenance, source, uncertainty); library properties with validity and frequency tables | conditions (temperature, frequency, orientation) on architecture values; the words calibrated and homogenized checked in one list | -095 |
| II.4 revisions | content revisions; the editor makes one undoable revision per Apply; a calibration is applied as a new library revision | a history in the architecture: which revision a calibrated or optimized one came from, and why | -095 |
| III families | compositions (porous, cellular, composite) with Gibson–Ashby and the bounds; stacks (laminates) | cell and lattice families with their parameters and relative density; fibre and particle composites with orientation; declared functions tied to a measurable objective | -097 |
| IV.1 explicit microstructure | voxel RVEs; microstructure statistics; resolved 3D layered bodies | a resolution report (smallest feature against the voxel or element size) and the refusal to call an unresolved feature resolved | -100 |
| IV.2, IV.3 homogenized properties | conductivities and permittivity as tensors from RVEs; estimators | elastic stiffness of an RVE (stated missing in the status); effective density, impedance and wave speed from it | -101 |
| IV.4 to IV.6 validity, transfer, size effects | validity text per estimator; RVE size studies; derivations with staleness; region-RVE coupling | a quantitative scale-separation assessment; the transfer record from RVE to component and back; finite cell count | -102 |
| V graded and anisotropic | one-axis fields (constant, linear, power law, exponential, table); tensor fields with frames; Bond rotation; refusal of invalid tensors | polynomial, radial and combined gradings; symmetry classification; principal directions as a result | -098 |
| VI interfaces | see the table above | interfacial damping; the energy stored and dissipated at an interface as a reported quantity; property provenance in the 3D solid's report | -099 |
| VII.1, VII.2 processes and constraints | twenty kinds; constraints listed in section 1 | material extrusion, vat photopolymerization, casting and layup as kinds of their own; overhang, build orientation, support, tool access, surface finish | -103 |
| VII.3, VII.4 manufacturability | the check, with violations, unassessed items and margins | a structured report by question; expected dimensional deviation; orientation sensitivity; process metadata kept apart from simulated outcomes | -104 |
| VII.5 and IX optimization | the adapter and its variables; Pareto; robust | family parameters as variables (cell size, strut diameter, relative density); inverse targets on effective properties | -105 |
| VIII multiphysics | stack analyses in mechanics, heat, electricity, electromagnetics, piezoelectricity; the coupled engine | which domains are coupled and which analyzed independently, stated per analysis; architected cells in those analyses | -106 |
| X atomistic | engine adapters (in-house lattice, LAMMPS, GROMACS applicability); the bridge record | a derived material revision from a bridge record with its uncertainty; convergence checks | -107 |
| XI characterization | imports, studies, comparisons, calibration, identifiability, validation, application as a revision | specimen and manufacturing metadata; stress-strain and force-displacement models; material models for the calibrations the prompt lists | -108, -109 |
| XII visualization | the 3D material view | unit-cell and hierarchy views, tensor glyphs, manufacturing overlays | -110 |
| XIII workspace | the Matter panel and editor | the guided workflow and the comparison of architectures | -111 |
| XIV demonstration K | Demo Studio; scenarios | the demonstration itself | -112 |
| XV validation | the reference registry, dimensional checks, `ARCHITECTED_MATTER_VALIDATION.md` | the references of what the milestone adds | each request, collected by -113 |

## 3. Dependencies between the gaps

- The elements of -095 and the levels of -096 come first: the families (-097),
  the resolution report (-100) and the optimization variables (-105) refer to
  them.
- Elastic homogenization (-101) needs a voxel elasticity solver on the RVE the
  potential solver already uses. Scale separation and transfer (-102) need it.
- The manufacturability report (-104) needs the process descriptions (-103).
- Calibration of effective parameters (-109) needs the characterization
  models (-108).
- Visualization (-110), the workspace (-111) and the demonstration (-112) show
  what the earlier requests compute; they add no physics.

## 4. What stays limited, by decision or by environment

| Limitation | Category | Why |
|---|---|---|
| Process simulation (residual stress fields, distortion, porosity from a build) | 5 | no process solver; the thermal-mismatch stress at the process temperature is the only computed outcome, and metadata is labelled as metadata |
| LAMMPS, GROMACS and other engines | 4 | none is installed and nothing is installed for the milestone; adapters run when the engine is found |
| Cohesive-zone damage evolution, fatigue, fracture propagation | 3 | recorded and refused; a traction criterion of initiation only |
| Microscopy-derived geometry, image imports | 5 | no image import; voxel data is imported as numbers |
| Topology optimization of a unit cell | 3 | the optimizer's topology proof of concept is two-dimensional compliance; cells are optimized through their family parameters |
| Volumetric rendering, isosurfaces | 3 | the view draws surfaces; milestone 28 owns the visualization data model |
| Full-wave analysis of an explicit three-dimensional lattice | 3 | wave structures are analyzed by the domain methods of milestone 31 |

## 5. Rules the audit fixes for the milestone

1. One implementation per abstraction (RES-FAM-028): see ADR-000243.
2. Resolved and homogenized results are kept apart (RES-FAM-029).
3. A capability already satisfied is cited with its tests, not rebuilt.
4. New solvers carry an independent reference in
   `docs/verification/REFERENCE_RESULTS.md`.
5. Synthetic data is labelled synthetic; no measurement is fabricated.
