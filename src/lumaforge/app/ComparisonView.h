// The target against the calculated result (REQ-CHAT-20261206-016, RES-LUMA-013): four panels
// side by side, each from the design's recorded grids (LumaDesign::designImages):
//   Your target      the processed target the design aimed at (peak white)
//   Simulated        the independent forward trace of the designed optic over the intended
//                    image, scaled to the target's total (brighter than the target clips)
//   Difference       the simulation minus the target (blue: too little light, red: too much;
//                    full colour at half the target's peak)
//   Surface relief   the designed face's heights (white: the highest)
// A note (a preliminary round, or an out-of-date design) is drawn under the panels.
// Nothing here is drawn from the target into the prediction: the prediction is the trace.
#pragma once
#include "LumaDesign.h"

#include <QImage>
#include <QString>
#include <QWidget>

namespace lumaforge {

class ComparisonView : public QWidget {
    Q_OBJECT
public:
    explicit ComparisonView(QWidget* parent = nullptr);
    // `note` replaces the caption at the bottom (e.g. "Preliminary: round 2 of 3").
    void setImages(const DesignImages& images, bool current, const QString& note = {});
    QString note() const { return note_; }
    void clear(const QString& message);
    bool hasImages() const { return !target_.isNull(); }
    bool isCurrent() const { return current_; }
    QString message() const { return message_; }
    // The panels' pixels (one per cell, up at the top).
    QImage targetPixels() const { return target_; }
    QImage predictedPixels() const { return predicted_; }
    QImage differencePixels() const { return difference_; }
    QImage reliefPixels() const { return relief_; }
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    static QImage renderTarget(const DesignImages& images);
    static QImage renderPredicted(const DesignImages& images);
    static QImage renderDifference(const DesignImages& images);
    static QImage renderRelief(const DesignImages& images);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QImage target_, predicted_, difference_, relief_;
    double imageAspect_ = 1.0, surfaceAspect_ = 1.0;
    double reliefMm_ = 0.0;
    bool current_ = true;
    QString message_, note_;
};

}  // namespace lumaforge
