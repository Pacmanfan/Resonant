# ADR-000304: The Physical Computing Studio as modules over one design, with programmed requests and its automation

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-170 (Prompt 37 stage 8: sections 15, 16 and 20)
**Requirements:** RES-PHC-072..077 (`docs/requirements/physical_computing.md`)
**Builds on:** ADR-000259 (physical computing), ADR-000294 (programmable physical computing), ADR-000302 (benchmarks of programmed devices)

## Context

Prompt 36 (REQ-CHAT-20261128-149) built the Physical Computing Studio as one panel: a design edited as
JSON, requests of every kind run on it, views from the result's numbers, the provenance of the last run.
Prompt 37 asks for a dedicated workspace with modular panels for the task, the physical architecture,
material programming, input encoding, simulation, readout and decoding, the digital reference,
benchmarking, comparison, experimental validation and provenance; synchronized views from the input
through the material state to the output; and automation operations for each step. The audit found:

- the service's requests carried no field-programmable materials, so every programmed configuration was
  refused by the Studio, the API and MCP (stated as a limitation by ADR-000302);
- the core functions of the material stage (`programConfiguration`, `programmedTransfer`,
  `materialStateRoundTrip`, `solveControlField`) had no request kind;
- a design could only be replaced whole through the API; revisions of devices and configurations were
  chained only by the core functions;
- there was no way to send a design to the laboratory except a synthetic acquisition, no export and no
  provenance beyond the last run's keys.

## Decision

1. **One design, eleven modules.** The Studio stays one panel of the main window with one design document.
   Its modules A..K (`coupling::computingStudioModules`) are views of that design: each names the design
   sections it edits (a module's part is applied into the design, which is validated whole), the request
   kinds it runs and the existing editors it opens. No module holds data of its own, so there is no second
   design model and no module can disagree with another. The panel is a `.ui` form with a module list, a
   module page (table, section editor, request kinds, editors, actions), the design, the run with its
   stages and the provenance with the run history.
2. **Existing editors are opened, not copied.** Geometry, the material library, the Material State panel,
   the resonators of the Acoustics panel, the unit cells of the Mechanics panel, the Programmable
   Structures panel and the Laboratory are reached through a signal the main window maps to its docks. A
   network is imported from another design or project; a configuration from a programmable structure
   through the existing `configurationFromProgrammable`.
3. **Programmed requests through the project's materials.** `runComputingRequest` takes the project's
   field-programmable materials; the service passes them for a design with a material configuration (a
   job copies them when it starts). Operations, benchmarks and integrity use their programmed paths; the
   other network kinds run on the network the materials resolve and report the material states.
4. **Six request kinds, each an existing function.** program, transfer, encode, material-encoding,
   reference and decode call the existing core functions and label their results (reduced-order,
   simulated, synthetic, reference, or the stated label of decoded samples). The reference kind computes
   only references that follow from an operation's own parameters; where the reference is the network's
   own response it is refused.
5. **Views grouped by stage.** A programmed result adds the stages control, material and constitutive to
   the pipeline; the Studio shows a stage's views. The views remain line-plot data from the result.
6. **Automation through three methods.** EditPhysicalComputingDesign (section edits and material states,
   one undoable step, revisions chained by `reviseDevice`/`reviseConfiguration` and the design's key),
   ExportPhysicalComputingResult (JSON with provenance, or CSV of the views) and
   CreatePhysicalComputingExperiment (a laboratory study linking the stored design with its measurement
   plan, through the laboratory's own `setStudy`). Everything else is a request kind of the existing run
   and job methods.

## Consequences

- The limitation of ADR-000302 is lifted: programmed configurations run through the service, the API,
  MCP and the Studio.
- The Studio has no graphical network editor; parts of a design are edited as JSON in their modules. The
  field-programmable materials are read from the project and referred to; their editor is the
  field-programmable materials workspace (REQ-CHAT-20261128-160).
- Wave propagation through a programmed material is not a computing backend (the programmed elements are
  lumped strips); no computing element is voltage-programmed, so the Studio shows each cell's shunt as its
  electrical control and solves no field; a region's cells are plotted by index, not mapped in 3D; a material-state transition is
  shown as the response envelope through the stiffness change, not animated.
- The laboratory model of programmed networks (`computing.network-transfer` on a programmed design) is the
  subject of REQ-CHAT-20261128-172; a study can be planned for any configuration.
