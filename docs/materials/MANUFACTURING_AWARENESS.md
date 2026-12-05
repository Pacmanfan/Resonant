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


## Process descriptions (REQ-CHAT-20261128-103)

**Kinds.** Beside the kinds above there are material extrusion, vat
photopolymerization, casting, composite layup and a user-defined process
(RES-FAM-047). Each kind lists the constraints it can state. Powder-bed fusion
can state an overhang limit and whether enclosed voids can be emptied;
machining can state its smallest tool and reach, and no overhang limit; a
user-defined process lists nothing and is held only to what it states.

**Constraints** (`constraintKeys`, in the capabilities as `processConstraints`):

| Constraint | Unit | Limits |
|---|---|---|
| `minFeatureSize`, `minWallThickness`, `minStrutDiameter`, `minLayerThickness` | m | the smallest feature, wall, strut, layer |
| `maxLayerThickness`, `maxDimension` | m | the thickest layer, the largest part |
| `maxAspectRatio` | 1 | height over width |
| `minSelfSupportingAngle` | rad | the overhang limit: the smallest inclination from the layers that needs no support |
| `maxBridgeLength` | m | the longest span made without support |
| `supportsAllowed`, `emptiesEnclosedVoids` | flag | whether supports can be built and removed; whether a closed void can be emptied |
| `minToolDiameter`, `maxToolDepthRatio` | m, 1 | tool access |
| `roughness` | m | surface finish |
| `repeatability`, `dimensionalTolerance` | 1, m | relative and absolute deviation of a dimension |
| `materialClasses`, `substrateClasses`, `featureKinds` | list | what it makes, what it can be applied onto, which internal features |
| `layerOrientations` | rad list | the in-plane orientations it places layers at |
| `temperature`, `maxResidualStress` | K, Pa | process temperature, built-in stress limit |

The build direction is a process parameter (`parameters.buildDirection`, in
the object's frame). Values are the architecture's, with their `source`.

A description is read as stated, not stated, or wrong:
- a constraint of its kind that it does not state is **not assessed**;
- a value of the wrong type or sign, an overhang limit beyond a right angle
  and a zero build direction are errors of the validation;
- a key that is no constraint is kept and warned about: a typing error would
  otherwise never be checked.

## What a process leaves in the material

The `process-state` evaluation lists every process-induced effect with its
basis (RES-FAM-048):

| Effect | Basis here |
|---|---|
| residual stress at an interface | **simulated**: thermal mismatch on cooling from the process temperature (lamination theory) |
| thermal distortion (curvature of the free stack) | **simulated** by the same model, when a process states its temperature |
| porosity | metadata when the region states it, measured when a record does, otherwise not known |
| anisotropy, microstructural variation | metadata or measured |
| property variation | metadata: the process's stated repeatability |
| interfacial stress stated on an interface | metadata or measured |

There is no process simulation: no melt pool, cure, sintering or
solidification model. A porosity or a microstructure is never predicted from a
process.

## The manufacturability report (REQ-CHAT-20261128-104)

The `manufacturability` evaluation answers, feature by feature, what the
process of its region allows (`matter/Manufacturability`, RES-FAM-049):

| Question | Held against | Violated when |
|---|---|---|
| geometry | `featureKinds` | the process does not make this kind of feature |
| feature size | `minStrutDiameter`, `minWallThickness`, `minFeatureSize` | a strut, wall or body is below the minimum |
| support | `minSelfSupportingAngle`, `maxBridgeLength`, `emptiesEnclosedVoids`, the build direction | a strut or wall lies flatter than the limit and is not bridged; an enclosed void cannot be emptied |
| access | `minToolDiameter`, `maxToolDepthRatio` | a channel is narrower or deeper than the tool reaches; a tool has no path into the feature |
| material | the process kind | (a second material in one build is not assessed unless the process is multi-material) |
| orientation | the support question for seven build directions | (information: whether the answer depends on the direction) |
| deviation | `dimensionalTolerance`, `repeatability` | the tolerance is as large as the feature |
| layers | the layer check above | as there |

Each answer is satisfied, violated, **not assessed** or not applicable.
The design is feasible only when nothing is violated and nothing is left not
assessed. A lattice whose process states no overhang limit is not feasible: it
is not assessed.

**Overhangs come from the family's geometry.** Each strut direction has an
inclination from the layers for the stated build direction:

```text
cubic along z        struts along x and y lie in the layer (0 deg), struts along z stand (90 deg)
octet-truss along z  8 struts per cell lie in the layer, 16 stand at 45 deg
tetrahedral along z  all 16 struts at 35.3 deg
```

A strut lying in a layer may be bridged when the process states how far it
bridges. A sheet lattice is judged by the share of its area that is nearly
flat; closed cubic cells by the span of their flat walls. Supports that the
process allows leave the question not assessed, because their removal from
inside a feature is not assessed.

**Deviation.** The process's tolerance on a strut or a wall is carried to the
solid fraction by the family's closed form, as a range.

Not assessed by this report: thermal distortion of the internal geometry
during the build, powder removal from open but tortuous cells, minimum hole
sizes for drainage, and tool access to features other than channels.
## Records

A manufacturing record keeps what was made:
- batch, composition, process and parameters;
- deposition conditions and heat treatment;
- the layer sequence, interface preparation and post-processing;
- inspections, measured datasets (laboratory) and measured properties.

`MatterService.AddManufacturingRecord` adds one in one undo step. An alternative
duplicated from an architecture does not inherit its records.

## Validation (Part XV, REQ-CHAT-20261128-113)

The checks are validated on known valid and invalid reference geometries
(minimum feature, wall thickness, strut diameter, build orientation, process
windows, the report): `ARCHITECTED_MATTER_VALIDATION.md` (15.5) names each test
and the closed form it uses. The value of a process residual stress rests on
lamination theory (checked against Timoshenko's bimetal); it is not compared with
the thin-film closed form, and that is stated.
