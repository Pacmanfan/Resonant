# ADR-000236: Manufacturing-aware, multi-objective design of architectures

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-007 (Prompt 27, Part V)
**Requirements:**
- `docs/requirements/architected_matter.md` RES-FAM-022..024;
- `docs/requirements/optimization.md` RES-OPT-026.

**Builds on:**
- RES-FAM-014 (the architecture optimization adapter) and RES-FAM-015 (manufacturing awareness);
- ADR-000232 (layered 3D solids), ADR-000233 (energy conversion: the 3D piezoelectric continuum) and ADR-000234 (tensor material fields);
- RES-OPT-001..025 (the optimization engine, its Pareto methods and robust optimization).

## Context

Part V asks three things:
- integrate the expanded physical models with the functional architecture and
  the manufacturing system;
- support manufacturing constraints: feature dimensions, layer thickness,
  material compatibility, thermal processing, residual stress, interface
  integrity, geometric limitations and tolerances;
- let the optimizer weigh competing objectives (conversion efficiency,
  stiffness, mass, thermal and electrical performance, manufacturability,
  reliability), preserve Pareto sets, and never conceal infeasible designs by
  silently relaxing manufacturing constraints.

**What existed:**
- **The manufacturing check** covered layer thickness, feature size, material
  classes, process temperature against earlier layers, size, residual stress
  and interface strength.
- **The architecture adapter** offered stack-analysis metrics and the
  manufacturing quantities. NSGA-II kept a feasible Pareto front.

**The gaps:**
- the default adapter mode only reported the manufacturing violations, so a
  problem without its own constraint optimized infeasible designs unmarked;
- the documented "ignore" mode relaxed the constraints silently;
- a tolerance the process cannot hold was only a note;
- a process's compatibility with the layer it is applied onto, and the aspect
  ratio of features, were not checked;
- the 3D piezoelectric continuum (ADR-000233) and the material fields
  (ADR-000234) were not reachable from an architecture's optimization.

## Decision

1. **Adapter-required constraints (RES-OPT-026).**
   - `Capabilities::requiredConstraints` lists constraints, each with its
     reason, that an adapter requires of every problem using it.
   - A run adds each one that the problem does not already hold (the same id,
     or a hard constraint on the same quantity at least as strict), and says
     so in the run's notes. The run's recorded problem lists it.
   - This is generic: any adapter that knows a design is unusable can make it
     infeasible without relying on the user.

2. **Manufacturing modes of the architecture adapter (RES-FAM-023):**
   - `constrain` (the default) requires `manufacturing.violations <= 0` as a
     hard manufacturing constraint. A design that breaks a stated process
     constraint is infeasible: it is evaluated, kept in the record with its
     violations, and never on the Pareto front.
   - `reject` makes such a design an invalid design.
   - `report` evaluates without enforcing. The adapter's limitations say so,
     and every violating evaluation carries a warning naming its first
     violation.
   - `ignore` is refused with the reason; other names are refused.

3. **More manufacturing constraints (RES-FAM-022)**, all from the process's
   stated values; none is invented:
   - `substrateClasses`: what a deposition, additive or joining process can be
     applied onto, checked against the layer below. A missing class is not
     assessed.
   - `maxAspectRatio`: a feature's height over its narrower width (sub-volume
     regions), and a patterned layer's thickness over its line and gap widths.
   - `tolerance-not-achievable`: a stated thickness tolerance tighter than the
     process's repeatability is now a violation, not a note. Repeatability is
     the relative standard deviation of what the process makes, compared with
     the layer's standard uncertainty.
   - Margins: the smallest limit / |stress| of the built-in stress, against
     the processes' limits and against the cohesive interfaces' strength. They
     become the quantities `manufacturing.residualStressMargin` and
     `manufacturing.interfaceMargin`, usable as reliability objectives or
     constraints.

4. **Tolerances in robust optimization.**
   - `processTolerances` (matter) and `coupling::manufacturingTolerances` turn
     each layer's process repeatability into an uncertain parameter: its
     thickness, normal, with the repeatability as relative standard deviation
     and the process as its source.
   - Robust optimization then asks that a design stay manufacturable, and meet
     its constraints, with the required probability for parts as made.
   - Layers whose process states no repeatability get no tolerance.

5. **The expanded physics in the architecture (RES-FAM-024):**
   - The analysis `piezoelectric-solid` is the 3D piezoelectric harvester of a
     stack. It uses the layered body of ADR-000232 and the piezoelectric
     continuum of ADR-000233:
     - electrodes on both faces of each piezoelectric layer, all on one
       resistive load in parallel;
     - a harmonic base excitation along the stack's normal;
     - a load, by default 1 / (2 pi f C), with C from a static solve under the
       stated supports.
   - It reports the load power, the conversion efficiency (load / input), the
     input and damping power, the voltage, the short- and open-circuit
     frequencies, k² and the energy-balance residual.
   - Its constants are the piezoelectric region's tensor fields (e, eps^S,
     c^E; ADR-000234). The region's piezoelectric set gives only d31, d32 and
     eps33T, so without the fields the analysis refuses and says what is
     missing. A graded piezoelectric layer is refused.
   - With no stated loss, a warning says the efficiency is then 1 by
     construction.
   - A power-law material field's exponent is a design variable
     (`matter/field/<id>/exponent`), so graded properties can be designed.

**The objectives Part V names:**

| Objective | Quantity |
|---|---|
| conversion efficiency | `harvester.efficiency` (lumped), `piezoelectric-solid.efficiency` (3D) |
| stiffness | `laminate.bendingStiffness`, `laminate.Ex`, `layered-solid.compliance` |
| mass | `laminate.massPerArea`, `layered-solid.mass` |
| thermal | `thermal.resistance`, `layered-solid-thermal.heatIn` |
| electrical | `electrical.seriesResistance`, `electrical.capacitancePerArea` |
| manufacturability | `manufacturing.violations` (required as a constraint by default), `manufacturing.feasible` |
| reliability | `layered-solid.maxFailureIndex`, `manufacturing.residualStressMargin`, `manufacturing.interfaceMargin`, robust constraint probability under the process tolerances |

NSGA-II keeps the feasible Pareto front. The run record keeps every candidate,
feasible or not, and saves and reloads both.

## Consequences

- **Validation:**
  - **Manufacturing:** substrate compatibility (violated, held, not assessed);
    a 10:1 pillar against a limit of 5; pattern lines and gaps against an
    aspect ratio; a 0.2 % tolerance against 5 % repeatability; margins above
    one for the bonded plate, and below one for the hot cure that violates
    its limit; the stack's process tolerances.
  - **The 3D harvester:** the energy balance closes to 1e-5. Its first
    frequency agrees with the lumped beam within 2 % and changes under 1 %
    on refinement. The coupling has the lumped model's order: the 3D plate
    is not stress-free across its width, and uses the full tensors. The
    default load gives more power than ten times or a tenth of it, and a
    region without fields is refused.
  - **Optimization:**
    - the required constraint is added and stated;
    - the designs below the printable thickness are kept and marked
      infeasible, and none is on the front;
    - an equivalent problem constraint is not duplicated;
    - the record round-trips;
    - `report` flags every violating evaluation, and `ignore` is refused;
    - a graded density's exponent changes the 3D mass;
    - a 0.31 mm substrate, nominally makeable, is robustly infeasible under 5 %
      repeatability, and 0.40 mm is feasible.
- **Behaviour change:** a tolerance tighter than the process is now a
  violation. Problems of the architecture adapter that relied on the default
  mode to merely report manufacturing now have the constraint.
- **Limits:**
  - margins are those of the built-in stress assessed by lamination theory;
  - the harvester connects all piezoelectric layers in parallel to one load;
  - the 3D constants come only from fields;
  - other conversion mechanisms (thermoelectric, photovoltaic, magnetostrictive)
    are not stack analyses;
  - process repeatability is taken as a normal relative standard deviation,
    stated as such.
