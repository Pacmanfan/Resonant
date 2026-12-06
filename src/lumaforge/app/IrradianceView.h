// The simulated projection: a forward simulation's irradiance on the projection surface
// (REQ-CHAT-20261206-014, RES-LUMA-013).
//
// It draws only what a simulation recorded, never the target: either as the surface would
// look (brightness scaled to the brightest point, display gamma 2.2) or as a heatmap
// (viridis) with its scale in W/m². A dashed outline marks where the intended image belongs.
// The grid's i runs along the surface's local x (the viewer's right), j along its local y (up).
#pragma once

#include "SimulationRecord.h"

#include <QImage>
#include <QWidget>

namespace lumaforge {

class IrradianceView : public QWidget {
    Q_OBJECT
public:
    enum class Mode { AsSeen, Heatmap };

    explicit IrradianceView(QWidget* parent = nullptr);

    void setImage(const ScreenImage& image, bool current);
    void clear(const QString& message);
    void setMode(Mode mode);
    Mode mode() const { return mode_; }
    bool hasImage() const { return !image_.irradiance.empty(); }
    bool isCurrent() const { return current_; }
    const ScreenImage& screenImage() const { return image_; }
    QString message() const { return message_; }
    // What the view draws, one pixel per cell, up at the top.
    QImage pixels() const { return pixels_; }

    static QImage render(const ScreenImage& image, Mode mode);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ScreenImage image_;
    QImage pixels_;
    Mode mode_ = Mode::AsSeen;
    bool current_ = true;
    QString message_;
};

}  // namespace lumaforge
