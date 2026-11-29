#pragma once

// A colour legend (REQ-CHAT-20261128-013, RES-VIS-015): the quantity and its unit, a colour bar
// with the scale's ticks written as numbers (or one swatch per category), and the notes that
// change how the colours are read - thresholds, masked samples, a logarithmic or cyclic scale,
// a derived quantity. It draws exactly the colours of visualization::Legend, which are the
// colours the render layers use. It draws the data it is given and nothing else.
#include "visualization/ColorMap.h"

#include <QRect>
#include <QWidget>

class ColorLegendWidget : public QWidget {
    Q_OBJECT
public:
    explicit ColorLegendWidget(QWidget* parent = nullptr);

    void setLegend(const resonant::visualization::Legend& legend);
    void clear();
    const resonant::visualization::Legend& legend() const { return legend_; }
    bool hasLegend() const { return !legend_.colors.empty(); }
    // Where the colour bar was drawn (bottom: the minimum), for tests.
    QRect barRect() const;
    // The title line as written ("acoustic pressure [Pa]").
    QString titleText() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    QSize sizeHint() const override { return {180, 260}; }
    QSize minimumSizeHint() const override { return {120, 160}; }

private:
    resonant::visualization::Legend legend_;
};
