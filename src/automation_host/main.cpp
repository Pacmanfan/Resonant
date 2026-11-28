// resonant-automation: the headless automation host and the command line of
// the automation API (REQ-CHAT-20261126-012, ADR-000216; REQ-CHAT-20261128-003,
// ADR-000235). One project with its undo history and jobs, the application
// services, and the Dispatcher that every caller shares; no window.
//
//   resonant-automation [serve] [--socket PATH | --no-socket] [--tcp HOST:PORT]
//                       [--token-file PATH] [--discovery-dir DIR | --no-discovery]
//                       [--project FILE] [--project-dir DIR] [--allow-files]
//                       [--admin] [--workers N]
//       runs the built-in automation server on the project. On start it prints
//       one JSON line: {"socket": ..., "tcp": ..., "tokenFile": ...,
//       "discoveryFile": ..., "pid": ...}. The token itself is only written to
//       the token file (0600), never printed.
//   resonant-automation call METHOD [JSON] [--project FILE [--save]]
//                       [--project-dir DIR] [--max-items N] [--timeout S]
//       makes one call in this process through the same Dispatcher, acting as
//       the application (like a Python project), and prints the response as
//       JSON. A streaming method prints one JSON line per message.
//   resonant-automation methods
//       lists the contract's methods with their permission.
#include "Dispatcher.h"
#include "JsonCall.h"
#include "Server.h"
#include "foundation/Version.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <thread>

namespace {

std::atomic<bool> g_stop{false};

void onSignal(int)
{
    g_stop = true;
}

void usage()
{
    std::cout << "resonant-automation " << resonant::kApplicationVersion
              << ": the headless Resonant automation host and command line\n\n"
                 "resonant-automation [serve] [options]   run the built-in automation server\n"
                 "  --socket PATH       the Unix-domain socket (default: $XDG_RUNTIME_DIR/resonant/automation.sock)\n"
                 "  --no-socket         no Unix-domain socket (then --tcp is needed)\n"
                 "  --tcp HOST:PORT     also listen on a loopback TCP port (127.0.0.1, ::1 or localhost; port 0: any free one)\n"
                 "  --token-file PATH   where the access token is written, mode 0600 (default: beside the socket)\n"
                 "                      RESONANT_AUTOMATION_TOKEN sets the token instead of a random one\n"
                 "  --discovery-dir DIR where the discovery file goes (default: $XDG_RUNTIME_DIR/resonant/servers)\n"
                 "  --no-discovery      write no discovery file\n"
                 "  --project FILE      open this project (default: a new, empty project)\n"
                 "  --project-dir DIR   the directory remote clients may open and save projects in\n"
                 "  --allow-files       grant remote sessions the files permission (needs --project-dir)\n"
                 "  --admin             grant remote sessions the admin permission (all sessions' audit, all sessions)\n"
                 "  --workers N         simulation worker threads (default 2)\n\n"
                 "resonant-automation call METHOD [JSON] [options]   one call in this process, printed as JSON\n"
                 "  METHOD              /resonant.v1.Service/Method (or Service/Method, or Service.Method)\n"
                 "  JSON                the request in the proto3 JSON mapping (default {})\n"
                 "  --project FILE      the project to call on (default: a new, empty project)\n"
                 "  --save              save the project back to --project after a successful call\n"
                 "  --project-dir DIR   the directory the call may open and save projects in\n"
                 "  --max-items N       a streaming method stops after N messages (default 1000)\n"
                 "  --timeout S         a streaming method stops after S seconds (default 10)\n\n"
                 "resonant-automation methods   list the contract's methods\n";
}

std::string writeTokenFile(const std::string& path, const std::string& token)
{
    const mode_t previous = ::umask(0177);
    std::ofstream out(path, std::ios::trunc);
    out << token << "\n";
    out.close();
    ::umask(previous);
    ::chmod(path.c_str(), 0600);
    return out ? std::string() : "the token file could not be written";
}

// "/resonant.v1.SceneService/GetObject", "SceneService/GetObject" or "SceneService.GetObject".
std::string fullMethodName(std::string m)
{
    if (!m.empty() && m.front() == '/')
        return m;
    if (m.find('/') == std::string::npos) {
        const auto dot = m.rfind('.');
        if (dot != std::string::npos)
            m[dot] = '/';
    }
    if (m.rfind("resonant.v1.", 0) != 0)
        m = "resonant.v1." + m;
    return "/" + m;
}

std::unique_ptr<resonant::Project> openProject(const std::string& file)
{
    using namespace resonant;
    if (file.empty())
        return Project::createNew("Automation");
    auto loaded = loadProjectFile(file);
    if (!loaded) {
        std::cerr << "the project could not be opened: " << loaded.message() << "\n";
        return nullptr;
    }
    return std::move(loaded.value().project);
}

}  // namespace

int main(int argc, char** argv)
{
    using namespace resonant;
    namespace fs = std::filesystem;
    std::string mode = "serve";
    int first = 1;
    if (argc > 1 && (std::string(argv[1]) == "serve" || std::string(argv[1]) == "call" || std::string(argv[1]) == "methods")) {
        mode = argv[1];
        first = 2;
    }
    std::string socketPath = automation_api::Server::defaultSocketPath(), tcpAddress, discoveryDir = automation_api::Server::defaultDiscoveryDirectory();
    std::string tokenFile, projectFile, projectDir, method, requestJson;
    bool allowFiles = false, admin = false, save = false;
    unsigned workers = 2;
    long maxItems = 1000;
    double timeout = 10.0;
    for (int k = first; k < argc; ++k) {
        const std::string a = argv[k];
        const auto next = [&]() -> std::string {
            if (k + 1 >= argc) {
                std::cerr << a << " needs a value\n";
                std::exit(2);
            }
            return argv[++k];
        };
        if (a == "--socket")
            socketPath = next();
        else if (a == "--no-socket")
            socketPath.clear();
        else if (a == "--tcp")
            tcpAddress = next();
        else if (a == "--token-file")
            tokenFile = next();
        else if (a == "--discovery-dir")
            discoveryDir = next();
        else if (a == "--no-discovery")
            discoveryDir.clear();
        else if (a == "--project")
            projectFile = next();
        else if (a == "--project-dir")
            projectDir = next();
        else if (a == "--allow-files")
            allowFiles = true;
        else if (a == "--admin")
            admin = true;
        else if (a == "--save")
            save = true;
        else if (a == "--workers")
            workers = static_cast<unsigned>(std::max(1, std::atoi(next().c_str())));
        else if (a == "--max-items")
            maxItems = std::max(1L, std::atol(next().c_str()));
        else if (a == "--timeout")
            timeout = std::max(0.1, std::atof(next().c_str()));
        else if (a == "--help" || a == "-h") {
            usage();
            return 0;
        } else if (mode == "call" && method.empty() && a.rfind("--", 0) != 0)
            method = fullMethodName(a);
        else if (mode == "call" && requestJson.empty() && a.rfind("--", 0) != 0)
            requestJson = a;
        else {
            std::cerr << "unknown option " << a << " (see --help)\n";
            return 2;
        }
    }
    if (allowFiles && projectDir.empty()) {
        std::cerr << "--allow-files needs --project-dir (remote file access stays within one directory)\n";
        return 2;
    }
    if (mode == "call" && method.empty()) {
        std::cerr << "call needs a METHOD (resonant-automation methods lists them)\n";
        return 2;
    }
    if (save && projectFile.empty()) {
        std::cerr << "--save needs --project\n";
        return 2;
    }

    std::unique_ptr<Project> project = mode == "methods" ? Project::createNew("Automation") : openProject(projectFile);
    if (!project)
        return 1;
    services::OwnedProjectHost host(std::move(project), workers);
    services::Session session(host, mode == "serve" ? "headless" : "command line");
    host.setSession(&session);
    if (!projectFile.empty())
        host.setFilePath(fs::absolute(projectFile).string());
    if (!projectDir.empty())
        session.services().project.setProjectDirectory(fs::absolute(projectDir).string());

    std::uint32_t policy = services::kDefaultRemotePermissions;
    if (allowFiles)
        policy |= static_cast<std::uint32_t>(services::Permission::Files);
    if (admin)
        policy |= static_cast<std::uint32_t>(services::Permission::Admin);
    std::mutex owner;  // the session is used by one thread at a time
    automation_api::Dispatcher dispatcher(
        session,
        [&owner](const std::function<void()>& f) {
            std::lock_guard lock(owner);
            f();
        },
        policy);

    if (mode == "methods") {
        for (const automation_api::MethodInfo& m : dispatcher.methods())
            std::cout << m.method << "  " << services::toString(m.permission) << (m.mutating ? "  mutating" : "") << (m.streaming ? "  streaming" : "")
                      << "\n";
        return 0;
    }

    if (mode == "call") {
        // The command line acts as the application on its own project, like a Python project: same
        // Dispatcher, same services, same validation and audit trail, attributed to the command line.
        const automation_api::MethodInfo* info = dispatcher.method(method);
        automation_api::JsonReply reply;
        if (info && info->streaming) {
            std::atomic<bool> stop{false};
            long items = 0;
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::duration<double>(timeout);
            std::thread watchdog([&] {
                while (!stop && std::chrono::steady_clock::now() < deadline)
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                stop = true;
            });
            reply = automation_api::streamJson(
                dispatcher, method, requestJson, services::Interface::Cli,
                [&](const std::string& line) {
                    std::cout << line << "\n";
                    if (++items < maxItems)
                        return true;
                    stop = true;
                    return false;
                },
                &stop);
            const bool stoppedHere = stop.exchange(true);  // by --timeout or --max-items
            watchdog.join();
            std::cout.flush();
            if (stoppedHere && (reply.status == 14 || reply.status == 1))
                reply.status = 0;  // the stream was ended here, not by a failure
        } else {
            reply = automation_api::callJson(dispatcher, method, requestJson, services::Interface::Cli);
            if (reply.status == 0)
                std::cout << reply.json << "\n";
        }
        if (reply.status != 0) {
            std::cerr << reply.json << "\n";
            return 1;
        }
        {
            std::lock_guard lock(owner);
            session.collectFinishedJobs();
        }
        if (save) {
            if (auto saved = saveProjectFile(host.project(), projectFile); !saved) {
                std::cerr << "the project could not be saved: " << saved.message() << "\n";
                return 1;
            }
        }
        return 0;
    }

    std::string token;
    if (const char* fromEnv = std::getenv("RESONANT_AUTOMATION_TOKEN"); fromEnv && *fromEnv)
        token = fromEnv;
    else
        token = automation_api::Server::newToken();
    if (token.empty()) {
        std::cerr << "no random source for the token\n";
        return 1;
    }
    if (socketPath.empty() && tcpAddress.empty()) {
        std::cerr << "--no-socket needs --tcp\n";
        return 2;
    }
    if (tokenFile.empty())
        tokenFile = socketPath.empty() ? (fs::path(automation_api::Server::defaultSocketPath()).parent_path() / "automation.token").string()
                                       : (fs::path(socketPath).parent_path() / "automation.token").string();
    automation_api::Server server(dispatcher);
    automation_api::Server::Options options;
    options.socketPath = socketPath;
    options.tcpAddress = tcpAddress;
    options.token = token;
    options.host = "headless";
    options.tokenFile = fs::absolute(tokenFile).string();
    options.discoveryDirectory = discoveryDir;
    if (const std::string error = server.start(options); !error.empty()) {
        std::cerr << error << "\n";
        return 1;
    }
    if (const std::string error = writeTokenFile(tokenFile, token); !error.empty()) {
        std::cerr << error << "\n";
        server.stop();
        return 1;
    }
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    const auto orNull = [](const std::string& s) { return s.empty() ? nlohmann::json(nullptr) : nlohmann::json(s); };
    std::cout << nlohmann::json{{"socket", orNull(server.socketPath())},
                                {"tcp", orNull(server.tcpAddress())},
                                {"tokenFile", tokenFile},
                                {"discoveryFile", orNull(server.discoveryFile())},
                                {"serverId", server.serverId()},
                                {"pid", ::getpid()}}
                     .dump()
              << std::endl;

    // The owner loop: finished jobs are collected here (results, applied workflow changes).
    while (!g_stop) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::lock_guard lock(owner);
        session.collectFinishedJobs();
    }
    server.stop();
    std::error_code ec;
    fs::remove(tokenFile, ec);
    // Jobs still running are cancelled with the host.
    for (const JobInfo& info : host.jobs().jobs())
        if (!isFinished(info.state))
            host.jobs().cancel(info.id);
    return 0;
}
