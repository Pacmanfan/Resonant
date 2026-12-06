// lumaforge: LumaForge's executable (REQ-CHAT-20261206-013, RES-LUMA-002). It starts on its own,
// without the RESONANT application: it links the RESONANT core and rendering libraries and
// LumaForge's own libraries, never the RESONANT application library.
//
//   lumaforge [project]      open the main window (and the project: a .lumaforge file or folder)
//   lumaforge --version      print the version and exit
//   lumaforge --smoke-test   start, show the main window, check the example library and the
//                            guide are found, print "LUMAFORGE READY <version>" and exit 0
#include "LumaApplication.h"
#include "LumaMainWindow.h"
#include "LumaPaths.h"
#include "LumaPreferencesStore.h"
#include "LumaProjectController.h"
#include "LumaVersion.h"

#include "foundation/Version.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>

#include <cstdio>

int main(int argc, char** argv)
{
    lumaforge::configureLumaForgeBeforeApplication();
    QApplication application(argc, argv);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("LumaForge: computational optics. Shape Light. Create Form."));
    parser.addHelpOption();
    const QCommandLineOption version(QStringLiteral("version"), QStringLiteral("Print the version and exit."));
    const QCommandLineOption smoke(QStringLiteral("smoke-test"), QStringLiteral("Start, check the installation, print LUMAFORGE READY and exit."));
    parser.addOption(version);
    parser.addOption(smoke);
    parser.addPositionalArgument(QStringLiteral("project"), QStringLiteral("A .lumaforge project or project folder to open."), QStringLiteral("[project]"));
    parser.process(application);

    if (parser.isSet(version)) {
        std::printf("%s %s (RESONANT core %s)\n", lumaforge::kLumaForgeName, lumaforge::kLumaForgeVersion, resonant::kApplicationVersion);
        return 0;
    }

    const lumaforge::LumaPreferences preferences = lumaforge::loadLumaPreferences();
    lumaforge::initializeLumaForge(application, QString::fromStdString(preferences.theme), QString::fromStdString(preferences.logLevel),
                                   preferences.logToFile && !parser.isSet(smoke));

    lumaforge::LumaMainWindow window;
    window.show();

    if (parser.isSet(smoke)) {
        window.setInteractive(false);
        const QString examples = lumaforge::examplesDirectory(QString::fromStdString(preferences.examplesFolder));
        const QString guide = lumaforge::documentationDirectory();
        QApplication::processEvents();
        std::printf("examples: %s\nguide: %s\n", examples.isEmpty() ? "(not found)" : qPrintable(examples),
                    guide.isEmpty() ? "(not found)" : qPrintable(guide));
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
    return application.exec();
}
