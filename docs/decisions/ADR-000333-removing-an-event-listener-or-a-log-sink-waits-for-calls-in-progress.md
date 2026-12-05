# ADR-000333: Removing an event listener or a log sink waits for calls in progress

**Status:** ACCEPTED
**Date:** 2026-12-05
**Requirements:** `docs/requirements/automation_api.md` RES-API-EVT-001,
`docs/requirements/application_foundation.md` RES-APP-018
**Request:** REQ-AUTO-20261202-001
**Amends:** ADR-000295 (the same rule for job listeners)

## Context

ADR-000295 fixed a heap corruption of the core tests: `JobManager::removeListener()`
returned while a worker was still inside the listener, so an owner destroyed after
removing its listener could be written to after it was freed. It named two more
registries with the same defect:

- `EventBus::unsubscribe()` (`services/EventBus`);
- `Logger::removeSink()` (`foundation/Log`).

Both copy their listener lists and call the copies with no lock held. Removal
erases the entry and returns at once, even when another thread has already copied
the listener and is calling it.

Their subscribers today:

- The automation event stream captures a shared pointer, so it outlives a call in
  progress.
- The GUI's event listener (`DocumentController`) touches its owner only for
  material events. Those are published on the owner's thread.
- The Analysis panel's log sink is not safe. It calls
  `QMetaObject::invokeMethod(this, ...)` from whichever thread logged. If the panel
  is destroyed while a worker logs (a job ending as the main window closes), a call
  in progress reads a destroyed object.

These registries differ from the job manager in one way. The job manager delivers
on one thread at a time (ADR-000231). Here several threads may publish or log at
once: jobs publish their progress from their workers, the GUI publishes from its
own thread, and any thread logs. So several calls of one listener may be in
progress together.

## Decision

- **Removal returns only when no other thread is calling the listener.** After
  `unsubscribe()` or `removeSink()` returns, the listener is never called again,
  so its owner may be destroyed.
  - Each call is marked under the registry's lock with its handle and its thread,
    and unmarked under the lock when it ends (also when the listener throws).
  - Removal erases the entry, then waits on a condition variable until no call of
    that handle is in progress.
  - The marks are a list of (handle, thread) pairs, so any number of threads may be
    calling at once.
  - `foundation/ListenerCalls.h` holds this bookkeeping. Both registries use it
    under their own mutex.
- **A listener removed while a publication is under way is not called by it
  afterwards.** Before each call, the publishing thread checks under the lock that
  the listener is still registered.
- **A removal made from inside a call returns at once.** On a thread that is itself
  calling a listener of the same registry, removal erases the entry and does not
  wait.
  - A listener may therefore remove itself, or another listener, from inside its
    call.
  - Without this rule, two threads inside one listener would each wait for the
    other.
  - The consequence is that such a removal does not wait for other threads' calls,
    and the job manager's rule is the same (ADR-000295). Owners are destroyed from
    their own threads, outside any listener call (the panel, the document
    controller, the stream).
- **Unchanged:** the order of the listeners, events published while a listener
  runs, a sink that logs from inside its call (the lock is not held during calls),
  and the event ring.
- **Rejected:**
  - *Holding the registry's lock during calls.* That would serialize every publish
    and log behind the slowest listener. A sink that logs, or a listener that
    publishes, would then deadlock.
  - *Shared pointers to the listeners.* They would keep the function object alive,
    but not its owner, which the function captures by `this`.

## Consequences

- **A new waiting dependency,** as in ADR-000295. A thread that removes a listener
  outside any call waits for the calls in progress. Do not remove a listener while
  holding a lock that the listener takes. No current listener does that:
  - the stream's listener takes only its own wake-up state;
  - the document controller's listener posts a queued call;
  - the panel's sink posts a queued call;
  - the application's console sink writes to standard error.
- **The Analysis panel is safe to destroy while workers log.** Its destructor's
  `removeSink()` returns only after a call in progress has posted. A queued call
  whose context object is destroyed is discarded by Qt.
- **Regression coverage.** The tests hold a listener inside its call on purpose, so
  they fail every time against the old code:
  - `Services.UnsubscribingWaitsForACallInProgressOnAnotherThread`
  - `Services.AListenerUnsubscribedDuringAPublicationIsNotCalledAgain`
  - `Log.RemovingASinkWaitsForACallInProgressOnAnotherThread`
  - `Log.ASinkRemovedWhileAnEntryIsBeingDeliveredIsNotCalledAgain`

  Two more pass against both versions. They guard the fix against a deadlock:
  - `Services.AListenerMayUnsubscribeItselfWhileTwoThreadsAreCallingIt`
  - `Log.ASinkMayRemoveItselfWhileTwoThreadsAreCallingIt`
- **Not affected:** `Scene` and `CommandStack` keep listener lists without a lock.
  They are used on their owner's thread only, so no call can be in progress on
  another thread.
