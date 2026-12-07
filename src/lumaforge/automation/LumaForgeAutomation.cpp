#include "LumaForgeAutomation.h"

#include "HandlerSupport.h"
#include "Server.h"

#include "CapabilityMatrix.h"
#include "LumaForgeService.h"
#include "LumaVersion.h"

#include "project/Project.h"
#include "resonant/v1/application/application_service.pb.h"
#include "resonant/v1/lumaforge/lumaforge_service.pb.h"

#include <google/protobuf/util/json_util.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

namespace lumaforge {

namespace fs = std::filesystem;
namespace api = resonant::automation_api;
namespace services = resonant::services;
namespace v1 = resonant::v1;
using nlohmann::json;
using services::CallContext;
using services::ErrorCode;
using services::Permission;
using services::ServiceError;
using Failure = api::detail::Failure;

namespace {

constexpr const char* kService = "LumaForgeService";
const char* const kAccesses[] = {"read", "modify", "execute", "files"};

Permission permissionOf(const std::string& access)
{
    if (access == "modify")
        return Permission::Modify;
    if (access == "execute")
        return Permission::Execute;
    if (access == "files")
        return Permission::Files;
    return Permission::Read;
}

ServiceError error(ErrorCode code, std::string message)
{
    return ServiceError::make(code, std::move(message));
}

// LumaForgeService's error codes as the automation API's.
ErrorCode codeOf(const std::string& code)
{
    if (code == "invalid-argument")
        return ErrorCode::InvalidArgument;
    if (code == "not-found")
        return ErrorCode::NotFound;
    if (code == "unavailable")
        return ErrorCode::Unavailable;
    if (code == "cancelled")
        return ErrorCode::Cancelled;
    return ErrorCode::FailedPrecondition;  // failed-precondition, io
}

Failure toStruct(const json& j, google::protobuf::Struct* out)
{
    if (!google::protobuf::util::JsonStringToMessage(j.is_object() ? j.dump() : json::object().dump(), out).ok())
        return error(ErrorCode::Internal, "the result could not be encoded");
    return std::nullopt;
}

Failure toValue(const json& j, google::protobuf::Value* out)
{
    if (!google::protobuf::util::JsonStringToMessage(j.dump(), out).ok())
        return error(ErrorCode::Internal, "the result could not be encoded");
    return std::nullopt;
}

json fromStruct(const google::protobuf::Struct& s)
{
    std::string text;
    if (!google::protobuf::util::MessageToJsonString(s, &text).ok())
        return json::object();
    return json::parse(text, nullptr, false);
}

bool knownOperation(const std::string& name)
{
    for (const OperationInfo& o : LumaForgeService::operations())
        if (o.name == name)
            return true;
    return false;
}

bool inside(const fs::path& path, const fs::path& folder)
{
    const fs::path rel = path.lexically_relative(folder);
    return !rel.empty() && *rel.begin() != "..";
}

std::string writeTokenFile(const std::string& path, const std::string& token)
{
    const mode_t previous = ::umask(0177);
    std::ofstream out(path, std::ios::trunc);
    out << token << "\n";
    out.close();
    ::umask(previous);
    ::chmod(path.c_str(), 0600);
    return out ? std::string() : "the token file " + path + " could not be written";
}

}  // namespace

struct LumaForgeAutomation::State {
    Call call;
    ProjectState projectState;
    Executor run;
    std::unique_ptr<services::OwnedProjectHost> host;
    std::unique_ptr<services::Session> session;
    std::unique_ptr<api::Dispatcher> dispatcher;
    std::unique_ptr<api::Server> server;
    std::string tokenFile;
    fs::path filesDirectory;
    std::string hostKind = "headless";

    // The paths an operation is given, made absolute and kept inside the allowed folder.
    Failure confine(const std::string& operation, json& arguments) const
    {
        if (filesDirectory.empty())
            return error(ErrorCode::PermissionDenied,
                         "this LumaForge server allows no file access ('" + operation + "' reads or writes files); start it with "
                         "--allow-files <folder>");
        for (const char* key : {"path", "directory"}) {
            const auto it = arguments.find(key);
            if (it == arguments.end() || !it->is_string() || it->get<std::string>().empty())
                continue;
            fs::path p = it->get<std::string>();
            if (p.is_relative())
                p = filesDirectory / p;
            std::error_code ec;
            p = fs::weakly_canonical(p, ec);
            if (ec || !(p == filesDirectory || inside(p, filesDirectory)))
                return error(ErrorCode::PermissionDenied, std::string("'") + key + "' must lie inside " + filesDirectory.string());
            *it = p.string();
        }
        if (operation == "project.save" && !arguments.contains("path")) {
            const std::string current = projectState().value("path", std::string());
            std::error_code ec;
            if (!current.empty() && !inside(fs::weakly_canonical(current, ec), filesDirectory))
                return error(ErrorCode::PermissionDenied, "the project was saved outside " + filesDirectory.string() +
                                                              "; give a path inside it");
        }
        return std::nullopt;
    }

    void audit(const CallContext& c, const std::string& operation, bool ok, const std::optional<ServiceError>& failure, double seconds)
    {
        services::AuditRecord r;
        r.time = std::chrono::system_clock::now();
        r.requestId = c.requestId;
        r.sessionId = c.sessionId;
        r.clientName = c.clientName;
        r.source = c.source;
        r.operation = std::string("lumaforge.") + operation;
        r.succeeded = ok;
        r.error = failure;
        r.durationSeconds = seconds;
        session->record(std::move(r));
    }

    void registerMethods()
    {
        api::Dispatcher& d = *dispatcher;
        // The application's own information: this is LumaForge, not Resonant.
        d.addUnary<v1::GetApplicationInfoRequest, v1::GetApplicationInfoResponse>(
            "ApplicationService", "GetApplicationInfo", Permission::Read, false, true,
            [this](const v1::GetApplicationInfoRequest&, v1::GetApplicationInfoResponse& out, const CallContext&) -> Failure {
                out.mutable_info()->set_application_name(kLumaForgeName);
                out.mutable_info()->set_application_version(kLumaForgeVersion);
                out.mutable_info()->set_api_version("resonant.v1");
                out.mutable_info()->set_api_revision(api::kApiRevision);
                out.mutable_info()->set_host(hostKind);
                return std::nullopt;
            });
        d.addUnary<v1::DescribeLumaForgeRequest, v1::DescribeLumaForgeResponse>(
            kService, "DescribeLumaForge", Permission::Read, false, true,
            [this](const v1::DescribeLumaForgeRequest&, v1::DescribeLumaForgeResponse& out, const CallContext&) -> Failure {
                // Needs no session, like GetApplicationInfo: a client reads what the service offers first.
                json described = call("service.describe", json::object());
                if (!described.value("ok", false))
                    return error(ErrorCode::Internal, "the service could not describe itself");
                json service = described["result"];
                for (json& o : service["operations"])
                    o["method"] = methodFor(o.value("access", std::string("read")));
                service["statement"] = physicsStatement();
                service["filesDirectory"] = filesDirectory.empty() ? json(nullptr) : json(filesDirectory.string());
                return toStruct(service, out.mutable_service());
            });
        for (const char* access : kAccesses) {
            const std::string kind = access;
            const Permission permission = permissionOf(kind);
            d.addUnary<v1::LumaForgeOperationRequest, v1::LumaForgeOperationResponse>(
                // Changes of the design and file writes are mutations; a calculation is an execution (as in resonant.v1).
                kService, methodFor(kind), permission, kind == "modify" || kind == "files", kind == "read",
                [this, kind, permission](const v1::LumaForgeOperationRequest& in, v1::LumaForgeOperationResponse& out,
                                         const CallContext& context) -> Failure {
                    auto authorized = session->authorize(context, permission);
                    if (!authorized)
                        return authorized.error();
                    const CallContext& c = authorized.value();
                    const std::string& operation = in.operation();
                    if (operation.empty())
                        return error(ErrorCode::InvalidArgument, "name the operation (DescribeLumaForge lists them)");
                    if (!knownOperation(operation))
                        return error(ErrorCode::NotFound, "LumaForge has no operation '" + operation + "' (DescribeLumaForge lists them)");
                    json arguments = in.has_arguments() ? fromStruct(in.arguments()) : json::object();
                    if (!arguments.is_object())
                        return error(ErrorCode::InvalidArgument, "the arguments are not an object");
                    const std::string needed = requiredAccess(operation, arguments);
                    if (needed != kind)
                        return error(ErrorCode::InvalidArgument,
                                     "'" + operation + "'" +
                                         (needed == "files" && operationAccess(operation) != "files" ? " given a path or a directory" : "") +
                                         " needs the " + needed + " permission: call " + methodFor(needed));
                    if (needed == "files")
                        if (Failure refused = confine(operation, arguments)) {
                            audit(c, operation, false, refused, 0.0);
                            return refused;
                        }
                    const auto start = std::chrono::steady_clock::now();
                    const json reply = call(operation, arguments);
                    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                    Failure failed;
                    if (!reply.value("ok", false)) {
                        const json e = reply.value("error", json::object());
                        failed = error(codeOf(e.value("code", std::string())), e.value("message", std::string("the operation failed")));
                    }
                    if (kind != "read")
                        audit(c, operation, !failed, failed, seconds);
                    if (failed)
                        return failed;
                    if (Failure f = toValue(reply.value("result", json(nullptr)), out.mutable_result()))
                        return f;
                    return toStruct(projectState(), out.mutable_project());
                });
        }
    }
};

LumaForgeAutomation::LumaForgeAutomation(Call call, ProjectState state, Executor run) : state_(std::make_unique<State>())
{
    state_->call = std::move(call);
    state_->projectState = std::move(state);
    state_->run = run ? std::move(run) : Executor([](const std::function<void()>& f) { f(); });
    // Sessions, permissions and the audit trail are the automation server's (services::Session);
    // its Resonant project stays empty and is never offered.
    state_->host = std::make_unique<services::OwnedProjectHost>(resonant::Project::createNew("LumaForge automation"), 1);
    state_->session = std::make_unique<services::Session>(*state_->host, "headless");
    state_->host->setSession(state_->session.get());
}

LumaForgeAutomation::~LumaForgeAutomation()
{
    stop();
}

std::string LumaForgeAutomation::methodFor(const std::string& access)
{
    if (access == "modify")
        return "ModifyLumaForge";
    if (access == "execute")
        return "ExecuteLumaForge";
    if (access == "files")
        return "FilesLumaForge";
    return "ReadLumaForge";
}

std::string LumaForgeAutomation::start(const Options& options)
{
    if (running())
        return "the automation server is already running";
    State& s = *state_;
    s.hostKind = options.host;
    s.filesDirectory.clear();
    if (!options.filesDirectory.empty()) {
        std::error_code ec;
        const fs::path dir = fs::weakly_canonical(fs::absolute(options.filesDirectory), ec);
        if (ec || !fs::is_directory(dir))
            return "the folder for file access does not exist: " + options.filesDirectory;
        s.filesDirectory = dir;
    }
    std::uint32_t policy = services::kDefaultRemotePermissions;
    if (!s.filesDirectory.empty())
        policy |= static_cast<std::uint32_t>(Permission::Files);
    s.server.reset();
    s.dispatcher = std::make_unique<api::Dispatcher>(*s.session, s.run, policy, api::Dispatcher::ApplicationGroup);
    s.registerMethods();

    std::string token = options.token;
    if (token.empty())
        if (const char* fromEnv = std::getenv("LUMAFORGE_AUTOMATION_TOKEN"); fromEnv && *fromEnv)
            token = fromEnv;
    if (token.empty())
        token = api::Server::newToken();
    if (token.empty())
        return "no random source for the token";

    api::Server::Options o;
    o.socketPath = options.socketPath;
    if (o.socketPath.empty() && options.useDefaultSocket)
        o.socketPath = (fs::path(api::Server::defaultSocketPath()).parent_path() / "lumaforge.sock").string();
    o.tcpAddress = options.tcpAddress;
    if (o.socketPath.empty() && o.tcpAddress.empty())
        return "give a socket or a TCP address";
    o.token = token;
    o.host = options.host;
    s.tokenFile = options.tokenFile;
    if (s.tokenFile.empty())
        s.tokenFile = (o.socketPath.empty() ? fs::path(api::Server::defaultSocketPath()).parent_path() / "lumaforge.token"
                                            : fs::path(o.socketPath).parent_path() / "lumaforge.token")
                          .string();
    s.tokenFile = fs::absolute(s.tokenFile).string();
    o.tokenFile = s.tokenFile;
    o.discoveryDirectory = options.discoveryDirectory == "-" ? std::string()
                           : options.discoveryDirectory.empty() ? api::Server::defaultDiscoveryDirectory()
                                                                : options.discoveryDirectory;
    s.server = std::make_unique<api::Server>(*s.dispatcher);
    if (const std::string e = s.server->start(o); !e.empty()) {
        s.server.reset();
        return e;
    }
    if (const std::string e = writeTokenFile(s.tokenFile, token); !e.empty()) {
        s.server->stop();
        s.server.reset();
        return e;
    }
    return {};
}

void LumaForgeAutomation::stop(const std::function<void()>& whileWaiting)
{
    if (!state_ || !state_->server)
        return;
    state_->server->stop(whileWaiting);
    state_->server.reset();
    std::error_code ec;
    fs::remove(state_->tokenFile, ec);
}

bool LumaForgeAutomation::running() const
{
    return state_->server && state_->server->running();
}

json LumaForgeAutomation::endpoint() const
{
    const auto orNull = [](const std::string& v) { return v.empty() ? json(nullptr) : json(v); };
    if (!running())
        return json::object();
    const api::Server& s = *state_->server;
    return {{"socket", orNull(s.socketPath())},
            {"tcp", orNull(s.tcpAddress())},
            {"tokenFile", state_->tokenFile},
            {"discoveryFile", orNull(s.discoveryFile())},
            {"serverId", s.serverId()},
            {"pid", ::getpid()},
            {"files", orNull(state_->filesDirectory.string())}};
}

std::vector<std::string> LumaForgeAutomation::methods() const
{
    std::vector<std::string> out;
    if (state_->dispatcher)
        for (const api::MethodInfo& m : state_->dispatcher->methods())
            out.push_back(m.method);
    return out;
}

}  // namespace lumaforge
