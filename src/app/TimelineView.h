// The presentation timeline drawn lane by lane (RES-DEMO-025): steps, camera, simulation,
// visualization, annotations, graphs, callouts, narration and markers along the planned time, an
// open wait (a calculation, the presenter, a condition) drawn at its least length with a ragged end,
// the selected step and the playhead. Click to select a step and scrub; Ctrl+wheel (or zoomIn and
// zoomOut) zooms. A painted widget used inside forms/PresentationEditor.ui.
#pragma once

#include "demo/PresentationTimeline.h"

#include <QWidget>

class TimelineView : public QWidget {
    Q_OBJECT
public:
    explicit TimelineView(QWidget* parent = nullptr);

    void setTimeline(const resonant::demo::PresentationTimeline& timeline);
    const resonant::demo::PresentationTimeline& timeline() const { return timeline_; }
    void setPlayhead(double seconds);
    double playhead() const { return playhead_; }
    void setSelectedStep(int index);
    int selectedStep() const { return selected_; }
    // Pixels per second of presentation.
    void setZoom(double pixelsPerSecond);
    double zoom() const { return zoom_; }
    void zoomIn();
    void zoomOut();
    // The time at a horizontal position and back (for scrubbing and for tests).
    double timeAt(int x) const;
    int xAt(double seconds) const;
    int laneTop(int lane) const;
    QSize sizeHint() const override;

signals:
    void stepSelected(int index);
    void scrubbed(double seconds);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    void scrubTo(int x);

    resonant::demo::PresentationTimeline timeline_;
    double playhead_ = 0.0;
    int selected_ = -1;
    double zoom_ = 40.0;
};
