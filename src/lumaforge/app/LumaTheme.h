// LumaForge's visual identity (REQ-CHAT-20261206-013, RES-LUMA-002, the prompt's section 22):
// a dark optical theme (a deep blue-black ground, cyan and warm-white light) and a light one.
// Widgets choose their look through the dynamic property "lfRole" (title, subtitle, tagline,
// caption, card, primary, stage, chip, preview, warning), so forms stay plain Designer files.
#pragma once

#include <QColor>
#include <QString>

class QApplication;
class QWidget;

namespace lumaforge {

struct LumaPalette {
    QColor ground, surface, raised, border, text, secondary, muted, accent, accentWarm, success, warning, danger;
};

const LumaPalette& lumaPalette(const QString& theme);
QString lumaStyleSheet(const QString& theme);
// Fusion style, the palette and the style sheet for the whole application.
void applyLumaTheme(QApplication& application, const QString& theme);
// The theme currently applied ("dark" or "light").
QString currentLumaTheme();
// Sets a widget's role and re-polishes it so the style sheet applies.
void setLumaRole(QWidget* widget, const char* role);

}  // namespace lumaforge
