// The essential operations (REQ-CHAT-20261128-010, RES-DIST-016): in the real main window of
// this build tree, every check passes - resources, physics against closed forms and a field
// job, a data import that leaves the original untouched, saving and reopening, the automation
// server answering the Python client, MCP, and the command line. The package lane runs the
// same checks in the ZIP and on the clean machines.
#include "EssentialChecks.h"
#include "MainWindow.h"
#include "ResourcePaths.h"

#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <map>

TEST(EssentialChecks, EveryEssentialOperationPassesInTheBuildTree)
{
    MainWindow window;
    window.unsavedChangesPrompt = [] { return QMessageBox::Discard; };
    window.resize(1400, 900);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    QTemporaryDir folder;
    ASSERT_TRUE(folder.isValid());
    const auto results = runEssentialChecks(window, ResourcePaths::locate(), folder.path());
    std::map<std::string, std::string> status;
    for (const EssentialResult& r : results) {
        status[r.name.toStdString()] = r.status.toStdString();
        // Python is on this machine: nothing may be skipped, and nothing may fail.
        EXPECT_EQ(r.status, QStringLiteral("PASS")) << r.name.toStdString() << ": " << r.detail.toStdString();
    }
    for (const char* name : {"resources", "physics: closed forms", "physics: acoustic field job", "data import", "save and reopen", "automation server", "MCP",
                             "command line"})
        EXPECT_EQ(status.count(name), 1u) << name;
}
