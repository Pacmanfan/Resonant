// Runner of the application tests: one QApplication for all of them. The
// tests need a display with OpenGL 4.5 (run them under xvfb-run when there
// is none). Settings go to a private scratch location so a test run never
// reads or changes the user's workspace.
//
// Qt's test mode alone puts the settings in $HOME/.qttest, one file for every
// application-test process on the machine (another worktree's run, CTest in
// the CMake verification): one run's save or clear then changes another's
// (REQ-CHAT-20261129-012). Each process therefore keeps its settings in a
// temporary directory of its own (RES-APP-019).
//
// It implements the runner contract of scripts/run_tests.py
// (tests/support/test_runner_contract.h): a listing of the cases, a case list
// or a shard to run, a result line per case and a watchdog per case. A listing
// ends before the QApplication is made: the orchestrator lists the cases
// without a display.
#include "../support/test_runner_contract.h"

#include "Application.h"

#include <QApplication>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include <cstdio>

int main(int argc, char** argv)
{
    resonant_tests::junitBeforeInit();
    ::testing::InitGoogleTest(&argc, argv);
    if (const int exitCode = resonant_tests::applyRunnerContract(argc, argv); exitCode >= 0)
        return exitCode;

    QStandardPaths::setTestModeEnabled(true);
    const QTemporaryDir settings(QDir::tempPath() + QStringLiteral("/resonant-app-tests-XXXXXX"));
    if (!settings.isValid()) {
        std::fprintf(stderr, "cannot create the run's private settings directory: %s\n",
                     qPrintable(settings.errorString()));
        return 1;
    }
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());

    resonant_app::configureBeforeApplication();
    QApplication application(argc, argv);
    QSettings().clear();

    // A second run started by TestRunnerIsolation.ConcurrentRunsDoNotShareSettings:
    // it has cleared its settings like every run at start; it writes one value
    // and reports where it went, then exits without running the tests.
    if (const QString probe = qEnvironmentVariable("RESONANT_APP_TESTS_SETTINGS_PROBE"); !probe.isEmpty()) {
        QSettings written;
        written.setValue(QStringLiteral("isolation/probe"), probe);
        written.sync();
        std::printf("SETTINGS %s\n", qPrintable(written.fileName()));
        return written.status() == QSettings::NoError ? 0 : 1;
    }
    return RUN_ALL_TESTS();
}
