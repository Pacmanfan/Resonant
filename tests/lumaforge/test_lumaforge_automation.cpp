// LumaForge's automation transport (REQ-CHAT-20261206-020, RES-LUMA-018, ADR-000337 decision 4):
// the contract lists LumaForgeService; every operation has its access class; a server in this
// process admits sessions, routes each operation to the RPC of its permission, refuses what the
// session or the server does not allow, and audits changes; the `lumaforge --serve` executable
// calculates a design and keeps files inside the folder it was given; the Python client reaches
// the same service. Built only with the automation API (Protocol Buffers).
#include <gtest/gtest.h>

#ifdef RESONANT_HAVE_AUTOMATION_API

#include "Client.h"
#include "LumaForgeAutomation.h"
#include "LumaForgeService.h"

#include "resonant/v1/application/application_service.pb.h"
#include "resonant/v1/automation/audit_service.pb.h"
#include "resonant/v1/automation/session_service.pb.h"
#include "resonant/v1/common/errors.pb.h"
#include "resonant/v1/lumaforge/lumaforge_service.pb.h"

#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/util/json_util.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>

#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>

using namespace lumaforge;
using nlohmann::json;
namespace api = resonant::automation_api;
namespace v1 = resonant::v1;
namespace fs = std::filesystem;

namespace {

constexpr int kOk = 0, kInvalidArgument = 3, kNotFound = 5, kPermissionDenied = 7;

fs::path examplesRoot()
{
    return fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge";
}

std::string readToken(const std::string& file)
{
    std::ifstream in(file);
    std::string token;
    std::getline(in, token);
    return token;
}

// One connection with one API session.
struct Caller {
    api::Client client;
    std::string session;
    int status = 0;
    v1::Error error;

    template <class Response, class Request>
    Response call(const std::string& method, Request request)
    {
        request.mutable_header()->set_session_id(session);
        const api::Reply r = client.call(method, request.SerializeAsString());
        status = r.status;
        error.Clear();
        if (!r.error.empty())
            error.ParseFromString(r.error);
        Response out;
        out.ParseFromString(r.payload);
        return out;
    }
    void open(const std::vector<v1::Permission>& permissions)
    {
        v1::OpenSessionRequest r;
        r.set_client_name("lumaforge test");
        for (v1::Permission p : permissions)
            r.add_requested_permissions(p);
        session = call<v1::OpenSessionResponse>("/resonant.v1.SessionService/OpenSession", r).session().session_id();
    }
    // An operation through the RPC `method` ("ReadLumaForge", ...): the result as JSON (null on a refusal).
    json op(const std::string& method, const std::string& operation, const json& arguments = json::object(), json* project = nullptr)
    {
        v1::LumaForgeOperationRequest r;
        r.set_operation(operation);
        EXPECT_TRUE(google::protobuf::util::JsonStringToMessage(arguments.dump(), r.mutable_arguments()).ok());
        const auto out = call<v1::LumaForgeOperationResponse>("/resonant.v1.LumaForgeService/" + method, r);
        if (status != kOk)
            return nullptr;
        std::string text;
        EXPECT_TRUE(google::protobuf::util::MessageToJsonString(out.result(), &text).ok());
        if (project) {
            std::string p;
            EXPECT_TRUE(google::protobuf::util::MessageToJsonString(out.project(), &p).ok());
            *project = json::parse(p);
        }
        return json::parse(text);
    }
};

// A LumaForgeService served in this process, as `lumaforge --serve` serves it.
struct InProcess {
    QTemporaryDir dir;
    LumaForgeService service{examplesRoot()};
    std::mutex owner;
    LumaForgeAutomation automation{[this](const std::string& op, const json& a) { return service.call(op, a); },
                                   [this] {
                                       return service.hasProject() ? json{{"id", service.project().info.id}, {"name", service.project().info.name},
                                                                          {"path", service.path().string()}, {"modified", service.modified()}}
                                                                   : json::object();
                                   },
                                   [this](const std::function<void()>& f) {
                                       std::lock_guard lock(owner);
                                       f();
                                   }};
    std::string start(const std::string& files = {})
    {
        LumaForgeAutomation::Options o;
        o.socketPath = QDir(dir.path()).filePath(QStringLiteral("s.sock")).toStdString();
        o.discoveryDirectory = "-";
        o.filesDirectory = files;
        return automation.start(o);
    }
    std::string socket() const { return automation.endpoint().value("socket", std::string()); }
    std::string token() const { return readToken(automation.endpoint().value("tokenFile", std::string())); }
};

QString lumaforgeExecutable()
{
    const QString fromEnvironment = qEnvironmentVariable("LUMAFORGE_EXECUTABLE");
    if (!fromEnvironment.isEmpty())
        return fromEnvironment;
    for (const QString& relative : {QStringLiteral("../../src/lumaforge/main/lumaforge"), QStringLiteral("lumaforge"),
                                    QStringLiteral("../../src/lumaforge/lumaforge")}) {
        const QString candidate = QDir(QCoreApplication::applicationDirPath()).filePath(relative);
        if (QFileInfo(candidate).isExecutable())
            return QDir::cleanPath(candidate);
    }
    return {};
}

}  // namespace

TEST(LumaAutomation, TheContractListsTheServiceAndEveryOperationHasItsMethod)
{
    std::ifstream in(LUMAFORGE_API_DESCRIPTORS, std::ios::binary);
    ASSERT_TRUE(in) << LUMAFORGE_API_DESCRIPTORS;
    google::protobuf::FileDescriptorSet set;
    ASSERT_TRUE(set.ParseFromIstream(&in));
    std::set<std::string> methods;
    for (const auto& file : set.file())
        if (file.package() == "resonant.v1")
            for (const auto& service : file.service())
                if (service.name() == "LumaForgeService")
                    for (const auto& m : service.method())
                        methods.insert(m.name());
    EXPECT_EQ(methods, (std::set<std::string>{"DescribeLumaForge", "ReadLumaForge", "ModifyLumaForge", "ExecuteLumaForge", "FilesLumaForge"}));

    std::set<std::string> classes;
    for (const OperationInfo& o : LumaForgeService::operations()) {
        const std::string access = operationAccess(o.name);
        classes.insert(access);
        EXPECT_TRUE(methods.count(LumaForgeAutomation::methodFor(access))) << o.name;
        // Every operation that changes the project is more than a read.
        if (o.mutating)
            EXPECT_NE(access, "read") << o.name;
    }
    EXPECT_EQ(classes, (std::set<std::string>{"read", "modify", "execute", "files"}));
    EXPECT_EQ(operationAccess("project.get"), "read");
    EXPECT_EQ(operationAccess("workflow.update"), "modify");
    EXPECT_EQ(operationAccess("design.run"), "execute");
    EXPECT_EQ(operationAccess("project.save"), "files");
    // A path or a directory makes any operation a file operation.
    EXPECT_EQ(requiredAccess("design.images", json::object()), "read");
    EXPECT_EQ(requiredAccess("design.images", {{"path", "pictures"}}), "files");
    EXPECT_EQ(requiredAccess("study.sweep", {{"path", ""}}), "execute");
}

TEST(LumaAutomation, AServerAdmitsSessionsRoutesOperationsByPermissionAndAuditsChanges)
{
    InProcess host;
    ASSERT_TRUE(host.dir.isValid());
    ASSERT_EQ(host.start(), "");
    Caller c;
    ASSERT_EQ(c.client.connectUnix(host.socket(), host.token()), "");

    // It is LumaForge, serving the application group and its own service, without files.
    const auto info = c.call<v1::GetApplicationInfoResponse>("/resonant.v1.ApplicationService/GetApplicationInfo", v1::GetApplicationInfoRequest());
    EXPECT_EQ(c.status, kOk);
    EXPECT_EQ(info.info().application_name(), "LumaForge");
    EXPECT_EQ(info.info().host(), "headless");
    std::map<std::string, bool> offered;
    for (const auto& [method, allowed] : c.client.discover())
        offered[method] = allowed;
    EXPECT_TRUE(offered.count("/resonant.v1.SessionService/OpenSession"));
    EXPECT_FALSE(offered.count("/resonant.v1.ProjectService/OpenProject")) << "a LumaForge server offers no Resonant project";
    EXPECT_TRUE(offered.at("/resonant.v1.LumaForgeService/ReadLumaForge"));
    EXPECT_TRUE(offered.at("/resonant.v1.LumaForgeService/ExecuteLumaForge"));
    EXPECT_FALSE(offered.at("/resonant.v1.LumaForgeService/FilesLumaForge")) << "started without a folder for files";

    // The description needs no session; an operation does.
    const auto described = c.call<v1::DescribeLumaForgeResponse>("/resonant.v1.LumaForgeService/DescribeLumaForge", v1::DescribeLumaForgeRequest());
    ASSERT_EQ(c.status, kOk);
    std::string text;
    ASSERT_TRUE(google::protobuf::util::MessageToJsonString(described.service(), &text).ok());
    const json service = json::parse(text);
    EXPECT_EQ(service["operations"].size(), LumaForgeService::operations().size());
    EXPECT_EQ(service["operations"][0].value("method", std::string()), "ReadLumaForge");
    EXPECT_NE(service.value("statement", std::string()).find("Geometric optics"), std::string::npos);
    EXPECT_TRUE(c.op("ReadLumaForge", "choices.list").is_null());
    EXPECT_NE(c.status, kOk) << "no session";

    c.open({v1::PERMISSION_READ, v1::PERMISSION_MODIFY, v1::PERMISSION_EXECUTE, v1::PERMISSION_FILES});
    ASSERT_FALSE(c.session.empty());
    json project;
    const json created = c.op("ModifyLumaForge", "project.new", {{"name", "Through the API"}}, &project);
    ASSERT_EQ(c.status, kOk) << c.error.message();
    EXPECT_EQ(created.value("name", std::string()), "Through the API");
    EXPECT_EQ(project.value("name", std::string()), "Through the API");
    EXPECT_FALSE(c.op("ModifyLumaForge", "workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "API"}}}}).is_null());
    EXPECT_FALSE(c.op("ModifyLumaForge", "workflow.update", {{"stage", 3}, {"settings", {{"distance", 0.5}}}}).is_null());
    EXPECT_EQ(host.service.project().target.text, "API") << "the same service as every other caller";

    // Each operation goes through the RPC of its permission, and says which one when it does not.
    EXPECT_TRUE(c.op("ModifyLumaForge", "project.get").is_null());
    EXPECT_EQ(c.status, kInvalidArgument);
    EXPECT_NE(c.error.message().find("ReadLumaForge"), std::string::npos) << c.error.message();
    EXPECT_TRUE(c.op("ReadLumaForge", "design.images", {{"path", "pictures"}}).is_null());
    EXPECT_EQ(c.status, kInvalidArgument);
    EXPECT_NE(c.error.message().find("FilesLumaForge"), std::string::npos) << c.error.message();
    EXPECT_TRUE(c.op("ReadLumaForge", "project.teleport").is_null());
    EXPECT_EQ(c.status, kNotFound);
    // The server allows no files, so the session does not hold the permission.
    EXPECT_TRUE(c.op("FilesLumaForge", "project.save", {{"path", "x.lumaforge"}}).is_null());
    EXPECT_EQ(c.status, kPermissionDenied);
    EXPECT_FALSE(fs::exists(fs::path(host.dir.path().toStdString()) / "x.lumaforge"));
    // A service error keeps its code: an unknown stage is an invalid argument.
    EXPECT_TRUE(c.op("ModifyLumaForge", "workflow.update", {{"stage", 9}, {"settings", json::object()}}).is_null());
    EXPECT_EQ(c.status, kInvalidArgument);

    // A calculation: the forward simulation of the blank, kept in the project.
    const json simulated = c.op("ExecuteLumaForge", "simulation.run", {{"quality", "preview"}});
    ASSERT_EQ(c.status, kOk) << c.error.message();
    const json record = c.op("ReadLumaForge", "simulation.get");
    ASSERT_EQ(c.status, kOk);
    EXPECT_TRUE(record.value("current", false)) << record.dump().substr(0, 400);
    EXPECT_EQ(host.service.project().history.size(), 1u);

    // A session that may only read cannot change the design.
    Caller reader;
    ASSERT_EQ(reader.client.connectUnix(host.socket(), host.token()), "");
    reader.open({v1::PERMISSION_READ});
    EXPECT_FALSE(reader.op("ReadLumaForge", "workflow.status").is_null());
    EXPECT_TRUE(reader.op("ModifyLumaForge", "project.rename", {{"name", "Taken over"}}).is_null());
    EXPECT_EQ(reader.status, kPermissionDenied);
    EXPECT_EQ(host.service.project().info.name, "Through the API");

    // Changes and calculations are in the audit trail, attributed to the session.
    v1::QueryAuditRequest q;
    q.set_session_id(c.session);
    const auto audit = c.call<v1::QueryAuditResponse>("/resonant.v1.AuditService/QueryAudit", q);
    ASSERT_EQ(c.status, kOk) << c.error.message();
    std::set<std::string> operations;
    for (const auto& r : audit.records())
        operations.insert(r.operation());
    EXPECT_TRUE(operations.count("lumaforge.project.new"));
    EXPECT_TRUE(operations.count("lumaforge.simulation.run"));
    EXPECT_FALSE(operations.count("lumaforge.project.get")) << "reads are not audited";
    host.automation.stop();
    EXPECT_FALSE(host.automation.running());
}

TEST(LumaAutomation, TheExecutableCalculatesADesignAndKeepsFilesInsideItsFolder)
{
    const QString exe = lumaforgeExecutable();
    ASSERT_FALSE(exe.isEmpty()) << "the lumaforge executable was not found";
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString files = QDir(dir.path()).filePath(QStringLiteral("files"));
    ASSERT_TRUE(QDir().mkpath(files));
    QProcess server;
    server.setProgram(exe);
    server.setArguments({QStringLiteral("--serve"), QStringLiteral("--socket"), QDir(dir.path()).filePath(QStringLiteral("s.sock")),
                         QStringLiteral("--no-discovery"), QStringLiteral("--allow-files"), files});
    server.start();
    ASSERT_TRUE(server.waitForStarted(10000));
    ASSERT_TRUE(server.waitForReadyRead(30000)) << server.readAllStandardError().toStdString();
    const json endpoint = json::parse(server.readLine().toStdString(), nullptr, false);
    ASSERT_TRUE(endpoint.is_object()) << server.readAllStandardError().toStdString();
    const std::string tokenFile = endpoint.value("tokenFile", std::string());
    EXPECT_TRUE(endpoint["discoveryFile"].is_null());

    Caller c;
    ASSERT_EQ(c.client.connectUnix(endpoint.value("socket", std::string()), readToken(tokenFile)), "");
    c.open({v1::PERMISSION_READ, v1::PERMISSION_MODIFY, v1::PERMISSION_EXECUTE, v1::PERMISSION_FILES});
    ASSERT_FALSE(c.op("ModifyLumaForge", "project.new", {{"name", "Served"}}).is_null()) << c.error.message();
    c.op("ModifyLumaForge", "workflow.update", {{"stage", 1}, {"settings", {{"kind", "text"}, {"text", "LUMA"}}}});
    c.op("ModifyLumaForge", "workflow.update", {{"stage", 3}, {"settings", {{"distance", 0.5}}}});
    c.op("ModifyLumaForge", "workflow.update", {{"stage", 5}, {"settings", {{"quality", "preview"}}}});
    for (int s = 1; s <= 4; ++s)
        ASSERT_FALSE(c.op("ModifyLumaForge", "workflow.confirm", {{"stage", s}}).is_null()) << s << ": " << c.error.message();

    // The inverse design, validated by its own forward simulation, through the transport.
    ASSERT_FALSE(c.op("ExecuteLumaForge", "design.run", {{"sensitivity", false}}).is_null()) << c.error.message();
    const json design = c.op("ReadLumaForge", "design.get");
    ASSERT_EQ(c.status, kOk) << c.error.message();
    EXPECT_TRUE(design.value("current", false));
    const json analysis = design["design"]["analysis"];
    EXPECT_GT(analysis["metrics"].value("ncc", 0.0), 0.5) << analysis.dump().substr(0, 600);
    EXPECT_GT(analysis["metrics"].value("ncc", 0.0), analysis["blankMetrics"].value("ncc", 1.0)) << "better than the unshaped blank";

    // Files: inside the folder, relative or absolute; never outside it.
    const json saved = c.op("FilesLumaForge", "project.save", {{"path", "served.lumaforge"}});
    ASSERT_EQ(c.status, kOk) << c.error.message();
    EXPECT_TRUE(QFileInfo::exists(QDir(files).filePath(QStringLiteral("served.lumaforge"))));
    EXPECT_EQ(saved.value("path", std::string()), QDir(files).filePath(QStringLiteral("served.lumaforge")).toStdString());
    const QString outside = QDir(dir.path()).filePath(QStringLiteral("outside.lumaforge"));
    EXPECT_TRUE(c.op("FilesLumaForge", "project.save", {{"path", "../outside.lumaforge"}}).is_null());
    EXPECT_EQ(c.status, kPermissionDenied);
    EXPECT_TRUE(c.op("FilesLumaForge", "project.save", {{"path", outside.toStdString()}}).is_null());
    EXPECT_EQ(c.status, kPermissionDenied);
    EXPECT_FALSE(QFileInfo::exists(outside));
    const json exported = c.op("FilesLumaForge", "fabrication.export", {{"directory", "mold"}, {"workflow", "negative-mold"}});
    ASSERT_EQ(c.status, kOk) << c.error.message();
    EXPECT_FALSE(QDir(QDir(files).filePath(QStringLiteral("mold"))).entryList(QDir::Files).isEmpty()) << exported.dump().substr(0, 400);

    // Run an example: the library's flagship checked against its versioned expectation.
    const json checked = c.op("ExecuteLumaForge", "examples.check", {{"id", "light-writes-a-word"}});
    ASSERT_EQ(c.status, kOk) << c.error.message();
    EXPECT_TRUE(checked.value("ok", false)) << checked.dump();

    // Stopped by a signal, it removes its socket and token file.
    server.terminate();
    ASSERT_TRUE(server.waitForFinished(30000));
    EXPECT_EQ(server.exitCode(), 0);
    EXPECT_FALSE(fs::exists(tokenFile));
    EXPECT_FALSE(fs::exists(endpoint.value("socket", std::string())));
}

TEST(LumaAutomation, ThePythonClientReachesTheService)
{
    const fs::path python = fs::path(LUMAFORGE_SOURCE_DIR) / "python";
    if (std::system("python3 -c 'import google.protobuf' >/dev/null 2>&1") != 0)
        GTEST_SKIP() << "python3 with protobuf is not installed";
    InProcess host;
    ASSERT_EQ(host.start(), "");
    const fs::path script = fs::path(host.dir.path().toStdString()) / "client.py";
    std::ofstream(script) << "import sys\n"
                             "from resonant_api import connect, load_contract\n"
                             "from google.protobuf.json_format import MessageToDict\n"
                             "contract = load_contract(open(sys.argv[1], 'rb').read())\n"
                             "with connect(socket_path=sys.argv[2], token=sys.argv[3], client_name='python', contract=contract,\n"
                             "             permissions=['read', 'modify']) as api:\n"
                             "    print('app', api.ApplicationService.GetApplicationInfo().info.application_name)\n"
                             "    api.LumaForgeService.ModifyLumaForge(operation='project.new', arguments={'name': 'From Python'})\n"
                             "    r = api.LumaForgeService.ReadLumaForge(operation='workflow.status')\n"
                             "    print('stage', int(MessageToDict(r.result)['current']), MessageToDict(r.project)['name'])\n";
    const std::string command = "PYTHONPATH='" + python.string() + "' python3 '" + script.string() + "' '" + LUMAFORGE_API_DESCRIPTORS + "' '" +
                                host.socket() + "' '" + host.token() + "' 2>&1";
    std::string output;
    std::unique_ptr<FILE, int (*)(FILE*)> pipe(popen(command.c_str(), "r"), pclose);
    ASSERT_TRUE(pipe);
    char buffer[4096];
    while (fgets(buffer, sizeof buffer, pipe.get()))
        output += buffer;
    EXPECT_EQ(pclose(pipe.release()), 0) << output;
    EXPECT_NE(output.find("app LumaForge"), std::string::npos) << output;
    EXPECT_NE(output.find("stage 1 From Python"), std::string::npos) << output;
    EXPECT_EQ(host.service.project().info.name, "From Python");
}

#else

TEST(LumaAutomation, NeedsTheAutomationApi)
{
    GTEST_SKIP() << "this build has no automation API (Protocol Buffers)";
}

#endif
