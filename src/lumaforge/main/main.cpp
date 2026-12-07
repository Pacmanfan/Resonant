// lumaforge: LumaForge's executable (REQ-CHAT-20261206-013, RES-LUMA-002). It starts on its own,
// without the RESONANT application: it links the RESONANT core and rendering libraries and
// LumaForge's own libraries, never the RESONANT application library.
//
//   lumaforge [project]      open the main window (and the project: a .lumaforge file or folder)
//   lumaforge --version      print the version and exit
//   lumaforge --smoke-test   start, show the main window, check the example library and the
//                            guide are found, print "LUMAFORGE READY <version>" and exit 0
//   lumaforge --build-examples <library> [--example <id>]
//                            make the example library's finished examples again from their
//                            recipes (ExampleBuilder): each design calculated, validated and
//                            saved, its thumbnail and expected metrics recorded in catalog.json
//   lumaforge --run-demo <id|letter|all> [--demo-output FOLDER] [--demo-parameters JSON]
//                            no window: compute Demo Studio demonstrations (DemoStudio.h), print
//                            each acceptance criterion and DEMO <id> PASSED|FAILED, write each run
//                            (manifest.json, views.json, pictures); exit 0 when all passed, 1 when
//                            one failed, 2 when one could not be computed
//   lumaforge --serve [--socket PATH | --no-socket] [--tcp ADDRESS] [--token-file PATH]
//                     [--discovery-dir FOLDER | --no-discovery] [--allow-files FOLDER] [--open PROJECT]
//                            no window: serve LumaForgeService through the automation server
//                            (proto/resonant/v1/lumaforge) until stopped; prints the endpoint as JSON
//   lumaforge --automation [...the same options] [project]
//                            the window, with its project served through the automation server
// The automation options exist when this build has the automation API (Protocol Buffers).
#include "DemoStudio.h"
#include "ExampleBuilder.h"
#include "LumaApplication.h"
#include "LumaMainWindow.h"
#include "LumaPaths.h"
#include "LumaPreferencesStore.h"
#include "LumaProjectController.h"
#include "LumaVersion.h"

#include "compute/ThreadPool.h"
#include "foundation/Version.h"

#ifdef RESONANT_HAVE_AUTOMATION_API
#include "LumaForgeAutomation.h"
#include "LumaForgeService.h"
#endif

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QTimer>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <memory>
#include <thread>
#include <mutex>
#include <thread>

namespace {

// lumaforge --run-demo: the same calculation as the Demo Studio window and `demos.run`.
int runDemos(const QString& which, const QString& output, const QString& parametersText)
{
    const QString folder = lumaforge::demosDirectory();
    if (folder.isEmpty()) {
        std::fprintf(stderr, "LUMAFORGE DEMO FAILED: the Demo Studio's demonstrations were not found (LUMAFORGE_DEMOS_DIR)\n");
        return 2;
    }
    auto catalogue = lumaforge::loadDemoCatalogue(folder.toStdString());
    if (!catalogue) {
        std::fprintf(stderr, "LUMAFORGE DEMO FAILED: %s\n", catalogue.message().c_str());
        return 2;
    }
    nlohmann::json parameters = nlohmann::json::object();
    if (!parametersText.isEmpty()) {
        parameters = nlohmann::json::parse(parametersText.toStdString(), nullptr, false);
        if (parameters.is_discarded() || !parameters.is_object()) {
            std::fprintf(stderr, "LUMAFORGE DEMO FAILED: --demo-parameters must be a JSON object\n");
            return 2;
        }
    }
    std::vector<const lumaforge::DemoInfo*> chosen;
    if (which == QStringLiteral("all")) {
        for (const lumaforge::DemoInfo& d : catalogue.value())
            if (d.available)
                chosen.push_back(&d);
    } else if (const lumaforge::DemoInfo* d = lumaforge::findDemo(catalogue.value(), which.toStdString())) {
        chosen.push_back(d);
    } else {
        std::fprintf(stderr, "LUMAFORGE DEMO FAILED: there is no demonstration '%s'\n", qPrintable(which));
        return 2;
    }
    int code = 0;
    // On every core but one, as the Demo Studio window and demos.run compute (REQ-CHAT-20261206-029:
    // the performance review found the command line computing on one core).
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    resonant::compute::ThreadPool pool(static_cast<int>(cores > 2 ? cores - 1 : cores));
    for (const lumaforge::DemoInfo* demo : chosen) {
        auto run = lumaforge::runDemo(*demo, chosen.size() == 1 ? parameters : nlohmann::json::object(), &pool);
        if (!run) {
            std::fprintf(stderr, "DEMO %s NOT COMPUTED: %s\n", demo->id.c_str(), run.message().c_str());
            code = 2;
            continue;
        }
        for (const lumaforge::DemoCriterion& c : run.value().criteria)
            std::printf("  %s %s: %s\n", c.result.passed ? "met" : "NOT MET", c.criterion.id.c_str(), c.result.message.c_str());
        const QString target = output.isEmpty() ? QDir(QStringLiteral("lumaforge-demo-runs")).filePath(QString::fromStdString(demo->id))
                               : chosen.size() == 1 ? output
                                                    : QDir(output).filePath(QString::fromStdString(demo->id));
        if (const resonant::Status written = lumaforge::writeDemoRun(run.value(), QDir(target).absolutePath().toStdString()); !written) {
            std::fprintf(stderr, "DEMO %s: the run could not be written: %s\n", demo->id.c_str(), written.message().c_str());
            code = 2;
        }
        std::printf("DEMO %s %s in %.1f s (%s)\n", demo->id.c_str(), run.value().passed ? "PASSED" : "FAILED", run.value().seconds,
                    qPrintable(QDir(target).absolutePath()));
        std::fflush(stdout);
        if (!run.value().passed && code == 0)
            code = 1;
    }
    return code;
}

}  // namespace

#ifdef RESONANT_HAVE_AUTOMATION_API
namespace {

std::atomic<bool> g_stop{false};
void onSignal(int)
{
    g_stop = true;
}

struct AutomationArguments {
    lumaforge::LumaForgeAutomation::Options options;
    QString open;
};

// The project as the automation reports it with each reply.
nlohmann::json projectState(const lumaforge::LumaForgeService& service, const std::string& path)
{
    if (!service.hasProject())
        return nlohmann::json::object();
    return {{"id", service.project().info.id}, {"name", service.project().info.name}, {"path", path}, {"modified", service.modified()}};
}

// lumaforge --serve: LumaForgeService without a window, one call at a time.
int serveHeadless(const AutomationArguments& args)
{
    const lumaforge::LumaPreferences preferences = lumaforge::loadLumaPreferences();
    lumaforge::LumaForgeService service(lumaforge::examplesDirectory(QString::fromStdString(preferences.examplesFolder)).toStdString());
    service.setDemosRoot(lumaforge::demosDirectory().toStdString());
    service.setPreferences(preferences);
    if (!args.open.isEmpty()) {
        const nlohmann::json opened = service.call("project.open", {{"path", args.open.toStdString()}});
        if (!opened.value("ok", false)) {
            std::fprintf(stderr, "lumaforge: %s\n", opened["error"].value("message", std::string("the project could not be opened")).c_str());
            return 1;
        }
    }
    std::mutex owner;  // the service is used by one thread at a time
    lumaforge::LumaForgeAutomation automation(
        [&service](const std::string& op, const nlohmann::json& a) { return service.call(op, a); },
        [&service] { return projectState(service, service.path().string()); },
        [&owner](const std::function<void()>& f) {
            std::lock_guard lock(owner);
            f();
        });
    lumaforge::LumaForgeAutomation::Options options = args.options;
    options.host = "headless";
    if (const std::string error = automation.start(options); !error.empty()) {
        std::fprintf(stderr, "lumaforge: %s\n", error.c_str());
        return 1;
    }
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    std::printf("%s\n", automation.endpoint().dump().c_str());
    std::fflush(stdout);
    while (!g_stop)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    automation.stop();
    return 0;
}

}  // namespace
#endif

int main(int argc, char** argv)
{
    lumaforge::configureLumaForgeBeforeApplication();
    // Serving without a window needs no display: a core application is enough.
    bool headless = false;
    for (int i = 1; i < argc; ++i)
        headless = headless || std::strcmp(argv[i], "--serve") == 0 || std::strcmp(argv[i], "--version") == 0 ||
                   std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0 ||
                   std::strncmp(argv[i], "--run-demo", 10) == 0;
    std::unique_ptr<QCoreApplication> app = headless ? std::make_unique<QCoreApplication>(argc, argv) : std::make_unique<QApplication>(argc, argv);
    QCoreApplication& application = *app;

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("LumaForge: computational optics. Shape Light. Create Form."));
    parser.addHelpOption();
    const QCommandLineOption version(QStringLiteral("version"), QStringLiteral("Print the version and exit."));
    const QCommandLineOption smoke(QStringLiteral("smoke-test"), QStringLiteral("Start, check the installation, print LUMAFORGE READY and exit."));
    const QCommandLineOption buildExamples(QStringLiteral("build-examples"),
                                           QStringLiteral("Make the example library's finished examples again from their recipes."),
                                           QStringLiteral("library"));
    const QCommandLineOption onlyExample(QStringLiteral("example"), QStringLiteral("With --build-examples: only this example."),
                                         QStringLiteral("id"));
    const QCommandLineOption runDemo(QStringLiteral("run-demo"),
                                     QStringLiteral("No window: compute a Demo Studio demonstration (an id, a letter or all) and write its run."),
                                     QStringLiteral("id"));
    const QCommandLineOption demoOutput(QStringLiteral("demo-output"),
                                        QStringLiteral("With --run-demo: the folder the run is written to (default lumaforge-demo-runs/<id>)."),
                                        QStringLiteral("folder"));
    const QCommandLineOption demoParameters(QStringLiteral("demo-parameters"), QStringLiteral("With --run-demo: the parameters as a JSON object."),
                                            QStringLiteral("json"));
    parser.addOption(version);
    parser.addOption(smoke);
    parser.addOption(runDemo);
    parser.addOption(demoOutput);
    parser.addOption(demoParameters);
    parser.addOption(buildExamples);
    parser.addOption(onlyExample);
#ifdef RESONANT_HAVE_AUTOMATION_API
    const QCommandLineOption serve(QStringLiteral("serve"), QStringLiteral("No window: serve LumaForgeService through the automation server until stopped."));
    const QCommandLineOption automationOption(QStringLiteral("automation"), QStringLiteral("Serve the window's project through the automation server."));
    const QCommandLineOption socket(QStringLiteral("socket"), QStringLiteral("The Unix-domain socket (default: lumaforge.sock in the per-user folder)."),
                                    QStringLiteral("path"));
    const QCommandLineOption noSocket(QStringLiteral("no-socket"), QStringLiteral("No Unix-domain socket (needs --tcp)."));
    const QCommandLineOption tcp(QStringLiteral("tcp"), QStringLiteral("Also listen on a loopback TCP address (127.0.0.1:PORT, [::1]:PORT, localhost:PORT)."),
                                 QStringLiteral("address"));
    const QCommandLineOption tokenFile(QStringLiteral("token-file"), QStringLiteral("Where the session token is written (0600)."), QStringLiteral("path"));
    const QCommandLineOption discoveryDir(QStringLiteral("discovery-dir"), QStringLiteral("Where the discovery file goes (default: the per-user folder)."),
                                          QStringLiteral("folder"));
    const QCommandLineOption noDiscovery(QStringLiteral("no-discovery"), QStringLiteral("Write no discovery file."));
    const QCommandLineOption allowFiles(QStringLiteral("allow-files"),
                                       QStringLiteral("Offer the files permission: open, save, import and export within this folder."),
                                       QStringLiteral("folder"));
    const QCommandLineOption openProjectOption(QStringLiteral("open"), QStringLiteral("With --serve: open this project first."), QStringLiteral("project"));
    for (const QCommandLineOption* o : {&serve, &automationOption, &socket, &noSocket, &tcp, &tokenFile, &discoveryDir, &noDiscovery, &allowFiles,
                                        &openProjectOption})
        parser.addOption(*o);
#endif
    parser.addPositionalArgument(QStringLiteral("project"), QStringLiteral("A .lumaforge project or project folder to open."), QStringLiteral("[project]"));
    parser.process(application);

#ifdef RESONANT_HAVE_AUTOMATION_API
    AutomationArguments automationArgs;
    automationArgs.options.socketPath = parser.value(socket).toStdString();
    automationArgs.options.useDefaultSocket = !parser.isSet(noSocket);
    automationArgs.options.tcpAddress = parser.value(tcp).toStdString();
    automationArgs.options.tokenFile = parser.value(tokenFile).toStdString();
    automationArgs.options.discoveryDirectory = parser.isSet(noDiscovery) ? std::string("-") : parser.value(discoveryDir).toStdString();
    automationArgs.options.filesDirectory = parser.value(allowFiles).toStdString();
    automationArgs.open = parser.value(openProjectOption);
    if (parser.isSet(serve))
        return serveHeadless(automationArgs);
#endif

    if (parser.isSet(version)) {
        std::printf("%s %s (RESONANT core %s)\n", lumaforge::kLumaForgeName, lumaforge::kLumaForgeVersion, resonant::kApplicationVersion);
        return 0;
    }

    if (parser.isSet(runDemo))
        return runDemos(parser.value(runDemo), parser.value(demoOutput), parser.value(demoParameters));

    if (parser.isSet(buildExamples)) {
        // No window: the examples are made through the service, as a script would.
        auto built = lumaforge::rebuildExampleLibrary(parser.value(buildExamples).toStdString(), parser.value(onlyExample).toStdString());
        if (!built) {
            std::fprintf(stderr, "LUMAFORGE EXAMPLES FAILED: %s\n", built.message().c_str());
            return 1;
        }
        for (const lumaforge::BuiltExample& b : built.value())
            std::printf("%s: similarity %.4f, structural similarity %.4f, light in the image %.4f (%s, %s quality) in %.0f s\n", b.id.c_str(),
                        b.metrics.ncc, b.metrics.ssim, b.metrics.efficiency, b.metrics.verdict.c_str(), b.metrics.quality.c_str(), b.seconds);
        return 0;
    }

    if (headless) {
        std::fprintf(stderr, "lumaforge: this option needs the window\n");
        return 2;
    }
    QApplication& gui = static_cast<QApplication&>(application);
    const lumaforge::LumaPreferences preferences = lumaforge::loadLumaPreferences();
    lumaforge::initializeLumaForge(gui, QString::fromStdString(preferences.theme), QString::fromStdString(preferences.logLevel),
                                   preferences.logToFile && !parser.isSet(smoke));

    lumaforge::LumaMainWindow window;
    window.show();

    if (parser.isSet(smoke)) {
        window.setInteractive(false);
        const QString examples = lumaforge::examplesDirectory(QString::fromStdString(preferences.examplesFolder));
        const QString guide = lumaforge::documentationDirectory();
        const QString demos = lumaforge::demosDirectory();
        QApplication::processEvents();
        std::printf("examples: %s\nguide: %s\ndemos: %s\n", examples.isEmpty() ? "(not found)" : qPrintable(examples),
                    guide.isEmpty() ? "(not found)" : qPrintable(guide), demos.isEmpty() ? "(not found)" : qPrintable(demos));
        // A new design must open in the workspace: the whole window stack works.
        if (!window.newDesign() || window.page() != lumaforge::LumaMainWindow::Page::Workspace) {
            std::fprintf(stderr, "LUMAFORGE FAILED: a new design did not open\n");
            return 1;
        }
        QApplication::processEvents();
        std::printf("LUMAFORGE READY %s\n", lumaforge::kLumaForgeVersion);
        std::fflush(stdout);
        window.controller().close();
        return 0;
    }

    const QStringList arguments = parser.positionalArguments();
    if (!arguments.isEmpty())
        QTimer::singleShot(0, &window, [&window, path = arguments.first()] { window.openProject(path); });

#ifdef RESONANT_HAVE_AUTOMATION_API
    // The window's project through the automation server: every call runs on the window's thread
    // through its controller, so the window shows what automation changes.
    std::unique_ptr<lumaforge::LumaForgeAutomation> automation;
    if (parser.isSet(automationOption)) {
        lumaforge::LumaProjectController* controller = &window.controller();
        automation = std::make_unique<lumaforge::LumaForgeAutomation>(
            [controller](const std::string& op, const nlohmann::json& a) { return controller->reply(op, a); },
            [controller] { return projectState(controller->service(), controller->path().toStdString()); },
            [&window](const std::function<void()>& f) { QMetaObject::invokeMethod(&window, [&f] { f(); }, Qt::BlockingQueuedConnection); });
        lumaforge::LumaForgeAutomation::Options options = automationArgs.options;
        options.host = "gui";
        if (const std::string error = automation->start(options); !error.empty()) {
            std::fprintf(stderr, "lumaforge: the automation server could not start: %s\n", error.c_str());
            return 1;
        }
        std::printf("%s\n", automation->endpoint().dump().c_str());
        std::fflush(stdout);
        QObject::connect(&gui, &QCoreApplication::aboutToQuit, [&automation] { automation->stop([] { QCoreApplication::processEvents(); }); });
    }
#endif
    return gui.exec();
}
