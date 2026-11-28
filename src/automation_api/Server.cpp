#include "Server.h"

#include "HandlerSupport.h"
#include "foundation/Version.h"
#include "resonant/transport/v2/automation_session.pb.h"

#include <nlohmann/json.hpp>

#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace resonant::automation_api {

namespace tv2 = ::resonant::transport::v2;
using services::ErrorCode;
using services::ServiceError;

namespace {

bool readAll(int fd, char* data, std::size_t size)
{
    while (size > 0) {
        const ssize_t n = ::recv(fd, data, size, 0);
        if (n == 0)
            return false;
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return false;
        }
        data += n;
        size -= static_cast<std::size_t>(n);
    }
    return true;
}

bool writeAll(int fd, const char* data, std::size_t size)
{
    while (size > 0) {
        const ssize_t n = ::send(fd, data, size, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return false;
        }
        data += n;
        size -= static_cast<std::size_t>(n);
    }
    return true;
}

enum class FrameRead { Ok, Closed, TooLarge };

FrameRead readFrame(int fd, std::string& out, std::size_t limit)
{
    unsigned char header[4];
    if (!readAll(fd, reinterpret_cast<char*>(header), 4))
        return FrameRead::Closed;
    const std::size_t size = header[0] | (header[1] << 8) | (header[2] << 16) | (static_cast<std::size_t>(header[3]) << 24);
    if (size > limit)
        return FrameRead::TooLarge;
    out.resize(size);
    return size == 0 || readAll(fd, out.data(), size) ? FrameRead::Ok : FrameRead::Closed;
}

bool writeFrame(int fd, const std::string& message)
{
    const std::size_t size = message.size();
    const unsigned char header[4] = {static_cast<unsigned char>(size), static_cast<unsigned char>(size >> 8), static_cast<unsigned char>(size >> 16),
                                     static_cast<unsigned char>(size >> 24)};
    return writeAll(fd, reinterpret_cast<const char*>(header), 4) && writeAll(fd, message.data(), size);
}

bool readable(int fd, int timeoutMs)
{
    pollfd p{fd, POLLIN, 0};
    for (;;) {
        const int n = ::poll(&p, 1, timeoutMs);
        if (n < 0 && errno == EINTR)
            continue;
        return n > 0;
    }
}

bool connected(int fd)
{
    pollfd p{fd, POLLRDHUP, 0};
    if (::poll(&p, 1, 0) < 0)
        return true;
    return (p.revents & (POLLRDHUP | POLLHUP | POLLERR | POLLNVAL)) == 0;
}

bool sameToken(const std::string& given, const std::string& expected)
{
    // Constant time in the length of the expected token.
    unsigned char diff = static_cast<unsigned char>(given.size() != expected.size());
    for (std::size_t k = 0; k < expected.size(); ++k)
        diff |= static_cast<unsigned char>(expected[k] ^ (k < given.size() ? given[k] : 0));
    return diff == 0;
}

bool loopbackPeer(const sockaddr_storage& peer)
{
    if (peer.ss_family == AF_INET)
        return (ntohl(reinterpret_cast<const sockaddr_in&>(peer).sin_addr.s_addr) >> 24) == 127;
    if (peer.ss_family == AF_INET6) {
        const in6_addr& a = reinterpret_cast<const sockaddr_in6&>(peer).sin6_addr;
        if (IN6_IS_ADDR_LOOPBACK(&a))
            return true;
        return IN6_IS_ADDR_V4MAPPED(&a) && a.s6_addr[12] == 127;
    }
    return false;
}

// Splits "host:port" or "[v6]:port".
bool splitAddress(const std::string& address, std::string& host, std::string& port)
{
    if (!address.empty() && address.front() == '[') {
        const auto close = address.find(']');
        if (close == std::string::npos || close + 1 >= address.size() || address[close + 1] != ':')
            return false;
        host = address.substr(1, close - 1);
        port = address.substr(close + 2);
    } else {
        const auto colon = address.rfind(':');
        if (colon == std::string::npos)
            return false;
        host = address.substr(0, colon);
        port = address.substr(colon + 1);
    }
    return !host.empty() && !port.empty() && port.find_first_not_of("0123456789") == std::string::npos;
}

std::string privateDirectory(const std::filesystem::path& dir)
{
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec)
        return "the directory " + dir.filename().string() + " could not be created: " + ec.message();
    struct stat st{};
    if (::stat(dir.c_str(), &st) != 0 || st.st_uid != ::getuid())
        return "the directory " + dir.filename().string() + " does not belong to this user";
    ::chmod(dir.c_str(), 0700);
    return {};
}

std::filesystem::path userRuntimeDirectory()
{
    namespace fs = std::filesystem;
    if (const char* runtime = std::getenv("XDG_RUNTIME_DIR"); runtime && *runtime)
        return fs::path(runtime) / "resonant";
    return fs::temp_directory_path() / ("resonant-" + std::to_string(::getuid()));
}

Reply errorReply(ErrorCode code, const std::string& message)
{
    return detail::failure(ServiceError::make(code, message), {});
}

}  // namespace

// --- a connection ------------------------------------------------------------------------------

struct Server::Connection {
    int fd = -1;
    std::string id;
    services::Interface source = services::Interface::Remote;
    std::mutex write;  // one frame at a time
    struct Call {
        std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
        std::shared_ptr<std::atomic<bool>> cancelled = std::make_shared<std::atomic<bool>>(false);
    };
    std::mutex calls;  // guards inFlight and workers
    std::map<std::uint64_t, Call> inFlight;
    struct Worker {
        std::thread thread;
        std::shared_ptr<std::atomic<bool>> done;
    };
    std::list<Worker> workers;

    bool send(const tv2::ServerFrame& frame)
    {
        std::string bytes;
        frame.SerializeToString(&bytes);
        std::lock_guard lock(write);
        return writeFrame(fd, bytes);
    }
    void protocolError(const std::string& code, const std::string& message)
    {
        tv2::ServerFrame f;
        f.mutable_protocol_error()->set_code(code);
        f.mutable_protocol_error()->set_message(message);
        send(f);
    }
    void stopAll()
    {
        std::lock_guard lock(calls);
        for (auto& entry : inFlight)
            *entry.second.stop = true;
    }
    void reapWorkers()
    {
        std::list<Worker> finished;
        {
            std::lock_guard lock(calls);
            for (auto it = workers.begin(); it != workers.end();) {
                auto next = std::next(it);
                if (it->done->load())
                    finished.splice(finished.end(), workers, it);
                it = next;
            }
        }
        for (Worker& w : finished)
            w.thread.join();
    }
    void joinWorkers()
    {
        std::list<Worker> all;
        {
            std::lock_guard lock(calls);
            all.swap(workers);
        }
        for (Worker& w : all)
            w.thread.join();
    }
};

// --- the server --------------------------------------------------------------------------------

Server::Server(Dispatcher& dispatcher) : dispatcher_(dispatcher) {}

Server::~Server()
{
    stop();
}

std::string Server::newToken()
{
    std::ifstream random("/dev/urandom", std::ios::binary);
    unsigned char bytes[32] = {};
    if (!random.read(reinterpret_cast<char*>(bytes), sizeof bytes))
        return {};
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (unsigned char b : bytes) {
        out += hex[b >> 4];
        out += hex[b & 15];
    }
    return out;
}

std::string Server::defaultSocketPath()
{
    return (userRuntimeDirectory() / "automation.sock").string();
}

std::string Server::defaultDiscoveryDirectory()
{
    return (userRuntimeDirectory() / "servers").string();
}

bool Server::isLoopback(const std::string& host)
{
    if (host == "localhost" || host == "::1")
        return true;
    in_addr a{};
    return ::inet_pton(AF_INET, host.c_str(), &a) == 1 && (ntohl(a.s_addr) >> 24) == 127;
}

std::string Server::start(const Options& options)
{
    namespace fs = std::filesystem;
    if (running_)
        return "the automation server is already running";
    if (options.token.size() < 16)
        return "the token is too short (at least 16 characters)";
    if (options.socketPath.empty() && options.tcpAddress.empty())
        return "give a socket path, a loopback TCP address, or both";
    token_ = options.token;
    host_ = options.host;
    serverId_ = newToken().substr(0, 16);
    stop_ = false;
    if (!options.socketPath.empty()) {
        sockaddr_un address{};
        if (options.socketPath.size() >= sizeof(address.sun_path))
            return "the socket path is too long";
        if (std::string e = privateDirectory(fs::path(options.socketPath).parent_path()); !e.empty())
            return "the socket's directory: " + e;
        std::error_code ec;
        if (fs::exists(fs::symlink_status(options.socketPath))) {
            // A socket left by a crash is replaced; anything else is not touched.
            if (!fs::is_socket(fs::symlink_status(options.socketPath)))
                return "the socket path exists and is not a socket";
            fs::remove(options.socketPath, ec);
        }
        const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd < 0)
            return std::string("socket: ") + std::strerror(errno);
        address.sun_family = AF_UNIX;
        std::strncpy(address.sun_path, options.socketPath.c_str(), sizeof(address.sun_path) - 1);
        const mode_t previous = ::umask(0177);
        const int bound = ::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof address);
        ::umask(previous);
        if (bound != 0 || ::listen(fd, 16) != 0) {
            const std::string error = std::strerror(errno);
            ::close(fd);
            return "the socket could not listen: " + error;
        }
        ::chmod(options.socketPath.c_str(), 0600);
        unixFd_ = fd;
        socketPath_ = options.socketPath;
    }
    if (!options.tcpAddress.empty()) {
        if (std::string e = listenTcp(options.tcpAddress); !e.empty()) {
            stop();
            if (unixFd_ >= 0) {
                ::close(unixFd_);
                unixFd_ = -1;
                std::error_code ec;
                fs::remove(socketPath_, ec);
                socketPath_.clear();
            }
            return e;
        }
    }
    running_ = true;
    acceptor_ = std::thread([this] { acceptLoop(); });
    if (!options.discoveryDirectory.empty()) {
        if (std::string e = writeDiscoveryFile(options); !e.empty()) {
            stop();
            return e;
        }
    }
    return {};
}

std::string Server::listenTcp(const std::string& address)
{
    std::string host, port;
    if (!splitAddress(address, host, port))
        return "the TCP address '" + address + "' is not host:port";
    if (!isLoopback(host))
        return "the TCP address '" + host + "' is not a loopback address: the automation server listens on 127.0.0.1, ::1 or localhost only "
               "(the channel is not encrypted)";
    if (host == "localhost")
        host = "127.0.0.1";
    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_NUMERICHOST | AI_PASSIVE | AI_NUMERICSERV;
    addrinfo* found = nullptr;
    if (::getaddrinfo(host.c_str(), port.c_str(), &hints, &found) != 0 || !found)
        return "the TCP address '" + address + "' cannot be used";
    const int fd = ::socket(found->ai_family, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        ::freeaddrinfo(found);
        return std::string("socket: ") + std::strerror(errno);
    }
    const int one = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (::bind(fd, found->ai_addr, found->ai_addrlen) != 0 || ::listen(fd, 16) != 0) {
        const std::string error = std::strerror(errno);
        ::close(fd);
        ::freeaddrinfo(found);
        return "the TCP address '" + address + "' could not listen: " + error;
    }
    const int family = found->ai_family;
    ::freeaddrinfo(found);
    sockaddr_storage bound{};
    socklen_t length = sizeof bound;
    ::getsockname(fd, reinterpret_cast<sockaddr*>(&bound), &length);
    const int boundPort = family == AF_INET6 ? ntohs(reinterpret_cast<sockaddr_in6&>(bound).sin6_port) : ntohs(reinterpret_cast<sockaddr_in&>(bound).sin_port);
    tcpFd_ = fd;
    tcpAddress_ = (family == AF_INET6 ? "[" + host + "]" : host) + ":" + std::to_string(boundPort);
    return {};
}

std::string Server::writeDiscoveryFile(const Options& options)
{
    namespace fs = std::filesystem;
    const fs::path dir = options.discoveryDirectory;
    if (std::string e = privateDirectory(dir); !e.empty())
        return "the discovery directory: " + e;
    // Files of servers whose process has ended are pruned (only the files: never a socket or a token).
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.path().extension() != ".json")
            continue;
        try {
            std::ifstream in(entry.path());
            const nlohmann::json j = nlohmann::json::parse(in);
            const long pid = j.value("pid", 0L);
            if (pid > 0 && ::kill(static_cast<pid_t>(pid), 0) != 0 && errno == ESRCH)
                fs::remove(entry.path(), ec);
        } catch (const std::exception&) {
            // Not ours to judge: left alone.
        }
    }
    const nlohmann::json info{{"protocol", "resonant.transport.v2"},
                              {"version", kProtocolVersion},
                              {"serverId", serverId_},
                              {"pid", static_cast<long>(::getpid())},
                              {"host", host_},
                              {"socket", socketPath_.empty() ? nlohmann::json(nullptr) : nlohmann::json(socketPath_)},
                              {"tcp", tcpAddress_.empty() ? nlohmann::json(nullptr) : nlohmann::json(tcpAddress_)},
                              {"tokenFile", options.tokenFile.empty() ? nlohmann::json(nullptr) : nlohmann::json(options.tokenFile)},
                              {"applicationVersion", kApplicationVersion},
                              {"apiRevision", kApiRevision}};
    const fs::path file = dir / (serverId_ + ".json");
    const mode_t previous = ::umask(0177);
    std::ofstream out(file, std::ios::trunc);
    out << info.dump(2) << "\n";
    out.close();
    ::umask(previous);
    if (!out)
        return "the discovery file could not be written";
    ::chmod(file.c_str(), 0600);
    discoveryFile_ = file.string();
    return {};
}

void Server::stop(const std::function<void()>& whileWaiting)
{
    namespace fs = std::filesystem;
    if (!running_ && unixFd_ < 0 && tcpFd_ < 0)
        return;
    stop_ = true;
    if (acceptor_.joinable())
        acceptor_.join();
    if (unixFd_ >= 0)
        ::close(unixFd_);
    if (tcpFd_ >= 0)
        ::close(tcpFd_);
    unixFd_ = tcpFd_ = -1;
    {
        std::lock_guard lock(mutex_);
        for (const auto& c : connections_) {
            c->stopAll();
            ::shutdown(c->fd, SHUT_RDWR);  // unblocks reads and writes
        }
    }
    // A call in progress may be waiting for the host's thread: let it run there until every connection ended.
    while (active_.load() > 0) {
        if (whileWaiting)
            whileWaiting();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    std::list<Worker> workers;
    {
        std::lock_guard lock(mutex_);
        workers.swap(workers_);
    }
    for (Worker& w : workers)
        if (w.thread.joinable())
            w.thread.join();
    std::error_code ec;
    if (!socketPath_.empty())
        fs::remove(socketPath_, ec);
    if (!discoveryFile_.empty())
        fs::remove(discoveryFile_, ec);
    socketPath_.clear();
    tcpAddress_.clear();
    discoveryFile_.clear();
    running_ = false;
}

void Server::acceptLoop()
{
    while (!stop_) {
        reap();
        pollfd p[2];
        nfds_t n = 0;
        if (unixFd_ >= 0)
            p[n++] = {unixFd_, POLLIN, 0};
        if (tcpFd_ >= 0)
            p[n++] = {tcpFd_, POLLIN, 0};
        if (::poll(p, n, 200) <= 0)
            continue;
        for (nfds_t k = 0; k < n; ++k)
            if (p[k].revents & POLLIN)
                accept(p[k].fd, p[k].fd == unixFd_);
    }
}

void Server::accept(int listenFd, bool unixSocket)
{
    sockaddr_storage peerAddress{};
    socklen_t addressLength = sizeof peerAddress;
    const int fd = ::accept4(listenFd, reinterpret_cast<sockaddr*>(&peerAddress), &addressLength, SOCK_CLOEXEC);
    if (fd < 0)
        return;
    bool admitted = active_.load() < kMaxConnections;
    if (admitted && unixSocket) {
        ucred peer{};
        socklen_t length = sizeof peer;
        admitted = ::getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &length) == 0 && peer.uid == ::getuid();
    } else if (admitted) {
        admitted = loopbackPeer(peerAddress);
        const int one = 1;
        ::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
    }
    if (!admitted) {
        ::close(fd);
        return;
    }
    auto c = std::make_shared<Connection>();
    c->fd = fd;
    c->id = serverId_ + "-" + std::to_string(nextConnection_++);
    std::lock_guard lock(mutex_);
    connections_.push_back(c);
    ++active_;
    auto done = std::make_shared<std::atomic<bool>>(false);
    workers_.push_back({std::thread([this, c, done] {
                            serve(c);
                            c->stopAll();
                            c->joinWorkers();
                            {
                                std::lock_guard l(mutex_);
                                connections_.remove(c);
                            }
                            ::close(c->fd);
                            --active_;
                            *done = true;
                        }),
                        done});
}

void Server::reap()
{
    // Joins the connection threads that ended (called by the acceptor, which owns the list's growth).
    std::list<Worker> finished;
    {
        std::lock_guard lock(mutex_);
        for (auto it = workers_.begin(); it != workers_.end();) {
            auto next = std::next(it);
            if (it->done->load())
                finished.splice(finished.end(), workers_, it);
            it = next;
        }
    }
    for (Worker& w : finished)
        w.thread.join();
}

void Server::serve(const std::shared_ptr<Connection>& c)
{
    // The session opens with a Hello, and nothing is accepted before it.
    std::string bytes;
    if (!readable(c->fd, kHelloTimeoutMs)) {
        c->protocolError("protocol.hello_required", "no Hello within " + std::to_string(kHelloTimeoutMs / 1000) + " s");
        return;
    }
    if (const FrameRead r = readFrame(c->fd, bytes, kMaxFrameBytes); r != FrameRead::Ok) {
        if (r == FrameRead::TooLarge)
            c->protocolError("protocol.invalid_frame", "the frame is larger than the limit");
        return;
    }
    tv2::ClientFrame first;
    if (!first.ParseFromString(bytes) || !first.has_hello()) {
        c->protocolError("protocol.hello_required", "the first frame of a session must be a Hello");
        return;
    }
    const tv2::Hello& hello = first.hello();
    bool versionKnown = false;
    for (const std::string& v : hello.versions())
        versionKnown = versionKnown || v == kProtocolVersion;
    if (!versionKnown) {
        c->protocolError("protocol.unsupported_version", std::string("this server speaks protocol version ") + kProtocolVersion);
        return;
    }
    if (!sameToken(hello.token(), token_)) {
        c->protocolError("protocol.unauthenticated", "a valid token is needed");
        return;
    }
    switch (hello.client_kind()) {
    case tv2::CLIENT_KIND_MCP: c->source = services::Interface::Mcp; break;
    case tv2::CLIENT_KIND_GRPC_GATEWAY: c->source = services::Interface::Grpc; break;
    default: c->source = services::Interface::Remote; break;
    }
    {
        tv2::ServerFrame f;
        tv2::HelloReply* r = f.mutable_hello();
        r->set_version(kProtocolVersion);
        r->set_server_id(serverId_);
        r->set_connection_id(c->id);
        r->set_api_revision(kApiRevision);
        r->set_application_version(kApplicationVersion);
        r->set_host(host_);
        if (!c->send(f))
            return;
    }
    for (;;) {
        c->reapWorkers();
        const FrameRead r = readFrame(c->fd, bytes, kMaxFrameBytes);
        if (r == FrameRead::TooLarge) {
            c->protocolError("protocol.invalid_frame", "the frame is larger than the limit");
            return;
        }
        if (r != FrameRead::Ok || stop_)
            return;
        tv2::ClientFrame frame;
        if (!frame.ParseFromString(bytes) || frame.kind_case() == tv2::ClientFrame::KIND_NOT_SET) {
            c->protocolError("protocol.invalid_frame", "the frame is not a ClientFrame");
            return;
        }
        const std::uint64_t id = frame.request_id();
        switch (frame.kind_case()) {
        case tv2::ClientFrame::kHello:
            c->protocolError("protocol.unexpected_hello", "the session is already open");
            return;
        case tv2::ClientFrame::kDiscover: {
            tv2::ServerFrame f;
            f.set_request_id(id);
            tv2::Discovery* d = f.mutable_discovery();
            d->set_protocol_version(kProtocolVersion);
            d->set_api_revision(kApiRevision);
            d->set_max_in_flight(kMaxInFlight);
            d->set_max_frame_bytes(kMaxFrameBytes);
            const std::uint32_t policy = dispatcher_.policy();
            for (const MethodInfo& m : dispatcher_.methods()) {
                tv2::MethodDescriptor* md = d->add_methods();
                md->set_method(m.method);
                md->set_permission(std::string(services::toString(m.permission)));
                md->set_mutating(m.mutating);
                md->set_idempotent(m.idempotent);
                md->set_streaming(m.streaming);
                md->set_allowed((policy & static_cast<std::uint32_t>(m.permission)) != 0);
            }
            for (services::Permission p : {services::Permission::Read, services::Permission::Modify, services::Permission::Execute,
                                           services::Permission::Files, services::Permission::Admin})
                if (policy & static_cast<std::uint32_t>(p))
                    d->add_permissions(std::string(services::toString(p)));
            if (!c->send(f))
                return;
            break;
        }
        case tv2::ClientFrame::kCancel: {
            std::lock_guard lock(c->calls);
            if (const auto it = c->inFlight.find(id); it != c->inFlight.end()) {
                *it->second.cancelled = true;
                *it->second.stop = true;
            }
            break;
        }
        case tv2::ClientFrame::kCall: {
            if (id == 0) {
                c->protocolError("protocol.invalid_request_id", "a call needs a request id other than 0");
                return;
            }
            Connection::Call call;
            bool duplicate = false, busy = false;
            {
                std::lock_guard lock(c->calls);
                duplicate = c->inFlight.count(id) > 0;
                busy = c->inFlight.size() >= static_cast<std::size_t>(kMaxInFlight);
                if (!duplicate && !busy)
                    c->inFlight.emplace(id, call);
            }
            if (duplicate) {
                c->protocolError("protocol.duplicate_request", "request id " + std::to_string(id) + " is already in flight");
                return;
            }
            if (busy) {
                tv2::ServerFrame f;
                f.set_request_id(id);
                const Reply refused = errorReply(ErrorCode::ResourceExhausted,
                                                 "too many calls in flight on this connection (at most " + std::to_string(kMaxInFlight) + ")");
                f.mutable_reply()->set_status(refused.status);
                f.mutable_reply()->set_error(refused.error);
                if (!c->send(f))
                    return;
                break;
            }
            auto done = std::make_shared<std::atomic<bool>>(false);
            auto method = std::make_shared<std::string>(frame.call().method());
            auto payload = std::make_shared<std::string>(frame.call().payload());
            std::thread worker([this, c, id, call, method, payload, done] {
                Reply reply;
                const MethodInfo* info = dispatcher_.method(*method);
                if (info && info->streaming) {
                    reply = dispatcher_.stream(
                        *method, *payload, c->source,
                        [c, id, stop = call.stop](const std::string& message) {
                            if (stop->load())
                                return false;
                            if (message.empty())
                                return connected(c->fd);
                            tv2::ServerFrame item;
                            item.set_request_id(id);
                            item.mutable_item()->set_payload(message);
                            return c->send(item);
                        },
                        call.stop.get());
                    if (call.cancelled->load())
                        reply = errorReply(ErrorCode::Cancelled, "the client cancelled the stream");
                } else {
                    reply = dispatcher_.call(*method, *payload, c->source);
                }
                tv2::ServerFrame f;
                f.set_request_id(id);
                f.mutable_reply()->set_status(reply.status);
                f.mutable_reply()->set_payload(reply.payload);
                f.mutable_reply()->set_error(reply.error);
                {
                    // Out of flight before the reply is sent: the client may reuse the id once it has the reply.
                    std::lock_guard lock(c->calls);
                    c->inFlight.erase(id);
                }
                c->send(f);
                *done = true;
            });
            std::lock_guard lock(c->calls);
            c->workers.push_back({std::move(worker), done});
            break;
        }
        case tv2::ClientFrame::KIND_NOT_SET: break;
        }
    }
}

}  // namespace resonant::automation_api
