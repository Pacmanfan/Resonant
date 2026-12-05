# Automation Architecture

How programs, scripts and AI assistants drive Resonant (REQ-CHAT-20261126-012,
ADR-000216; the built-in automation server: REQ-CHAT-20261128-003, ADR-000235;
requirements `RES-API-*` in [automation_api.md](../requirements/automation_api.md)). For the workflow
engine itself see [the workflow architecture](../automation/AUTOMATION_ARCHITECTURE.md).

## Layers

```text
  GUI (DocumentController,   Python in      Python client   MCP assistant   gRPC clients     command line
       panels)               process        (resonant_api)  (resonant_api   (any language)   (resonant-automation
        |                      |                  |           .mcp)              |             call)
        |  direct calls        | AutomationSession|              |               v                |
        |                      | (native module)  |              |     resonant_api.bridge        |
        |                      |                  |   session protocol v2  (an optional         |
        |                      |                  v              v          gateway)            |
        |                      |        built-in automation server (automation_api::Server) <---+ (no: in process)
        |                      |         Unix-domain socket | loopback TCP | Hello + token |     |
        |                      |         calls and streams multiplexed | Discover | Cancel  |     |
        |                      v                  v                                             v
        |            src/automation_api: Dispatcher  (decode, call, encode: the only user of generated protobuf types)
        v                                  v
  src/core/services: ProjectService, SceneService, GeometryService, MaterialService, EmitterService,
                     ArrayService, SimulationService, JobService, ResultService, OptimizationService,
                     WorkflowService, TransactionService, ApplicationService
                     Session: revisions, events (EventBus), sessions, audit, idempotency, jobs, results
        v
  domains and infrastructure: scene, commands, materials, acoustics, optimization, automation, ...
```

There is one dispatch path. Every caller from outside the GUI reaches the
services through the `Dispatcher`:
- the server's clients: the Python client, MCP and the gRPC gateway;
- the native module, in process;
- the command line, in process (`JsonCall`).

A future remote gateway is another client of the server, with its own client
kind; it never calls the services itself.

Rules (checked by `tools/check_layering.py`): the services include no Qt,
protobuf or gRPC header; nothing outside `src/core/services` includes them;
`src/automation_api` and `src/automation_host` include no Qt.

## The session

`services::Session` belongs to a **project host** (`ProjectHost`: project,
undo history, jobs, file path, replacing the project). Hosts: the GUI's
`DocumentController` (through `DocumentHost`), `OwnedProjectHost` (the
headless host `resonant-automation`, tests), and the native module's
`AutomationSession` (a Python project).

- **Mutations** go through `Session::mutate`: authorize, replay an idempotency key, check expected revisions, build the command (on a copy for a dry run), push it, record the audit. A call that changes nothing adds no undo step.
- **Revisions** are counted by listeners on the scene and the history: every committed change advances the project revision by one, including the GUI's own commands, undo, redo and direct Python edits; objects record their last revision.
- **Events** are published to the `EventBus` (thread-safe, 10 000 retained, global sequence) by the same listeners, attributed to the call being executed. Its listeners are called on the publishing thread, several threads may publish at once, and `unsubscribe()` returns only when no other thread is still calling the listener, so its owner may then be destroyed; a listener may unsubscribe itself from inside its call (ADR-000333, as for job listeners in ADR-000295; the logger's sinks follow the same rule).
- **Jobs** started by services are tracked; when they end, their results are registered on the owner's thread (`collectFinishedJobs`).

## Threads

Calls run on the session's owner thread:
- the GUI's `AutomationServer` marshals each call to the user-interface
  thread (`BlockingQueuedConnection`);
- the headless host serializes calls with a lock and collects finished jobs
  every 50 ms.

The server reads each connection on a thread of its own and runs each call
on a worker thread, up to 16 in flight per connection. Frames are written one
at a time per connection. Streams (`SubscribeEvents`, `ReadFieldSlice`) wait
on their worker and visit the owner only to read. Stopping the server ends
the streams and keeps the owner's events flowing until every connection has
ended.

## The contract and its build

`proto/resonant/v1` (17 files of services and their messages, plus common
types) is compiled by protoc at build time: C++ messages for the adapter and
a descriptor set with comments for Python, documentation and compatibility.
qmake: `protobuf.pri` (`RESONANT_AUTOMATION_API`), CMake:
`RESONANT_WITH_AUTOMATION_API`. Without protoc and libprotobuf the
application builds without the API. `proto/resonant/transport/v2/automation_session.proto`
is the built-in server's session protocol, not part of the public contract.

## Transports

- **The built-in automation server** (`automation_api::Server`): the
  application's way in from outside its process, in the GUI and in
  `resonant-automation`.
  - **Endpoints:** a Unix-domain socket, and a loopback TCP port when asked.
  - **Sessions:** a connection is one session. The client's Hello (protocol
    version "2", the token, its kind) comes first. Then 4-byte
    little-endian length frames of `ClientFrame` / `ServerFrame` carry calls
    multiplexed by request id: stream items, final replies, `Cancel` and
    `Discover`.
  - **Discovery file:** each server writes one (0600) into
    `$XDG_RUNTIME_DIR/resonant/servers`; `resonant_api.find_servers()` reads
    them.
  - See [the security document](../security/AUTOMATION_SECURITY.md).
- **The command line:** `resonant-automation call METHOD [JSON]` and
  `methods`, in process through the same Dispatcher. JSON is converted with
  the generated descriptors.
- **gRPC** (`python3 -m resonant_api.bridge`): an optional gateway and a
  client of the server.
  - Its grpcio generic handlers relay each method's bytes.
  - Server streaming carries events and slices.
  - Errors come back as a gRPC status plus `resonant-error-bin`.
- **In process:** `resonant_api.connect(project=...)` uses the native
  module's dispatcher.

### No C++ gRPC (ADR-000235)

A C++ gRPC server in the application was planned. The owner dropped it on
2026-11-28, and the system packages it would need (`libgrpc++-dev`,
`protobuf-compiler-grpc`) are not installed and are not a dependency of any
build. The built-in server serves every client directly. The gRPC bridge
remains for programs that want a gRPC channel: it needs only the `grpcio`
Python package and has no path of its own to the application.

## Where the GUI uses the services

`DocumentController` creates primitives, renames, moves, shows and hides,
reparents, edits geometry parameters, assigns materials, replaces the
material library, deletes, duplicates, undoes, redoes and saves through the
services; `AcousticController` starts field runs through `SimulationService`.
Panels that set a whole component state push one command; the session counts
it like any other change.
