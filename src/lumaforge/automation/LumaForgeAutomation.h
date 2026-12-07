// LumaForge's automation transport (REQ-CHAT-20261206-020, RES-LUMA-018, ADR-000337 decision 4).
//
// LumaForgeService (lumaforge/model) is LumaForge's one implementation of every operation. This
// adapter serves it through RESONANT's automation server: the same Unix-domain socket or
// loopback TCP endpoint, token, discovery file, sessions, permissions and audit trail as
// Resonant's (src/automation_api, ADR-000235), and the contract
// proto/resonant/v1/lumaforge/lumaforge_service.proto. Its dispatcher serves only the
// application group of resonant.v1 (ApplicationService, SessionService, AuditService) and
// LumaForgeService: a LumaForge process has no Resonant project to offer.
//
// Each operation is reached by name through the RPC of the permission it needs (read, modify,
// execute, files: lumaforge::requiredAccess). File operations are refused unless the host
// names a folder for them, and every path an operation is given must lie inside it.
//
// The adapter has no Qt. The host gives it the function that runs an operation and the
// executor that runs work on the thread owning the project: the window marshals to its GUI
// thread (so the window shows what automation changes), the headless host takes a lock.
#pragma once

#include <nlohmann/json.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace lumaforge {

class LumaForgeAutomation {
public:
    // Runs one LumaForgeService operation on the owner thread: {"ok", "result" | "error"}.
    using Call = std::function<nlohmann::json(const std::string& operation, const nlohmann::json& arguments)>;
    // The open project's state on the owner thread: {"id", "name", "path", "modified"} or {}.
    using ProjectState = std::function<nlohmann::json()>;
    using Executor = std::function<void(const std::function<void()>&)>;

    struct Options {
        std::string socketPath;          // empty with useDefaultSocket: the default per-user socket
        bool useDefaultSocket = true;
        std::string tcpAddress;          // "127.0.0.1:0", ...; empty: none
        std::string token;               // empty: $LUMAFORGE_AUTOMATION_TOKEN, else a new random token
        std::string tokenFile;           // empty: automation.token beside the socket
        std::string discoveryDirectory;  // empty: the default; "-": no discovery file
        std::string filesDirectory;      // non-empty: the files permission is offered, within this folder
        std::string host = "headless";   // "gui" or "headless"
    };

    LumaForgeAutomation(Call call, ProjectState state, Executor run);
    ~LumaForgeAutomation();
    LumaForgeAutomation(const LumaForgeAutomation&) = delete;
    LumaForgeAutomation& operator=(const LumaForgeAutomation&) = delete;

    // Starts the server. Returns an error message, or empty.
    std::string start(const Options& options);
    // Stops it; `whileWaiting` runs repeatedly meanwhile (the window processes its events there).
    void stop(const std::function<void()>& whileWaiting = {});
    bool running() const;

    // Where it listens, for the host to print: {"socket", "tcp", "tokenFile", "discoveryFile", "serverId", "pid"}.
    nlohmann::json endpoint() const;
    // The methods the dispatcher serves ("/resonant.v1.LumaForgeService/ReadLumaForge", ...).
    std::vector<std::string> methods() const;

    // The method that runs an access class ("read" -> "ReadLumaForge", ...).
    static std::string methodFor(const std::string& access);

private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace lumaforge
