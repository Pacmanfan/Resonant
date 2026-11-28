"""resonant_api: the Resonant automation API for Python (REQ-CHAT-20261126-012, REQ-CHAT-20261128-003).

A client of the resonant.v1 protobuf contract over the application's built-in
automation server (its Unix-domain socket or a loopback TCP port), in process,
or through the optional gRPC bridge; plus that bridge and the MCP adapter,
which are both clients of the server. It needs only the `protobuf` package
(and `grpcio` for the bridge); message classes come from the contract's
descriptor set.

    from resonant_api import connect
    with connect(client_name="my script") as api:
        print(api.ProjectService.GetProject().project.name)

See docs/reference/GRPC_CLIENT_GUIDE.md and docs/reference/PYTHON_AUTOMATION.md.
"""

from .client import Client, connect, to_dict
from .contract import Contract, Method, load_contract
from .transports import (ApiError, GrpcTransport, InProcessTransport, LocalTransport, ProtocolRefusal, ServerTransport, default_socket_path,
                         discovery_directory, find_servers, read_token)

__all__ = [
    "ApiError", "Client", "Contract", "GrpcTransport", "InProcessTransport", "LocalTransport", "Method", "ProtocolRefusal",
    "ServerTransport", "connect", "default_socket_path", "discovery_directory", "find_servers", "load_contract", "read_token", "to_dict",
]
