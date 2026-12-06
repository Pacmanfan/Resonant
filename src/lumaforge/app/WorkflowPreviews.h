// The design workspace's visual panels (REQ-CHAT-20261206-013, RES-LUMA-012).
//
// TargetPreview shows the processed target (REQ-CHAT-20261206-015): the text, pattern, custom
// definition or imported image as the optical engine read or drew it, after LumaForge's recorded
// processing, on the target's grid: the distribution the design aims for. SetupSchematic draws
// the arrangement (source,
// optic, projection surface, distance, image size) as a labelled schematic. Neither is a
// simulation result, and both say so: what the light actually does is shown only from the
// optical engine's forward simulation (stage 5).
#pragma once

#include "LumaProject.h"
#include "TargetPipeline.h"

#include <QImage>
#include <QWidget>

namespace lumaforge {

class TargetPreview : public QWidget {
    Q_OBJECT
public:
    explicit TargetPreview(QWidget* parent = nullptr);
    // Shows the processed target (the model's TargetPipeline: what the engine read or drew, after
    // the recorded processing, on the target's grid), or the problem when it cannot be processed.
    void setProcessed(const ProcessedTarget* target, const QString& problem, bool hasContent);
    QSize sizeHint() const override { return {320, 240}; }
    QSize minimumSizeHint() const override { return {160, 120}; }
    // What the preview shows, for the accessible description and the tests.
    QString description() const { return description_; }
    // The processed target in white on black, keeping its proportions, in `size` (thumbnails, tests).
    static QImage render(const ProcessedTarget& target, QSize size);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QImage image_;  // the processed target
    double aspect_ = 1.0;
    bool hasContent_ = false;
    QString problem_;
    QString description_;
};

class SetupSchematic : public QWidget {
    Q_OBJECT
public:
    explicit SetupSchematic(QWidget* parent = nullptr);
    void setProject(const LumaProject& project, const QString& units);
    QSize sizeHint() const override { return {320, 150}; }
    QSize minimumSizeHint() const override { return {200, 110}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QString light_, optic_, surface_, distance_, size_, units_;
    bool reflective_ = false;
};

}  // namespace lumaforge
