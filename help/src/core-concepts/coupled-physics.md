---
id: concepts.coupled-physics
title: Coupled Physics: Waves, Heat and Structures Together
category: Core Concepts
order: 35
status: experimental
summary: The coupled engine runs the electromagnetic, thermal and mechanical solvers on one physical system and passes heat, temperature, expansion and geometry between them until they agree, with an energy ledger. It runs through the automation API; there is no panel for it yet.
keywords: [coupled, multiphysics, physical system, thermal, heat conduction, microwave heating, thermal expansion, thermal stress, feedback, iteration, fixed point, coupling model, convergence, ledger]
related: [concepts.accounting, concepts.material-state, py.automation-server, exp.laboratory]
---

One solver answers a question in one domain. In a coupled system the answers
depend on each other: a microwave heats a slab, the heat raises the slab's
loss, and the higher loss absorbs more of the wave. The slab also expands, and
the thicker slab changes the wave again. The **coupled engine** runs each
domain's own solver on one **physical system** and passes quantities between
them until they agree. It does not solve any equations itself: the domains
compute, and the engine orchestrates them and keeps the books.

## What it couples

| Coupling | From, to | Status |
|---|---|---|
| Absorption heats | absorbed electromagnetic power density to a heat source | validated |
| Temperature changes the loss | temperature to the electromagnetic properties (two-way, iterated) | validated |
| Thermal expansion and stress | temperature to strain and stress | validated |
| Temperature changes the stiffness | temperature to Young's modulus | validated |
| Deformation changes the geometry | displacement to a layer's thickness, and so to a new wave solution | validated |
| A structure radiates sound | a vibrating plate to the sound field (the Rayleigh integral) | validated, outside the engine |
| Acoustic pressure on structures, Lorentz and Maxwell forces, acoustic heating, fluid and structure | - | planned: a system that names one is refused when it is checked |

Each case was compared with an analytical or independent reference; the
tolerances and results are in the developer documentation
(`docs/physics/COUPLED_SIMULATION_VALIDATION.md`).

## The physical system

A physical system is stored in the project. It names:

- the **regions**, with their materials and dimensions;
- the **domains**, each with its solver and settings (for example the layered
  plane-wave solver at 2.45 GHz, and heat conduction with convective faces);
- the **couplings** between the domains, by coupling model;
- the **material laws**: how a property changes with temperature, with the
  range it is valid in and where the values come from;
- the **scheme**: *one-way* (each domain once, in the order of the couplings),
  *sequential* (a fixed number of passes) or *iterative* (until every
  monitored change is below its tolerance, with relaxation). A loop of
  couplings needs a sequential or iterative scheme.

The materials need the properties every domain reads: permittivity and loss
tangent; conductivity, specific heat, density and expansion coefficient;
Young's modulus and Poisson's ratio. A system is checked before it runs: its
references resolve, its coupling models exist and are not planned, and the
quantities they pass match.

## Running one

There is no panel yet. Start the [automation server](../python/automation-server.md)
(**Tools > Automation Server**), allow it to start jobs, and use the
`MultiphysicsService` from Python, from another program or from an AI
assistant through MCP. Open `examples/multiphysics/a-microwave-heated-slab.resonant`
first: it holds one system.

```python
from resonant_api import connect
with connect(client_name="coupled study") as api:
    mp = api.MultiphysicsService
    print([s.system_id for s in mp.ListPhysicalSystems().systems])
    check = mp.ValidatePhysicalSystem(system_id="sys-microwave-heated-slab").validation
    print(check.valid, [i.message for i in check.issues])
    job = mp.StartCoupledSimulation(system_id="sys-microwave-heated-slab").job
    done = api.wait_for_job(job.job_id, timeout_seconds=120)
    result = mp.GetCoupledResult(result_id=done.results[0].id).result
    print(result.status, result.passes, result.audit.balanced)
```

The run is a job like any other: it reports its progress by stage and can be
cancelled. **SetPhysicalSystem** stores a new or changed system and can be
undone, and **ListCouplingModels** lists every model with its status and the
quantities it passes.

## What a result carries

- **Its status.** *Converged*, or *not converged* with the history of each
  pass. A run that did not converge is never shown as converged. A failed or
  cancelled run says at which stage it ended and keeps the passes it finished.
- **The transfers.** Heat and power are passed *conservatively* between grids:
  the integral is preserved, and each transfer records both integrals and
  their difference.
- **The energy ledger.** For each domain: input, losses at its boundaries,
  dissipation, storage and transfers, and a residual for each domain and for
  the system. In the heated slab, the power absorbed equals the heat
  transferred and the heat that leaves, to one part in 10⁹. See
  [Energy accounting](energy-accounting.md).
- **Its provenance.** The system and its checksum, the scheme and its
  convergence settings, each solver and its version, the material and
  geometry revisions, and the build.

Demonstration L, *From Experiment to Model*, compares a measurement with a
coupled thermal model and calibrates it
([The Laboratory](../experiments/laboratory.md)).

## Limits

- Geometry is layered: a plane wave at normal incidence on homogeneous layers,
  heat conducted through their thickness only (the side faces lose no heat),
  and linear thermoelasticity.
- Transfers are between grids of rectangular cells; mapping between other
  meshes is planned.
- The material values and the loss law of the example are illustrative.
- Only the validated couplings above can run.
