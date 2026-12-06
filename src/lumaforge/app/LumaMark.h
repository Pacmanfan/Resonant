// The LumaForge mark (REQ-CHAT-20261206-013): parallel rays enter a lens-shaped form and leave
// it converging into a small star of light. It is a logo, drawn as a logo; it is never shown as
// a simulation result.
#pragma once

#include <QIcon>
#include <QWidget>

namespace lumaforge {

class LumaMark : public QWidget {
    Q_OBJECT
public:
    explicit LumaMark(QWidget* parent = nullptr);
    QSize sizeHint() const override { return {220, 140}; }
    QSize minimumSizeHint() const override { return {110, 70}; }
    // Paints the mark into `rect` (also used for the window icon).
    static void paint(QPainter& painter, const QRectF& rect, bool compact = false);
    static QIcon icon();

protected:
    void paintEvent(QPaintEvent* event) override;
};

}  // namespace lumaforge
