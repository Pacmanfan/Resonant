// LumaForge starts on its own (REQ-CHAT-20261206-013, RES-LUMA-002): the `lumaforge` executable
// runs without the RESONANT application, finds its example library and guide, opens its main
// window and a new design, and reports ready. The executable comes from LUMAFORGE_EXECUTABLE
// (scripts/run_tests.py sets it from the build tree), else from beside this test program's build.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>

#include <gtest/gtest.h>

namespace {

QString executable()
{
    const QString fromEnvironment = qEnvironmentVariable("LUMAFORGE_EXECUTABLE");
    if (!fromEnvironment.isEmpty())
        return fromEnvironment;
    // qmake: <build>/tests/lumaforge/ -> <build>/src/lumaforge/main/lumaforge; CMake: the same folder.
    for (const QString& relative : {QStringLiteral("../../src/lumaforge/main/lumaforge"), QStringLiteral("lumaforge"),
                                    QStringLiteral("../../src/lumaforge/lumaforge")}) {
        const QString candidate = QDir(QCoreApplication::applicationDirPath()).filePath(relative);
        if (QFileInfo(candidate).isExecutable())
            return QDir::cleanPath(candidate);
    }
    return {};
}

struct LaunchResult {
    int exitCode = -1;
    bool finished = false;
    QString out, err;
};

LaunchResult run(const QStringList& arguments, const QTemporaryDir& home)
{
    QProcess process;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    // A private home for the settings, the log and the documents of this run.
    env.insert(QStringLiteral("HOME"), home.path());
    env.insert(QStringLiteral("XDG_CONFIG_HOME"), home.filePath(QStringLiteral("config")));
    env.insert(QStringLiteral("XDG_DATA_HOME"), home.filePath(QStringLiteral("data")));
    process.setProcessEnvironment(env);
    process.start(executable(), arguments);
    LaunchResult r;
    r.finished = process.waitForFinished(120000);
    if (!r.finished)
        process.kill();
    r.exitCode = process.exitCode();
    r.out = QString::fromLocal8Bit(process.readAllStandardOutput());
    r.err = QString::fromLocal8Bit(process.readAllStandardError());
    return r;
}

}  // namespace

TEST(LumaForgeLaunch, TheExecutableExistsAndReportsItsVersion)
{
    ASSERT_FALSE(executable().isEmpty()) << "the lumaforge executable is not built (set LUMAFORGE_EXECUTABLE)";
    QTemporaryDir home;
    const LaunchResult r = run({QStringLiteral("--version")}, home);
    ASSERT_TRUE(r.finished);
    EXPECT_EQ(r.exitCode, 0) << r.err.toStdString();
    EXPECT_TRUE(r.out.startsWith(QStringLiteral("LumaForge 0.1.0"))) << r.out.toStdString();
}

TEST(LumaForgeLaunch, TheExecutableStartsOnItsOwnAndReportsReady)
{
    ASSERT_FALSE(executable().isEmpty());
    QTemporaryDir home;
    const LaunchResult r = run({QStringLiteral("--smoke-test")}, home);
    ASSERT_TRUE(r.finished) << "the smoke test did not finish in 120 s";
    EXPECT_EQ(r.exitCode, 0) << r.out.toStdString() << r.err.toStdString();
    EXPECT_TRUE(r.out.contains(QStringLiteral("LUMAFORGE READY 0.1.0"))) << r.out.toStdString() << r.err.toStdString();
    EXPECT_FALSE(r.out.contains(QStringLiteral("(not found)"))) << "the example library and the guide must be found: " << r.out.toStdString();
}

TEST(LumaForgeLaunch, TheDemoStudioRunsWithoutAWindow)
{
    // REQ-CHAT-20261206-022: lumaforge --run-demo computes a demonstration headless, prints its
    // criteria and verdict and writes the run; an unknown demonstration exits 2.
    ASSERT_FALSE(executable().isEmpty());
    QTemporaryDir home;
    const QString folder = home.filePath(QStringLiteral("splitter-run"));
    const LaunchResult r = run({QStringLiteral("--run-demo"), QStringLiteral("B"), QStringLiteral("--demo-output"), folder,
                                QStringLiteral("--demo-parameters"), QStringLiteral(R"({"pattern": "three"})")},
                               home);
    ASSERT_TRUE(r.finished) << "the demonstration did not finish in 120 s";
    EXPECT_EQ(r.exitCode, 0) << r.out.toStdString() << r.err.toStdString();
    EXPECT_TRUE(r.out.contains(QStringLiteral("DEMO light-splitter PASSED"))) << r.out.toStdString();
    EXPECT_TRUE(r.out.contains(QStringLiteral("met uniformity"))) << r.out.toStdString();
    EXPECT_TRUE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("manifest.json"))));
    EXPECT_TRUE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("views.json"))));

    const LaunchResult unknown = run({QStringLiteral("--run-demo"), QStringLiteral("nonsense")}, home);
    ASSERT_TRUE(unknown.finished);
    EXPECT_EQ(unknown.exitCode, 2);
    EXPECT_TRUE(unknown.err.contains(QStringLiteral("no demonstration"))) << unknown.err.toStdString();
    const LaunchResult refused = run({QStringLiteral("--run-demo"), QStringLiteral("G"), QStringLiteral("--demo-parameters"),
                                      QStringLiteral(R"({"condition": "polarization"})")},
                                     home);
    ASSERT_TRUE(refused.finished);
    EXPECT_EQ(refused.exitCode, 2) << "a demonstration with a parameter outside its choices is not computed";
    EXPECT_TRUE(refused.err.contains(QStringLiteral("NOT COMPUTED"))) << refused.err.toStdString();
}

TEST(LumaForgeLaunch, TheExecutableDoesNotContainTheResonantApplication)
{
    const QString path = executable();
    ASSERT_FALSE(path.isEmpty());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const QByteArray bytes = file.readAll();
    // The symbol table holds LumaForge's own (mangled) names, so it is there to search ...
    ASSERT_TRUE(bytes.contains("9lumaforge14LumaMainWindow")) << "no symbol table to check";
    // ... and none of the RESONANT application's (namespace resonant_app, src/app).
    EXPECT_FALSE(bytes.contains("12resonant_app")) << "the lumaforge executable links the RESONANT application";
}
