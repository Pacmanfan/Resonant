# WORK-000039: Prompt 32 baseline: the architected-material engineering audit, the scope by part and the plan of twenty requests

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-32-architected-matter-m-req-chat-20261128-094.md
**Requirements:** RES-FAM-028, RES-FAM-029
**Decision:** ADR-000243
**Evidence:** VER-000041
**Test-Suites:** audits, layering
**Test-Run:** 20261128T215312-1952599

## Scope

Prompt 32 baseline: the architected-material engineering audit, the scope by part and the plan of twenty requests

## Implementation

- `docs/materials/ARCHITECTED_MATERIAL_ENGINEERING_AUDIT.md`: the Part I architecture report (representations, geometry, tensors, interfaces, homogenization, solvers, manufacturing, optimization variables, experimental data, calibration and validation), the prompt's parts against what exists with the request that adds each gap, the dependencies, and what stays limited with its category.
- `docs/requirements/architected_matter.md`: RES-FAM-028 (the audit, one implementation per abstraction) and RES-FAM-029 (resolved and homogenized results kept apart; five categories).
- `docs/decisions/ADR-000243-architected-material-engineering-plan.md`: one record extended, twenty requests, no engine installed, visualization through the existing view.
- The indexes: `docs/decisions/decisions.txt`, `DECISIONS.md`, `docs/requirements/requirements.txt`, `docs/README.md`.
- `IMPLEMENTATION_STATUS.md`: the milestone's section, to which each request adds its rows.

## Tests

- No code changed. The documents are checked by `scripts/doc_integrity.py`, `scripts/drift_detect.py`, `scripts/invariant_check.py` and `tools/check_layering.py`, through the run linked above.

## Regression impact and documentation

- Documentation only; no behaviour changes.
- The capabilities themselves are delivered by REQ-CHAT-20261128-095..113, each from its row of the audit.

## Traceability

REQ-CHAT-20261128-094 -> RES-FAM-028, RES-FAM-029 -> WORK-000039 -> evidence (pending)

## Transitions

- 2026-11-29T02:33:31.745477+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-29T02:53:30.787423+00:00 active -> completed by agent-dev-20261128213103-dd8d61
