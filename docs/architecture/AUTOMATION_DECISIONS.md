# Automation Decisions

A reading guide to the choices behind the automation API. The records of the
decisions are [ADR-000216](../decisions/ADR-000216-automation-api.md) and
[ADR-000235](../decisions/ADR-000235-built-in-automation-server.md) (the
built-in automation server). This page explains each choice with its
alternatives.

| Question | Chosen | Alternatives considered | Why |
|---|---|---|---|
| Where do operations live? | Qt-free services in `src/core/services` | keep them in `DocumentController`; a new library | the GUI, Python, gRPC and MCP must share one implementation; the core is already Qt-free and tested without a display |
| How are changes counted? | listeners on the scene and the undo history | count only service calls | GUI commands, undo, redo and Python edits must advance revisions and produce events too |
| What is the contract? | proto3 in `proto/resonant/v1`, generated at build time | hand-written JSON over HTTP; FlatBuffers | the request asks for Protocol Buffers; typed, versioned, streaming, generated docs |
| Who sees generated types? | only `src/automation_api` | services returning messages | domains and services stay independent of the transport (layering rule) |
| How do programs reach a running application? | its built-in automation server: sessions opened by a Hello with the token, calls and streams multiplexed by request id, discovery of the methods (ADR-000235, after RF_IQ_Analyst's pattern) | one call per connection (the earlier local endpoint); C++ gRPC in the application | one protocol and one dispatch path for every client; streams and calls share a session; nothing new to install |
| How is gRPC served? | the grpcio bridge, an optional gateway that is a client of the server | libgrpc++ in the application | the owner dropped the C++ gRPC component (2026-11-28) and the system packages are not installed; the bridge needs only `grpcio` and has no path of its own |
| How does the application listen? | a Unix-domain socket (same user, a token); a loopback TCP port when asked | TCP on any address | file permissions and peer credentials limit the socket to the user; TCP is unencrypted, so loopback only, and the token is required at the Hello |
| How do tools find a running application? | a discovery file per server (0600, no token), pruned when its process has ended | a fixed socket path only | several applications and hosts may run at once; MCP and scripts connect without being told the socket |
| A command line? | `resonant-automation call METHOD [JSON]` through the same Dispatcher (JSON from the descriptors) | separate command implementations | no second implementation of any operation; every method is reachable from a shell |
| Which thread runs a call? | the owner's (GUI thread / host lock) | a thread per call with locks in the services | the project and its history are single-threaded; a remote change is then exactly a GUI change |
| Transactions? | staged on a copy, committed as one undo step, refused on a moved base | locks; undo-based rollback of anything | honest scope: project changes only, no claim of rolling back files, jobs or hardware |
| Large results? | summaries, chunked slices with a stride and a limit, point samples | whole fields in one message | bounded memory on both sides; gRPC message limits |
| Compatibility? | a project tool against a recorded baseline | Buf | Buf is not installed; the tool checks what matters (removals, renumbering, type, cardinality, name, streaming) |
| Python? | build messages from the descriptor set | commit generated `_pb2.py` | nothing generated is committed; one schema source |
| MCP? | an adapter deriving tools from the contract, by permission level | hand-written tools | the same validation, permissions and audit as any client; tools follow the contract |
| Permissions by default? | read, modify, execute for remote sessions; files and admin only when the host allows them | everything; read only | useful by default, file access only within one directory, administration explicit |
