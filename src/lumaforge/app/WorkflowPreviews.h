// The design workspace's visual panels (REQ-CHAT-20261206-013, RES-LUMA-012).
//
// TargetPreview shows the user's input: the typed text, the chosen pattern or the imported
// image, as the target the light should form. SetupSchematic draws the arrangement (source,
// optic, projection surface, distance, image size) as a labelled schematic. Neither is a
// simulation result, and both say so: what the light actually does is shown only from the
// optical engine's forward simulation (stage 5).
#pragma once

#include "LumaProject.h"

#include <QImage>
#include <QWidget>

namespace lumaforge {

class TargetPreview : public QWidget {
    Q_OBJECT
public:
    explicit TargetPreview(QWidget* parent = nullptr);
    void setTarget(const TargetSettings& target, const std::map<std::string, std::string>& blobs);
    QSize sizeHint() const override { return {320, 240}; }
    QSize minimumSizeHint() const override { return {160, 120}; }
    // What the preview shows, for the accessible description and the tests.
    QString description() const { return description_; }
    // Renders the target in white on black into `size` (the gallery's and the tests' thumbnail).
    static QImage render(const TargetSettings& target, const std::map<std::string, std::string>& blobs, QSize size);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    TargetSettings target_;
    QImage image_;  // a decoded imported image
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
