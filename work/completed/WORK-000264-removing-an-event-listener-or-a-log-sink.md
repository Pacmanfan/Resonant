# WORK-000264: Removing an event listener or a log sink waits for calls in progress

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-02-two-more-listener-registries-c-req-auto-20261202-001.md
**Requirements:** RES-API-EVT-001, RES-APP-018
**Decision:** ADR-000333
**Evidence:** VER-000270
**Test-Suites:** core
**Test-Run:** 20261205T105543-4087780

## Scope

`EventBus::unsubscribe` and `Logger::removeSink` erased the entry and returned at once while another
thread could already be calling a copy of that listener (`publish()` and `log()` copy their lists and
call them with no lock held; several threads publish and log at once) - the lifetime defect ADR-000295
fixed for job listeners. The Analysis panel's log sink posts to the panel from any thread, so a panel
destroyed while a worker logs could be read after it was destroyed. Make both removals wait for calls in
progress on other threads (a listener may remove itself), with tests that fail every time against the
old code.

## Findings

- The defect is as stated, in both registries; their removal returned while a call was in progress,
  and a listener removed during a publication was still called from the publisher's copy.
- Unlike the job manager (one delivering thread, ADR-000231), several threads may be calling one
  listener at once, so a single "the listener being called" mark is not enough: the calls are a list of
  (handle, thread) pairs.
- A removal from inside a call must not wait (two threads inside one self-removing listener would wait
  for each other): it returns at once on a thread that is calling a listener of the registry, as
  ADR-000295 does for the delivering thread.
- Other registries: `Scene` and `CommandStack` keep listener lists without a lock and are used on their
  owner's thread only - not affected. `JobManager` was fixed by ADR-000295.

## Implementation

- `src/core/foundation/ListenerCalls.h` (new): the calls in progress of a registry's listeners - a
  `Call` begun under the registry's mutex and ended (also on an exception) under it, and
  `waitUntilIdle`, which waits on a condition variable until no call of a handle is in progress unless
  the removing thread is itself inside a call.
- `src/core/services/EventBus.{h,cpp}`: `publish()` checks that each copied listener is still
  subscribed and marks its call; `unsubscribe()` waits.
- `src/core/foundation/Log.{h,cpp}`: the same for `log()` and `removeSink()`.
- No subscriber changes: the Analysis panel's destructor already removes its sink, which now waits.

## Tests

- `Log.RemovingASinkWaitsForACallInProgressOnAnotherThread`,
  `Log.ASinkRemovedWhileAnEntryIsBeingDeliveredIsNotCalledAgain`,
  `Services.UnsubscribingWaitsForACallInProgressOnAnotherThread`,
  `Services.AListenerUnsubscribedDuringAPublicationIsNotCalledAgain`: each holds a listener inside its
  call on purpose; against the old registries (the committed EventBus and Log built in this tree) all
  four failed in each of three runs, and pass with the fix.
- `Log.ASinkMayRemoveItselfWhileTwoThreadsAreCallingIt`,
  `Services.AListenerMayUnsubscribeItselfWhileTwoThreadsAreCallingIt`: two threads inside one listener
  that removes itself - pass against both versions; they guard the fix against a deadlock.
- `Log.*`, `Jobs.*` and the new `Services` cases: 21/21 before t2.

## Regression impact and documentation

- Every publish and log takes the registry's lock once more per listener (a short critical section);
  removal may now block while another thread is inside the listener - do not remove a listener while
  holding a lock it takes (none of the current ones do: ADR-000333).
- Documentation: ADR-000333 (new), ADR-000295 (the follow-up named), `decisions.txt`, RES-API-EVT-001
  and RES-APP-018 and `requirements.txt`, `docs/architecture/AUTOMATION_ARCHITECTURE.md`, the headers'
  contracts.

## Traceability

REQ-AUTO-20261202-001 -> RES-API-EVT-001, RES-APP-018 -> WORK-000264 -> evidence (pending)

## Transitions

- 2026-12-05T15:47:59.681041+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T16:07:03.682048+00:00 active -> completed by agent-dev-20261204224355-fd84e4
