# WORK-000199: Inverse design of physical computation: a computing adapter of the optimization framework (Prompt 37, stage 5)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-11-inverse-design-of-physical--req-chat-20261128-167.md
**Requirements:** RES-PHC-064, RES-PHC-065, RES-PHC-066, RES-PHC-067, RES-PHC-068
**Decision:** ADR-000294
**Evidence:** VER-000199
**Test-Suites:** core, gui, audits
**Test-Run:** 20261203T204351-1814574

## Scope

Prompt 37, stage 5 of 10 (REQ-CHAT-20261128-167, section 11): inverse design of physical computation. The
existing optimization framework (`src/core/optimization`, its adapters, `coupling/OptimizationRegistry`, the
Optimization Studio) gains a domain adapter for physical computing devices, so that an engineer states an
operation of the task and searches the device's physical variables for a configuration that performs it.
No second optimizer, physics model or computing system: the adapter composes the material stage, the
programmed network and the operation library of stages 1 to 3.

## Implementation

- **`coupling/ComputingInverseDesign.{h,cpp}`** (new): the adapter `computing.inverse-design`
  (`bindInverseDesignAdapter` from a project snapshot, `bindInverseDesign` on a design and materials,
  `inverseDesignConfiguration`), registered in `coupling/OptimizationRegistry.cpp` with the template
  `computing.inverse-design.material-state` for the Optimization Studio.
  - Binding: the operation's realizability on the device is checked first; lumped backends and operation
    kinds with an accuracy against a reference only; configuration keys are a closed list (no output to
    assign); a resistive shunt is refused.
  - Variables: cell shunts (open, short, capacitance) and capacitances on the device's declared bank
    (range and step), the strips' axis, node and coupling parameters (never a programmed one), couplings
    built or left out (topology, boundary springs), Helmholtz flanges, input and output channels.
  - Evaluation: the candidate configuration in a design of the device alone, catalog and material checks,
    a physical path from the inputs to the output, the programmed network, the strips' quasi-static range,
    the operation library against the reference; quantities for accuracy, bandwidth, SNR, size, control
    energy, switching time, robustness, repeatability, manufacturing and readout complexity, and the
    count of controls outside the validated range (a required constraint).
  - Promotion: a configuration of the device derived from the base configuration's key (a revision when
    it exists), its material states and no programmed parameter; a changed axis revises the device.

## Tests

- `tests/core/test_computing_inverse_design.cpp` (new, 8 tests), each optimum against an independent
  closed form: the shunt capacitance that centres a band-pass (k = m w^2 + c^2 / 2m and the shunted
  modulus inverted, within the bank's step); a Helmholtz neck length (f = c / 2 pi sqrt(S / V L_eff));
  the one input, output, boundary-spring and coupling combination whose peak is the centre (and no score
  without a physical path); every figure of a candidate against its definition; a Pareto front of
  accuracy against control energy at its three energy levels; the worst-case stiffness under a mass
  tolerance over the engine's own samples (bisection) against the nominal optimum; promotion and the
  Studio template.
- `OptimizationAdapters.CapabilitiesAreExplicitAndPromotionWritesOnlyTheBoundValues` and
  `OptimizationUiTest.TheStudioIsADockWithAMenuAndOffersTemplatesOfEveryDomain`: the template domains
  include the new adapter's.

## Regression impact and documentation

- **Regression impact.** A new adapter and template in the registry; no existing adapter, model or
  operation changes. The two tests that list the template domains name the new one.
- **Limitations (RES-PHC-068).** No electrode voltage (no implemented mechanism programs a network
  element by a voltage), no resistive shunt, no region-material choice, orientation only as the strips'
  axis, lumped backends only; the switch energy and the setting repeatability are stated figures; the
  complexities are counts; a result is a prediction of the model.
- **Documentation.** RES-PHC-064..068 in `docs/requirements/physical_computing.md`;
  `docs/computing/INVERSE_DESIGN.md` (new); a section in `docs/optimization/DOMAIN_OPTIMIZATION_ADAPTERS.md`;
  the help page `help/src/core-concepts/physical-computing.md`; `IMPLEMENTATION_STATUS.md`,
  `docs/README.md`, `docs/requirements/requirements.txt` and the architecture's section table.
- **Decision.** Within ADR-000294 (the architecture already names a computing design evaluator for
  section 11); no new architecture.

## Traceability

REQ-CHAT-20261128-167 -> RES-PHC-064, RES-PHC-065, RES-PHC-066, RES-PHC-067, RES-PHC-068 -> WORK-000199 -> evidence (pending)

## Transitions

- 2026-12-04T01:40:32.213845+00:00 created in active by agent-dev-20261203201212-fcd3ee
- 2026-12-04T01:57:29.886338+00:00 active -> completed by agent-dev-20261203201212-fcd3ee
