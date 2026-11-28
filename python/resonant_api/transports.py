"""How a Client reaches the application (REQ-CHAT-20261126-012; REQ-CHAT-20261128-003).

Every transport moves the same serialized resonant.v1 messages:

* ServerTransport: the built-in automation server of the application (the
  GUI's Tools > Automation Server, `resonant --automation-server`, or the
  headless host resonant-automation), over its Unix-domain socket or a
  loopback TCP port. It speaks the session protocol of
  proto/resonant/transport/v2/automation_session.proto: a Hello with the
  token, then calls multiplexed by request id. Unary calls borrow a session
  from a small pool, so the transport may be used from several threads. Each
  stream has a session of its own, and closing it early cancels it.
  (LocalTransport is the same class, under its earlier name.)
* GrpcTransport: a gRPC channel to the bridge (python3 -m resonant_api.bridge),
  an optional gateway that is itself a client of the server.
* InProcessTransport: the dispatcher inside this Python process, around a
  resonant.Project (the native module built with the automation API).

find_servers() lists the running servers from their discovery files.

A failed call raises ApiError with the structured resonant.v1.Error.
"""

from __future__ import annotations

import json
import os
import pathlib
import socket
import struct
import threading
from typing import Dict, Iterator, List, Optional, Tuple

from .contract import Contract

# gRPC status codes by number (the transports' common language).
STATUS_NAMES = {
    0: "OK", 1: "CANCELLED", 2: "UNKNOWN", 3: "INVALID_ARGUMENT", 4: "DEADLINE_EXCEEDED", 5: "NOT_FOUND",
    6: "ALREADY_EXISTS", 7: "PERMISSION_DENIED", 8: "RESOURCE_EXHAUSTED", 9: "FAILED_PRECONDITION",
    10: "ABORTED", 11: "OUT_OF_RANGE", 12: "UNIMPLEMENTED", 13: "INTERNAL", 14: "UNAVAILABLE",
    15: "DATA_LOSS", 16: "UNAUTHENTICATED",
}

ERROR_METADATA_KEY = "resonant-error-bin"
TOKEN_METADATA_KEY = "x-resonant-token"


class ApiError(Exception):
    """A refused or failed call, with the application's structured error."""

    def __init__(self, status: int, error=None, message: str = ""):
        self.status = status
        self.status_name = STATUS_NAMES.get(status, str(status))
        self.error = error
        if error is not None:
            from google.protobuf import descriptor  # noqa: F401  (the enum descriptor lives on the message)

            self.code = error.DESCRIPTOR.fields_by_name["code"].enum_type.values_by_number[error.code].name.replace("ERROR_CODE_", "")
            self.message = error.message
            self.violations = [(v.field, v.description) for v in error.violations]
            self.current_revision = error.current_revision
            self.retryable = error.retryable
            self.request_id = error.request_id
            self.resource_id = error.resource.id
        else:
            self.code = self.status_name
            self.message = message
            self.violations = []
            self.current_revision = 0
            self.retryable = status == 14
            self.request_id = ""
            self.resource_id = ""
        text = f"{self.code}: {self.message}"
        if self.violations:
            text += " (" + "; ".join(f"{f}: {d}" if f else d for f, d in self.violations) + ")"
        super().__init__(text)


def _error(contract: Contract, status: int, data: bytes, fallback: str = "") -> ApiError:
    if data:
        err = contract.new("resonant.v1.Error")
        err.ParseFromString(data)
        return ApiError(status, err)
    return ApiError(status, None, fallback or STATUS_NAMES.get(status, "error"))


TRANSPORT = "resonant.transport.v2"
PROTOCOL_VERSION = "2"


def _runtime_directory() -> pathlib.Path:
    runtime = os.environ.get("XDG_RUNTIME_DIR")
    if runtime:
        return pathlib.Path(runtime) / "resonant"
    import tempfile

    return pathlib.Path(tempfile.gettempdir()) / f"resonant-{os.getuid()}"


def default_socket_path() -> str:
    """The socket the application listens on by default (as Server::defaultSocketPath)."""
    return str(_runtime_directory() / "automation.sock")


def discovery_directory() -> str:
    """Where running servers write their discovery files (as Server::defaultDiscoveryDirectory)."""
    return str(_runtime_directory() / "servers")


def _alive(pid: int) -> bool:
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def find_servers(directory: Optional[str] = None) -> List[Dict]:
    """The running automation servers of this user, newest first: their discovery files
    (protocol, serverId, pid, host, socket, tcp, tokenFile, versions). Files of processes
    that have ended are skipped (the next server to start removes them)."""
    found = []
    root = pathlib.Path(directory or discovery_directory())
    if not root.is_dir():
        return found
    for path in root.glob("*.json"):
        try:
            info = json.loads(path.read_text())
        except (OSError, ValueError):
            continue
        if info.get("protocol") != TRANSPORT or not _alive(int(info.get("pid", 0))):
            continue
        info["discoveryFile"] = str(path)
        info["_mtime"] = path.stat().st_mtime
        found.append(info)
    found.sort(key=lambda i: i["_mtime"], reverse=True)
    for info in found:
        info.pop("_mtime", None)
    return found


def read_token(socket_path: Optional[str] = None, token_file: Optional[str] = None) -> str:
    """The access token: RESONANT_AUTOMATION_TOKEN, else the token file (beside the socket by default)."""
    env = os.environ.get("RESONANT_AUTOMATION_TOKEN")
    if env:
        return env.strip()
    path = pathlib.Path(token_file) if token_file else pathlib.Path(socket_path or default_socket_path()).parent / "automation.token"
    return path.read_text().strip()


class ProtocolRefusal(ApiError):
    """The server refused the session (a protocol error such as protocol.unauthenticated)."""

    def __init__(self, code: str, message: str):
        super().__init__(16 if code == "protocol.unauthenticated" else 14, None, f"{code}: {message}")
        self.protocol_code = code


class _Session:
    """One connection to the server, its Hello done."""

    MAX_FRAME = 256 << 20

    def __init__(self, transport: "ServerTransport", timeout: Optional[float]):
        self.contract = transport.contract
        if transport.tcp:
            host, _, port = transport.tcp.rpartition(":")
            host = host.strip("[]")
            try:
                self.sock = socket.create_connection((host, int(port)), timeout=timeout)
            except OSError as e:
                raise ApiError(14, None, f"the application is not reachable at {transport.tcp} ({e.strerror or e})") from None
            self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        else:
            self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            self.sock.settimeout(timeout)
            try:
                self.sock.connect(transport.socket_path)
            except OSError as e:
                self.sock.close()
                raise ApiError(14, None, f"the application is not reachable at its socket ({e.strerror})") from None
        self.next_id = 1
        hello = self.contract.new(f"{TRANSPORT}.ClientFrame")
        hello.hello.versions.append(PROTOCOL_VERSION)
        hello.hello.token = transport.token
        hello.hello.client_name = transport.client_name
        hello.hello.client_kind = self.contract.enum_value(f"{TRANSPORT}.ClientKind", transport.client_kind)
        try:
            self.send(hello)
            reply = self.read()  # raises ProtocolRefusal when the server refuses the session
        except (OSError, ApiError):
            self.close()
            raise
        if reply.WhichOneof("kind") != "hello":
            self.close()
            raise ApiError(14, None, "the server did not answer the Hello")
        self.hello = reply.hello

    def send(self, frame):
        data = frame.SerializeToString()
        self.sock.sendall(struct.pack("<I", len(data)) + data)

    def _read_exact(self, n: int) -> bytes:
        chunks, got = [], 0
        while got < n:
            chunk = self.sock.recv(min(n - got, 1 << 20))
            if not chunk:
                raise ApiError(14, None, "the application closed the connection")
            chunks.append(chunk)
            got += len(chunk)
        return b"".join(chunks)

    def read(self):
        (size,) = struct.unpack("<I", self._read_exact(4))
        if size > self.MAX_FRAME:
            raise ApiError(8, None, "a frame from the server is too large")
        frame = self.contract.new(f"{TRANSPORT}.ServerFrame")
        frame.ParseFromString(self._read_exact(size))
        if frame.WhichOneof("kind") == "protocol_error":
            raise ProtocolRefusal(frame.protocol_error.code, frame.protocol_error.message)
        return frame

    def call(self, method: str, payload: bytes) -> int:
        rid = self.next_id
        self.next_id += 1
        frame = self.contract.new(f"{TRANSPORT}.ClientFrame")
        frame.request_id = rid
        frame.call.method = method
        frame.call.payload = payload
        self.send(frame)
        return rid

    def cancel(self, rid: int):
        frame = self.contract.new(f"{TRANSPORT}.ClientFrame")
        frame.request_id = rid
        frame.cancel.SetInParent()
        self.send(frame)

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


class ServerTransport:
    """The application's built-in automation server (Unix-domain socket or loopback TCP)."""

    POOL = 4  # idle sessions kept for unary calls

    def __init__(self, contract: Contract, socket_path: Optional[str] = None, token: Optional[str] = None, timeout: Optional[float] = 120.0,
                 tcp: Optional[str] = None, token_file: Optional[str] = None, client_name: str = "resonant_api client",
                 client_kind: str = "CLIENT_KIND_TOOL"):
        self.contract = contract
        self.tcp = tcp
        self.socket_path = None if tcp else (socket_path or default_socket_path())
        self.token = token if token is not None else read_token(socket_path, token_file)
        self.timeout = timeout
        self.client_name = client_name
        self.client_kind = client_kind
        self._idle: List[_Session] = []
        self._lock = threading.Lock()
        self.hello = None

    def _take(self) -> _Session:
        with self._lock:
            if self._idle:
                return self._idle.pop()
        s = _Session(self, self.timeout)
        self.hello = self.hello or s.hello
        return s

    def _give(self, s: _Session):
        with self._lock:
            if len(self._idle) < self.POOL:
                self._idle.append(s)
                return
        s.close()

    def raw_unary(self, method: str, payload: bytes) -> Tuple[int, bytes, bytes]:
        s = self._take()
        try:
            rid = s.call(method, payload)
            while True:
                frame = s.read()
                if frame.request_id == rid and frame.WhichOneof("kind") == "reply":
                    break
        except (OSError, ApiError) as e:
            s.close()
            if isinstance(e, ApiError):
                raise
            raise ApiError(14, None, f"the connection to the application failed ({e})") from None
        self._give(s)
        return frame.reply.status, frame.reply.payload, frame.reply.error

    def unary(self, method: str, payload: bytes) -> bytes:
        status, data, error = self.raw_unary(method, payload)
        if status != 0:
            raise _error(self.contract, status, error)
        return data

    def raw_stream(self, method: str, payload: bytes, timeout: Optional[float] = None):
        """Yields (True, item) per item, then (False, (status, error)). Closing it early cancels the stream."""
        s = _Session(self, self.timeout)
        s.sock.settimeout(timeout)
        finished = False
        try:
            rid = s.call(method, payload)
            while True:
                frame = s.read()
                if frame.request_id != rid:
                    continue
                kind = frame.WhichOneof("kind")
                if kind == "item":
                    yield True, frame.item.payload
                elif kind == "reply":
                    finished = True
                    yield False, (frame.reply.status, frame.reply.error)
                    return
        finally:
            if not finished:
                try:
                    s.cancel(rid)
                except (OSError, UnboundLocalError):
                    pass
            s.close()

    def stream(self, method: str, payload: bytes, timeout: Optional[float] = None) -> Iterator[bytes]:
        for is_item, value in self.raw_stream(method, payload, timeout):
            if is_item:
                yield value
            else:
                status, error = value
                if status != 0:
                    raise _error(self.contract, status, error)

    def discover(self):
        """The server's Discovery: its methods, what its policy allows, its limits."""
        s = self._take()
        try:
            frame = self.contract.new(f"{TRANSPORT}.ClientFrame")
            frame.request_id = 0
            frame.discover.SetInParent()
            s.send(frame)
            while True:
                reply = s.read()
                if reply.WhichOneof("kind") == "discovery":
                    break
        except (OSError, ApiError):
            s.close()
            raise
        self._give(s)
        return reply.discovery

    def close(self):
        with self._lock:
            idle, self._idle = self._idle, []
        for s in idle:
            s.close()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()


# The earlier name of the server's transport.
LocalTransport = ServerTransport


class GrpcTransport:
    """A gRPC channel to the bridge. Messages travel as bytes (the bridge relays them)."""

    def __init__(self, contract: Contract, target: str, token: str, timeout: Optional[float] = 120.0, channel=None):
        import grpc

        self._grpc = grpc
        self.contract = contract
        self.target = target
        self.token = token
        self.timeout = timeout
        self.channel = channel or grpc.insecure_channel(target)
        self._metadata = ((TOKEN_METADATA_KEY, token),)

    def _raise(self, e) -> ApiError:
        data = b""
        try:
            for key, value in e.trailing_metadata() or ():
                if key == ERROR_METADATA_KEY:
                    data = value
        except Exception:
            pass
        code = e.code().value[0] if e.code() is not None else 2
        return _error(self.contract, code, data, e.details() or "")

    def unary(self, method: str, payload: bytes) -> bytes:
        call = self.channel.unary_unary(method)
        try:
            return call(payload, metadata=self._metadata, timeout=self.timeout)
        except self._grpc.RpcError as e:
            raise self._raise(e) from None

    def stream(self, method: str, payload: bytes, timeout: Optional[float] = None) -> Iterator[bytes]:
        call = self.channel.unary_stream(method)
        responses = call(payload, metadata=self._metadata, timeout=timeout)
        try:
            for item in responses:
                yield item
        except self._grpc.RpcError as e:
            raise self._raise(e) from None
        finally:
            responses.cancel()

    def close(self):
        self.channel.close()


class InProcessTransport:
    """The dispatcher in this process, around a resonant.Project (same contract, no socket)."""

    def __init__(self, contract: Contract, project):
        from resonant._native import native  # the native module of the resonant package

        if not hasattr(native, "AutomationSession"):
            raise RuntimeError("this build of the Python module has no automation API (built without protobuf)")
        self.contract = contract
        self.project = project
        self.native = native.AutomationSession(project)

    def unary(self, method: str, payload: bytes) -> bytes:
        status, data, error = self.native.call(method, payload)
        if status != 0:
            raise _error(self.contract, status, error)
        return data

    def stream(self, method: str, payload: bytes, timeout: Optional[float] = None) -> Iterator[bytes]:
        status, items, error = self.native.stream(method, payload)
        yield from items
        if status != 0:
            raise _error(self.contract, status, error)

    def close(self):
        self.native = None
