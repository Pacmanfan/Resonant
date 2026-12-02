# Request: # PART XX — TESTING AND SCIENTIFIC VALIDATION

Every visualization method must b

**Request ID:** REQ-CHAT-20261128-032
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:34:13-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XX — TESTING AND SCIENTIFIC VALIDATION

Every visualization method must be tested against known mathematical or geometric cases.

## 20.1 Data model tests

Test:

- Scalar datasets.
- Vector datasets.
- Tensor datasets.
- Complex datasets.
- Particle datasets.
- Mesh datasets.
- Time-dependent datasets.
- Uncertainty metadata.
- Unit conversions.
- Coordinate transformations.

## 20.2 Algorithm tests

Test:

- Isosurface extraction.
- Volume sampling.
- Interpolation.
- Streamline integration.
- Pathline integration.
- Tensor eigendecomposition.
- Phase mapping.
- LIC.
- Contour generation.
- Field probing.
- Temporal interpolation.

## 20.3 Rendering tests

Test:

- Color mapping.
- Transparency.
- Multiple layers.
- Volume rendering.
- Particle rendering.
- Vector glyphs.
- Deformation.
- Camera behavior.
- Large datasets.
- GPU fallback.

## 20.4 Scientific correctness

Visualization must not alter simulation results.

Verify:

- Correct physical units.
- Correct coordinate systems.
- Correct field magnitudes.
- Correct phase handling.
- Correct tensor transformations.
- Correct interpolation behavior.
- Correct temporal alignment.

Exaggerated visualization must be clearly distinguished from physical scale.

## 20.5 GUI testing

Add automated GUI coverage for:

- Creating layers.
- Editing layer properties.
- Switching visualization techniques.
- Using probes.
- Changing time.
- Comparing simulations.
- Saving and restoring configurations.
- Loading existing demos.

## 20.6 Performance benchmarks

Create benchmark datasets with increasing complexity.

Measure:

- Rendering time.
- Memory usage.
- Frame rate.
- GPU utilization where available.
- Dataset loading.
- Interaction latency.

Document tested hardware and dataset dimensions.

Do not claim million-particle or large-volume performance without actual benchmark evidence.

---

# PART XXI — DOCUMENTATION

Update:

- Architecture documentation.
- Visualization API documentation.
- Physics-to-visualization data contracts.
- Visualization technique reference.
- Color-map documentation.
- Units and coordinate-system documentation.
- Performance guidance.
- GUI user documentation.
- Demo Studio documentation.
- Example projects.

Create a visualization catalog showing:

1. Technique.
2. Supported data types.
3. Appropriate physical applications.
4. Limitations.
5. Performance characteristics.
6. Example usage.

Provide screenshots for the new visualization techniques.

Ensure screenshots are generated from actual application output.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: DOCUMENTATION (confidence low)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests DOCUMENTATION: no framing in the request statement; body suggests documentation: Document, documentation, screenshots)
  - evidence: 'integration' [body]; 'integration' [body]; 'Add' [body]; 'Creating' [body]; 'Create' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 21 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Documentation and comprehensive audit. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 21 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Documentation and comprehensive audit. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000193
- Evidence: pending
