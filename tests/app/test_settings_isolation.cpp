// Overlapping application-test runs keep their settings apart (RES-APP-019,
// REQ-CHAT-20261129-012). Qt's test mode alone gave every run on the machine
// the one file $HOME/.qttest/config/<organization>/<application>.conf, so a
// run starting during another (another worktree's, CTest in the CMake
// verification) cleared the other's saved workspace mid-test.
#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QStringList>
#include <QUuid>

#include <gtest/gtest.h>

namespace {

const QString kToken = QStringLiteral("isolation/token");
const QString kProbe = QStringLiteral("isolation/probe");

}  // namespace

// A second copy of this runner, started while this run holds a value, clears
// its settings as every run does at start and writes one of its own. This
// run's value survives, the other's never appears here, and the two settings
// files are different files.
TEST(TestRunnerIsolation, ConcurrentRunsDoNotShareSettings)
{
    const QString token = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QSettings mine;
    mine.setValue(kToken, token);
    mine.sync();
    ASSERT_EQ(mine.status(), QSettings::NoError);
    const QString myFile = QFileInfo(mine.fileName()).absoluteFilePath();

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("RESONANT_APP_TESTS_SETTINGS_PROBE"), QStringLiteral("the other run"));
    environment.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
    // The probe runs no case: it gets none of this run's runner-contract
    // variables (a case list, a shard, a results file, a report).
    for (const char* name : {"PROJECT_TEST_JUNIT", "PROJECT_TEST_RESULTS", "PROJECT_TEST_CASES", "PROJECT_TEST_SHARD",
                             "PROJECT_TEST_LIST", "PROJECT_TEST_CASE_TIMEOUT"})
        environment.remove(QString::fromLatin1(name));
    QProcess other;
    other.setProcessEnvironment(environment);
    other.start(QCoreApplication::applicationFilePath(), QStringList{});
    ASSERT_TRUE(other.waitForStarted(30000)) << other.errorString().toStdString();
    ASSERT_TRUE(other.waitForFinished(120000)) << "the second run did not finish";
    const QString output = QString::fromLocal8Bit(other.readAllStandardOutput());
    const QString errors = QString::fromLocal8Bit(other.readAllStandardError());
    ASSERT_EQ(other.exitStatus(), QProcess::NormalExit) << errors.toStdString();
    ASSERT_EQ(other.exitCode(), 0) << errors.toStdString();

    QString theirFile;
    for (const QString& line : output.split(QLatin1Char('\n')))
        if (line.startsWith(QStringLiteral("SETTINGS ")))
            theirFile = QFileInfo(line.mid(9).trimmed()).absoluteFilePath();
    ASSERT_FALSE(theirFile.isEmpty()) << output.toStdString();
    EXPECT_NE(theirFile.toStdString(), myFile.toStdString());

    // A new QSettings reads the file again if it changed on disk.
    QSettings after;
    EXPECT_EQ(after.value(kToken).toString().toStdString(), token.toStdString());
    EXPECT_FALSE(after.contains(kProbe));
    after.remove(QStringLiteral("isolation"));
}
