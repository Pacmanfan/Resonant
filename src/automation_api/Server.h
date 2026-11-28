// The built-in automation server (REQ-CHAT-20261128-003, ADR-000235): the one
// way into a running Resonant from outside its process. The desktop
// application and the headless host resonant-automation both run it on their
// own project. Every call it accepts goes to the Dispatcher, the single
// funnel to the application services that the GUI's own automation, the
// in-process Python dispatch and the command line (JsonCall) share. MCP and
// the gRPC bridge are its clients; they have no path of their own.
//
// Endpoints:
// - a Unix-domain socket in a directory private to the user (0700, socket
//   0600), whose peers must run as the same user (SO_PEERCRED);
// - optionally, a TCP port on a loopback address (127.0.0.1, ::1 or
//   localhost). Any other address is refused: the channel is not encrypted.
//
// Protocol (proto/resonant/transport/v2/automation_session.proto):
// - one session per connection, opened by a Hello that carries the token
//   (compared in constant time) and the protocol version; nothing is
//   accepted before it;
// - calls are multiplexed by request id: up to kMaxInFlight per connection;
// - a streaming call's items arrive on the connection that made it, and
//   Cancel ends it;
// - Discover lists the methods this server offers and what its policy
//   allows.
//
// Bounds: frames, connections, calls in flight per connection, and the
// time allowed for the Hello.
//
// Discovery: while running, the server writes a 0600 JSON file naming its
// endpoints, token file, process and versions into a private directory. Local
// tools find running servers through these files; files of processes that no
// longer run are pruned at start.
//
// Not a sandbox: whoever holds the token acts with the permissions of the
// sessions it opens, within the policy.
#pragma once

#include "Dispatcher.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace resonant::automation_api {

class Server {
public:
    struct Options {
        std::string socketPath;          // the Unix-domain socket; empty: none
        std::string tcpAddress;          // "127.0.0.1:0" (any free port), "[::1]:8790", "localhost:9000"; empty: none
        std::string token;               // at least 16 characters (newToken() gives 64)
        std::string host = "headless";   // "gui" or "headless": reported to clients
        std::string tokenFile;           // named in the discovery file (the host writes it)
        std::string discoveryDirectory;  // where the discovery file goes; empty: no discovery file
    };

    explicit Server(Dispatcher& dispatcher);
    ~Server();
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    // Starts listening. Returns an error message, or empty.
    std::string start(const Options& options);
    // Stops listening, ends every connection and waits for them. `whileWaiting` runs repeatedly
    // meanwhile: a host whose executor marshals calls to its own thread (the GUI) processes them there.
    void stop(const std::function<void()>& whileWaiting = {});

    bool running() const { return running_; }
    const std::string& socketPath() const { return socketPath_; }
    const std::string& tcpAddress() const { return tcpAddress_; }  // the bound address and port; empty without TCP
    const std::string& discoveryFile() const { return discoveryFile_; }
    const std::string& serverId() const { return serverId_; }
    int activeConnections() const { return active_.load(); }

    static constexpr const char* kProtocolVersion = "2";
    static constexpr std::size_t kMaxFrameBytes = 64u << 20;  // the largest frame a client may send
    static constexpr int kMaxConnections = 64;
    static constexpr int kMaxInFlight = 16;                    // calls in flight per connection
    static constexpr int kHelloTimeoutMs = 10000;

    // A random token (hex, 256 bits) from the system's random source.
    static std::string newToken();
    // $XDG_RUNTIME_DIR/resonant/automation.sock, else a per-user folder in the temp directory.
    static std::string defaultSocketPath();
    // $XDG_RUNTIME_DIR/resonant/servers, else the per-user temp folder's servers/.
    static std::string defaultDiscoveryDirectory();
    // Whether a host name or address is a loopback one the server may listen on.
    static bool isLoopback(const std::string& host);

private:
    struct Connection;
    void acceptLoop();
    void accept(int listenFd, bool unixSocket);
    void serve(const std::shared_ptr<Connection>& c);
    void reap();
    std::string listenTcp(const std::string& address);
    std::string writeDiscoveryFile(const Options& options);

    Dispatcher& dispatcher_;
    std::string socketPath_, tcpAddress_, token_, host_, serverId_, discoveryFile_;
    int unixFd_ = -1, tcpFd_ = -1;
    std::atomic<bool> running_{false}, stop_{false};
    std::atomic<int> active_{0};
    std::atomic<std::uint64_t> nextConnection_{1};
    std::thread acceptor_;
    std::mutex mutex_;
    struct Worker {
        std::thread thread;
        std::shared_ptr<std::atomic<bool>> done;
    };
    std::list<Worker> workers_;
    std::list<std::shared_ptr<Connection>> connections_;
};

}  // namespace resonant::automation_api
