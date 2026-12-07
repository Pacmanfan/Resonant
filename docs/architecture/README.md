# Current Architecture

This directory holds the current architecture documents of Resonant: one
document per subsystem, plus this index. It is the "current system
explanation" layer of the authority chain in `AGENTS.md` (below
requirements, decisions and evidence). The architecture audit
(`./tools/audit`, `docs/verification/architecture-audit.md`) checks that the
paths these documents name exist.

## Documents

* `overview.md` — layers, core modules, data flow, conventions.
* `roadmap.md` — milestones, the request that delivers each, and the
  product requirements they serve.
* `SHAPE_FUNCTION_ENERGY_AUDIT.md` — how the Shape–Function–Energy direction maps to the current subsystems, the gaps and the proposed abstractions; `COUPLED_MULTIPHYSICS_ARCHITECTURE.md` (the direction of the Coupled Energy–Matter Engine); `ENERGY_MATTER_RESEARCH_ROADMAP.md` (twelve research stages). The principle: `docs/vision/SHAPE_FUNCTION_ENERGY.md`; the physics: `docs/physics/`, `docs/materials/`, `docs/geometry/`.
* `COUPLED_ENGINE_ARCHITECTURE.md` — the Coupled Energy–Matter Engine as implemented (modules, data flow, participants, services); `COUPLED_ENGINE_AUDIT.md` (the audit before it), `PHYSICAL_SYSTEM_MODEL.md` (the system document), `COUPLED_ENGINE_ROADMAP.md` (its phases and next steps).
* `FUNCTIONAL_STRUCTURE_ARCHITECTURE.md` — functional structures: geometry as a physical design variable, analyses, studies, services, the panel; `FUNCTIONAL_STRUCTURE_AUDIT.md` (the audit before them).
* Resonance engineering (ADR-000222): `docs/physics/RESONANCE_ARCHITECTURE.md`, `docs/physics/COUPLED_RESONATORS.md`, `docs/physics/RESONANCE_SPECTROSCOPY.md`.
* `ADAPTIVE_SYSTEMS_ARCHITECTURE.md` — adaptive resonant systems (milestone 34, ADR-000244): the audit and capability matrix, the dynamics module, nonlinear networks, the control module, studies and the service; `docs/physics/NONLINEAR_DYNAMICS.md`.
* `ENERGY_HARVESTER_ARCHITECTURE.md` — the Resonant Energy Harvester (milestone 33, ADR-000276): the audit, the architecture map of the reused models, the capability matrix and the milestone's stages; `docs/physics/ENERGY_HARVESTER.md`.
* `PHYSICAL_COMPUTING_ARCHITECTURE.md` — physical information processing (Prompt 36, ADR-000259): the audit and the capability and dependency map, the computing data model, backends on the existing solvers, the five kinds of computation, how the stages and Prompt 37 build on it.
* `ENGINEERED_WAVE_STRUCTURE_AUDIT.md` — the audit before engineered wave structures (Prompt 31, ADR-000241): solvers, geometry, periodicity, boundaries, eigenvalue and optimization capabilities, what is reused, what is missing and who owns each shared interface.
* Metamaterials (ADR-000223): `docs/materials/METAMATERIAL_ARCHITECTURE.md`, `docs/materials/EFFECTIVE_PROPERTIES.md`, `docs/physics/HOMOGENIZATION_AND_VALIDITY.md`.
* Functionally architected matter (ADR-000228): `docs/materials/ARCHITECTED_MATTER.md`, `docs/materials/ARCHITECTED_MATTER_AUDIT.md`, `docs/materials/INTERFACE_ENGINEERING.md`, `docs/materials/ARCHITECTED_MATTER_INTEGRATION.md`, `docs/materials/MANUFACTURING_AWARENESS.md`, `docs/materials/SOLVER_CAPABILITY_MATRIX.md`, `docs/materials/ARCHITECTED_MATTER_VALIDATION.md`, `docs/materials/ARCHITECTED_MATTER_ROADMAP.md`.
* Experimental laboratory (ADR-000227): `docs/experiments/LABORATORY_ARCHITECTURE.md`, `docs/experiments/LABORATORY_AUDIT.md`, `docs/experiments/DATA_IMPORT.md`, `docs/experiments/MODEL_CALIBRATION.md`, `docs/experiments/LABORATORY_VALIDATION.md`.
* Unified accounting (ADR-000226): `docs/architecture/ACCOUNTING_ARCHITECTURE.md`, `docs/architecture/ACCOUNTING_AUDIT.md`, `docs/physics/FORCE_AND_MOMENTUM.md`, `docs/physics/CONSERVATION_MONITORING.md`, `docs/physics/ACCOUNTING_VALIDATION.md`.
* `LUMAFORGE_OPTICAL_ENGINEERING.md` — LumaForge Prompt 2, computational optical engineering (ADR-000338): the audit, the wave and diffractive engine in `src/core/optics`, fabrication engineering in `src/core/fabrication`, physical experiments and calibration, the application's choices, workflow and windows, the Demo Studio and the plan by phase (REQ-CHAT-20261206-022..029).
* `LUMAFORGE_ARCHITECTURE.md` — LumaForge, the standalone computational optical design application (ADR-000337): the audit, the targets and their one-way dependencies on the core and the renderer, the shared optical engine consumed, the data model, the `.lumaforge` package, the guided workflow and progressive disclosure, physical geometry in `src/core/fabrication`, the service and automation, testing and the plan by phase.
* Dynamic material state (ADR-000225): `docs/materials/DYNAMIC_MATERIAL_STATE.md`, `docs/physics/CONSTITUTIVE_MODELS.md`, `docs/physics/STATE_EVOLUTION.md`, `docs/physics/MATERIAL_STATE_VALIDATION.md`.
* Multiscale materials (ADR-000224): `docs/materials/MULTISCALE_ARCHITECTURE.md`, `docs/materials/MATERIAL_LINEAGE.md`, `docs/physics/RVE_HOMOGENIZATION.md`, `docs/physics/ATOMISTIC_MODELS.md`.
* `MATTER_FABRICATOR_ARCHITECTURE.md` — the Vibrational Matter Fabricator (Prompt 40, ADR-000293): the audit, the three fidelity levels, the plate, grain, bowl, radiation-force and particle models, fabrication in the frame of Prompt 41, the stage plan.
* `COMPUTATIONAL_OPTICS_ARCHITECTURE.md` — computational optics, the Sculpting Light prompt (ADR-000336): the audit, the domain `src/core/optics` and its four capabilities (forward simulation, inverse design, analysis, visualization), materials, sampling and fidelity, the inverse-design stages, the layers above the engine and the plan by phase.
* `AUTOMATION_ARCHITECTURE.md` — the application services, the protobuf contract, transports, threads; `AUTOMATION_DECISIONS.md` (the choices and alternatives); `MCP_INTEGRATION.md` (AI assistants).
