#include "Client.h"

#include "Server.h"
#include "resonant/transport/v2/automation_session.pb.h"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace resonant::automation_api {

namespace tv2 = ::resonant::transport::v2;

namespace {

Reply unavailable(const std::string& message)
{
    Reply r;
    r.status = 14;
    r.error = message;  // not a serialized Error: the connection is gone
    return r;
}

bool waitReadable(int fd, int timeoutMs)
{
    pollfd p{fd, POLLIN, 0};
    for (;;) {
        const int n = ::poll(&p, 1, timeoutMs);
        if (n < 0 && errno == EINTR)
            continue;
        return n > 0;
    }
}

bool readAll(int fd, char* data, std::size_t size, int timeoutMs)
{
    while (size > 0) {
        if (!waitReadable(fd, timeoutMs))
            return false;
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

}  // namespace

Client::Client() = default;

Client::~Client()
{
    close();
}

void Client::close()
{
    if (fd_ >= 0)
        ::close(fd_);
    fd_ = -1;
    kept_.clear();
}

std::string Client::connectUnixRaw(const std::string& socketPath)
{
    close();
    sockaddr_un address{};
    if (socketPath.size() >= sizeof(address.sun_path))
        return "the socket path is too long";
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return std::strerror(errno);
    address.sun_family = AF_UNIX;
    std::strncpy(address.sun_path, socketPath.c_str(), sizeof(address.sun_path) - 1);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0) {
        const std::string error = std::strerror(errno);
        ::close(fd);
        return "the server is not reachable at its socket (" + error + ")";
    }
    fd_ = fd;
    return {};
}

std::string Client::connectUnix(const std::string& socketPath, const std::string& token, const std::string& clientName, Kind kind)
{
    if (std::string e = connectUnixRaw(socketPath); !e.empty())
        return e;
    return openSession(token, clientName, kind);
}

std::string Client::connectTcp(const std::string& address, const std::string& token, const std::string& clientName, Kind kind)
{
    close();
    std::string host, port;
    if (!address.empty() && address.front() == '[') {
        const auto end = address.find("]:");
        if (end == std::string::npos)
            return "the address is not [host]:port";
        host = address.substr(1, end - 1);
        port = address.substr(end + 2);
    } else {
        const auto colon = address.rfind(':');
        if (colon == std::string::npos)
            return "the address is not host:port";
        host = address.substr(0, colon);
        port = address.substr(colon + 1);
    }
    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    if (::getaddrinfo(host.c_str(), port.c_str(), &hints, &found) != 0 || !found)
        return "the address '" + address + "' cannot be resolved";
    const int fd = ::socket(found->ai_family, SOCK_STREAM | SOCK_CLOEXEC, 0);
    const bool ok = fd >= 0 && ::connect(fd, found->ai_addr, found->ai_addrlen) == 0;
    const std::string error = ok ? std::string() : std::string(std::strerror(errno));
    ::freeaddrinfo(found);
    if (!ok) {
        if (fd >= 0)
            ::close(fd);
        return "the server is not reachable at " + address + " (" + error + ")";
    }
    fd_ = fd;
    return openSession(token, clientName, kind);
}

std::string Client::openSession(const std::string& token, const std::string& clientName, Kind kind)
{
    failure_.reset();
    tv2::ClientFrame f;
    tv2::Hello* h = f.mutable_hello();
    h->add_versions(Server::kProtocolVersion);
    h->set_token(token);
    h->set_client_name(clientName);
    h->set_client_kind(kind == Kind::Mcp ? tv2::CLIENT_KIND_MCP : kind == Kind::GrpcGateway ? tv2::CLIENT_KIND_GRPC_GATEWAY : tv2::CLIENT_KIND_TOOL);
    if (!send(f)) {
        close();
        return "the server closed the connection";
    }
    auto reply = receive();
    if (!reply) {
        close();
        return "the server did not answer the Hello";
    }
    if (reply->has_protocol_error()) {
        failure_ = ProtocolFailure{reply->protocol_error().code(), reply->protocol_error().message()};
        close();
        return failure_->code + ": " + failure_->message;
    }
    if (!reply->has_hello()) {
        close();
        return "the server answered the Hello with something else";
    }
    const tv2::HelloReply& r = reply->hello();
    hello_ = {r.version(), r.server_id(), r.connection_id(), r.api_revision(), r.application_version(), r.host()};
    return {};
}

bool Client::send(const tv2::ClientFrame& frame)
{
    return sendBytes(frame.SerializeAsString());
}

bool Client::sendBytes(const std::string& body)
{
    const std::size_t size = body.size();
    std::string bytes(4, '\0');
    for (int k = 0; k < 4; ++k)
        bytes[static_cast<std::size_t>(k)] = static_cast<char>((size >> (8 * k)) & 0xff);
    return sendRaw(bytes + body);
}

bool Client::sendRaw(const std::string& bytes)
{
    if (fd_ < 0)
        return false;
    const char* data = bytes.data();
    std::size_t left = bytes.size();
    while (left > 0) {
        const ssize_t n = ::send(fd_, data, left, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return false;
        }
        data += n;
        left -= static_cast<std::size_t>(n);
    }
    return true;
}

std::unique_ptr<tv2::ServerFrame> Client::receive(int timeoutMs)
{
    if (!kept_.empty()) {
        auto f = std::move(kept_.front());
        kept_.pop_front();
        return f;
    }
    return readFrame(timeoutMs);
}

std::unique_ptr<tv2::ServerFrame> Client::readFrame(int timeoutMs)
{
    if (fd_ < 0)
        return nullptr;
    unsigned char header[4];
    if (!readAll(fd_, reinterpret_cast<char*>(header), 4, timeoutMs))
        return nullptr;
    const std::size_t size = header[0] | (header[1] << 8) | (header[2] << 16) | (static_cast<std::size_t>(header[3]) << 24);
    std::string body(size, '\0');
    if (size > 0 && !readAll(fd_, body.data(), size, timeoutMs))
        return nullptr;
    auto f = std::make_unique<tv2::ServerFrame>();
    if (!f->ParseFromString(body))
        return nullptr;
    return f;
}

std::unique_ptr<tv2::ServerFrame> Client::receiveFor(std::uint64_t id, int timeoutMs)
{
    for (auto it = kept_.begin(); it != kept_.end(); ++it)
        if ((*it)->request_id() == id || (*it)->has_protocol_error()) {
            auto f = std::move(*it);
            kept_.erase(it);
            return f;
        }
    for (;;) {
        auto f = readFrame(timeoutMs);
        if (!f || f->request_id() == id || f->has_protocol_error())
            return f;
        kept_.push_back(std::move(f));
    }
}

bool Client::closedByServer(int timeoutMs)
{
    if (fd_ < 0)
        return true;
    kept_.clear();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    char buffer[4096];
    for (;;) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0 || !waitReadable(fd_, static_cast<int>(left)))
            return false;
        const ssize_t n = ::recv(fd_, buffer, sizeof buffer, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return true;
    }
}

Reply Client::call(const std::string& method, const std::string& payload)
{
    const std::uint64_t id = nextRequestId();
    tv2::ClientFrame f;
    f.set_request_id(id);
    f.mutable_call()->set_method(method);
    f.mutable_call()->set_payload(payload);
    if (!send(f))
        return unavailable("the connection is closed");
    auto r = receiveFor(id, static_cast<int>(Dispatcher::kMaxWaitSeconds * 1000) + 30000);
    if (!r)
        return unavailable("the server closed the connection");
    if (r->has_protocol_error()) {
        failure_ = ProtocolFailure{r->protocol_error().code(), r->protocol_error().message()};
        return unavailable(failure_->code + ": " + failure_->message);
    }
    Reply out;
    out.status = r->reply().status();
    out.payload = r->reply().payload();
    out.error = r->reply().error();
    return out;
}

Reply Client::stream(const std::string& method, const std::string& payload, const std::function<bool(const std::string&)>& onItem)
{
    const std::uint64_t id = nextRequestId();
    tv2::ClientFrame f;
    f.set_request_id(id);
    f.mutable_call()->set_method(method);
    f.mutable_call()->set_payload(payload);
    if (!send(f))
        return unavailable("the connection is closed");
    bool cancelled = false;
    for (;;) {
        auto r = receiveFor(id, static_cast<int>(Dispatcher::kMaxWaitSeconds * 1000) + 30000);
        if (!r)
            return unavailable("the server closed the connection");
        if (r->has_protocol_error()) {
            failure_ = ProtocolFailure{r->protocol_error().code(), r->protocol_error().message()};
            return unavailable(failure_->code + ": " + failure_->message);
        }
        if (r->has_item()) {
            if (!cancelled && !onItem(r->item().payload())) {
                cancelled = true;
                tv2::ClientFrame cancel;
                cancel.set_request_id(id);
                cancel.mutable_cancel();
                send(cancel);
            }
            continue;
        }
        Reply out;
        out.status = r->reply().status();
        out.payload = r->reply().payload();
        out.error = r->reply().error();
        return out;
    }
}

std::vector<std::pair<std::string, bool>> Client::discover()
{
    std::vector<std::pair<std::string, bool>> out;
    const std::uint64_t id = nextRequestId();
    tv2::ClientFrame f;
    f.set_request_id(id);
    f.mutable_discover();
    if (!send(f))
        return out;
    auto r = receiveFor(id, 30000);
    if (!r || !r->has_discovery())
        return out;
    for (const tv2::MethodDescriptor& m : r->discovery().methods())
        out.emplace_back(m.method(), m.allowed());
    return out;
}

}  // namespace resonant::automation_api
