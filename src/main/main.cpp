// Resonant - Wave Field Engineering Studio. Program entry point.
#include "Application.h"
#include "AcousticController.h"
#include "AcousticsPanel.h"
#include "FdtdController.h"
#include "FdtdPanel.h"
#include "EssentialChecks.h"
#include "MainWindow.h"
#include "AutomationServer.h"
#include "OptimizationController.h"
#include "OptimizationPanel.h"
#include "MechanicsController.h"
#include "EmController.h"
#include "EmPanel.h"
#include "ExperimentsController.h"
#include "ExperimentsPanel.h"
#include "MechanicsPanel.h"
#include "ViewportWidget.h"
#include "DemoAssetCapture.h"
#include "DemoController.h"
#include "HelpWindow.h"
#include "ResourcePaths.h"
#include "RuntimeDiagnostics.h"
#include "demo/Assets.h"
#include "demo/Coverage.h"
#include "demo/Demo.h"
#include "demo/Package.h"
#include "demo/Recording.h"
#include "render/Renderer.h"
#include "foundation/Log.h"
#include "foundation/Version.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDockWidget>
#include <QMessageBox>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>

#include <atomic>
#include <csignal>
#include <memory>

#include <QElapsedTimer>
#include <QSurfaceFormat>

#include <cstdio>

namespace {

// SIGINT / SIGTERM: the first ends the event loop, so the window's normal teardown runs
// (the automation server stops and removes its socket, token file and discovery file).
// Unsaved changes are not saved, as before when the signal ended the process, and there
// is no prompt: nobody may be there to answer it. A second signal ends the process at once.
std::atomic<int> g_stopSignals{0};
std::atomic<int> g_stopSignal{0};

extern "C" void onStopSignal(int signal)
{
    g_stopSignal = signal;
    if (g_stopSignals.fetch_add(1) > 0) {
        std::signal(signal, SIG_DFL);
        std::raise(signal);
    }
}

}  // namespace

int main(int argc, char** argv)
{
    resonant_app::configureBeforeApplication();
    QApplication application(argc, argv);
    std::signal(SIGINT, onStopSignal);
    std::signal(SIGTERM, onStopSignal);
    QTimer stopWatcher;
    QObject::connect(&stopWatcher, &QTimer::timeout, &application, [] {
        // exit(), not quit(): quit() would ask the windows to close, and a window with unsaved
        // changes answers with a prompt.
        if (g_stopSignals.load() > 0)
            QCoreApplication::exit(128 + g_stopSignal.load());
    });
    stopWatcher.start(100);

    // Everything logged also goes to standard error, so a failure before
    // the console panel exists is still visible.
    resonant::Logger::global().addSink([](const resonant::LogEntry& entry) {
        std::fprintf(stderr, "%s\n", resonant::formatLogEntry(entry).c_str());
    });
    resonant_app::logStartup(application);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Resonant - Wave Field Engineering Studio"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("project"), QStringLiteral("Project file to open."), QStringLiteral("[project]"));
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"),
        QStringLiteral("Save an image of the main window to <file> once it is shown, then exit."), QStringLiteral("file"));
    parser.addOption(screenshotOption);
    const QCommandLineOption runFieldOption(
        QStringLiteral("run-field"),
        QStringLiteral("Run the field simulation of the project's first field region after opening it."));
    parser.addOption(runFieldOption);
    const QCommandLineOption runFullWaveOption(
        QStringLiteral("run-full-wave"),
        QStringLiteral("Run the full-wave (FDTD) solver on the project's first field region after opening it."));
    parser.addOption(runFullWaveOption);
    const QCommandLineOption runMechanicsOption(
        QStringLiteral("run-mechanics"),
        QStringLiteral("Run a mechanical analysis (modal, harmonic, transient or static) of the project's first structure after opening it."),
        QStringLiteral("analysis"));
    parser.addOption(runMechanicsOption);
    const QCommandLineOption runEmOption(
        QStringLiteral("run-em"),
        QStringLiteral("After opening the project: 'field' evaluates the analytical electromagnetic field on its first region, 'pattern' "
                       "shows the 3D pattern of its first antenna or array, 'full-wave' runs the Yee solver on its first region."),
        QStringLiteral("what"));
    parser.addOption(runEmOption);
    const QCommandLineOption runExperimentOption(
        QStringLiteral("run-experiment"),
        QStringLiteral("After opening the (saved) project: run its experiment with this id (or its first experiment for 'first'). "
                       "An experiment with physical outputs runs only with --authorize-output."),
        QStringLiteral("id"));
    parser.addOption(runExperimentOption);
    const QCommandLineOption authorizeOutputOption(
        QStringLiteral("authorize-output"),
        QStringLiteral("Authorize the physical outputs of the --run-experiment run, as this operator (an explicit act: outputs are never "
                       "started without it)."),
        QStringLiteral("operator"));
    parser.addOption(authorizeOutputOption);
    const QCommandLineOption runOptimizationOption(
        QStringLiteral("run-optimization"),
        QStringLiteral("After opening the project: run its optimization problem with this id (or its first problem for 'first') in the "
                       "Optimization Studio and log the outcome."),
        QStringLiteral("id"));
    parser.addOption(runOptimizationOption);
    const QCommandLineOption runDemoOption(
        QStringLiteral("run-demo"),
        QStringLiteral("Run the Demo Studio demonstration with this profile id unattended (narration pauses pass), write its run manifest, "
                       "then exit (status 0 when it completed)."),
        QStringLiteral("profile"));
    parser.addOption(runDemoOption);
    const QCommandLineOption demoOutputOption(QStringLiteral("demo-output"),
                                              QStringLiteral("Where --run-demo writes its screenshots and run manifest."), QStringLiteral("directory"));
    parser.addOption(demoOutputOption);
    const QCommandLineOption demoFramesOption(
        QStringLiteral("demo-frames"),
        QStringLiteral("With --run-demo: capture the window at this many frames per second into <run folder>/frames, each frame tied to its "
                       "time and step in frames/frames.json (for assembling a video; no encoder is run)."),
        QStringLiteral("fps"));
    parser.addOption(demoFramesOption);
    const QCommandLineOption demoVideoOption(
        QStringLiteral("demo-video"),
        QStringLiteral("With --run-demo or --run-tour: write a narrated video into the run folder. Each narrated step holds for the duration of "
                       "its narration; the narration is in the picture and spoken (a recorded voice-over of the step, else espeak-ng, else text "
                       "only). The video is assembled by ffmpeg; without it the frames and clips are kept and the command fails."));
    parser.addOption(demoVideoOption);
    const QCommandLineOption demoVoiceOption(
        QStringLiteral("demo-voice"),
        QStringLiteral("With --demo-video: 'auto' (the default: a recorded voice-over, else espeak-ng, else none) or 'off' (on-screen narration only)."),
        QStringLiteral("auto|off"), QStringLiteral("auto"));
    parser.addOption(demoVoiceOption);
    const QCommandLineOption runTourOption(
        QStringLiteral("run-tour"),
        QStringLiteral("Run the demonstrations of this tour (demos/tours) one after the other, unattended, each with its run manifest, and write "
                       "the tour's manifest; with --demo-video also one video of the whole tour."),
        QStringLiteral("tour id"));
    parser.addOption(runTourOption);
    const QCommandLineOption demoCompositionOption(
        QStringLiteral("demo-composition"),
        QStringLiteral("With --run-demo or --run-tour: what a recording shows. 'workspace' (the default): the whole window. 'presentation': the "
                       "clean layout - the viewport, the narration, callouts and only the panels a step shows."),
        QStringLiteral("workspace|presentation"), QStringLiteral("workspace"));
    parser.addOption(demoCompositionOption);
    const QCommandLineOption demoClockOption(
        QStringLiteral("demo-clock"),
        QStringLiteral("With --demo-frames or --demo-video: the clock the frames follow. 'wall' (the default): a timer takes them at the rate, "
                       "each at the time it was taken. 'frames': the frame scheduler - frame k at k / rate on the run's clock, each taken when "
                       "the previous one was saved, calculations taking no time on that clock and holds, narration and animations counted in "
                       "frames: the same configuration gives the same frames on any machine, rendered offline when it is slower than real time."),
        QStringLiteral("clock"), QStringLiteral("wall"));
    parser.addOption(demoClockOption);
    const QCommandLineOption compareRunsOption(
        QStringLiteral("compare-demo-runs"),
        QStringLiteral("Compare two recorded runs of a demonstration, given as --compare-demo-runs <first run folder> <second run folder>: the "
                       "same frames at the same times with the same pictures, configuration, versions, datasets, seeds and results. Prints what "
                       "differs and exits (status 0 when the second reproduces the first)."),
        QStringLiteral("first run folder"));
    parser.addOption(compareRunsOption);
    // Demonstration versions and packages (RES-DEMO-030): no main window.
    const QCommandLineOption migrateDemoOption(
        QStringLiteral("migrate-demo"),
        QStringLiteral("Read a demonstration file (profile, sequence, tour, package manifest) through the migrations to the version this "
                       "Resonant writes and print what changed; with --migrate-demo-output also write the migrated file (it may be the same "
                       "file). Exits 0 when the file is current or was migrated, 1 when it cannot be read."),
        QStringLiteral("file"));
    parser.addOption(migrateDemoOption);
    const QCommandLineOption migrateOutputOption(QStringLiteral("migrate-demo-output"),
                                                 QStringLiteral("With --migrate-demo: where the migrated file is written."), QStringLiteral("file"));
    parser.addOption(migrateOutputOption);
    const QCommandLineOption exportDemoOption(
        QStringLiteral("export-demo"),
        QStringLiteral("Export a demonstration as a package into the folder given by --demo-package-output: its definition, the projects it "
                       "opens, its datasets, camera bookmarks, narration, sounds, notes, README.md and the asset manifest package.json. Your own "
                       "files and datasets marked not redistributable are left out unless --include-private-data states the authorization."),
        QStringLiteral("demonstration id"));
    parser.addOption(exportDemoOption);
    const QCommandLineOption packageOutputOption(QStringLiteral("demo-package-output"),
                                                 QStringLiteral("With --export-demo: the new or empty folder the package is written into."),
                                                 QStringLiteral("folder"));
    parser.addOption(packageOutputOption);
    const QCommandLineOption includePrivateOption(
        QStringLiteral("include-private-data"),
        QStringLiteral("With --export-demo: include your own files and data that may not be passed on; the text states who authorized it and "
                       "on which terms, and is recorded in the package."),
        QStringLiteral("authorization"));
    parser.addOption(includePrivateOption);
    const QCommandLineOption importDemoOption(
        QStringLiteral("import-demo"),
        QStringLiteral("Check a demonstration package (every listed file and its SHA-256, the demonstration loading, older formats migrated) "
                       "and import it into your demonstrations; with --replace-demo an earlier import of it is replaced."),
        QStringLiteral("folder"));
    parser.addOption(importDemoOption);
    const QCommandLineOption replaceDemoOption(QStringLiteral("replace-demo"), QStringLiteral("With --import-demo: replace an earlier import."));
    parser.addOption(replaceDemoOption);
    const QCommandLineOption demoCoverageOption(
        QStringLiteral("demo-coverage"),
        QStringLiteral("Assess the demonstration coverage registry (demos/coverage.json) against the demonstrations, the help and the "
                       "screenshots, and write the report (docs/demos/DEMONSTRATION_COVERAGE.md) to the file given. Exits 1 when the "
                       "registry names something missing or a demonstration that does not show what it is listed for."),
        QStringLiteral("report file"));
    parser.addOption(demoCoverageOption);
    // Demonstration assets and the catalog (RES-DEMO-010, REQ-CHAT-20261128-055).
    const QCommandLineOption demoCatalogOption(
        QStringLiteral("demo-catalog"),
        QStringLiteral("Write the demonstration catalog (docs/demos/DEMO_CATALOG.md) to the file given, from the demonstrations and their "
                       "assets (demos/assets). Exits 1 when an asset record does not match its folder."),
        QStringLiteral("catalog file"));
    parser.addOption(demoCatalogOption);
    const QCommandLineOption demoAssetsOption(
        QStringLiteral("demo-assets"),
        QStringLiteral("With --run-demo: when the run completes, write the demonstration's kept assets into <folder>/<id> (demos/assets in "
                       "the source tree): a preview captured from the window after the preview step, its thumbnail, the run's scientific "
                       "result summary and the asset record (assets.json) with each file's provenance and SHA-256. A failed run writes nothing."),
        QStringLiteral("folder"));
    parser.addOption(demoAssetsOption);
    const QCommandLineOption demoPreviewStepOption(
        QStringLiteral("demo-preview-step"),
        QStringLiteral("With --demo-assets: the step after which the preview is captured (default: the step the asset record names, else "
                       "the last step)."),
        QStringLiteral("step id"));
    parser.addOption(demoPreviewStepOption);
    // Recording quality and the presentation package (RES-DEMO-020).
    const QCommandLineOption recordingProfileOption(
        QStringLiteral("recording-profile"),
        QStringLiteral("With --run-demo or --run-tour: record with a profile - preview, standard, high-quality, presentation or "
                       "high-resolution (size, rate, encoder, antialiasing, rendering quality, clock, composition); the options below change "
                       "single settings. 'list' prints the profiles and exits."),
        QStringLiteral("profile"));
    parser.addOption(recordingProfileOption);
    const QCommandLineOption demoCrfOption(QStringLiteral("demo-crf"),
                                           QStringLiteral("H.264's quality factor of the video, 0 (lossless) to 51; lower is better and larger (20)."),
                                           QStringLiteral("crf"));
    parser.addOption(demoCrfOption);
    const QCommandLineOption demoBitrateOption(QStringLiteral("demo-bitrate"),
                                               QStringLiteral("A target bitrate of the video in kbit/s instead of the quality factor."),
                                               QStringLiteral("kbps"));
    parser.addOption(demoBitrateOption);
    const QCommandLineOption demoPresetOption(
        QStringLiteral("demo-preset"), QStringLiteral("The encoder's effort: ultrafast ... medium ... veryslow (slower: smaller for the same quality)."),
        QStringLiteral("preset"));
    parser.addOption(demoPresetOption);
    const QCommandLineOption demoAntialiasingOption(QStringLiteral("demo-antialiasing"),
                                                    QStringLiteral("Samples per pixel of the 3D viewport's antialiasing: 0, 2, 4 (the default), 8 or 16."),
                                                    QStringLiteral("samples"));
    parser.addOption(demoAntialiasingOption);
    const QCommandLineOption demoRenderQualityOption(
        QStringLiteral("demo-render-quality"),
        QStringLiteral("'standard' or 'high': the samples along a ray of the volume rendering (the Living Wave Engine)."), QStringLiteral("quality"));
    parser.addOption(demoRenderQualityOption);
    const QCommandLineOption demoPackageOption(
        QStringLiteral("demo-package"),
        QStringLiteral("With --run-demo: also write a presentation package (<run folder>/package): the video, subtitles, a thumbnail, the "
                       "manifests, the results, screenshots, presenter notes and how to make the recording again."));
    parser.addOption(demoPackageOption);
    const QCommandLineOption presenterOption(QStringLiteral("presenter"), QStringLiteral("Start in presenter mode (with --run-demo: present it)."));
    parser.addOption(presenterOption);
    const QCommandLineOption livingWaveOption(
        QStringLiteral("living-wave-engine"),
        QStringLiteral("Start the Living Wave Engine demonstration when the window opens, as from Tools > THE LIVING WAVE ENGINE, and stay "
                       "open afterwards with its result on screen."));
    parser.addOption(livingWaveOption);
    const QCommandLineOption windowSizeOption(QStringLiteral("window-size"),
                                              QStringLiteral("Window size WIDTHxHEIGHT, e.g. 1920x1080 for recording."), QStringLiteral("size"));
    parser.addOption(windowSizeOption);
    const QCommandLineOption captureOption(
        QStringLiteral("capture-screenshots"),
        QStringLiteral("Capture the help's screenshots from the running application as the manifest describes "
                       "(help/screenshots/manifest.json), then exit."),
        QStringLiteral("manifest"));
    parser.addOption(captureOption);
    const QCommandLineOption onlyOption(QStringLiteral("only"), QStringLiteral("With --capture-screenshots: only these names (comma separated)."),
                                        QStringLiteral("names"));
    parser.addOption(onlyOption);
    const QCommandLineOption runWorkflowOption(
        QStringLiteral("run-workflow"),
        QStringLiteral("After opening the project: run the workflow template with this id on it (changes applied as one undoable step), "
                       "then exit with its outcome."),
        QStringLiteral("id"));
    parser.addOption(runWorkflowOption);
    const QCommandLineOption checkHelpOption(
        QStringLiteral("check-help"),
        QStringLiteral("Load the installed help, open its home page, search it, and exit (status 0 when the help works)."));
    parser.addOption(checkHelpOption);
    const QCommandLineOption checkRuntimeOption(
        QStringLiteral("check-runtime"),
        QStringLiteral("Check the runtime (package files, C library, Qt, OpenGL 4.5 core, Python, help, examples, plugins) without opening the "
                       "main window, print the results and exit (status 0 when nothing failed)."));
    parser.addOption(checkRuntimeOption);
    const QCommandLineOption diagnosticsOption(
        QStringLiteral("diagnostics"),
        QStringLiteral("Print a diagnostic report (the runtime checks and every loaded library; no private data) and exit."));
    parser.addOption(diagnosticsOption);
    const QCommandLineOption reportOption(QStringLiteral("report"), QStringLiteral("With --diagnostics or --check-runtime: also save the report to <file>."),
                                          QStringLiteral("file"));
    parser.addOption(reportOption);
    const QCommandLineOption checkProjectsOption(
        QStringLiteral("check-projects"),
        QStringLiteral("Open every project (*.resonant) under <folder> in turn in the main window, report each one, and exit (status 0 when all "
                       "opened)."),
        QStringLiteral("folder"));
    parser.addOption(checkProjectsOption);
    const QCommandLineOption checkEssentialsOption(
        QStringLiteral("check-essentials"),
        QStringLiteral("Exercise the essential operations in the main window, working in <folder>: resources found relative to the executable, "
                       "physics against closed forms and a field job, a data import, saving and reopening, the automation server with the "
                       "Python client, the command line and MCP. Prints each result and exits (status 0 when nothing failed)."),
        QStringLiteral("folder"));
    parser.addOption(checkEssentialsOption);
    const QCommandLineOption automationServerOption(
        QStringLiteral("automation-server"),
        QStringLiteral("Start the built-in automation server on the open project when the window opens (as Tools > Automation Server: "
                       "remote sessions may read, modify and run jobs). Its socket, token file and discovery file are printed as one JSON "
                       "line."));
    parser.addOption(automationServerOption);
    const QCommandLineOption automationTcpOption(
        QStringLiteral("automation-tcp"),
        QStringLiteral("With --automation-server: also listen on this loopback TCP address (127.0.0.1:PORT, [::1]:PORT or localhost:PORT; "
                       "port 0 picks a free one)."),
        QStringLiteral("address"));
    parser.addOption(automationTcpOption);
    parser.process(application);

    // --check-runtime / --diagnostics: no main window (RES-DIST-006).
    if (parser.isSet(checkRuntimeOption) || parser.isSet(diagnosticsOption)) {
        const bool details = parser.isSet(diagnosticsOption);
        runtime_diagnostics::Options options;
        options.libraries = details;
        const runtime_diagnostics::Report report = runtime_diagnostics::run(ResourcePaths::locate(), options);
        const QString text = QStringLiteral("Resonant %1 %2\n\n").arg(QString::fromLatin1(resonant::kApplicationVersion),
                                                                      details ? QStringLiteral("diagnostic report") : QStringLiteral("runtime check"))
                             + runtime_diagnostics::format(report, details);
        std::fputs(text.toUtf8().constData(), stdout);
        if (parser.isSet(reportOption)) {
            QFile out(parser.value(reportOption));
            if (!out.open(QIODevice::WriteOnly | QIODevice::Text) || out.write(text.toUtf8()) < 0) {
                std::fprintf(stderr, "could not write the report to %s\n", qPrintable(parser.value(reportOption)));
                return 2;
            }
            std::printf("report saved to %s\n", qPrintable(parser.value(reportOption)));
        }
        return report.failures() == 0 ? 0 : 1;
    }

    // --recording-profile (RES-DEMO-020): the profiles, or the one to record with. Its antialiasing is the
    // viewport's, chosen before the window opens.
    const resonant::demo::RecordingProfile* recordingProfile = nullptr;
    if (parser.isSet(recordingProfileOption)) {
        const QString id = parser.value(recordingProfileOption);
        if (id == QLatin1String("list")) {
            for (const resonant::demo::RecordingProfile& p : resonant::demo::recordingProfiles())
                std::printf("%-16s %4d x %-4d %2.0f fps  %s, %s, antialiasing %d, %s rendering, %s clock, %s - %s\n", p.id.c_str(), p.width, p.height,
                            p.fps, p.encoder.bitrateKbps > 0 ? (std::to_string(p.encoder.bitrateKbps) + " kbit/s").c_str() : ("crf " + std::to_string(p.encoder.crf)).c_str(),
                            p.encoder.preset.c_str(), p.antialiasing, p.renderQuality.c_str(), p.clock.c_str(), p.composition.c_str(), p.purpose.c_str());
            return 0;
        }
        recordingProfile = resonant::demo::findRecordingProfile(id.toStdString());
        if (!recordingProfile) {
            std::fprintf(stderr, "no recording profile '%s' (--recording-profile list shows them)\n", qPrintable(id));
            return 2;
        }
    }
    if (parser.isSet(demoAntialiasingOption) || recordingProfile) {
        bool ok = true;
        const int samples = parser.isSet(demoAntialiasingOption) ? parser.value(demoAntialiasingOption).toInt(&ok) : recordingProfile->antialiasing;
        if (!ok || (samples != 0 && samples != 2 && samples != 4 && samples != 8 && samples != 16)) {
            std::fprintf(stderr, "--demo-antialiasing is 0, 2, 4, 8 or 16 samples per pixel\n");
            return 2;
        }
        resonant::render::setViewportSamples(samples);
        QSurfaceFormat::setDefaultFormat(resonant::render::requiredSurfaceFormat());
    }

    // --compare-demo-runs <first> <second>: two recordings of a demonstration compared (RES-DEMO-019); no main window.
    if (parser.isSet(compareRunsOption)) {
        const QString first = parser.value(compareRunsOption);
        const QString second = parser.positionalArguments().value(0);
        if (second.isEmpty()) {
            std::fprintf(stderr, "--compare-demo-runs needs two run folders: --compare-demo-runs <first> <second>\n");
            return 2;
        }
        const auto load = [](const QString& folder, const QString& name) {
            QFile f(QDir(folder).absoluteFilePath(name));
            if (!f.open(QIODevice::ReadOnly))
                return nlohmann::json();
            return nlohmann::json::parse(f.readAll().toStdString(), nullptr, false);
        };
        const nlohmann::json manifestA = load(first, QStringLiteral("run-manifest.json")), manifestB = load(second, QStringLiteral("run-manifest.json"));
        for (const auto& [folder, manifest] : {std::pair{first, manifestA}, std::pair{second, manifestB}})
            if (!manifest.is_object()) {
                std::fprintf(stderr, "no readable run manifest (run-manifest.json) in %s\n", qPrintable(folder));
                return 2;
            }
        const resonant::demo::RecordingComparison c = resonant::demo::compareRecordings(
            manifestA, load(first, QStringLiteral("frames/frames.json")), manifestB, load(second, QStringLiteral("frames/frames.json")));
        std::printf("%s\n", c.reproduced ? "reproduced: the same frames at the same times, the same pictures, configuration, versions and results"
                                         : "not reproduced:");
        for (const std::string& d : c.differences)
            std::printf("  %s\n", d.c_str());
        if (c.moreDifferences > 0)
            std::printf("  ... and %lld more\n", c.moreDifferences);
        std::printf("frames compared: %lld, with identical pictures: %lld\n", c.frames, c.identicalPictures);
        // What the differences amount to (REQ-CHAT-20261128-056): scientific, presentation or rendering only.
        std::printf("differences: %lld scientific, %lld presentation, %lld rendering\n%s\n", c.scientificDifferences, c.presentationDifferences,
                    c.renderingDifferences, c.verdict().c_str());
        return c.reproduced ? 0 : 1;
    }

    // --migrate-demo, --export-demo, --import-demo: demonstration versions and packages (RES-DEMO-030); no main window.
    if (parser.isSet(migrateDemoOption)) {
        QFile in(parser.value(migrateDemoOption));
        if (!in.open(QIODevice::ReadOnly)) {
            std::fprintf(stderr, "cannot read %s\n", qPrintable(parser.value(migrateDemoOption)));
            return 1;
        }
        const auto migrated = resonant::demo::migrateText(in.readAll().toStdString());
        if (!migrated) {
            std::fprintf(stderr, "%s\n", migrated.message().c_str());
            return 1;
        }
        const resonant::demo::MigrationRecord& m = migrated.value().record;
        if (!m.migrated())
            std::printf("%s version %d: current, nothing to migrate\n", m.format.c_str(), m.from);
        else
            std::printf("%s: migrated from version %d to %d\n", m.format.c_str(), m.from, m.to);
        for (const std::string& c : m.changes)
            std::printf("  changed: %s\n", c.c_str());
        for (const std::string& w : m.warnings)
            std::printf("  check: %s\n", w.c_str());
        if (parser.isSet(migrateOutputOption) && m.migrated()) {
            QFile out(parser.value(migrateOutputOption));
            if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(QByteArray::fromStdString(migrated.value().text)) < 0) {
                std::fprintf(stderr, "cannot write %s\n", qPrintable(parser.value(migrateOutputOption)));
                return 1;
            }
            std::printf("written: %s\n", qPrintable(QFileInfo(parser.value(migrateOutputOption)).fileName()));
        }
        return 0;
    }
    // --demo-coverage: the coverage registry assessed and its report written (RES-DEMO-031); no main window.
    if (parser.isSet(demoCoverageOption)) {
        const std::filesystem::path root = ResourcePaths::locate().resourceRoot.toStdString();
        auto registry = resonant::demo::loadCoverage(root / "demos" / "coverage.json");
        if (!registry) {
            std::fprintf(stderr, "%s\n", registry.message().c_str());
            return 1;
        }
        const resonant::demo::CoverageReport report =
            resonant::demo::assessCoverage(registry.value(), resonant::demo::loadDemoLibrary(root), root);
        QFile out(parser.value(demoCoverageOption));
        const std::string text = report.markdown();
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(text.data(), static_cast<qint64>(text.size())) < 0) {
            std::fprintf(stderr, "cannot write %s\n", qPrintable(parser.value(demoCoverageOption)));
            return 1;
        }
        for (const auto& [category, count] : report.counts)
            std::printf("%s: %d\n", std::string(resonant::demo::toString(category)).c_str(), count);
        for (const std::string& p : report.problems)
            std::printf("problem: %s\n", p.c_str());
        return report.problems.empty() ? 0 : 1;
    }
    // --demo-catalog <file>: the demonstration catalog, generated (RES-DEMO-010); no main window.
    if (parser.isSet(demoCatalogOption)) {
        const std::filesystem::path root = ResourcePaths::locate().resourceRoot.toStdString();
        std::vector<std::string> problems;
        const std::string text = resonant::demo::catalogMarkdown(resonant::demo::loadDemoLibrary(root), root, &problems);
        QFile out(parser.value(demoCatalogOption));
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(text.data(), static_cast<qint64>(text.size())) < 0) {
            std::fprintf(stderr, "cannot write %s\n", qPrintable(parser.value(demoCatalogOption)));
            return 1;
        }
        std::printf("catalog: %s\n", qPrintable(parser.value(demoCatalogOption)));
        for (const std::string& p : problems)
            std::printf("problem: %s\n", p.c_str());
        return problems.empty() ? 0 : 1;
    }
    if (parser.isSet(exportDemoOption) || parser.isSet(importDemoOption)) {
        const QString resources = ResourcePaths::locate().resourceRoot;
        const QString demonstrations = DemoController::defaultUserDemonstrationsDirectory();
        resonant::demo::DemoLibrary library = resonant::demo::loadDemoLibrary(resources.toStdString());
        std::vector<std::string> own;
        for (const auto& d : library.demos)
            own.push_back(d.profile.id);
        if (parser.isSet(importDemoOption)) {
            QDir().mkpath(demonstrations);
            const auto imported =
                resonant::demo::importPackage(parser.value(importDemoOption).toStdString(), demonstrations.toStdString(), own, parser.isSet(replaceDemoOption));
            if (!imported) {
                std::fprintf(stderr, "not imported: %s\n", imported.message().c_str());
                return 1;
            }
            const auto check = resonant::demo::checkPackage(imported.value());
            std::printf("imported: %s\n", imported.value().filename().string().c_str());
            if (check)
                for (const std::string& w : check.value().warnings)
                    std::printf("  note: %s\n", w.c_str());
            return 0;
        }
        resonant::demo::addImportedDemonstrations(library, demonstrations.toStdString());
        if (!parser.isSet(packageOutputOption)) {
            std::fprintf(stderr, "--export-demo needs --demo-package-output <folder>\n");
            return 2;
        }
        const resonant::demo::LoadedDemo* demo = library.find(parser.value(exportDemoOption).toStdString());
        if (!demo) {
            std::fprintf(stderr, "no demonstration '%s'\n", qPrintable(parser.value(exportDemoOption)));
            return 2;
        }
        resonant::demo::PackageOptions options;
        options.includePrivate = parser.isSet(includePrivateOption);
        options.authorization = parser.value(includePrivateOption).toStdString();
        options.applicationVersion = resonant::kApplicationVersion;
        options.componentFolders = {(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/components")).toStdString()};
        auto plan = resonant::demo::planPackage(*demo, resources.toStdString(), library.bookmarks, options);
        if (!plan) {
            std::fprintf(stderr, "%s\n", plan.message().c_str());
            return 1;
        }
        const auto manifest = resonant::demo::writePackage(plan.value(), parser.value(packageOutputOption).toStdString());
        if (!manifest) {
            std::fprintf(stderr, "%s\n", manifest.message().c_str());
            return 1;
        }
        std::printf("package written: %zu files\n", manifest.value()["assets"].size());
        for (const auto& e : manifest.value()["excluded"])
            std::printf("  left out: %s (%s): %s\n", e.value("path", std::string()).c_str(), e.value("role", std::string()).c_str(),
                        e.value("reason", std::string()).c_str());
        return 0;
    }

    int result = 0;
    // --capture-screenshots: the manifest's environment (for example the plugin
    // search path that shows the test plugins) applies before the window exists.
    // Capture runs keep their settings apart: they never change the user's (last folder, layout).
    QTemporaryDir captureSettings;
    if (parser.isSet(captureOption) && captureSettings.isValid())
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, captureSettings.path());
    if (parser.isSet(captureOption)) {
        QFile manifestFile(parser.value(captureOption));
        if (manifestFile.open(QIODevice::ReadOnly)) {
            const QJsonObject env = QJsonDocument::fromJson(manifestFile.readAll()).object().value(QStringLiteral("environment")).toObject();
            const QDir root(QFileInfo(parser.value(captureOption)).absoluteDir().absoluteFilePath(QStringLiteral("../..")));
            for (auto it = env.begin(); it != env.end(); ++it)
                qputenv(it.key().toLocal8Bit(), root.absoluteFilePath(it.value().toString()).toLocal8Bit());
        }
    }
    {
        MainWindow window;
        const bool automated = parser.isSet(captureOption) || parser.isSet(runDemoOption) || parser.isSet(runTourOption);
        if (!automated)
            window.restoreWorkspace();  // automated runs start from the default layout, for repeatable results
        if (parser.isSet(windowSizeOption)) {
            const QStringList wh = parser.value(windowSizeOption).split(QLatin1Char('x'));
            if (wh.size() == 2)
                window.resize(wh[0].toInt(), wh[1].toInt());
        } else if (recordingProfile && automated)
            window.resize(recordingProfile->width, recordingProfile->height);  // the picture's size (RES-DEMO-020)
        else if (automated)
            window.resize(1600, 1000);
        window.show();
        // --check-projects: every example project opens in this application (RES-DIST-010).
        if (parser.isSet(checkProjectsOption)) {
            window.unsavedChangesPrompt = [] { return QMessageBox::Discard; };
            const QDir folder(parser.value(checkProjectsOption));
            QStringList files;
            for (QDirIterator it(folder.absolutePath(), {QStringLiteral("*.resonant")}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();)
                files << it.next();
            files.sort();
            int failed = 0;
            for (const QString& file : files) {
                const resonant::Status status = window.openProjectFile(file);
                QCoreApplication::processEvents();  // the window and the viewport show it
                std::printf("project: %s %s%s\n", status ? "PASS" : "FAIL", qPrintable(folder.relativeFilePath(file)),
                            status ? "" : qPrintable(QStringLiteral(": ") + QString::fromStdString(status.message())));
                if (!status)
                    ++failed;
            }
            std::printf("projects: %d opened, %d failed\n", static_cast<int>(files.size()) - failed, failed);
            return files.isEmpty() || failed > 0 ? 1 : 0;
        }
        // --check-essentials: what a clean machine must do beyond starting (RES-DIST-016).
        if (parser.isSet(checkEssentialsOption)) {
            QCoreApplication::processEvents();
            const auto results = runEssentialChecks(window, ResourcePaths::locate(), QDir(parser.value(checkEssentialsOption)).absolutePath());
            int failed = 0, passed = 0;
            for (const EssentialResult& r : results) {
                std::printf("essential: %s %s: %s\n", qPrintable(r.status), qPrintable(r.name), qPrintable(r.detail));
                failed += r.status == QLatin1String("FAIL");
                passed += r.status == QLatin1String("PASS");
            }
            std::printf("essentials: %d passed, %d failed, %d skipped\n", passed, failed, static_cast<int>(results.size()) - passed - failed);
            std::fflush(stdout);
            return failed > 0 ? 1 : 0;
        }
        if (parser.isSet(presenterOption))
            window.setPresenterMode(true);
        if (!parser.positionalArguments().isEmpty()) {
            const QString path = parser.positionalArguments().first();
            if (resonant::Status status = window.openProjectFile(path); !status)
                QMessageBox::critical(&window, QStringLiteral("Could not open the project"),
                                      QString::fromStdString(status.message()));
        }
        // --automation-server: the built-in automation server, as Tools > Automation Server starts it (RES-API-GUI-002).
        if (parser.isSet(automationServerOption)) {
            AutomationServer::Options o;
            o.tcpAddress = parser.value(automationTcpOption);
            if (const QString error = window.automationServer().start(o); !error.isEmpty()) {
                std::fprintf(stderr, "automation server: %s\n", qPrintable(error));
                return 1;
            }
            AutomationServer& server = window.automationServer();
            const auto orNull = [](const QString& v) { return v.isEmpty() ? QJsonValue() : QJsonValue(v); };
            const QJsonObject line{{QStringLiteral("socket"), orNull(server.socketPath())},
                                   {QStringLiteral("tcp"), orNull(server.tcpAddress())},
                                   {QStringLiteral("tokenFile"), orNull(server.tokenFile())},
                                   {QStringLiteral("discoveryFile"), orNull(server.discoveryFile())},
                                   {QStringLiteral("pid"), static_cast<qint64>(QCoreApplication::applicationPid())}};
            std::printf("%s\n", QJsonDocument(line).toJson(QJsonDocument::Compact).constData());
            std::fflush(stdout);
        } else if (parser.isSet(automationTcpOption)) {
            std::fprintf(stderr, "--automation-tcp needs --automation-server\n");
            return 2;
        }
        const auto capture = [&window, &parser, &screenshotOption] {
            // Let the window lay out and the viewport draw before capturing.
            const QString file = parser.value(screenshotOption);
            QTimer::singleShot(1500, &window, [&window, file] {
                const bool saved = window.grab().save(file);
                if (!saved)
                    resonant::logError("application", "could not save the screenshot to " + file.toStdString());
                window.unsavedChangesPrompt = [] { return QMessageBox::Discard; };
                window.close();
                QApplication::exit(saved ? 0 : 1);
            });
        };
        bool waitingForField = false;
        if (parser.isSet(runFieldOption)) {
            window.viewport().frameAll();
            waitingForField = window.acousticsPanel().runSimulation();
            if (!waitingForField)
                resonant::logError("application", "--run-field: the project has no field region that can be simulated");
        }
        bool waitingForFullWave = false;
        if (parser.isSet(runFullWaveOption)) {
            window.viewport().frameAll();
            waitingForFullWave = window.fullWavePanel().run();
            if (!waitingForFullWave)
                resonant::logError("application", "--run-full-wave: " + window.fullWavePanel().statusText().toStdString());
        }
        bool waitingForMechanics = false;
        if (parser.isSet(runMechanicsOption)) {
            window.viewport().frameAll();
            const QString analysis = parser.value(runMechanicsOption);
            MechanicsPanel& panel = window.mechanicsPanel();
            waitingForMechanics = analysis == QLatin1String("modal")       ? panel.runModal()
                                  : analysis == QLatin1String("harmonic")  ? panel.runHarmonic()
                                  : analysis == QLatin1String("transient") ? panel.runTransient()
                                  : analysis == QLatin1String("static")    ? panel.runStatic()
                                                                           : false;
            if (!waitingForMechanics)
                resonant::logError("application", "--run-mechanics: " + panel.statusText().toStdString());
        }
        bool waitingForEm = false;
        if (parser.isSet(runEmOption)) {
            window.viewport().frameAll();
            EmController& em = window.electromagnetics();
            EmPanel& panel = window.emPanel();
            if (auto* dock = qobject_cast<QDockWidget*>(panel.parentWidget())) {
                dock->show();
                dock->raise();
            }
            const QString what = parser.value(runEmOption);
            const auto regions = em.regions();
            const auto objects = em.objects();
            bool done = false;
            if (what == QLatin1String("pattern") && !objects.empty()) {
                panel.selectObject(objects.front().first);
                panel.showTab(QStringLiteral("patternTab"));
                panel.calculatePattern();
                done = panel.showPattern3D();
            } else if ((what == QLatin1String("field") || what == QLatin1String("full-wave")) && !regions.empty()) {
                if (!objects.empty())
                    panel.selectObject(objects.front().first);
                panel.selectRegion(regions.front().first);
                panel.showTab(QStringLiteral("fieldsTab"));
                if (what == QLatin1String("field"))
                    done = panel.evaluateRegion();
                else
                    done = waitingForEm = panel.runFullWave();
            }
            if (!done)
                resonant::logError("application", "--run-em " + what.toStdString() + ": nothing suitable in the project, or it was refused ("
                                                      + panel.planText().toStdString() + ")");
        }
        bool waitingForExperiment = false;
        if (parser.isSet(runExperimentOption)) {
            ExperimentsPanel& panel = window.experimentsPanel();
            if (auto* dock = qobject_cast<QDockWidget*>(panel.parentWidget())) {
                dock->show();
                dock->raise();
            }
            const auto experiments = window.experiments().workspace().experiments;
            std::string id = parser.value(runExperimentOption).toStdString();
            if (id == "first" && !experiments.empty())
                id = experiments.front().id;
            panel.selectExperiment(id);
            bool ready = panel.selectedExperiment() == id;
            if (!ready)
                resonant::logError("application", "--run-experiment: the project has no experiment '" + id + "'");
            if (ready && parser.isSet(authorizeOutputOption))
                ready = panel.authorizeSelected(parser.value(authorizeOutputOption));
            if (ready)
                waitingForExperiment = panel.runSelected();
            if (!waitingForExperiment)
                resonant::logError("application", "--run-experiment: " + panel.statusText().toStdString());
            else
                QObject::connect(&window.experiments(), &ExperimentsController::runFinished, &window, [](const QString& message) {
                    resonant::logInfo("application", "--run-experiment: " + message.toStdString());
                });
        }
        bool waitingForOptimization = false;
        if (parser.isSet(runOptimizationOption)) {
            OptimizationPanel& panel = window.optimizationPanel();
            if (auto* dock = qobject_cast<QDockWidget*>(panel.parentWidget())) {
                dock->show();
                dock->raise();
            }
            const auto problems = window.optimization().workspace().problems;
            std::string id = parser.value(runOptimizationOption).toStdString();
            if (id == "first" && !problems.empty())
                id = problems.front().id;
            panel.selectProblem(id);
            if (panel.selectedProblem() != id)
                resonant::logError("application", "--run-optimization: the project has no optimization problem '" + id + "'");
            else {
                panel.showTab(QStringLiteral("runTab"));
                waitingForOptimization = panel.start();
                if (!waitingForOptimization)
                    resonant::logError("application", "--run-optimization: " + panel.statusText().toStdString());
                else
                    QObject::connect(&window.optimization(), &OptimizationController::runFinished, &window, [&panel](const QString& message) {
                        panel.showTab(QStringLiteral("candidatesTab"));
                        resonant::logInfo("application", "--run-optimization: " + message.toStdString());
                    });
            }
        }
        // --check-help: the help as installed (or built) works offline.
        if (parser.isSet(checkHelpOption)) {
            HelpWindow& help = window.helpWindow();
            bool ok = help.isLoaded() && help.showTopic(QStringLiteral("home"));
            const QStringList hits = ok ? help.search(QStringLiteral("array")) : QStringList();
            ok = ok && !hits.isEmpty() && help.openResult(0) && help.highlightCount() > 0;
            std::printf("help: %s; %s; search 'array': %d topics, first %s\n", ok ? "PASS" : "FAIL",
                        help.isLoaded() ? qPrintable(QStringLiteral("%1 topics from %2").arg(help.index()->topics().size()).arg(
                                              QString::fromStdString(help.index()->directory().string())))
                                        : qPrintable(help.loadError()),
                        static_cast<int>(hits.size()), hits.isEmpty() ? "-" : qPrintable(hits.front()));
            window.unsavedChangesPrompt = [] { return QMessageBox::Discard; };
            return ok ? 0 : 1;
        }
        // --run-demo / --run-workflow: unattended, ended by the run's own event.
        if (parser.isSet(runDemoOption) || parser.isSet(runWorkflowOption) || parser.isSet(runTourOption)) {
            DemoController& demos = window.demos();
            if (parser.isSet(demoOutputOption))
                demos.setOutputDirectory(QDir(parser.value(demoOutputOption)).absolutePath());
            // A recording profile first (RES-DEMO-020); the single options below change its settings.
            if (recordingProfile) {
                demos.setRecordingProfile(recordingProfile);
                if (parser.isSet(windowSizeOption))
                    demos.setRecordingSize(QSize());  // the window as --window-size made it
            }
            if (parser.isSet(demoFramesOption)) {
                const double fps = parser.value(demoFramesOption).toDouble();
                if (!(fps > 0.0 && fps <= 60.0)) {
                    std::fprintf(stderr, "--demo-frames needs a rate between 0 and 60 frames per second\n");
                    return 2;
                }
                demos.setFrameRate(fps);
            }
            if (!recordingProfile || parser.isSet(demoCompositionOption)) {
                const QString composition = parser.value(demoCompositionOption);
                if (composition != QLatin1String("workspace") && composition != QLatin1String("presentation")) {
                    std::fprintf(stderr, "--demo-composition is 'workspace' or 'presentation'\n");
                    return 2;
                }
                demos.setComposition(composition == QLatin1String("presentation") ? DemoController::Composition::Presentation
                                                                                 : DemoController::Composition::Workspace);
            }
            // --demo-clock: the wall clock, or the frame scheduler (RES-DEMO-019).
            if (!recordingProfile || parser.isSet(demoClockOption)) {
                if (const auto clock = resonant::demo::recordingClockFromString(parser.value(demoClockOption).toStdString()); clock)
                    demos.setClock(*clock);
                else {
                    std::fprintf(stderr, "--demo-clock is 'wall' or 'frames'\n");
                    return 2;
                }
            }
            // The encoder and the rendering quality (RES-DEMO-020).
            {
                resonant::demo::EncoderSettings encoding = demos.encoding();
                bool ok = true;
                if (parser.isSet(demoCrfOption))
                    encoding.crf = parser.value(demoCrfOption).toInt(&ok);
                if (ok && parser.isSet(demoBitrateOption))
                    encoding.bitrateKbps = parser.value(demoBitrateOption).toInt(&ok);
                if (parser.isSet(demoPresetOption))
                    encoding.preset = parser.value(demoPresetOption).toStdString();
                if (const resonant::Status s = encoding.validate(); !ok || !s) {
                    std::fprintf(stderr, "%s\n", ok ? s.message().c_str() : "--demo-crf and --demo-bitrate take a whole number");
                    return 2;
                }
                demos.setEncoding(encoding);
                if (parser.isSet(demoRenderQualityOption)) {
                    const int samples = resonant::demo::volumeSamplesFor(parser.value(demoRenderQualityOption).toStdString());
                    if (samples == 0) {
                        std::fprintf(stderr, "--demo-render-quality is 'standard' or 'high'\n");
                        return 2;
                    }
                    demos.setRenderQuality(parser.value(demoRenderQualityOption).toStdString());
                }
                demos.setPackage(parser.isSet(demoPackageOption));
            }
            // What a recording is doing, every two seconds at most.
            auto shown = std::make_shared<QElapsedTimer>();
            shown->start();
            QObject::connect(&demos, &DemoController::recordingProgress, &window, [&demos, shown] {
                const DemoController::RecordingStatus& s = demos.recordingStatus();
                if (shown->elapsed() < 2000 || (!s.recording && !s.encoding))
                    return;
                shown->restart();
                if (s.encoding)
                    std::printf("encoding: %.0f %%, %.1f MB\n", 100.0 * s.encodedFraction, static_cast<double>(s.outputBytes) / 1e6);
                else
                    std::printf("recording: frame %d of about %d, %.1f s of picture, %.0f s elapsed, %.0f ms per frame\n", s.frame, s.targetFrames,
                                s.pictureSeconds, s.recordingSeconds, s.renderMilliseconds);
                std::fflush(stdout);
            });
            // --demo-video: the narration sets the pace, is in the picture and is spoken (RES-DEMO-015).
            const bool video = parser.isSet(demoVideoOption);
            if (video) {
                const QString voice = parser.value(demoVoiceOption);
                if (voice != QLatin1String("auto") && voice != QLatin1String("off")) {
                    std::fprintf(stderr, "--demo-voice is 'auto' or 'off'\n");
                    return 2;
                }
                demos.setVideo(true);
                demos.setVoice(voice == QLatin1String("auto"));
                demos.setPacing(DemoController::Pacing::FollowNarration);
            }
            // What a recording says about itself: the voice that was used and the video, or why there is none.
            const auto report = [video](const nlohmann::json& videoRecord, const QString& file) {
                if (!video)
                    return true;
                const bool written = videoRecord.value("status", std::string()) == "written";
                if (written) {
                    std::printf("video: %s\n", qPrintable(file));
                    // Checked, not assumed (RES-DEMO-020): what the file itself holds.
                    const nlohmann::json checked = videoRecord.value("validated", nlohmann::json::object());
                    if (checked.value("ok", false))
                        std::printf("video checked: %s %d x %d, %.3g fps, %.2f s, sound %s\n", checked.value("codec", std::string()).c_str(),
                                    checked["size"][0].get<int>(), checked["size"][1].get<int>(), checked.value("fps", 0.0), checked.value("seconds", 0.0),
                                    checked.value("audio", std::string()).c_str());
                    else
                        std::printf("video not checked or not as asked: %s\n", checked.dump().c_str());
                }
                else
                    std::printf("video: not written - %s\n", videoRecord.value("reason", std::string("no reason recorded")).c_str());
                return written;
            };
            // --demo-assets: the demonstration's kept assets from this run (RES-DEMO-010). Connected before the
            // handler below, so the files are written before the application exits.
            std::shared_ptr<DemoAssetCapture> assets;
            if (parser.isSet(demoAssetsOption)) {
                if (!parser.isSet(runDemoOption)) {
                    std::fprintf(stderr, "--demo-assets needs --run-demo\n");
                    return 2;
                }
                assets = std::make_shared<DemoAssetCapture>(window, demos, QDir(parser.value(demoAssetsOption)).absolutePath(),
                                                            parser.value(runDemoOption), parser.value(demoPreviewStepOption));
                if (assets->done()) {
                    std::fprintf(stderr, "assets: %s\n", qPrintable(assets->message()));
                    return 2;
                }
            }
            const bool tour = parser.isSet(runTourOption);
            QObject::connect(&demos, &DemoController::runFinished, &window, [&demos, report, tour, assets](const QString& status, const QString& message) {
                std::printf("demo: %s%s; manifest %s\n", qPrintable(status), message.isEmpty() ? "" : qPrintable(QStringLiteral(" (") + message + QLatin1Char(')')),
                            qPrintable(demos.manifestPath()));
                if (demos.lastRun().narration.contains("statement"))
                    std::printf("narration: %s\n", demos.lastRun().narration["statement"].get<std::string>().c_str());
                // On the frame clock: how many frames, how long they last, and how long they took to render.
                const nlohmann::json clock = demos.lastRun().reproduction.value("clock", nlohmann::json::object());
                const nlohmann::json timing = demos.lastRun().reproduction.value("timing", nlohmann::json::object());
                if (!demos.packagePath().isEmpty())
                    std::printf("package: %s\n", qPrintable(demos.packagePath()));
                if (clock.value("name", std::string()) == "frames")
                    std::printf("frames: %lld on the frame clock (%.2f s of picture), rendered in %.1f s\n", timing.value("frames", 0LL),
                                timing.value("seconds", 0.0), timing.value("wallSeconds", 0.0));
                const bool recorded = report(demos.lastRun().video, demos.videoPath());
                if (assets)
                    std::printf("assets: %s%s\n", assets->written() ? "" : "not written - ", qPrintable(assets->message()));
                const bool assetsWritten = !assets || assets->written();
                // No window.close(): an automated run leaves the user's saved layout alone.
                if (!tour)
                    QApplication::exit(status == QLatin1String("completed") && recorded && assetsWritten ? 0 : 1);
            });
            QObject::connect(&demos, &DemoController::tourFinished, &window, [&demos, report](const QString& status, const QString& message) {
                std::printf("tour: %s%s; manifest %s\n", qPrintable(status), message.isEmpty() ? "" : qPrintable(QStringLiteral(" (") + message + QLatin1Char(')')),
                            qPrintable(demos.tourManifestPath()));
                const nlohmann::json record = demos.lastTour().value("video", nlohmann::json::object());
                const QString file = QFileInfo(demos.tourManifestPath()).absolutePath() + QLatin1Char('/') +
                                     QString::fromStdString(record.value("file", std::string()));
                const bool recorded = report(record, file);
                QApplication::exit(status == QLatin1String("completed") && recorded ? 0 : 1);
            });
            bool started = false;
            if (tour)
                started = demos.startTour(parser.value(runTourOption), false);
            else if (parser.isSet(runDemoOption))
                started = demos.startProfile(parser.value(runDemoOption), false);
            else {
                resonant::demo::DemoSequence sequence;
                sequence.id = "workflow-" + parser.value(runWorkflowOption).toStdString();
                sequence.name = sequence.id;
                resonant::demo::DemoStep step;
                step.id = "workflow";
                step.action = "workflow";
                step.params = {{"id", parser.value(runWorkflowOption).toStdString()}};
                step.timeoutSeconds = 3600;
                sequence.steps.push_back(step);
                started = demos.start(sequence);
            }
            if (!started) {
                std::printf("demo: could not start (see the log)\n");
                return 1;
            }
            return QApplication::exec();
        }
        // --capture-screenshots: each entry of the manifest is a short sequence
        // of Demo Studio steps that ends with a capture into the help's images.
        if (parser.isSet(captureOption)) {
            QFile file(parser.value(captureOption));
            if (!file.open(QIODevice::ReadOnly)) {
                std::printf("screenshots: cannot read %s\n", qPrintable(parser.value(captureOption)));
                return 1;
            }
            const auto manifest = nlohmann::json::parse(file.readAll().toStdString(), nullptr, false);
            if (manifest.is_discarded() || !manifest.contains("screenshots")) {
                std::printf("screenshots: the manifest is not valid\n");
                return 1;
            }
            const QStringList only = parser.isSet(onlyOption) ? parser.value(onlyOption).split(QLatin1Char(',')) : QStringList();
            auto queue = std::make_shared<std::vector<resonant::demo::DemoSequence>>();
            for (const auto& shot : manifest["screenshots"]) {
                const std::string name = shot.value("name", std::string());
                if (!only.isEmpty() && !only.contains(QString::fromStdString(name)))
                    continue;
                nlohmann::json seq = {{"format", resonant::demo::kSequenceFormat}, {"version", 1}, {"id", "screenshot-" + name},
                                      {"name", shot.value("title", name)},
                                      {"steps", shot.value("steps", nlohmann::json::array())}};
                nlohmann::json captureStep = shot.value("capture", nlohmann::json::object());
                captureStep["name"] = name;
                captureStep["directory"] = manifest.value("outputDirectory", std::string("help/src/images/screenshots"));
                captureStep["page"] = shot.value("page", std::string());
                seq["steps"].push_back({{"id", "capture"}, {"action", "capture"}, {"description", shot.value("caption", std::string())},
                                        {"params", captureStep}, {"timeoutSeconds", 60}});
                auto parsed = resonant::demo::sequenceFromJson(seq);
                if (!parsed) {
                    std::printf("screenshots: %s: %s\n", name.c_str(), parsed.message().c_str());
                    return 1;
                }
                queue->push_back(parsed.take());
            }
            DemoController& demos = window.demos();
            demos.setOutputDirectory(QDir::temp().absoluteFilePath(QStringLiteral("resonant-screenshot-runs")));
            auto failures = std::make_shared<int>(0);
            auto position = std::make_shared<size_t>(0);
            auto runNext = std::make_shared<std::function<void()>>();
            *runNext = [&window, &demos, queue, position, failures, runNext] {
                if (*position >= queue->size()) {
                    std::printf("screenshots: %zu captured, %d failed\n", queue->size() - static_cast<size_t>(*failures), *failures);
                    QApplication::exit(*failures == 0 ? 0 : 1);
                    return;
                }
                window.setPresenterMode(false);
                demos.start((*queue)[(*position)++]);
            };
            QObject::connect(&demos, &DemoController::runFinished, &window, [failures, runNext, &demos](const QString& status, const QString& message) {
                std::printf("screenshot %s: %s %s\n", demos.lastRun().sequenceId.c_str(), qPrintable(status), qPrintable(message));
                if (status != QLatin1String("completed"))
                    ++*failures;
                QTimer::singleShot(0, [runNext] { (*runNext)(); });
            });
            QTimer::singleShot(0, [runNext] { (*runNext)(); });
            return QApplication::exec();
        }
        if (parser.isSet(screenshotOption)) {
            if (waitingForOptimization)
                QObject::connect(&window.optimization(), &OptimizationController::runFinished, &window, capture);
            else if (waitingForExperiment)
                QObject::connect(&window.experiments(), &ExperimentsController::runFinished, &window, capture);
            else if (waitingForEm)
                QObject::connect(&window.electromagnetics(), &EmController::resultsChanged, &window, capture);
            else if (waitingForMechanics)
                QObject::connect(&window.mechanics(), &MechanicsController::resultsChanged, &window, capture);
            else if (waitingForFullWave)
                QObject::connect(&window.fullWave(), &FdtdController::resultsChanged, &window, capture);
            else if (waitingForField)
                QObject::connect(&window.acoustics(), &AcousticController::resultsChanged, &window, capture);
            else
                capture();
        }
        // --living-wave-engine: the demonstration, started as from the interface; the application stays open.
        if (parser.isSet(livingWaveOption))
            QTimer::singleShot(0, &window, [&window] { window.startLivingWaveEngine(); });
        result = QApplication::exec();
    }
    resonant::logInfo("application", "shut down");
    return result;
}
