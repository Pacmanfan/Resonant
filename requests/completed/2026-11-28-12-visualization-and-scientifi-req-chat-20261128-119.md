# Request: # 12. Visualization and scientific exploration

Use the Universal Scientific Vis

**Request ID:** REQ-CHAT-20261128-119
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:58-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 12. Visualization and scientific exploration

Use the Universal Scientific Visualization Engine from Milestone 28.

Do not create a separate visualization framework for this milestone.

The harvester must be visually understandable as a complete physical system.

Provide synchronized views for:

**Acoustic domain**
- Pressure field.
- Particle velocity.
- Acoustic intensity.
- Wave propagation.
- Standing waves.
- Reflection and transmission.
- Focusing and concentration.
- Metamaterial unit-cell behavior.

**Mechanical domain**
- Undeformed and deformed geometry.
- Mode shapes.
- Displacement.
- Velocity.
- Stress and strain.
- Resonance response.
- Energy distribution.
- Damping.

**Piezoelectric domain**
- Strain distribution.
- Electric potential.
- Electric field.
- Electric displacement.
- Charge distribution where available.

**Electrical domain**
- Voltage.
- Current.
- Instantaneous power.
- Average power.
- Load response.
- Integrated energy.

**System-level views**
- Complete energy-flow diagram.
- Energy ledger.
- Frequency-response comparison.
- Efficiency breakdown.
- Design optimization history.
- Uncertainty and sensitivity visualization.

## 12.1 Synchronized simulation playback

The user must be able to select a simulation time or frequency and inspect the corresponding state across all coupled domains.

Linked views must use the same underlying simulation state.

Do not animate independent visual effects that imply physical coupling when the corresponding quantities were not calculated.

## 12.2 Presentation quality

The reference device should be visually compelling, but engineering accuracy takes priority.

Provide:

- A clear device cutaway.
- Visible acoustic propagation.
- Structural deformation.
- Transducer location.
- Electrical output indication.
- Energy-flow visualization.
- Optional particle or field visualization where scientifically appropriate.

Allow the user to switch between Engineering, Analytical, Material Science, and Cinematic presentation styles.

Every color mapping and visual encoding must have a defined physical meaning.

---

# 13. Dedicated Energy Harvester workspace

Create a coherent user workflow rather than scattering the capability across unrelated panels.

The workspace should guide users through the engineering process.

Suggested sections:

1. **Device Architecture** — assemble and configure the complete device.
2. **Acoustic Environment** — define source, medium, and incident field.
3. **Structure and Materials** — configure resonators and architected matter.
4. **Transducer and Circuit** — configure piezoelectric conversion and load.
5. **Simulation** — configure fidelity, excitation, solver, and time/frequency range.
6. **Results** — inspect fields, frequency response, output, and energy accounting.
7. **Optimization** — configure design variables, objectives, and constraints.
8. **Validation** — import measurements, calibrate, and independently validate.
9. **Comparison** — compare device revisions and alternative architectures.

The exact UI organization should follow the existing application conventions.

The user must be able to save the device as a project artifact with its complete configuration and provenance.

Every result must identify the design revision and simulation configuration that generated it.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Milestone
  - evidence: 'Milestone' [head]; 'create' [body]; 'framework' [body]; 'milestone' [body]; 'Provide' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 6 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Workspace and visualization. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 6 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Workspace and visualization. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000155
- Evidence: pending
