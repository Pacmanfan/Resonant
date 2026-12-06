// Runner of LumaForge's tests (REQ-CHAT-20261206-013): one QApplication for all of them, with
// LumaForge's settings identity in a private temporary folder, so a run never reads or changes
// the user's LumaForge settings or another run's. It implements the runner contract of
// scripts/run_tests.py (tests/support/test_runner_contract.h); a listing of the cases ends before
// the QApplication is made.
#include "../support/test_runner_contract.h"

#include "LumaApplication.h"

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
    const QTemporaryDir settings(QDir::tempPath() + QStringLiteral("/lumaforge-tests-XXXXXX"));
    if (!settings.isValid()) {
        std::fprintf(stderr, "cannot create the run's private settings directory: %s\n", qPrintable(settings.errorString()));
        return 1;
    }
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());

    lumaforge::configureLumaForgeBeforeApplication();
    QApplication application(argc, argv);
    QSettings().clear();
    lumaforge::initializeLumaForge(application, QStringLiteral("dark"), QStringLiteral("info"), false);
    return RUN_ALL_TESTS();
}
