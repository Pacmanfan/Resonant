# ADR-000295: Removing a job listener waits for a call in progress

**Status:** ACCEPTED
**Date:** 2026-11-30
**Requirements:** `docs/requirements/application_foundation.md` RES-APP-017
**Request:** REQ-CRASH-20261130-001
**Amends:** ADR-000231 (ordered job notifications)

## Context

The core test process aborted now and then with glibc's
"corrupted double-linked list" in
`MultiphysicsServices.ACoupledSimulationRunsAsAJobWithProvenance`. It
happened only in a sharded run at a load average near 49. Run alone, and in
300 isolated repetitions, the case passed. It recurred on 2026-12-02, at a
load of 60-80, as "malloc_consolidate(): unaligned fastbin chunk detected"
in `AccountingExamples.EveryStudyRunsAndNothingExceeds`, the first test of
its process, which creates and destroys a session for each of eight
example projects.

The cause is in `JobManager`, not in the multiphysics code:

1. A worker records a job's final state under the manager's lock. It then
   releases the lock and tells the listeners (ADR-000231). Between the two,
   `info()` already shows the final state and `hasUnfinishedJobs()` is false.
2. `deliver()` copies the listener list and calls the copies with no lock
   held.
3. `removeListener()` erased the entry and returned at once, even when the
   delivering thread had already copied the listener and was calling it.

A `Session` listens to its host's jobs. The tests' `waitForJobs()` polls
`hasUnfinishedJobs()`, so a test can see its job finished, check its results,
end, and destroy its session. The worker may still be inside
`Session::onJobChanged()` at that point. That listener writes the session's
throttle maps (`lastProgress_`, `lastState_`) and publishes on the session's
event bus, so it writes into freed memory. glibc detects the damage later
in the same process, at a free or an allocation.

The window is short: the worker must be descheduled between recording the
state and calling the listener, for longer than the test needs to finish.
That is why the abort appeared only under heavy load.

Every owner that removes its listener and is then destroyed while a worker
can still deliver has the same defect: the session, and the GUI's
`DocumentController`.

## Decision

- **`removeListener()` returns only when the listener is no longer being
  called on another thread.** After it returns, the listener is never called
  again, so its owner may be destroyed.
  - `deliver()` marks the listener it is calling (its handle and the calling
    thread) under the listener lock.
  - `removeListener()` waits on a condition variable until that mark names
    another listener.
  - One thread delivers at a time (ADR-000231), so there is at most one call
    in progress.
- **A listener removed during a delivery is not called afterwards.** Before
  each call, the delivering thread checks that the listener is still
  registered.
- **A listener may remove itself, or another one, from inside its call.** On
  the delivering thread, `removeListener()` returns at once, so it never
  waits for itself.
- **Unchanged:** the order of notifications; `wait()` returning only after
  delivery; `info()` and `hasUnfinishedJobs()` showing a state the moment it
  changes. The GUI enables Cancel from `hasUnfinishedJobs()` when a
  forwarded notification arrives, and expects the change to be visible then.
- **Rejected:** making `hasUnfinishedJobs()` stay true until the final
  notification is delivered. That would protect only teardown after a finished
  job. It would not protect a teardown while a job is still running and
  reporting progress. It would also change the GUI's Cancel state, which is
  read from the forwarded notification.

## Consequences

- **A new waiting dependency.** ADR-000231 had no dependency between the
  manager and the listeners' own locks. Now a thread that removes a listener
  waits for a call in progress. Do not remove a listener while holding a lock
  that the listener takes, or the two threads deadlock. No current listener
  does that:
  - the session's listener takes only its own `jobMutex_` and the event
    bus's lock;
  - the GUI's listener posts a queued call.
- **Regression coverage.** Three tests hold a listener inside its call on
  purpose, so they fail every time against the old code rather than now and
  then:
  - `Jobs.RemovingAListenerWaitsForACallInProgressOnAnotherThread`
  - `Jobs.AListenerRemovedDuringADeliveryIsNotCalledAgain`
  - `Services.ASessionIsNotDestroyedWhileAWorkerIsStillTellingItAJobFinished`

  A fourth, `Jobs.AListenerMayRemoveItselfWhileItIsBeingCalled`, passes
  against both versions: it guards the fix against a listener waiting for
  itself (a deadlock).
- **Test fixture.** The services tests' `waitForJobs()` now also calls
  `wait()` for each job, so assertions on the final `job.completed` event no
  longer race with its publication.
- **Same pattern elsewhere.** `EventBus::unsubscribe()` and
  `Logger::removeSink()` also return while a call may be in progress. Their
  current subscribers and sinks are safe:
  - the automation stream captures a shared pointer;
  - the GUI's event listener touches its owner only for material events,
    which are published on the owner's thread.

  The Analysis panel's log sink is the exception: it posts to the panel from
  any thread. It is left to the follow-up request REQ-AUTO-20261202-001,
  which gave both registries the same rule (ADR-000333).
- **Evidence.** The ASan and TSan reports, with and without the fix, are in
  the request's verification record.
