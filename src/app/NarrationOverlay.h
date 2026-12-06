// The narration overlay (RES-DEMO-013, ADR-000246): what a demonstration step says, shown
// over the main window where an audience reads it - the demonstration and step, the provenance
// of the statement (computed, idealized, synthetic, measured, explanatory), the text, which
// voice speaks it, and Back / Pause / Next for a live walk-through. It is part of the window,
// so screenshots, frames and videos show it as it was seen. It lies along the bottom of the
// central view, between the panels, and on top of the window's other children: a panel a step
// shows never covers it, nor does it cover the panel. Interface: forms/NarrationOverlay.ui.
#pragma once

#include <QFrame>
#include <QPointer>

#include <memory>

class QShortcut;
namespace Ui {
class NarrationOverlay;
}

class NarrationOverlay : public QFrame {
    Q_OBJECT
public:
    // `host` is the window it lies over; it follows the host's size and, in a main window, its central view's.
    explicit NarrationOverlay(QWidget* host);
    ~NarrationOverlay() override;

    void showNarration(const QString& title, int step, int count, const QString& text, const QString& provenance, const QString& caption, const QString& voice);
    void clearNarration();                 // hides it
    void setControlsVisible(bool visible); // a live walk-through shows them; a recording does not
    void setWaiting(bool waiting);         // Next is the way on
    void setPaused(bool paused);
    void setBackEnabled(bool enabled);
    void setNextShortcutEnabled(bool enabled);  // off while the presenter bar owns Page Down
    void setHint(const QString& hint);

    QString text() const;
    QString provenance() const;
    QString caption() const;
    QString voice() const;
    QString title() const;
    bool controlsVisible() const;
    bool backEnabled() const;
    bool waiting() const { return waiting_; }

signals:
    void nextRequested();
    void backRequested();
    void pauseToggled(bool pause);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void place();

    std::unique_ptr<Ui::NarrationOverlay> ui_;
    QWidget* host_;
    QPointer<QWidget> watchedCentral_;  // the main window's central view, followed when panels change its size
    QShortcut* nextKey_ = nullptr;
    bool paused_ = false;
    bool waiting_ = false;
    QString provenance_;
};
