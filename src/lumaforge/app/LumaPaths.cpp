#include "LumaPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace lumaforge {

namespace {

QString firstExisting(const QStringList& candidates, const QString& marker)
{
    for (const QString& candidate : candidates)
        if (!candidate.isEmpty() && QFileInfo::exists(QDir(candidate).filePath(marker)))
            return QDir(candidate).absolutePath();
    return {};
}

QStringList installedCandidates(const QString& relative)
{
    const QString app = QCoreApplication::applicationDirPath();
    QStringList list = {QDir(app).filePath(QStringLiteral("../share/lumaforge/") + relative), QDir(app).filePath(QStringLiteral("lumaforge/") + relative),
                        QDir(app).filePath(QStringLiteral("../lumaforge/") + relative)};
#ifdef LUMAFORGE_SOURCE_DIR
    list << QDir(QStringLiteral(LUMAFORGE_SOURCE_DIR))
                .filePath(relative == QStringLiteral("examples") ? QStringLiteral("examples/lumaforge")
                          : relative == QStringLiteral("demos")  ? QStringLiteral("examples/lumaforge-demos")
                                                                 : QStringLiteral("docs/lumaforge"));
#endif
    return list;
}

}  // namespace

QString examplesDirectory(const QString& preferred)
{
    QStringList candidates = {qEnvironmentVariable("LUMAFORGE_EXAMPLES_DIR"), preferred};
    candidates << installedCandidates(QStringLiteral("examples"));
    return firstExisting(candidates, QStringLiteral("catalog.json"));
}

QString documentationDirectory()
{
    QStringList candidates = {qEnvironmentVariable("LUMAFORGE_DOCS_DIR")};
    candidates << installedCandidates(QStringLiteral("docs"));
    return firstExisting(candidates, QStringLiteral("README.md"));
}

QString demosDirectory()
{
    QStringList candidates = {qEnvironmentVariable("LUMAFORGE_DEMOS_DIR")};
    candidates << installedCandidates(QStringLiteral("demos"));
    return firstExisting(candidates, QStringLiteral("catalog.json"));
}

QString defaultProjectDirectory(const QString& preferred)
{
    if (!preferred.isEmpty())
        return preferred;
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return QDir(documents.isEmpty() ? QDir::homePath() : documents).filePath(QStringLiteral("LumaForge"));
}

QString fabricationLibraryDirectory()
{
    const QString overridden = qEnvironmentVariable("LUMAFORGE_FABRICATION_DIR");
    if (!overridden.isEmpty())
        return overridden;
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return data.isEmpty() ? QString() : QDir(data).filePath(QStringLiteral("fabrication"));
}

}  // namespace lumaforge
