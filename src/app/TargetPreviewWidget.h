// The object-design view's drawing (REQ-CHAT-20261130-018, RES-VMF-054): a target arrangement seen from above
// (x, y) and from the front (x, z), each position with its tolerance circle, to the same scale, with the scale
// stated. It draws only the positions the target design gives.
#pragma once

#include "foundation/Types.h"

#include <QString>
#include <QWidget>

#include <vector>

class TargetPreviewWidget : public QWidget {
    Q_OBJECT
public:
    explicit TargetPreviewWidget(QWidget* parent = nullptr);

    void setPositions(const std::vector<resonant::Vec3>& positions, double tolerance);
    void setMessage(const QString& message);  // shown instead of a drawing (a design that cannot be built)
    const std::vector<resonant::Vec3>& positions() const { return positions_; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<resonant::Vec3> positions_;
    double tolerance_ = 0.0;
    QString message_;
};
