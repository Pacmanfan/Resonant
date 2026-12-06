#include "LumaPreferencesStore.h"

#include <QSettings>

namespace lumaforge {

namespace {

const QString kPreferences = QStringLiteral("preferences/json");
const QString kRecent = QStringLiteral("projects/recent");

}  // namespace

LumaPreferences loadLumaPreferences()
{
    const QString text = QSettings().value(kPreferences).toString();
    if (text.isEmpty())
        return {};
    const nlohmann::json j = nlohmann::json::parse(text.toStdString(), nullptr, false);
    return j.is_discarded() ? LumaPreferences{} : LumaPreferences::fromJson(j);
}

void saveLumaPreferences(const LumaPreferences& preferences)
{
    QSettings settings;
    settings.setValue(kPreferences, QString::fromStdString(preferences.toJson().dump()));
    QStringList recent = settings.value(kRecent).toStringList();
    while (recent.size() > preferences.recentLimit)
        recent.removeLast();
    settings.setValue(kRecent, recent);
}

QStringList recentProjects()
{
    return QSettings().value(kRecent).toStringList();
}

void addRecentProject(const QString& path, int limit)
{
    QSettings settings;
    QStringList recent = settings.value(kRecent).toStringList();
    recent.removeAll(path);
    recent.prepend(path);
    while (recent.size() > std::max(0, limit))
        recent.removeLast();
    settings.setValue(kRecent, recent);
}

void removeRecentProject(const QString& path)
{
    QSettings settings;
    QStringList recent = settings.value(kRecent).toStringList();
    recent.removeAll(path);
    settings.setValue(kRecent, recent);
}

void clearRecentProjects()
{
    QSettings().remove(kRecent);
}

}  // namespace lumaforge
