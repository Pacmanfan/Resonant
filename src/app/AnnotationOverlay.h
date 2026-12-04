// Presentation annotations (RES-DEMO-018, RES-DEMO-025): what a demonstration step draws over the
// window while it is shown - numbered callouts ("1: the focus"), labels, arrows, leader lines,
// highlighted regions, an object's bounding box, coordinate markers, numbers this run computed with
// their units, physical quantities, equations and legends. Each is placed on the screen (a fraction
// of the window or of the 3D viewport) or in the world (a coordinate or a scientific object, drawn
// where the viewport's camera shows it, frame after frame), and may show for a time within its step
// with fades. Drawn by the application over its own window, so frames and videos show them as the
// audience saw them; the mouse passes through. A painted layer without controls (no form).
#pragma once

#include "demo/Demo.h"

#include <QPointF>
#include <QString>
#include <QVector>
#include <QWidget>

#include <optional>
#include <vector>

class ViewportWidget;

class AnnotationOverlay : public QWidget {
    Q_OBJECT
public:
    struct Callout {
        double x = 0.5, y = 0.5;  // a fraction of the anchor's width and height
        QString text;
        bool viewport = false;    // relative to the 3D viewport instead of the whole window
    };
    // An annotation as written, with what the step resolved for it: the text it shows (a computed
    // number formatted in), its place in the world (a coordinate, or an object's centre), the corners
    // of an object's bounds (a box), and what an arrow or a leader points at in the world.
    struct Item {
        resonant::demo::StepAnnotation annotation;
        QString text;
        std::optional<resonant::Vec3> point;
        std::vector<resonant::Vec3> corners;
        std::optional<resonant::Vec3> toPoint;
    };
    // `host` is the window it covers; `viewport` the widget "viewport" annotations refer to and that
    // projects the world ones.
    AnnotationOverlay(QWidget* host, QWidget* viewport);

    void setCallouts(const QVector<Callout>& callouts);  // empty: hidden (numbered callouts only)
    void setItems(std::vector<Item> items);              // empty: hidden
    // The time within the step (s): an annotation shows from its `at` for its `seconds`, with fades.
    void setTime(double secondsIntoStep);
    double time() const { return time_; }
    bool timed() const;  // some annotation shows for a time, or fades
    int calloutCount() const { return static_cast<int>(items_.size()); }
    QPoint calloutPosition(int index) const;  // where an annotation's anchor is, in the window (a world one where the camera shows it)
    bool anchorVisible(int index) const;      // a world anchor in front of the camera (screen anchors always)
    double opacity(int index) const;          // 0 (not shown now) to 1
    QString textOf(int index) const;

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QRect anchorRect(const Item& item) const;
    std::optional<QPointF> toWindow(const resonant::Vec3& world) const;
    std::optional<QPointF> targetOf(const Item& item) const;

    QWidget* host_;
    QWidget* viewport_;
    ViewportWidget* view_ = nullptr;
    std::vector<Item> items_;
    double time_ = 0.0;
};
