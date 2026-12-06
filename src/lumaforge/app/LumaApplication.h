// Process-level setup of LumaForge, shared by the executable and its tests
// (REQ-CHAT-20261206-013, RES-LUMA-002, RES-LUMA-019).
#pragma once

#include <QString>

class QApplication;

namespace lumaforge {

// Before the QApplication exists: LumaForge's own settings identity (organization "Resonant",
// application "LumaForge") and the OpenGL surface format of the shared renderer.
void configureLumaForgeBeforeApplication();

// After it exists: the theme, the window icon and the startup log (with an optional log file
// in the application's data folder).
void initializeLumaForge(QApplication& application, const QString& theme, const QString& logLevel, bool logToFile);

// The log file of this run, when one is written.
QString lumaLogFile();

}  // namespace lumaforge
