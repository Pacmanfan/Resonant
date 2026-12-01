# WORK-000163: Field-programmable matter engineering: architecture, knowledge and verified literature

**Test-Run:** 20261130T190021-4030469
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-29-prompt-41-field-programmable-m-req-chat-20261129-005.md
**Requirements:** RES-FPM-001, RES-FPM-002, RES-FPM-003, RES-FPM-004, RES-FPM-005, RES-FPM-006, RES-FPM-007, RES-FPM-008, RES-FPM-009, RES-FPM-010, RES-FPM-011, RES-FPM-012, RES-FPM-013
**Decision:** ADR-000287
**Evidence:** VER-000166

## Scope

Prompt 41 asks for the architecture, scientific foundations and reference
literature of field-programmable matter engineering, explicitly not for its
implementation. Delivered as documentation on the existing modules (ADR-000287):
no source file, data type, process kind, catalogue entry or interface changed,
because each would imply a capability without a model.

## Implementation

Documents (new):
- `docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md`: the
  discipline and its boundaries with FPCM and programmable structures; the
  audit of what exists (read from the sources, their tests and
  `IMPLEMENTATION_STATUS.md`); operations O1-O10; the field taxonomy; the
  source, distribution and interaction models; field synthesis and inverse
  design; multi-field coordination; the material-state transformation, process
  and consolidation models; VME-1 and VME-2 step by step with what Resonant
  computes today; the evidence and validation framework; the status table; the
  smallest future steps; the dependency map.
- `docs/materials/FIELD_MATERIAL_INTERACTIONS.md`: one knowledge record per
  mechanism (acoustic A1-A6, optical B1-B3, photopolymerization C1-C3, coupled
  curing D1-D2, mechanical E1-E3, electric F1-F3, magnetic G1-G3, thermal H1,
  multi-field I, extension points J) with equations, SI units, assumptions,
  validity, failure modes, the present state in Resonant and references; one
  number calculated there (the acoustic radiation stress of a 1 MPa standing
  wave in water, about 0.1 kPa, against compaction pressures of tens to
  hundreds of MPa).
- `docs/materials/FIELD_PROGRAMMABLE_MATTER_LITERATURE.md`: 38 references in
  nine collections, the verification method, the resolution of the request's
  ten starting references, the classical sources named but not registered, the
  library's gaps and the recommended future registry.
- `docs/requirements/field_programmable_matter.md`: RES-FPM-001..013.
- ADR-000287.

Indexes: `docs/requirements/requirements.txt`, `DECISIONS.md`,
`docs/decisions/decisions.txt`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`
(a section with the categories: the documents 3, the library 2, every
fabrication capability 5).

Literature verification (2026-11-30): every DOI was resolved through the
Crossref API, a missing one through the DOI handle service, PubMed ids and
abstracts through NCBI E-utilities. Findings recorded in the library:
- #2 (DOI 10.1080/17452759.2023.2256707) is in Virtual and Physical
  Prototyping, not Progress in Additive Manufacturing;
- #7: PMID 34470709 is an ophthalmology corrigendum; the paper is PMID
  34442557, Micromachines 12(8) 935, DOI 10.3390/mi12080935;
- #9 (DOI 10.1016/j.ijmachtools.2023.104032) is in the International Journal
  of Machine Tools and Manufacture, not the Journal of Manufacturing Processes;
- #10 exists: Advanced Functional Materials 36(58) e76673, online 2026-06-29,
  DOI 10.1002/adfm.76673;
- #1, #3, #4, #5, #6, #8 resolve to the papers named;
- a commonly associated DOI of Piazza's thermophoresis review does not exist;
  the record carries the registered one (10.1039/b805888c).

Coordination: the owner of FPCM (Willow) and of programmable structures (Pine)
agreed to the boundaries of ADR-000287; Pine will reword section 4 of the
programmable-structures architecture in that track's own request. No file of
theirs was changed.

## Tests

No code changed, so no build or test suite applies (the request's completion
item 12). Verification:
- the request's completion list, item by item:
  1. the discipline: architecture sections 1-2, RES-FPM-001, ADR-000287;
  2. the external-field taxonomy: architecture section 4, knowledge sections
     A-J, RES-FPM-003;
  3. field-material interaction: architecture section 6, RES-FPM-004;
  4. electric and magnetic field focusing and synthesis as explicit future
     capabilities: architecture section 7, RES-FPM-005;
  5. multi-field coordination: architecture section 8, knowledge section I,
     RES-FPM-006;
  6. UV, visible and NIR photochemical and photothermal processes
     distinguished: knowledge table B2, records B3 and C1-C3, RES-FPM-008;
  7. VME-1 and VME-2: architecture section 11, RES-FPM-012;
  8. verified initial references: the library, RES-FPM-009;
  9. model validity and evidence: architecture sections 6 and 13, RES-FPM-004
     and -013;
  10. architecture and implementation status records: `IMPLEMENTATION_STATUS.md`,
      `docs/README.md`, the requirement and decision indexes;
  11. ADR-000287, this work record and its evidence;
  12. builds and tests: none warranted (documentation only);
  13. the report separates documents, decisions, reuse and future work (this
      record and the architecture's sections 2, 14 and 15);
- `scripts/doc_integrity.py`, `scripts/drift_detect.py` and the
  repository-content tests (`audits/repository`) through the run linked below.

## Regression impact and documentation

- Documentation only; no behaviour changes.
- Not claimed anywhere: that Resonant can perform field-programmable
  fabrication or compute any force on particles; the status table and the
  `IMPLEMENTATION_STATUS.md` section say the opposite.
- Future work, each a request of its own (architecture section 15): the
  acoustic radiation force and particle dynamics (Prompt 40,
  REQ-CHAT-20261129-004), a cure-dose evaluation, electrostatic and
  magnetostatic solvers with their particle forces, powder compaction, the
  machine-readable literature registry.

## Traceability

REQ-CHAT-20261129-005 -> RES-FPM-001, RES-FPM-002, RES-FPM-003, RES-FPM-004, RES-FPM-005, RES-FPM-006, RES-FPM-007, RES-FPM-008, RES-FPM-009, RES-FPM-010, RES-FPM-011, RES-FPM-012, RES-FPM-013 -> WORK-000163 -> evidence (pending)

## Transitions

- 2026-11-30T17:23:41.887510+00:00 created in active by agent-dev-20261128230635-217366
- 2026-12-01T00:06:39.689325+00:00 active -> completed by agent-dev-20261128230635-217366
