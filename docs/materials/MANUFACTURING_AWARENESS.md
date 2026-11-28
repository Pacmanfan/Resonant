# Manufacturing Awareness

**Status:** current (REQ-CHAT-20261127-001, RES-FAM-015, ADR-000228), `matter/Manufacturing`.

A theoretical arrangement is not a manufacturable design.

## Processes

Each region names the process that makes it. The process kinds are:

| Category | Kinds |
|---|---|
| additive | metal, polymer and ceramic additive manufacturing; multi-material printing; directed-energy deposition; powder-bed fusion |
| deposition | sputter, atomic layer, chemical vapour and physical vapour deposition; thin-film (solution) processing; thermal spraying |
| patterning | lithography; patterned electrode fabrication |
| joining | lamination; diffusion bonding |
| thermal | sintering; heat treatment |
| subtractive | machining and finishing |
| composite | composite fabrication |

Each process in an architecture states its constraints, with their source:
- minimum and maximum layer thickness;
- minimum feature size, maximum aspect ratio and maximum dimension;
- process temperature;
- compatible material classes, and the classes it can be applied onto
  (`substrateClasses`);
- maximum residual stress, roughness and repeatability (the relative standard
  deviation of what it makes).

Resonant states none of these values itself.

## The check

The check reports violations:
- **Layer thickness:** a layer thinner or thicker than its process allows.
- **Feature size:** a pattern feature or gap, or a sub-volume region, below
  the minimum feature size.
- **Aspect ratio:** a sub-volume feature taller than the process allows for its
  narrower width, or a patterned layer whose lines or gaps are deeper than that.
- **Material class:** a class the process does not take.
- **Substrate:** a process applied onto a layer whose class it does not take.
- **Tolerance:** a stated thickness tolerance tighter than the process's
  repeatability. It cannot be met, so it is a violation, not a remark.
- **Size:** a stack larger than the process makes.
- **Process temperature:** a temperature above the limit of the region made,
  *or of any layer made before it*.
- **Residual stress:**
  - the stress built in when the layers made so far cool from the process
    temperature, against the process's limit and against the interface's
    cohesive strength (a delamination risk);
  - it is computed by lamination theory (`coupling::processResidualStresses`),
    with the layers stress-free at the process temperature.

It also reports:
- **not assessed:** a region without a process, a missing material class
  (also of the layer below, for a substrate check) or temperature limit, an
  idealized field;
- **notes:** a layer thinner than ten times the roughness below it (a screening
  rule);
- **margins:** the smallest limit / |stress| of the built-in stress, against
  the processes' limits and against the cohesive interfaces' strength (above
  one holds).

The status is `infeasible` (a violation), `not-assessed`, or `feasible within the
stated constraints`. Feasible is not a validation, and an idealized architecture
is never reported feasible.

The energy-converter example shows the check at work:
- **Bonded plate:** cured at room temperature; no violation.
- **Hot cure:** curing the same plate at 393 K builds about 70 MPa into the
  PZT, which violates the stated 60 MPa limit.
- **Deposited film:** a sol-gel PZT film crystallized at 923 K on steel holds
  several hundred MPa on cooling, beyond its interface strength.

## In design and optimization (RES-FAM-023, ADR-000236)

The architecture optimization adapter never relaxes these constraints
silently:
- `constrain` (default): `manufacturing.violations <= 0` is required of every
  problem. Designs that break it are kept in the record as infeasible and are
  never on the Pareto front.
- `reject`: such designs are invalid.
- `report`: evaluated, not enforced; the adapter and every violating evaluation
  say so.
- `ignore`: refused.

The quantities `manufacturing.residualStressMargin` and
`manufacturing.interfaceMargin` are reliability objectives or constraints.
`coupling::manufacturingTolerances(architecture, stack)` turns each layer's
process repeatability into an uncertain thickness for robust optimization. A
design must then stay manufacturable for parts as made, with the required
probability.

## Records

A manufacturing record keeps what was made:
- batch, composition, process and parameters;
- deposition conditions and heat treatment;
- the layer sequence, interface preparation and post-processing;
- inspections, measured datasets (laboratory) and measured properties.

`MatterService.AddManufacturingRecord` adds one in one undo step. An alternative
duplicated from an architecture does not inherit its records.
