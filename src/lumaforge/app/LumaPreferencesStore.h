// LumaForge's preferences and recent projects in its own settings (organization "Resonant",
// application "LumaForge"; REQ-CHAT-20261206-013, RES-LUMA-019).
#pragma once

#include "LumaPreferences.h"

#include <QStringList>

namespace lumaforge {

LumaPreferences loadLumaPreferences();
void saveLumaPreferences(const LumaPreferences& preferences);

QStringList recentProjects();
// Puts `path` first, removes duplicates and keeps at most `limit` entries.
void addRecentProject(const QString& path, int limit);
void removeRecentProject(const QString& path);
void clearRecentProjects();

}  // namespace lumaforge
