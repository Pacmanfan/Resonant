# ADR-000287: Field-programmable matter engineering as an architecture on existing modules

**Status:** ACCEPTED
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261129-005 (Prompt 41)
**Requirements:** RES-FPM-001..013 (`docs/requirements/field_programmable_matter.md`)
**Builds on:** ADR-000279 (field-programmable constitutive materials),
ADR-000258 (programmable structures), ADR-000228 (functionally architected
matter and manufacturing awareness), ADR-000225 (dynamic material state),
ADR-000220 (the coupled engine), ADR-000226 (accounting), ADR-000240
(reference results)

## Context

Prompt 41 asks Resonant to establish field-programmable matter engineering:
the arrangement, orientation, compaction, transformation, bonding and
consolidation of matter by acoustic, optical, electric, magnetic, thermal and
mechanical fields, with a field taxonomy, a field-material interaction model,
field synthesis, multi-field coordination, a material-state and process model,
two reference experiments (VME-1, VME-2), a verified literature foundation and
evidence rules. It asks for architecture and knowledge, not implementation:
no new general multiphysics solver, no placeholder interfaces that imply
working manipulation, no unvalidated physical models.

The audit (architecture section 2) found: the field solvers exist for
acoustics, full-wave electromagnetics, heat conduction and structures; material
state, matter architectures, manufacturing descriptions and records, the
coupled engine, the ledgers, the laboratory, optimization and visualization
exist; no force on particles (acoustic, electric, magnetic or optical), no
particle dynamics in fields, no electrostatics outside piezoelectric bodies, no
magnetostatics, no photopolymerization, compaction or sintering model, and no
literature registry exist. Two neighbouring disciplines are close:
field-programmable constitutive materials (FPCM, ADR-000279) and programmable
structures (ADR-000258, which expected Prompts 40 and 41 to add field mechanism
kinds). Prompt 40 (REQ-CHAT-20261129-004, in the inbox) asks for the acoustic
radiation force, particle dynamics and a fabrication model.

## Decision

1. **Documentation, no code.** The discipline is established as an
   architecture (`docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md`),
   a knowledge base of mechanism records
   (`docs/materials/FIELD_MATERIAL_INTERACTIONS.md`), a verified reference
   library (`docs/materials/FIELD_PROGRAMMABLE_MATTER_LITERATURE.md`) and
   requirements RES-FPM-001..013. No data type, process kind, catalogue entry
   or interface is added: each would imply a capability that has no model.
2. **No new module, no second representation.** Future work goes into the
   existing modules: field distributions from the existing solvers;
   cross-domain forces (radiation force, dielectrophoresis, magnetophoresis,
   cure dose) as adapters in `src/core/coupling`; process state in
   `materialstate`; consolidated results as `matter` architectures with
   lineage; field-assisted processes in `matter/Manufacturing`, each added with
   its model; field programs and energy in `multiphysics` and `accounting`;
   field synthesis through `optimization`; evidence in `laboratory`.
3. **Boundaries with the neighbouring disciplines.**
   - FPCM models the in-service change of a continuum's constitutive state by a
     control field. Field-programmable matter models the making of a material.
     It reuses FPCM's vocabulary - control-input kinds, electrodes on regions
     (the data of future electric-field synthesis), the operating envelope's
     levels, the change kinds, reversible and irreversible state variables -
     and does not make a fabricated material a field-responsive material.
   - A field-made particle arrangement is a material state, not a
     configuration of an assembly: Prompt 41 adds no mechanism kind to
     programmable structures. A programmable structure's `material` mechanism
     can later name a fabrication process model as its model, once one exists.
     (The owner of programmable structures agreed and will reword section 4 of
     its architecture.)
   - Prompt 40 implements the acoustic part (radiation force, particle
     dynamics, the fabrication record) into this frame; nothing of it is
     pre-empted here.
4. **The literature is verified or absent.** A reference is registered only
   after its DOI or PubMed id resolved to it in the registry (Crossref, the DOI
   handle service, PubMed); a mislabelled reference is recorded with what it
   resolves to; a classical source without a registry record is named but not
   registered; a record without an abstract supports nothing beyond its title.

## Consequences

- The discipline has its vocabulary, rules and boundaries before any code, and
  every later request has a stated place to implement into and a list of the
  smallest next steps (architecture section 15).
- Nothing new can be mistaken for a capability: Resonant still performs no
  field-programmable fabrication, and the status table says so.
- Of the request's ten starting references, two name the wrong journal (the
  DOIs are right) and one has a wrong PubMed id; the library records what each
  resolves to.
- The literature library is Markdown that nothing reads; a machine-readable
  registry is a separate, later request (RES-FPM-010).
- Programmable structures' expectation that Prompt 41 adds field mechanism kinds
  (ADR-000258, section 4 of its architecture) is superseded by point 3.

## Verification

Documentation review against the request's completion list (the work record),
`scripts/doc_integrity.py` (links and paths), `scripts/drift_detect.py`
(requirement, decision and work records), and the repository-content tests
(`audits/repository`). No code changed, so no build or suite is required.
