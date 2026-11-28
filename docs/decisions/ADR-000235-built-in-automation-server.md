# ADR-000235: The built-in automation server; the C++ gRPC transport is dropped

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-003 (Prompt 27, Part VIII.2), resumed with the owner's decision
**Requirements:** `docs/requirements/automation_api.md` RES-API-SRV-001..006; RES-API-SEC-001, -SEC-002, -GUI-002, -PY-001, -MCP-001 and -PERF-001 amended
**Amends:**
- ADR-000216, decision 4: the local endpoint and the plan for a later C++ gRPC server;
- ADR-000231, Part VIII.2: the C++ transport left waiting for the system packages.

## Context

ADR-000216 put a Unix-domain socket endpoint in the application, one call per
connection. gRPC was a separate Python bridge (grpcio) in front of that
endpoint, and a C++ gRPC server was to replace the bridge later. Part VIII.2 of
Prompt 27 asked to build that C++ transport. It needs `libgrpc++-dev` and
`protobuf-compiler-grpc`, which are not installed, so REQ-CHAT-20261128-003
was parked for the owner.

**The owner's decision (2026-11-28):**
1. The C++ gRPC component is dropped from REQ-003.
2. `libgrpc++-dev` and `protobuf-compiler-grpc` are not installed.
3. The decision is recorded in an ADR and in the dependency documentation.
4. A built-in automation server follows the RF_IQ_Analyst architectural
   pattern.
5. One service and dispatch path serves the desktop, the command line, MCP
   and any future remote gateway.
6. The tests and the completion criteria validate the built-in server rather
   than gRPC.

**The RF_IQ_Analyst pattern** (read from its code and records; that
repository is not changed):
- **A server built into the application.** The desktop application starts it
  at start-up, and the command-line host serves the same server.
- **One protocol.** A length-prefixed protobuf frame on a Unix-domain socket
  or a loopback TCP port.
- **Sessions that begin with a Hello.** Requests are multiplexed by id, and
  events arrive on the connection that subscribed to them.
- **Discovery of the operations,** and a discovery file through which local
  tools find the running server.
- **A single dispatch funnel** that every caller reaches: socket clients,
  in-process callers, the command line, AI tools and the web gateway.
- **Bridges that are clients of the server,** never a second control path.
  MCP is one.
- **Tests on a real socket:** framing, lifecycle, invalid frames, and the
  truthfulness of the operation catalogue.

**What is not copied:** the gaps that study found in RF_IQ_Analyst's
implementation:
- the Hello is not enforced, and every connection reports the same session
  id;
- a cancel only marks the operation record;
- subscriptions leak when a client disconnects;
- send queues are unbounded;
- the command-line server does not check that TCP is loopback;
- the local socket has no authentication beyond file permissions.

## Decision

1. **No C++ gRPC.** The application does not link gRPC, and no build needs
   `libgrpc++` or `grpc_cpp_plugin`. The contract stays proto3 (`resonant.v1`).
   The grpcio bridge remains, as an optional gateway that is itself a client
   of the server.

2. **The built-in automation server** (`automation_api::Server`,
   `src/automation_api/Server.{h,cpp}`) replaces the one-call-per-connection
   `LocalEndpoint`. The GUI (`AutomationServer`) and the headless host
   (`resonant-automation`) run it on their own project.
   - **Endpoints:** a Unix-domain socket (directory 0700, socket 0600,
     same-user peers through SO_PEERCRED). Optionally also a TCP port on
     127.0.0.1, ::1 or localhost; any other address is refused, because the
     channel is not encrypted.
   - **Session protocol** (`proto/resonant/transport/v2/automation_session.proto`,
     internal, not part of the public contract): 4-byte little-endian length
     frames.
     - The client's Hello carries the protocol version ("2"), the token
       (compared in constant time) and its kind: tool, MCP or gRPC gateway.
       Nothing is accepted before it.
     - The server's HelloReply gives its id, the connection id, the API
       revision, the application version and the host (gui or headless).
     - Calls carry a client-chosen request id. Up to 16 may be in flight per
       connection; more are refused with RESOURCE_EXHAUSTED, not queued.
     - A streaming call's items and final reply carry its id, so events reach
       the connection that subscribed. `Cancel` ends a stream with
       CANCELLED.
     - `Discover` lists every method with its permission, whether it mutates,
       is idempotent or streams, and whether this server's policy allows it.
     - Protocol violations (no Hello, a bad token or version, an invalid or
       oversized frame, a second Hello, a request id of 0, a duplicate id in
       flight) end the session with a `ProtocolError` code.
   - **Bounds:** frames up to 64 MiB, 64 connections, 16 calls in flight per
     connection, and 10 s for the Hello. Sockets are close-on-exec.
   - **Discovery file:** while running, the server writes `<serverId>.json`
     (0600) into `$XDG_RUNTIME_DIR/resonant/servers`. It names the
     protocol, server id, process, host, socket, TCP address, token file and
     versions, but never the token. Files of processes that have ended are
     pruned when a server starts.
   - **Stopping:** stop ends every connection and stream and waits for calls
     in progress, letting the GUI's thread run them meanwhile. It then
     removes the socket and the discovery file.

3. **One dispatch path.** `Dispatcher` is the only way to the application
   services for every caller:
   - the GUI's remote calls, run on the user-interface thread;
   - the headless host, behind its lock;
   - the native module's in-process `AutomationSession`;
   - the command line;
   - the Python client and the MCP adapter, over the server;
   - the gRPC bridge, over the server.

   A future remote gateway is a client of the server too, with its own
   client kind. It translates its protocol into calls and has no path of its
   own.

4. **The command line** (`resonant-automation call METHOD [JSON]`, `methods`).
   - It makes one call in process through the same Dispatcher, converting
     the proto3 JSON mapping of the method's request and response with the
     generated descriptors (`JsonCall`). It acts as the application on its
     own project, as a Python project does.
   - `--project FILE [--save]` names the project and saves it back.
   - Streaming methods print one JSON line per message, ended by
     `--max-items` or `--timeout`.
   - `serve` (the default) runs the server, with `--tcp HOST:PORT`,
     `--no-socket`, `--discovery-dir DIR` and `--no-discovery`.

5. **The desktop application:** `resonant --automation-server
   [--automation-tcp 127.0.0.1:PORT]` starts the server when the window
   opens. The server is otherwise off until Tools > Automation Server starts
   it, where the dialog now also offers the loopback TCP port. It prints the
   socket, TCP address, token file and discovery file as one JSON line.
   - **SIGINT or SIGTERM** ends the event loop with status 128 + signal. The
     window's teardown then stops the server, which removes its socket,
     token file and discovery file.
   - **No prompt:** `exit()` is used rather than `quit()`, which would ask
     the windows to close and so prompt for unsaved changes when nobody may
     be there. Unsaved changes are not saved, as before, when the signal
     ended the process outright.
   - **A second signal** ends the process at once.

6. **Attribution.** Two values are added to `resonant.v1.SourceInterface` (a
   compatible addition within v1):
   - `SOURCE_INTERFACE_REMOTE` for the server's clients;
   - `SOURCE_INTERFACE_CLI` for the command line.

   `SOURCE_INTERFACE_GRPC` now means the gRPC gateway's clients; before, it
   labelled every socket client. `services::isRemote` replaces the three
   copies of the remote test.

7. **The Python client** (`resonant_api`):
   - `ServerTransport` (still also called `LocalTransport`) speaks the
     session protocol over the socket or TCP, borrowing pooled sessions for
     unary calls (thread-safe for the bridge). A stream gets its own
     session, which a Cancel closes early.
   - `connect(tcp=...)`; with no endpoint, `connect()` uses the newest
     server from `find_servers()`.
   - `ProtocolRefusal` carries the server's protocol code.
   - The MCP adapter connects as an MCP client (`--socket`, `--tcp`, or
     discovery); the bridge connects as the gRPC gateway.

## Consequences

- **Tests:**
  - C++ `AutomationServer.*` (7) covers: refusals at the Hello; multiplexed
    calls and streams on one connection, cancellation, too many in flight
    and a duplicate id; invalid and oversized frames; loopback-only TCP;
    discovery against the dispatcher and the discovery file (0600, pruned,
    removed); stopping with a stream open; the command line's JSON calls on
    the same dispatcher.
  - The GUI's `AutomationServerTest.*` (4) uses the session protocol,
    including a TCP client of the window.
  - Python `AutomationApiTests` runs over the server's socket and TCP port.
    The gRPC gateway is checked when grpcio is installed.
  - The desktop application itself is checked too. It runs under a virtual
    display with a private runtime directory and serves its server over TCP.
    It is found through its discovery file, applies a change, and ends on
    SIGTERM with nothing left behind.
  - The verification of RES-API-SEC-002 moves from "over gRPC" to the
    server.
- **Removed:** the one-call-per-connection frames
  (`resonant.transport.v1.LocalRequest/LocalResponse`) and `LocalEndpoint`.
  The frames were internal, and every in-repository client moved to v2.
- **Limits:**
  - a unary call in progress cannot be cancelled (WaitForJob waits at most
    its own timeout);
  - the TCP channel is unencrypted, hence loopback only;
  - the token is the only credential for TCP peers (no peer credentials
    there);
  - this is not a sandbox (RES-API-SEC-004).
