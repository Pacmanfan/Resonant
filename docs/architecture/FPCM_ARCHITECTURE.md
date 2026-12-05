# Field-Programmable Constitutive Materials: architecture

**Requirements:** `docs/requirements/fpcm.md` (RES-FPCM). **Decision:** ADR-000279.
**Requests:** REQ-CHAT-20261128-153 (Prompt 36, field-programmable constitutive
materials) and its stages REQ-CHAT-20261128-154..162.

A field-programmable constitutive material is a material whose state - and through
the state its constitutive response - can be changed deliberately by an applied
field or another controllable stimulus. This page is the audit that came before the
model, the dependency map, and the record of which mechanisms the existing solvers
can carry and which need physics that does not exist yet.

## The audit: what exists and what it is reused for

| Existing | Where | Reused for |
|---|---|---|
| Functionally architected matter: regions, stacks, interfaces, orientations, anisotropic sets, property fields, an adaptive class, revisions | `src/core/matter` (RES-FAM) | a field-responsive material references a library material or an architecture region; values carry `matter::SourcedValue` (unit, provenance, uncertainty, conditions); one-dimensional grading uses `matter::PropertyField` |
| Tensor-valued material fields with frames | `src/core/materials/MaterialField` | orientation-dependent tensors (the liquid-crystal interface) |
| Dynamic material state: state variables (reversible, irreversible, history), point states, the trial-commit update contract | `src/core/materialstate` (RES-DMS) | the state variables and the per-cell point states of a programmable region |
| Temperature-dependent property laws of a coupled run | `src/core/multiphysics/MaterialState` | the thermal mechanism's interface |
| The coupled engine: one-way, sequential and iterative couplings, the ledger | `src/core/multiphysics` | the coupling strategies of RES-FPCM (stage 4) |
| Piezoelectric continua: coupled displacement-potential finite elements, electrode boundary conditions, element fields (strain, stress, E, D, P) | `src/core/mechanics/PiezoelectricSolid` (REQ-CHAT-20261128-065) | the electrostatic boundary-value problem of electrodes on piezoelectric layers and the converse response (stages 2-4) |
| Tabulated piezoelectric materials | `src/core/mechanics/PiezoelectricMaterials` | the first mechanism's constants |
| Tuning mechanisms: axial preload of a beam, the capacitive shunt of a piezoelectric mode | `src/core/mechanics/TuningMechanisms` (RES-ADS-021) | effective stiffness by prestress and by shunt (stages 2, 5) |
| Two-way electromechanical transduction systems | `src/core/conversion/Transduction` | the shunted patches' coupled response |
| Structural finite elements: Kirchhoff plates, membranes, solids; static, modal, harmonic and transient analyses | `src/core/mechanics/StructuralModel`, `Analyses` | elastic (flexural) wave fields of a programmed plate (stage 6) |
| Bloch analysis and dispersion of periodic cells | `src/core/mechanics/Bloch`, `src/core/metastructure` | wave speeds of programmed periodic regions |
| A Preisach hysteresis model (magnetic) | `src/core/electromagnetics/Hysteresis` | the hysteresis interface (not ferroelectric switching) |
| Programmable structures: components, joints, connections, configurations; material mechanisms "stated, not modelled" | `src/core/programmable` (Prompt 35) | configuration changes stay there; a field-programmable material can become the model of a material mechanism |
| Optimization and inverse design, the laboratory, the visualization data model, Demo Studio, the automation API | `src/core/optimization`, `laboratory`, `visualization`, `demo`, `services` | stages 7-10, unchanged frameworks |

Not found, and therefore not claimed: an electrostatic solver for arbitrary
dielectrics outside the piezoelectric solid; a plate geometric-stiffness matrix from
a prestress field; large-deformation hyperelasticity; a ferroelectric switching law;
liquid-crystal director dynamics; an electrorheological constitutive model.

## Dependency map

```
             foundation, materials, matter, materialstate        (data, no physics)
                                   |
                              src/core/fpcm                       (data, no physics)
                materials, mechanisms catalogue, regions, electrodes,
                 channels, state snapshots, envelopes, calibration
                                   |
                           src/core/coupling                      (the adapters)
        +-------------------+------------------+----------------------+
        |                   |                  |                      |
 mechanics/Piezoelectric  mechanics/        mechanics/           conversion/
 Solid (potential, E,     TuningMechanisms  StructuralModel +    Transduction
 converse strain)         (shunt, preload)  Analyses (plates)    (shunted patches)
        |                   |                  |                      |
        +---------- multiphysics (coupling strategies, ledger) -------+
                                   |
   optimization (inverse design)  laboratory (calibration)  visualization (scenes)
                                   |
                  services / automation / MCP  ->  app (the Studio)  ->  Demo S
```

`src/core/fpcm` includes no physics domain and no coupling (the rule of the data
modules, `tools/check_layering.py`).

## Change kinds

Every change a mechanism makes to a property is one of:

| Kind | Meaning | Example |
|---|---|---|
| intrinsic | the material's own constitutive response changes | a liquid crystal's anisotropic tensor rotating with its director |
| effective | the apparent response changes through coupling, constraint, prestress or a circuit | a piezoelectric patch's stiffness between its short- and open-circuit values; restrained converse strain as prestress |
| geometric | the shape changes | free converse strain |
| configuration | connectivity or arrangement changes | a programmable structure's connection switched (`src/core/programmable`) |

A piezoelectric actuator changes the effective stiffness of a constrained structure
through coupling and induced prestress; it does not change the material's `c^E`.

## Mechanisms: what the current solvers can carry

| Mechanism | Family | Change | Carried by | Status |
|---|---|---|---|---|
| Converse piezoelectric strain and prestress | piezoelectric | geometric (free), effective (restrained) | PiezoelectricSolid; `coupling/FpcmMechanisms` | implemented (REQ-CHAT-20261128-154) |
| Electrically shunted piezoelectric stiffness | piezoelectric | effective | TuningMechanisms, Transduction; `coupling/FpcmMechanisms` | implemented (REQ-CHAT-20261128-154) |
| Stiffening by field-induced prestress | piezoelectric | effective | a plate geometric-stiffness matrix | needs that matrix (REQ-156, -158) |
| Ferroelectric domain switching | ferroelectric | intrinsic coupling, geometric remanent strain | - | needs a switching law |
| Dielectric elastomer (Maxwell stress) | electroactive polymer | geometric, effective | - | needs large-deformation hyperelasticity |
| Molecular director orientation | liquid crystal | intrinsic anisotropy | MaterialField (tensor rotation) | needs the director equilibrium |
| Field-dependent yield and damping | electrorheological | effective damping | - | needs a rheological model |
| Magnetostriction about a bias | magnetostrictive | geometric | mechanics/Magnetostrictive | adapter only |
| Field-dependent permeability | magnetic | intrinsic | Hysteresis | needs a magnetostatic solver |
| Thermal expansion prestress | thermal | effective | ThermalLoads | adapter only |
| Phase transformation | phase-change | intrinsic | PhaseChange (energies only) | needs transformation kinetics |
| Ionic actuation | electrochemical | geometric | - | no model |

The catalogue (`fpcm/Mechanisms`) records the same, and a mechanism is
"implemented" only when its equations and its adapter exist and are tested.

## The data model

- **Field-responsive material**: a referenced material (library or architecture
  region, with its revision), a mechanism, state variables, control inputs, the
  mechanism's parameters with provenance and uncertainty, a transition law, an
  operating envelope and a calibration profile. Its content revision is a digest of
  its definition.
- **Programmable region**: the material, the object or architecture region it
  occupies, its extent, its addressable cells (a regular grid) and its electrodes.
- **Control channel**: the control input it drives and its limits.
- **State snapshot**: one point state per cell, commanded, actual or measured, for
  one material revision and one model configuration, with the channel values that
  commanded it. A snapshot of another revision is stale and reported.
- **Operating envelope**: per quantity, the validated, documented and hard ranges; a
  value is within the validated range, within a documented but unvalidated range,
  outside the known limits, or physically unsupported (beyond a hard limit, or a
  quantity without a stated range: nothing is extrapolated).

The workspace is stored in the project extension `fpcm`.

## Stages

| Request | Prompt 36 sections | Scope |
|---|---|---|
| REQ-CHAT-20261128-153 | 1-3 | this audit, the architecture and the material-state foundation |
| REQ-CHAT-20261128-154 | 4 | the mechanism framework and the first mechanisms (piezoelectric) |
| REQ-CHAT-20261128-155 | 6 | electrodes, potentials and the electric field |
| REQ-CHAT-20261128-156 | 7, 11-13 | coupling strategies, switching dynamics, energy accounting, operating limits |
| REQ-CHAT-20261128-157 | 5 | spatially programmable property fields |
| REQ-CHAT-20261128-158 | 8, 9 | programmable elastic waves, focusing and routing objectives |
| REQ-CHAT-20261128-159 | 10 | inverse design of control configurations |
| REQ-CHAT-20261128-160 | 14, 15, 19 | the Field-Programmable Materials Studio, its visualization, the automation API (delivered: `docs/fpcm/STUDIO_AND_AUTOMATION.md`, ADR-000312; the MCP tool rows still open) |
| REQ-CHAT-20261128-161 | 17 | EPEWL-1, the electrically programmable elastic-wave lens (delivered: `coupling/FpcmLens`, `docs/fpcm/EPEWL_1_REFERENCE_APPLICATION.md`; the shunt mechanism, the prestress one estimated) |
| REQ-CHAT-20261128-162 | 16, 18, 20, 21, 23 | the laboratory, Demo S, the tests, the records and the completion (delivered: `coupling/FpcmLaboratory`, ADR-000316, `docs/fpcm/EXPERIMENTAL_VALIDATION.md`, `DEMO_S.md`, `FIDELITY_AND_LIMITATIONS.md`, `API_AND_MCP.md`; the MCP tool rows open) |
