// Where LumaForge finds its example library and documentation (REQ-CHAT-20261206-013).
//
// In order: an environment override (LUMAFORGE_EXAMPLES_DIR, LUMAFORGE_DOCS_DIR); the folder the
// preferences name (examples only); an installation beside the executable
// (<prefix>/share/lumaforge/... or, in the Linux bundle, <bundle>/lumaforge/...); the source tree
// of a development build. Empty when none exists.
#pragma once

#include <QString>

namespace lumaforge {

QString examplesDirectory(const QString& preferred = {});
QString documentationDirectory();
// The Demo Studio's demonstrations (catalog.json): LUMAFORGE_DEMOS_DIR, <prefix>/share/lumaforge/demos,
// or examples/lumaforge-demos in the source tree.
QString demosDirectory();
// The folder new projects are saved to by default (the preferences' folder, else Documents/LumaForge).
QString defaultProjectDirectory(const QString& preferred = {});
// The user's fabrication library (REQ-CHAT-20261206-027): LUMAFORGE_FABRICATION_DIR, else the
// application's data folder's "fabrication" (devices/, processes/, materials/, chains/,
// calibrations/). It need not exist until a profile is saved to it.
QString fabricationLibraryDirectory();

}  // namespace lumaforge
