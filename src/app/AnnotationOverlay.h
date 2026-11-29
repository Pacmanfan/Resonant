// Presentation annotations (RES-DEMO-018): numbered callouts a demonstration step draws over
// the window while it is shown - "1: the focus", "2: a side lobe". Drawn by the application
// over its own window, so frames and videos show them as the audience saw them; the mouse
// passes through. A painted layer without controls (no form).
#pragma once

#include <QString>
#include <QVector>
#include <QWidget>

class AnnotationOverlay : public QWidget {
    Q_OBJECT
public:
    struct Callout {
        double x = 0.5, y = 0.5;  // a fraction of the anchor's width and height
        QString text;
        bool viewport = false;    // relative to the 3D viewport instead of the whole window
    };
    // `host` is the window it covers; `viewport` the widget "viewport" callouts refer to.
    AnnotationOverlay(QWidget* host, QWidget* viewport);

    void setCallouts(const QVector<Callout>& callouts);  // empty: hidden
    int calloutCount() const { return callouts_.size(); }
    QPoint calloutPosition(int index) const;  // where a callout's marker is, in the window

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* host_;
    QWidget* viewport_;
    QVector<Callout> callouts_;
};
