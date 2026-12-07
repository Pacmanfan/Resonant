#include "LumaTheme.h"

#include <QApplication>
#include <QPalette>
#include <QStyle>
#include <QStyleFactory>
#include <QWidget>

namespace lumaforge {

namespace {

QString g_theme = QStringLiteral("dark");

QString hex(const QColor& c)
{
    return c.name(QColor::HexRgb);
}

}  // namespace

const LumaPalette& lumaPalette(const QString& theme)
{
    static const LumaPalette dark{QColor(0x0b, 0x10, 0x20), QColor(0x12, 0x1a, 0x2e), QColor(0x19, 0x23, 0x3c), QColor(0x27, 0x33, 0x52),
                                  QColor(0xe8, 0xec, 0xf5), QColor(0xa4, 0xaf, 0xc8), QColor(0x6f, 0x7b, 0x98), QColor(0x38, 0xd6, 0xff),
                                  QColor(0xff, 0xc8, 0x61), QColor(0x4a, 0xde, 0x80), QColor(0xfb, 0xbf, 0x24), QColor(0xf8, 0x71, 0x71)};
    static const LumaPalette light{QColor(0xf3, 0xf5, 0xfa), QColor(0xff, 0xff, 0xff), QColor(0xea, 0xee, 0xf6), QColor(0xd3, 0xd9, 0xe6),
                                   QColor(0x14, 0x1a, 0x2b), QColor(0x46, 0x51, 0x6c), QColor(0x76, 0x80, 0x99), QColor(0x08, 0x7f, 0xbf),
                                   QColor(0xc9, 0x7a, 0x00), QColor(0x16, 0x9c, 0x4c), QColor(0xb7, 0x79, 0x00), QColor(0xc6, 0x28, 0x28)};
    return theme == QStringLiteral("light") ? light : dark;
}

QString lumaStyleSheet(const QString& theme)
{
    const LumaPalette& p = lumaPalette(theme);
    QString s = QStringLiteral(R"(
QWidget { color: %TEXT%; font-size: 10.5pt; }
QMainWindow, QDialog, QWidget#homeScreen, QWidget#designWorkspace, QWidget#examplesPage { background: %GROUND%; }
QMenuBar { background: %GROUND%; color: %TEXT%; }
QMenuBar::item:selected, QMenu::item:selected { background: %RAISED%; }
QMenu { background: %SURFACE%; border: 1px solid %BORDER%; }
QStatusBar { background: %SURFACE%; color: %SECONDARY%; border-top: 1px solid %BORDER%; }
QToolTip { background: %RAISED%; color: %TEXT%; border: 1px solid %BORDER%; }
QLabel { background: transparent; }
QLabel[lfRole="hero"] { font-size: 30pt; font-weight: 600; color: %TEXT%; }
QLabel[lfRole="title"] { font-size: 17pt; font-weight: 600; color: %TEXT%; }
QLabel[lfRole="subtitle"] { font-size: 12pt; color: %SECONDARY%; }
QLabel[lfRole="tagline"] { font-size: 13pt; font-weight: 500; color: %ACCENT%; }
QLabel[lfRole="section"] { font-size: 11pt; font-weight: 600; color: %TEXT%; }
QLabel[lfRole="caption"] { font-size: 9.5pt; color: %MUTED%; }
QLabel[lfRole="explain"] { color: %SECONDARY%; }
QLabel[lfRole="warning"] { color: %WARNING%; }
QLabel[lfRole="chip"] { background: %RAISED%; border: 1px solid %BORDER%; border-radius: 9px; padding: 1px 8px; font-size: 9pt; color: %SECONDARY%; }
QFrame[lfRole="card"] { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 12px; }
QFrame[lfRole="panel"] { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 12px; }
QFrame[lfRole="preview"] { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 14px; }
QFrame[lfRole="strip"] { background: %RAISED%; border: 1px solid %BORDER%; border-radius: 10px; }
QPushButton { background: %RAISED%; border: 1px solid %BORDER%; border-radius: 8px; padding: 7px 16px; }
QPushButton:hover { border-color: %ACCENT%; }
QPushButton:disabled { color: %MUTED%; border-color: %BORDER%; }
QPushButton:checked { background: %SURFACE%; border: 2px solid %ACCENT%; }
QPushButton[lfRole="primary"] { background: %ACCENT%; color: %GROUND%; border: none; font-weight: 600; }
QPushButton[lfRole="primary"]:disabled { background: %RAISED%; color: %MUTED%; }
QPushButton[lfRole="link"] { background: transparent; border: none; color: %ACCENT%; padding: 2px 6px; }
QToolButton[lfRole="action"] { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 14px; padding: 14px; font-size: 12pt; font-weight: 600; text-align: left; }
QToolButton[lfRole="action"]:hover { border: 1px solid %ACCENT%; background: %RAISED%; }
QToolButton[lfRole="section"] { background: transparent; border: none; color: %SECONDARY%; font-weight: 600; padding: 4px 0; }
QToolButton[lfRole="section"]:hover { color: %ACCENT%; }
QLineEdit, QComboBox, QDoubleSpinBox, QSpinBox, QPlainTextEdit, QTextBrowser {
    background: %GROUND%; border: 1px solid %BORDER%; border-radius: 6px; padding: 4px 6px; selection-background-color: %ACCENT%; }
QLineEdit:focus, QComboBox:focus, QDoubleSpinBox:focus, QSpinBox:focus, QPlainTextEdit:focus { border-color: %ACCENT%; }
QComboBox QAbstractItemView { background: %SURFACE%; border: 1px solid %BORDER%; selection-background-color: %RAISED%; }
QListWidget { background: transparent; border: none; outline: none; }
QListWidget::item { padding: 8px; border-radius: 8px; }
QListWidget::item:selected { background: %RAISED%; color: %TEXT%; }
QListWidget::item:hover { background: %RAISED%; }
QListWidget#stageList::item { padding: 10px 8px; }
QRadioButton, QCheckBox { spacing: 8px; }
QTabWidget::pane { border: 1px solid %BORDER%; border-radius: 8px; top: -1px; }
QTabBar::tab { background: %SURFACE%; border: 1px solid %BORDER%; padding: 6px 14px; border-top-left-radius: 6px; border-top-right-radius: 6px; }
QTabBar::tab:selected { background: %RAISED%; color: %ACCENT%; }
QTabWidget#previewTabs QTabBar::tab { padding: 6px 8px; }
QHeaderView::section { background: %RAISED%; border: none; padding: 4px; }
QTableWidget { background: %SURFACE%; gridline-color: %BORDER%; border: 1px solid %BORDER%; border-radius: 6px; }
QScrollArea { background: transparent; border: none; }
QScrollArea > QWidget > QWidget { background: transparent; }
QScrollBar:vertical { background: transparent; width: 10px; }
QScrollBar::handle:vertical { background: %BORDER%; border-radius: 5px; min-height: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
)");
    s.replace(QStringLiteral("%GROUND%"), hex(p.ground));
    s.replace(QStringLiteral("%SURFACE%"), hex(p.surface));
    s.replace(QStringLiteral("%RAISED%"), hex(p.raised));
    s.replace(QStringLiteral("%BORDER%"), hex(p.border));
    s.replace(QStringLiteral("%TEXT%"), hex(p.text));
    s.replace(QStringLiteral("%SECONDARY%"), hex(p.secondary));
    s.replace(QStringLiteral("%MUTED%"), hex(p.muted));
    s.replace(QStringLiteral("%ACCENT%"), hex(p.accent));
    s.replace(QStringLiteral("%WARNING%"), hex(p.warning));
    return s;
}

void applyLumaTheme(QApplication& application, const QString& theme)
{
    g_theme = theme == QStringLiteral("light") ? theme : QStringLiteral("dark");
    const LumaPalette& p = lumaPalette(g_theme);
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        application.setStyle(fusion);
    QPalette palette;
    palette.setColor(QPalette::Window, p.ground);
    palette.setColor(QPalette::WindowText, p.text);
    palette.setColor(QPalette::Base, p.ground);
    palette.setColor(QPalette::AlternateBase, p.surface);
    palette.setColor(QPalette::Text, p.text);
    palette.setColor(QPalette::Button, p.raised);
    palette.setColor(QPalette::ButtonText, p.text);
    palette.setColor(QPalette::Highlight, p.accent);
    palette.setColor(QPalette::HighlightedText, p.ground);
    palette.setColor(QPalette::ToolTipBase, p.raised);
    palette.setColor(QPalette::ToolTipText, p.text);
    palette.setColor(QPalette::PlaceholderText, p.muted);
    palette.setColor(QPalette::Link, p.accent);
    palette.setColor(QPalette::Disabled, QPalette::Text, p.muted);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, p.muted);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, p.muted);
    application.setPalette(palette);
    application.setStyleSheet(lumaStyleSheet(g_theme));
}

QString currentLumaTheme()
{
    return g_theme;
}

void setLumaRole(QWidget* widget, const char* role)
{
    widget->setProperty("lfRole", QString::fromLatin1(role));
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

}  // namespace lumaforge
