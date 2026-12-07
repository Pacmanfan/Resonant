# Request: Record the nine LumaForge demonstrations of "Computational Optical Design, Diffr

**Request ID:** REQ-CHAT-20261207-003
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-07T11:12:08-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Record the nine LumaForge demonstrations of "Computational Optical Design, Diffractive Engineering & Microfabrication" (LumaForge Prompt 2: Rainbow Signature, Light Splitter, Flat Lens, Hidden Message, Holographic Portrait, Vortex Beam, Two Images One Surface, Sculpted Light, Structural Color) as narrated videos and post them with the other demonstration videos: the owner asked "are the demo videos for COMPUTATIONAL OPTICAL DESIGN, DIFFRACTIVE ENGINEERING & MICROFABRICATION posted?" (2026-12-07). They are not: the GitHub release demo-videos-2026-12-06 and the gallery hold 32 videos (Resonant A to W and the nine Sculpting Light videos); LumaForge's Demo Studio has no video recorder and none of its nine demonstrations has been recorded.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests BUG: request statement is framed as bug: are not)

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Asked by the owner in chat while the LGPL licence and Ubuntu release tickets were queued. LumaForge Prompt 2 (REQ-CHAT-20261206-021..029) did not ask for videos; the nine demonstrations live in examples/lumaforge-demos and run in LumaForge's own Demo Studio window, outside Resonant's recorder (tools/demo/record_videos.py, resonant --run-demo --demo-video).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-07T16:12:31.851118+00:00

> Owner instruction in chat, 2026-12-07 (after being told they are not posted): complete the "COMPUTATIONAL OPTICAL DESIGN, DIFFRACTIVE ENGINEERING & MICROFABRICATION" videos and post them.


## Follow-up Context

Asked by the owner in chat while the LGPL licence and Ubuntu release tickets were queued. LumaForge Prompt 2 (REQ-CHAT-20261206-021..029) did not ask for videos; the nine demonstrations live in examples/lumaforge-demos and run in LumaForge's own Demo Studio window, outside Resonant's recorder (tools/demo/record_videos.py, resonant --run-demo --demo-video).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000313
- Evidence: pending
