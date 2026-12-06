#include "LumaApplication.h"

#include "LumaMark.h"
#include "LumaTheme.h"
#include "LumaVersion.h"

#include "compute/Compute.h"
#include "foundation/Log.h"
#include "foundation/Version.h"
#include "render/Renderer.h"

#include <QApplication>
#include <QDir>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QSysInfo>

#include <fstream>
#include <memory>
#include <mutex>

namespace lumaforge {

namespace {

QString g_logFile;

resonant::LogLevel levelOf(const QString& name)
{
    if (name == QStringLiteral("debug"))
        return resonant::LogLevel::Debug;
    if (name == QStringLiteral("warning"))
        return resonant::LogLevel::Warning;
    if (name == QStringLiteral("error"))
        return resonant::LogLevel::Error;
    return resonant::LogLevel::Info;
}

}  // namespace

void configureLumaForgeBeforeApplication()
{
    QCoreApplication::setOrganizationName(QStringLiteral("Resonant"));
    QCoreApplication::setApplicationName(QString::fromLatin1(kLumaForgeName));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(kLumaForgeVersion));
    QSurfaceFormat::setDefaultFormat(resonant::render::requiredSurfaceFormat());
}

void initializeLumaForge(QApplication& application, const QString& theme, const QString& logLevel, bool logToFile)
{
    QApplication::setApplicationDisplayName(QString::fromLatin1(kLumaForgeName));
    QApplication::setWindowIcon(LumaMark::icon());
    applyLumaTheme(application, theme);

    if (logToFile && g_logFile.isEmpty()) {
        const QString folder = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(QStringLiteral("logs"));
        if (QDir().mkpath(folder)) {
            g_logFile = QDir(folder).filePath(QStringLiteral("lumaforge.log"));
            auto stream = std::make_shared<std::ofstream>(g_logFile.toStdString(), std::ios::app);
            auto mutex = std::make_shared<std::mutex>();
            const resonant::LogLevel minimum = levelOf(logLevel);
            resonant::Logger::global().addSink([stream, mutex, minimum](const resonant::LogEntry& entry) {
                if (int(entry.level) < int(minimum))
                    return;
                std::lock_guard<std::mutex> lock(*mutex);
                *stream << resonant::formatLogEntry(entry) << '\n';
                stream->flush();
            });
        }
    }
    using resonant::logInfo;
    logInfo("lumaforge", std::string(kLumaForgeName) + " " + kLumaForgeVersion + " starting (RESONANT core " + resonant::kApplicationVersion + ")");
    logInfo("lumaforge", "operating system: " + QSysInfo::prettyProductName().toStdString() + "; platform plugin: " +
                             application.platformName().toStdString() + "; Qt " + qVersion());
    logInfo("lumaforge", "compute: " + resonant::compute::detectCompute().summary());
}

QString lumaLogFile()
{
    return g_logFile;
}

}  // namespace lumaforge
