# WORK-000302: Sculpting Light PART IX: the scientific foundations of computational optics

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-sculpting-light-part-ix-comput-req-chat-20261206-008.md
**Requirements:** RES-COPT-034
**Evidence:** VER-000307
**Test-Suites:** devsys
**Test-Run:** 20261206T233541-864365

## Scope

PART IX of the Sculpting Light prompt: a permanent scientific reference of computational optics,
covering its sixteen topics (geometric optics to the simulation's limitations), with the
literature, assumptions and equations, and with each topic labelled as established physics, a
published method, Resonant-specific or exploratory.

## Implementation

- `docs/optics/SCIENTIFIC_FOUNDATIONS.md` (new): sixteen sections, one per topic of the prompt,
  each labelled. A table of labels opens it, and the symbols are defined once. Each section
  states the model's equations and assumptions, the published methods it uses, Resonant's own
  algorithms (named by file) and the tests that check them. The references are grouped by
  subject, with DOIs where they exist.
- The starting references of the prompt, investigated:
  - Schwartzburg, Testuz, Tagliasacchi, Pauly, *High-contrast computational caustic design*
    (ACM TOG 33(4) 74, SIGGRAPH 2014);
  - "Controlling Caustics": Kiser, Eigensatz, Nguyen, Bompas, Pauly, *Architectural caustics —
    controlling light with geometry* (Advances in Architectural Geometry 2012, pp. 91-106);
  - EPFL's Computer Graphics and Geometry Laboratory: both of the above;
  - non-imaging optics (Winston, Miñano, Benítez 2005) and ray tracing (Whitted 1980,
    Möller-Trumbore 1997, Halton 1960);
  - beam shaping and freeform design (Dickey 2014, Ries and Muschaweck 2002, Oliker 2003).
  Also: Papas et al. 2011 (goal-based caustics), Yue et al. 2014, Meyron, Mérigot and Thibert
  2018, Prins et al. 2015, Brenier 1991, Caffarelli 1992, Villani 2009, Berry and Upstill 1980.
  Each citation was checked against its publisher's record. One candidate (Damberg and
  Heidrich 2015) could not be confirmed and is not cited.
- Accuracy checked:
  - every test name the document cites exists;
  - every file path it cites exists;
  - the Abbe numbers were recomputed from the catalogue's coefficients. The polymers' one-term
    fits (PMMA 53.2, polycarbonate 27.9) are lower than data sheets (about 57-58 and 30); the
    document says so, and says that demonstration E's fringes are wider for it.
- `docs/requirements/computational_optics.md` RES-COPT-034: the document as a requirement.
  `docs/requirements/requirements.txt`: the row now reads 001..034. The merge of
  REQ-CHAT-20261206-007 with master had left the row's earlier copy (001..032) beside it; that
  copy is removed.
- `docs/README.md` and `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` point to the
  document.

## Tests

- Documentation only: `scripts/doc_integrity.py` PASS. Every cited test exists (checked by
  script). The t2 run below covers the audits and the selected suites.

## Regression impact and documentation

- No code changes. The requirements manifest loses a duplicate row.

## Traceability

REQ-CHAT-20261206-008 -> RES-COPT-034 -> WORK-000302 -> evidence (pending)

## Transitions

- 2026-12-07T04:35:12.294937+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T04:36:06.456503+00:00 active -> completed by agent-dev-20261204224355-fd84e4
