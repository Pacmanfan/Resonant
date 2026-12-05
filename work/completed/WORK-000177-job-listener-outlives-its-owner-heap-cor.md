# WORK-000177: Job listener outlives its owner: heap corruption in the core tests under load

**Status:** completed
**Type:** CRASH
**Request:** requests/processing/2026-11-30-intermittent-heap-corruption-t-req-crash-20261130-001.md
**Requirements:** RES-APP-017
**Decision:** ADR-000295
**Investigation-Outcome:** FIX_IMPLEMENTED
**Evidence:** VER-000252

## Scope

The core test process aborted now and then with glibc's "corrupted
double-linked list". Find the cause, fix it in the job system, and add
regression tests that fail every time against the defect instead of now and
then.

## Investigation

OBSERVED FACT

- t2 run 20261130T190125-4056456 (p28-viz, REQ-CHAT-20261128-026), group
  core/unit shard 3 of 4, 280 tests in one process, load average about 49:
  the shard log ends with `[ RUN ] MultiphysicsServices.ACoupledSimulationRunsAsAJobWithProvenance`
  followed by `corrupted double-linked list`; the group is classified CRASH.
- The case passed alone, in 300 isolated repetitions, and in the earlier full
  run 20261130T053429-2164033 on the same code.
- No core file exists: the gtest processes do not install the application's
  dump handler, and `log/dump/` is empty (`scripts/crash_evidence.py
  --discover`: no crash dump). The shard log is the only artifact of the
  abort; a copy is in the verification record.
- A second occurrence on code without the fix (reported by p28-viz,
  2026-12-02): t2 run 20261202T121213-4030537, core/unit shard 2 of 4, load
  60-80: `malloc_consolidate(): unaligned fastbin chunk detected` in
  `AccountingExamples.EveryStudyRunsAndNothingExceeds`, the first test of a
  fresh process. That test builds and destroys a fixture (a host with two
  workers and a session) for each of eight example projects in a loop, after
  polling `hasUnfinishedJobs()`: the damage was made by that teardown and
  found by the next iteration's allocations. A copy of the log is in the
  verification record.

CONFIRMED ROOT CAUSE (by reproduction, see Verification)

1. A worker records a job's final state under the manager's lock, releases
   it, and only then tells the listeners (ADR-000231). In between, `info()`
   shows the final state and `hasUnfinishedJobs()` is false.
2. `deliver()` copied the listener list and called the copies with no lock.
3. `removeListener()` erased the entry and returned at once, also when the
   delivering thread was already inside that listener.

The core tests' services fixtures (`test_multiphysics_services.cpp` and the
other fixtures that run jobs through a session) poll `hasUnfinishedJobs()`,
check their results and end. The multiphysics `Fixture` declares the host
before the session, so the session is destroyed first while
the host's worker may still be inside `Session::onJobChanged()`, which writes
the session's throttle maps and publishes on its event bus: a write into
freed memory. glibc notices the damaged heap later, at an unrelated
allocation or free in the same process. The window opens only when the
worker is descheduled between recording the state and calling the listener,
hence only under heavy load.

What remains inference: no dump exists of either abort, so that these
particular aborts came from this race is not proven; it is the only defect
found that matches them (an intermittent heap corruption, only under load,
in processes that destroy a session after running jobs; the second one in
the first test of a process, whose only racing step is that teardown), and
the reproductions below produce exactly that kind of damage.

## Implementation

- `src/core/simulation/Job.h`, `src/core/simulation/Job.cpp`:
  `JobManager::deliver()` marks the listener it is calling (handle and
  thread) under the listener lock and skips a listener removed since the
  copy was taken; `removeListener()` waits on a condition variable until no
  other thread is inside that listener, and returns at once when called
  from inside the call itself (a listener may remove itself or another
  one). Order of notifications, `wait()` after delivery, and `info()` /
  `hasUnfinishedJobs()` showing a change at once are unchanged.
- Callers checked for the new wait (no deadlock): `Session::~Session` holds
  no lock; the session's listener takes only its own `jobMutex_` and the
  event bus's lock, and its event subscribers (the automation stream's
  wake-up, the GUI's material forwarder) never block on the destroying
  thread; the GUI's `DocumentController` listener posts a queued call.
- RES-APP-017 amended (`docs/requirements/application_foundation.md`);
  ADR-000295 (amends ADR-000231); rows in `docs/requirements/requirements.txt`,
  `DECISIONS.md`, `docs/decisions/decisions.txt`; `IMPLEMENTATION_STATUS.md`
  (background jobs row).
- Same pattern elsewhere: `EventBus::unsubscribe()` and
  `Logger::removeSink()` still return while a call may be in progress; the
  Analysis panel's log sink is exposed. Filed as REQ-AUTO-20261202-001 (BUG,
  submit only).

## Tests

- `tests/core/test_jobs.cpp`:
  `Jobs.RemovingAListenerWaitsForACallInProgressOnAnotherThread`,
  `Jobs.AListenerRemovedDuringADeliveryIsNotCalledAgain` (both hold a
  listener inside its call, so they fail every time against the defect),
  `Jobs.AListenerMayRemoveItselfWhileItIsBeingCalled` (guards the fix
  against waiting for itself).
- `tests/core/test_services.cpp`:
  `Services.ASessionIsNotDestroyedWhileAWorkerIsStillTellingItAJobFinished`
  (a session destroyed while a worker is held inside its job listener);
  the fixture's `waitForJobs()` also waits for each job's final delivery,
  so assertions on the final `job.completed` event no longer race it.

## Verification

Sanitizer builds of the job system alone (`Job`, `Log`, `Id`, `Types`,
`Simulation`, `tests/core/test_jobs.cpp` and a focused reproducer), built
once against the code before the fix (HEAD's `Job.h`/`Job.cpp`) and once
against the fix, with g++ 13 `-fsanitize=address,undefined` and
`-fsanitize=thread` (TSan run with address randomization off, `setarch -R`,
which this kernel needs):

- Focused reproducer (`listener_race.cpp`, copied into the verification
  record): an owner whose job listener writes a map, destroyed after polling
  `hasUnfinishedJobs()`, as `Session` and the fixtures do.
  - Before the fix: ASan `heap-use-after-free` in every run, also with no
    artificial delay (4 of 4 runs of 2000 rounds, 1 of 1 of 200 rounds with a
    5 ms listener): the worker inside `JobManager::deliver()` reads the owner
    freed by the main thread. TSan: `data race` on the same object.
  - With the fix: no report in 14,200 rounds (200 x 5 ms, 2000 x 0 ms, and
    two concurrent copies each of 5000 x 0 ms and 1000 x 1 ms), nor under TSan
    (200 x 5 ms).
- `Jobs.*` (14 cases): before the fix
  `Jobs.RemovingAListenerWaitsForACallInProgressOnAnotherThread` and
  `Jobs.AListenerRemovedDuringADeliveryIsNotCalledAgain` fail, under ASan and
  under TSan, the other 12 pass; with the fix all 14 pass 20 times in a row
  under ASan+UBSan and 10 times under TSan, with no sanitizer report.
- No sanitizer build of the whole core library or of the Session test was
  made (a full ASan build of the core did not fit the shared machine's build
  slots); the Session test is checked against the old code in the real test
  binary below.

The real core test binary (debug build of this tree), relinked once with the
old `Job.cpp` (compiled with the library's own flags against the current
header, swapped into a copy of `libresonant_core.a`; `oldlink.sh` in the
verification record):

- Before the fix: `Jobs.RemovingAListenerWaitsForACallInProgressOnAnotherThread`,
  `Jobs.AListenerRemovedDuringADeliveryIsNotCalledAgain` and
  `Services.ASessionIsNotDestroyedWhileAWorkerIsStillTellingItAJobFinished`
  fail in 3 of 3 runs ("the session was destroyed while a worker was still
  inside it"); `Jobs.AListenerMayRemoveItselfWhileItIsBeingCalled` passes
  (it guards the fix, not the defect).
- With the fix: all four pass 10 times in a row; then the t2 run linked
  above.

t2 so far (2026-12-02, not linked: each failed on one case outside this
change): runs 20261202T134609-603558 and 20261202T141722-856809 passed every
group and every case except `PythonApi.ThePackageTestsPassAgainstThisBuildsModule`,
whose desktop-application test cannot start the application's automation
server from this worktree: the runner's in-tree scratch path makes the
socket path longer than `sun_path` ("the socket path is too long",
reproduced by hand; ENVIRONMENTAL). Filed as REQ-AUTO-20261202-002; a passing
t2 from this worktree needs that fix first.

t2 of 2026-12-05 on the tree merged with master: run
20261205T002101-1422435 failed only `DemoPackage.*` and `DemoPackagesTest.*`,
a test-environment defect of the same kind as the one above (the runner's
TMPDIR inside the checkout puts the tests' "user's own" files under the
source tree; fixed under REQ-AUTO-20261202-002). With that fix:

**Test-Run:** 20261205T004004-1655254 (t2, PASS)
**Test-Run:** 20261205T004952-1722493 (PASS) (`--suite core --no-cache`, t1, which also runs the Python package tests)

## Regression impact and documentation

- Every owner of a job listener now waits in `removeListener()` for a call in
  progress (at most one listener call, usually microseconds). The GUI
  (`DocumentController`) gains the same protection at shutdown.
- Documentation: RES-APP-017, ADR-000295, `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CRASH-20261130-001 -> RES-APP-017 -> ADR-000295 -> WORK-000177 -> evidence (pending)

## Transitions

- 2026-12-01T00:26:01.160854+00:00 created in active by agent-dev-20261130191418-e0dcf7
- 2026-12-05T05:56:46.413634+00:00 active -> completed by agent-dev-20261130191418-e0dcf7
