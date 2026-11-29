#include "NarrationOverlay.h"

#include "ui_NarrationOverlay.h"

#include <QEvent>
#include <QShortcut>
#include <QStatusBar>
#include <QTimer>
#include <QMainWindow>

#include <algorithm>

NarrationOverlay::NarrationOverlay(QWidget* host) : QFrame(host), ui_(std::make_unique<Ui::NarrationOverlay>()), host_(host)
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("narrationOverlay"));
    setAutoFillBackground(true);
    // Readable over any view: a dark panel, light text, a coloured provenance tag.
    setStyleSheet(QStringLiteral(
        "#narrationOverlay { background-color: rgba(16, 24, 38, 235); border: 1px solid #5b7fa6; border-radius: 10px; }"
        "#narrationOverlay QLabel { color: #f2f5f9; background: transparent; }"
        "#narrationOverlay QLabel#titleLabel, #narrationOverlay QLabel#voiceLabel, #narrationOverlay QLabel#hintLabel { color: #a9bdd4; }"
        "#narrationOverlay QLabel#captionLabel { color: #f0c552; }"
        "#narrationOverlay QLabel#provenanceLabel { color: #10182a; background-color: #f0c552; border-radius: 4px; padding: 1px 8px; font-weight: bold; }"
        "#narrationOverlay QPushButton { color: #f2f5f9; background-color: #2c4a6e; border: 1px solid #5b7fa6; border-radius: 4px; padding: 3px 12px; }"
        "#narrationOverlay QPushButton:disabled { color: #7f8b99; background-color: #26303d; }"
        "#narrationOverlay QPushButton:default { background-color: #c8691e; }"));
    ui_->provenanceLabel->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Maximum);
    QFont text = ui_->textLabel->font();
    text.setPointSizeF(text.pointSizeF() * 1.7);
    ui_->textLabel->setFont(text);
    connect(ui_->nextButton, &QPushButton::clicked, this, &NarrationOverlay::nextRequested);
    connect(ui_->backButton, &QPushButton::clicked, this, &NarrationOverlay::backRequested);
    connect(ui_->pauseButton, &QPushButton::clicked, this, [this] { emit pauseToggled(!paused_); });
    nextKey_ = new QShortcut(QKeySequence(Qt::Key_PageDown), this, [this] { emit nextRequested(); });
    nextKey_->setContext(Qt::WindowShortcut);
    auto* back = new QShortcut(QKeySequence(Qt::Key_PageUp), this, [this] { emit backRequested(); });
    back->setContext(Qt::WindowShortcut);
    host_->installEventFilter(this);
    hide();
}

NarrationOverlay::~NarrationOverlay() = default;

void NarrationOverlay::showNarration(const QString& title, int step, int count, const QString& text, const QString& provenance, const QString& caption,
                                     const QString& voice)
{
    provenance_ = provenance;
    ui_->provenanceLabel->setText(provenance.toUpper());
    ui_->provenanceLabel->setVisible(!provenance.isEmpty());
    // The caption stays readable here whatever the status bar is showing meanwhile.
    ui_->captionLabel->setText(caption);
    ui_->titleLabel->setText(count > 0 ? tr("%1  ·  step %2 of %3").arg(title).arg(step + 1).arg(count) : title);
    ui_->textLabel->setText(text);
    ui_->voiceLabel->setText(voice);
    place();
    show();
    raise();
    // Once more when the new text is laid out (its height depends on the wrapped lines).
    QTimer::singleShot(0, this, [this] {
        if (isVisible())
            place();
    });
}

void NarrationOverlay::clearNarration()
{
    hide();
    ui_->textLabel->clear();
    provenance_.clear();
    waiting_ = false;
}

void NarrationOverlay::setControlsVisible(bool visible)
{
    ui_->controls->setVisible(visible);
    if (isVisible())
        place();
}

void NarrationOverlay::setWaiting(bool waiting)
{
    waiting_ = waiting;
    ui_->nextButton->setDefault(waiting);
    ui_->nextButton->setEnabled(waiting || paused_);
}

void NarrationOverlay::setPaused(bool paused)
{
    paused_ = paused;
    ui_->pauseButton->setText(paused ? tr("Resume") : tr("Pause"));
    ui_->nextButton->setEnabled(waiting_ || paused_);
}

void NarrationOverlay::setBackEnabled(bool enabled)
{
    ui_->backButton->setEnabled(enabled);
}

void NarrationOverlay::setNextShortcutEnabled(bool enabled)
{
    nextKey_->setEnabled(enabled);
}

void NarrationOverlay::setHint(const QString& hint)
{
    ui_->hintLabel->setText(hint);
}

QString NarrationOverlay::text() const { return ui_->textLabel->text(); }
QString NarrationOverlay::provenance() const { return provenance_; }
QString NarrationOverlay::caption() const { return ui_->captionLabel->text(); }
QString NarrationOverlay::voice() const { return ui_->voiceLabel->text(); }
QString NarrationOverlay::title() const { return ui_->titleLabel->text(); }
bool NarrationOverlay::controlsVisible() const { return !ui_->controls->isHidden(); }
bool NarrationOverlay::backEnabled() const { return ui_->backButton->isEnabled(); }

bool NarrationOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == host_ && event->type() == QEvent::Resize && isVisible())
        place();
    return QFrame::eventFilter(watched, event);
}

void NarrationOverlay::place()
{
    // Along the bottom of the window, above the status bar (whose caption stays visible).
    int bottom = host_->height() - 12;
    if (auto* window = qobject_cast<QMainWindow*>(host_))
        if (QStatusBar* bar = window->statusBar(); bar && bar->isVisible())
            bottom = bar->geometry().top() - 8;
    const int width = std::clamp(static_cast<int>(host_->width() * 0.8), std::min(host_->width(), 360), 1500);
    const int height = std::max(heightForWidth(width), sizeHint().height());
    setGeometry((host_->width() - width) / 2, std::max(0, bottom - height), width, height);
}
