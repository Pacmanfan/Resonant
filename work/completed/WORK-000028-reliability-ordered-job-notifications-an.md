# WORK-000028: Reliability: ordered job notifications and wait() after delivery (the flaky cancellation test's race); the built-in automation server in place of the dropped C++ gRPC transport

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-viii-reliability-and-test-req-chat-20261128-003.md
**Requirements:** RES-APP-017, RES-API-SRV-001, RES-API-SRV-002, RES-API-SRV-003, RES-API-SRV-004, RES-API-SRV-005, RES-API-SRV-006, RES-API-SEC-001, RES-API-SEC-002
**Decision:** ADR-000231, ADR-000235
**Evidence:** VER-000028, VER-000034
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261128T120814-2358487 20261128T153507-3544492 20261128T154601-3632405 20261128T155029-3669904

## Scope

Reliability: ordered job notifications and wait() after delivery (the flaky cancellation test's race); the built-in automation server in place of the dropped C++ gRPC transport

## Implementation

### Part VIII.1: the flaky cancellation test

**Root cause** (`src/core/simulation/Job.cpp`): two defects.
1. `wait()` returned as soon as a job's state was final. The worker told the
   listeners only after releasing the lock, so a caller descheduled between
   `cancel()` and `wait()` read the recorder before it heard `cancelled`.
2. `submit()` published `queued` after releasing the lock, so a worker that
   was not waiting could announce `running` first.

**Fix:**
- every change is recorded in one outbox under the lock that makes the change;
- one thread at a time delivers the outbox in order, and a concurrent or
  re-entrant caller hands its notification to that thread;
- no lock is held while listeners run;
- `wait()` waits for the final notification (`finishDelivered`);
- a failing listener is logged and stops nothing.

`Job.h` documents the contract.

### Part VIII.2: the C++ gRPC transport, answered by the built-in automation server

**Checked first:** `dpkg -s libgrpc++-dev protobuf-compiler-grpc` reported neither installed (Ubuntu candidate 1.51.1). The request was parked for the owner (see Escalation).

**The owner's decision (2026-11-28, given in the session):**
1. the C++ gRPC component is dropped;
2. the packages are not installed;
3. the decision goes into an ADR and the dependency documentation;
4. a built-in automation server follows the RF_IQ_Analyst pattern;
5. one service and dispatch path serves desktop, command line, MCP and any future remote gateway;
6. the tests and the completion criteria validate the built-in server rather than gRPC.

**The RF_IQ_Analyst pattern** was read from that repository's code and records, without changing it:
- a server built into the application and the command-line host;
- one framed protobuf protocol on a Unix socket or loopback TCP;
- sessions opened by a Hello, with requests multiplexed by id and events on the same connection;
- discovery of the operations, and a discovery file;
- a single dispatch funnel for every caller;
- bridges (MCP) as clients of the server;
- tests on a real socket.

Its gaps were not copied: the Hello is not enforced there, the session id is shared, cancel is not real, subscriptions leak, send queues are unbounded, and TCP is not checked as loopback in its command-line server.

**Implementation (ADR-000235, RES-API-SRV-001..006):**
- `proto/resonant/transport/v2/automation_session.proto` (new; `transport/v1/local.proto` removed):
  - ClientFrame: Hello, Call, Cancel, Discover; ServerFrame: HelloReply, Reply, StreamItem, Discovery, ProtocolError;
  - request ids, client kinds, protocol error codes.
- `src/automation_api/Server.{h,cpp}` (new; replaces `LocalEndpoint`):
  - endpoints: the Unix socket (0700/0600, SO_PEERCRED) and optional loopback-only TCP;
  - sessions: the Hello required first, a constant-time token check and version negotiation;
  - calls: a worker per call, up to 16 in flight per connection with RESOURCE_EXHAUSTED beyond; streams with Cancel (CANCELLED); writes serialized per connection; finished workers reaped;
  - protocol errors: invalid or oversized frames, a second Hello, request id 0, duplicate ids;
  - discovery: `Discover` (methods, permissions, policy, limits) and a 0600 discovery file, pruned for ended processes and removed at stop;
  - stop: ends streams and waits for calls while the host's thread runs them.
- `src/automation_api/Client.{h,cpp}` (new): a C++ client of the protocol (tests, tools).
- `src/automation_api/JsonCall.{h,cpp}` (new): the JSON form of a call through the same Dispatcher, using the generated descriptors.
- `src/automation_host/main.cpp`:
  - `serve`: `--tcp`, `--no-socket`, `--discovery-dir`, `--no-discovery`; prints the TCP address and discovery file;
  - `call METHOD [JSON]` with `--project`, `--save`, `--max-items`, `--timeout`;
  - `methods`.
- The GUI:
  - `src/app/AutomationServer.{h,cpp}` runs the server (host "gui"), adds TCP and discovery options, and exposes `tcpAddress()` and `discoveryFile()`;
  - the dialog (`forms/AutomationServerDialog.ui`, `AutomationServerDialog.cpp`) gains the loopback TCP option and calls the bridge the optional gRPC gateway;
  - `src/main/main.cpp` gains `--automation-server [--automation-tcp ADDRESS]` and prints the endpoints as one JSON line;
  - SIGINT and SIGTERM end the event loop with `exit()` (status 128 + signal), so the server removes its socket, token file and discovery file; a second signal ends the process at once. A hands-on run first showed these files left behind after a signal. `quit()` was tried and hung on the unsaved-changes prompt, which is why `exit()` is used.
- Attribution:
  - `SOURCE_INTERFACE_REMOTE` and `SOURCE_INTERFACE_CLI` (`events.proto`, compatible additions);
  - `services::Interface::Remote`, `Interface::Cli` and `services::isRemote()` replace the three copies of the remote test (`ServiceTypes.h`, `Session.cpp`, `Handlers.cpp`, `Conversions.cpp`).
- Python (`resonant_api`):
  - `ServerTransport` (alias `LocalTransport`) speaks the protocol: pooled sessions for unary calls (thread-safe), a session per stream, cancelled on early close;
  - `ProtocolRefusal`, `find_servers()`, `discovery_directory()`, `Contract.enum_value()`; `connect(tcp=..., client_kind=...)`, with discovery when no endpoint is given;
  - the bridge connects as the gRPC gateway; the MCP adapter as an MCP client (`--tcp`, discovery).
- `tools/check_layering.py`: no source under `src/` may include a C++ gRPC header.

## Tests

**Part VIII.2, the built-in server:**
- **C++ `AutomationServer.*` (7, `tests/core/test_automation_api.cpp`):**
  - only a token holder that says Hello is served: refusals before the Hello, for a wrong token or a wrong version, for a second Hello and for request id 0; 50 calls on one connection and 30 short sessions; REMOTE attribution;
  - calls and streams share one connection: an event arrives on the stream while unary replies arrive; Cancel gives CANCELLED; the 17th call in flight gets RESOURCE_EXHAUSTED; a duplicate id ends the session;
  - invalid frames, oversized lengths (before and after the Hello) and an empty first frame;
  - TCP is loopback only: five refused addresses, a bound port, a TCP client, a wrong token;
  - discovery equals the dispatcher and its policy, and the discovery file is 0600, holds no token, is pruned for an ended process and is removed at stop;
  - stopping with a stream open ends within 5 s;
  - the command line's JSON calls (CLI attribution, invalid JSON, unknown and streaming methods, `streamJson`).

  All passed 3 of 3 runs.
- **GUI `AutomationServerTest.*` (4, `tests/app/test_automation_server.cpp`):** moved onto `automation_api::Client`, plus `ALoopbackTcpClientReachesTheSameDocument`.
- **Python `AutomationApiTests` (19):**
  - now runs over the server's socket and loopback TCP port;
  - new: `test_the_server_refuses_a_session_without_the_token`, `test_discovery_finds_the_running_server_and_what_it_offers`, `test_a_stream_closed_early_is_cancelled_and_sessions_are_the_servers`, `test_the_command_line_calls_the_same_contract`;
  - the gRPC part of `test_crud_over_the_server_and_its_gateway_with_structured_errors` and of the latency test runs when grpcio is installed;
  - `test_the_desktop_application_serves_the_same_protocol_and_cleans_up_on_a_signal`: the real window under xvfb, with a private runtime directory, serves TCP; discovery finds it; a change is applied; SIGTERM ends it with no files left (3 of 3 runs);
  - 19 tests, no ResourceWarning under `-W error::ResourceWarning`.
- **Latency (this machine):** GetProject median 0.07 ms on the socket, 0.10 ms on TCP, 0.35 ms through the gRPC gateway.

**Part VIII.1, the flaky cancellation test:**

**Deterministic regression coverage** (`tests/core/test_jobs.cpp`):
- `Jobs.WaitReturnsOnlyAfterTheListenersWereToldTheJobFinished`: a
  deliberately slow listener.
- `Jobs.ListenersHearEachJobsStatesInTheOrderTheyHappened`: `queued` is held
  while the worker takes the job without being woken.
- `Jobs.CancellationIsAnnouncedBeforeWaitReturnsEveryTime`: the original
  scenario, 50 rounds.
- `Jobs.AListenerMaySubmitAJobAndAFailingListenerStopsNothing`: re-entrancy
  and a throwing listener.

**Proof against both versions** (a standalone binary of these tests linked
against the core library):
- **Old code** (HEAD's `Job.cpp`): the ordering and wait tests failed 3 of 3
  runs. The 50-round test failed in 1 of 3 runs, reproducing the original race.
- **New code:** all passed 3 of 3, and 40 of 40 with 8 runs in parallel.

The suites (core, gui, cmake/ctest, audits) run through the linked t2 run.

## Regression impact and documentation

- **Part VIII.1 callers:**
  - The job manager is used by every job (simulations, optimizer, workflows, the services' job tracking and the GUI). Notifications are now delivered in order.
  - A notification may arrive slightly after the call that caused it, when another thread is delivering at that moment.
  - No caller depended on the old timing; the GUI forwards to its own thread.
- **Part VIII.2 callers:**
  - Every in-repository client of the old one-call-per-connection frames moved to the session protocol: the GUI and its tests, the headless host, the Python client, the gRPC bridge and the MCP adapter. The frames were internal (not the public contract).
  - Sessions opened over the server are now attributed REMOTE instead of GRPC; the dialog shows "automation server".
  - The public contract changed only by two added enum values; `PROTOBUF_API.md` is regenerated.
- **Documentation:**
  - RES-APP-017 amended; RES-API-SRV-001..006 new; RES-API-SEC-001/002, -SEC-003, -GUI-002, -PY-001, -MCP-001, -PERF-001 and -SVC-001 amended;
  - ADR-000231 and ADR-000235, with an addendum to ADR-000216;
  - `AUTOMATION_ARCHITECTURE.md`, `AUTOMATION_DECISIONS.md`, `AUTOMATION_SECURITY.md`, `MCP_INTEGRATION.md`, `GRPC_CLIENT_GUIDE.md`, `PYTHON_AUTOMATION.md`, `AUTOMATION_AUDIT.md`, `ADDING_AUTOMATION_OPERATIONS.md`;
  - `BUILDING.md`, the dependency documentation: no C++ gRPC, and grpcio only for the gateway;
  - the help page `help/src/python/automation-server.md`;
  - `IMPLEMENTATION_STATUS.md`, the gap analysis, and the decision and requirement indexes.

## Resolution 2026-11-28

The owner answered the escalation: drop the C++ gRPC component, install nothing, and build the built-in automation server on one dispatch path (option B, extended by the owner's instructions; ADR-000235). The request resumed and Part VIII.2 is implemented as described above.

## Escalation 2026-11-28

**Reason:** Part VIII.2 requires `libgrpc++-dev` and `protobuf-compiler-grpc`.
They are not installed, and installing them needs administrator rights,
which the agent does not use.

**Evidence:** the `dpkg -s` output (not installed); `apt-cache policy`
(candidate 1.51.1-4.1build5).

**Options:**
- (A) The owner runs `sudo apt install libgrpc++-dev protobuf-compiler-grpc`.
  The request then resumes: build the C++ transport and test it against the
  Python client and the MCP tools.
- (B) The owner declines. The grpcio bridge remains the gRPC transport, and
  Part VIII.2 is closed as not planned.

## Traceability

REQ-CHAT-20261128-003 -> RES-APP-017 -> WORK-000028 -> evidence (pending)

## Transitions

- 2026-11-28T17:01:42.029801+00:00 created in active by agent-dev-20261126151713-76f632
- 2026-11-28T17:14:09.909199+00:00 active -> needs-review by agent-dev-20261126151713-76f632: Part VIII.2 needs the owner to install libgrpc++-dev and protobuf-compiler-grpc (administrator rights); Part VIII.1 (the flaky cancellation test) is fixed and verified; options A install / B decline in the Escalation section
- 2026-11-28T20:05:57.479897+00:00 needs-review -> active by agent-dev-20261126151713-76f632
- 2026-11-28T20:53:20.654505+00:00 active -> completed by agent-dev-20261126151713-76f632
