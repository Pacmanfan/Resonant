// A C++ client of the built-in automation server (REQ-CHAT-20261128-003,
// ADR-000235): opens a session over the Unix-domain socket or a loopback TCP
// port and makes calls. Used by the tests and available to C++ tools. Python
// programs use resonant_api, which speaks the same protocol.
//
// One client is one connection, and it is not thread-safe: calls are made one
// at a time, and frames of other requests that arrive meanwhile are kept for
// receive(). The raw frame access (send, receive) is for protocol tests, and
// for programs that keep several calls in flight.
#pragma once

#include "Dispatcher.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resonant::transport::v2 {
class ClientFrame;
class ServerFrame;
}  // namespace resonant::transport::v2

namespace resonant::automation_api {

struct HelloInfo {
    std::string version, serverId, connectionId, apiRevision, applicationVersion, host;
};

struct ProtocolFailure {
    std::string code, message;  // e.g. protocol.unauthenticated
};

class Client {
public:
    enum class Kind { Tool, Mcp, GrpcGateway };

    Client();
    ~Client();
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    // Connects and opens the session. Returns an error message (a refused Hello gives the server's
    // code and message), or empty.
    std::string connectUnix(const std::string& socketPath, const std::string& token, const std::string& clientName = "resonant C++ client",
                            Kind kind = Kind::Tool);
    std::string connectTcp(const std::string& address, const std::string& token, const std::string& clientName = "resonant C++ client",
                           Kind kind = Kind::Tool);
    // Only connects (no Hello): for protocol tests.
    std::string connectUnixRaw(const std::string& socketPath);
    void close();
    bool connected() const { return fd_ >= 0; }
    const HelloInfo& hello() const { return hello_; }
    const std::optional<ProtocolFailure>& protocolFailure() const { return failure_; }

    // A unary call; waits for its reply. A lost connection gives status 14 (UNAVAILABLE).
    Reply call(const std::string& method, const std::string& payload);
    // A streaming call: `onItem` receives each message; returning false cancels the stream. Returns the final reply.
    Reply stream(const std::string& method, const std::string& payload, const std::function<bool(const std::string&)>& onItem);
    // The methods this server offers: (method, allowed by its policy).
    std::vector<std::pair<std::string, bool>> discover();

    // Raw frames.
    std::uint64_t nextRequestId() { return nextId_++; }
    bool send(const transport::v2::ClientFrame& frame);
    bool sendBytes(const std::string& frameBody);  // writes the length prefix and these bytes as they are
    bool sendRaw(const std::string& bytes);        // writes these bytes only (no length prefix)
    // The next frame from the server (a kept one first); nullopt on timeout or a closed connection.
    std::unique_ptr<transport::v2::ServerFrame> receive(int timeoutMs = 30000);
    // Whether the server closes the connection within the timeout (frames still arriving are discarded).
    bool closedByServer(int timeoutMs = 2000);

private:
    std::string openSession(const std::string& token, const std::string& clientName, Kind kind);
    std::unique_ptr<transport::v2::ServerFrame> receiveFor(std::uint64_t id, int timeoutMs);
    std::unique_ptr<transport::v2::ServerFrame> readFrame(int timeoutMs);  // from the socket

    int fd_ = -1;
    std::uint64_t nextId_ = 1;
    HelloInfo hello_;
    std::optional<ProtocolFailure> failure_;
    std::deque<std::unique_ptr<transport::v2::ServerFrame>> kept_;
};

}  // namespace resonant::automation_api
