// One computed view of a Demo Studio run (REQ-CHAT-20261206-022, RES-LUMA-034, RES-LUMA-038):
// draws a DemoView with its axes, units and scale, from the run's numbers only.
//   intensity, map   a colour-mapped grid (viridis; a map's axes may differ in unit, so it fills
//                    the panel; an intensity keeps square samples), with a colour bar that states
//                    the normalization (linear, or logarithmic over the view's decades)
//   phase            the cyclic phase-circle map from −π to π
//   colour           a strip of the computed colours (sRGB)
//   plot             a curve against its x axis, an independent reference dashed beside it
//   bars             one bar per labelled value, the reference marked on each; labels too wide
//                    for their bars are written on two alternating lines (a narrow window, as
//                    in a recording: REQ-CHAT-20261207-003, RES-LUMA-040)
// The view's method and normalization are its tooltip; the window prints them under it.
#pragma once

#include "DemoStudio.h"

#include <QFontMetrics>
#include <QImage>
#include <QString>
#include <QWidget>

#include <string>
#include <vector>

namespace lumaforge {

class DemoViewWidget : public QWidget {
    Q_OBJECT
public:
    explicit DemoViewWidget(QWidget* parent = nullptr);

    void setView(const DemoView& view);
    void clear(const QString& message);
    const DemoView& view() const { return view_; }
    bool hasView() const { return !view_.values.empty(); }
    // The grid as drawn, one pixel per cell (intensity, map, phase, colour), up at the top.
    QImage pixels() const { return image_; }
    static QImage render(const DemoView& view);
    // The lines the labels of a bar chart take when each bar has `slot` pixels: 1 when every label
    // fits under its bar, else 2 (even bars on the first line, odd ones on the second, so that a
    // label has two bars' width).
    static int barLabelLines(const QFontMetrics& metrics, const std::vector<std::string>& labels, double slot);
    // The line a window writes under a view: how it was computed and, when the view states one, its
    // scale. A view without a scale of its own (a chart whose axes carry the units) gets no empty
    // "Scale: ." clause.
    static QString caption(const DemoView& view);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    DemoView view_;
    QImage image_;
    QString message_;
};

}  // namespace lumaforge
