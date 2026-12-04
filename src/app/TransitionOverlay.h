// A step's scene transition (RES-DEMO-025, REQ-CHAT-20261128-037): the picture as it was dissolves
// into the step's, or the picture fades through a colour. Only the picture is blended - the
// window's image taken before the step changed anything, painted over the window with a falling
// opacity - so no dataset, layer, colour map or camera is interpolated and the step's own state is
// exactly what shows at the end. Played on the wall clock (one running clock) or frame by frame
// on a recording's frame clock. A painted layer without controls (no form); the mouse passes through.
#pragma once

#include "demo/CameraChoreography.h"

#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QStringList>
#include <QTimer>
#include <QWidget>

class TransitionOverlay : public QWidget {
    Q_OBJECT
public:
    explicit TransitionOverlay(QWidget* host);

    // Starts a transition from `before` (the window's picture as it was): kind dissolve, fade or wipe
    // (the new picture revealed from the left behind a moving edge). `labels`, when given, name the
    // picture as it was and the new one (a comparison, RES-DEMO-026), each shown over its own picture.
    void start(const QImage& before, const QString& kind, double seconds, resonant::demo::Easing easing, const QColor& colour,
               const QStringList& labels = {});
    // Where a wipe's edge is now, as a fraction of the width (0 at its start).
    double wipeEdge() const;
    void stop();
    bool active() const { return seconds_ > 0.0; }
    double elapsed() const { return elapsed_; }
    // How much of the old picture (dissolve) or of the colour (fade) covers the window now, 0..1.
    double cover() const;
    void setFrameLocked(bool locked);
    void advance(double playbackSeconds);
    void setTimeScale(double scale) { timeScale_ = scale > 0.0 ? scale : 1.0; }
    double timeScale() const { return timeScale_; }

signals:
    void finished();

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void tick();

    QWidget* host_;
    QImage before_;
    QString kind_;
    QColor colour_;
    QStringList labels_;
    resonant::demo::Easing easing_ = resonant::demo::Easing::Smooth;
    double seconds_ = 0.0, elapsed_ = 0.0, clockAtLastTick_ = 0.0, timeScale_ = 1.0;
    bool frameLocked_ = false;
    QElapsedTimer clock_;
    QTimer timer_;
};
