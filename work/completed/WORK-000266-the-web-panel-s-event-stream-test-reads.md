# WORK-000266: The web panel's event-stream test reads on to its message and its clean-up ends the streams

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-04-the-web-panel-s-event-stream-t-req-auto-20261204-001.md
**Requirements:** REQ-DEVOPS-046
**Evidence:** VER-000272
**Test-Suites:** scripts
**Test-Run:** 20261205T113346-90045

## Scope

`WebPanel.test_the_event_stream_sends_a_snapshot_and_again_when_a_message_arrives` failed in scripts/unit of
t2 run 20261204T230159-573340 at a load of about 40 with `'live update' != 'settle'`, and `OSError: Directory
not empty: 'repo'` in its clean-up; alone it passed 3 of 3. Expected: the test waits for the snapshot that
holds the message it sent (within the read timeout), keeps its check that an announced change is pushed
within 10 s, and passes under parallel load.

## Findings

- The panel (`tools/panel/web_panel.py`) sends a snapshot whenever any part of it changes - the roster, the
  workers - not only its messages. Under load a snapshot that still ends with "live update" can arrive before
  the one with "settle"; the test took the next snapshot as the one that must hold "settle".
- The clean-up error follows from it: the failed test's stream thread was still building the "settle"
  snapshot (woken by the announcement) while the test's directory was removed, and a snapshot reads the
  repository through helpers that create lock files. `tearDown` set `closing` but woke no stream and waited for
  none (the handler threads are daemon threads; `server_close()` does not join them).
- Reproduced deterministically: announcing a change that is not a message (a second agent registers) and
  giving the stream 0.5 s to send it, before "settle", puts the snapshot to be read past in the stream every
  time. The former reading fails that in 3 of 3 runs with exactly the reported assertion.

## Implementation

- `scripts/tests/test_agent_coordination.py`: `snapshot_with(body)` reads snapshots until the last message is
  the one sent (20 s, then fails naming what arrived); the test uses it for "live update", "settle" and
  "pushed update", and keeps the 10 s push check; the deterministic intermediate change; the connection closed
  by a clean-up; `tearDown` calls `close_streams()` before `shutdown()`. New:
  `test_closing_ends_every_event_stream_before_it_returns`.
- `tools/panel/web_panel.py`: `Panel.streams` counts the event streams being served (under the change
  condition); `close_streams(timeout)` sets `closing`, wakes every stream and waits until none is left;
  `main()` uses it in place of set + notify + sleep. The station still stops the panel as before (set, notify,
  shutdown, close).

## Tests

- `test_agent_coordination` (52 cases) passes. The two stream tests passed 24 of 24 runs with 32 CPU-bound
  processes (load about 28) and 80 of 80 runs eight at a time with 48 (one-minute load 74), with no assertion
  and no clean-up error in any log.
- The former reading against the deterministic case: 3 of 3 failed (`'live update' != 'settle'`).

## Regression impact and documentation

- The panel's streams behave as before; only stopping waits for them.
- Requirement: REQ-DEVOPS-046 already states that "a process-script test that waits on another thread SHALL wait
  for an announced event rather than for the other thread's timing"; the test now waits for the snapshot that
  holds its message, and its clean-up for the stream threads. No requirement text changes: an amendment of
  `development_operations.md` was drafted and withdrawn, because it is a protected artifact and an ordinary BUG
  request must not modify it (`docs/process/process-protection.md`); the request was handed back and claimed
  again without it.
- The COORD-001..012 requirements the index names (`agent_coordination.md`) are not in this repository - a
  pre-existing gap, recorded here.

## Traceability

REQ-AUTO-20261204-001 -> REQ-DEVOPS-046 -> WORK-000266 -> evidence (pending)

## Transitions

- 2026-12-05T16:33:23.359351+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T16:40:18.359303+00:00 active -> completed by agent-dev-20261204224355-fd84e4
