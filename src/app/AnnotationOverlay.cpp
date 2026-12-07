#include "AnnotationOverlay.h"

#include "ViewportWidget.h"
#include "render/Camera.h"

#include <QEvent>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

using resonant::Vec3;
using resonant::demo::StepAnnotation;

namespace {
const QColor kMarker(0xc8, 0x3a, 0x1e);
const QColor kBox(0x13, 0x40, 0x6b, 225);

QColor colourOf(const StepAnnotation& a, const QColor& fallback)
{
    return a.color.empty() ? fallback : QColor(QString::fromStdString(a.color));
}

// A label in a rounded box at `at` (its left edge, vertically centred), kept inside the widget.
QRectF labelBox(QPainter& p, const QPointF& at, const QString& text, const QRect& bounds, bool italic = false)
{
    QFont font = p.font();
    font.setItalic(italic);
    if (italic)
        font.setFamily(QStringLiteral("serif"));
    p.setFont(font);
    QRectF box(at.x(), at.y() - 12, p.fontMetrics().horizontalAdvance(text) + 12, 24);
    if (box.right() > bounds.right() - 4)
        box.moveRight(std::max<double>(bounds.left() + 4, at.x() - 8));
    if (box.top() < bounds.top() + 2)
        box.moveTop(bounds.top() + 2);
    return box;
}

void drawLabel(QPainter& p, const QRectF& box, const QString& text, const QColor& background)
{
    p.setPen(Qt::NoPen);
    p.setBrush(background);
    p.drawRoundedRect(box, 4, 4);
    p.setPen(QColor(255, 255, 255));
    p.drawText(box, Qt::AlignCenter, text);
}

void drawArrowHead(QPainter& p, const QPointF& from, const QPointF& to, const QColor& colour)
{
    const QPointF d = to - from;
    const double len = std::hypot(d.x(), d.y());
    if (len < 1e-6)
        return;
    const QPointF u(d.x() / len, d.y() / len), n(-u.y(), u.x());
    QPainterPath head;
    head.moveTo(to);
    head.lineTo(to - 12.0 * u + 6.0 * n);
    head.lineTo(to - 12.0 * u - 6.0 * n);
    head.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(colour);
    p.drawPath(head);
}

QString coordinates(const Vec3& v)
{
    const auto c = [](double x) { return QString::number(x, 'g', 3); };
    return QStringLiteral("(%1, %2, %3) m").arg(c(v.x()), c(v.y()), c(v.z()));
}
}  // namespace

AnnotationOverlay::AnnotationOverlay(QWidget* host, QWidget* viewport) : QWidget(host), host_(host), viewport_(viewport)
{
    setObjectName(QStringLiteral("annotationOverlay"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    host_->installEventFilter(this);
    view_ = qobject_cast<ViewportWidget*>(viewport_);
    // World annotations follow the camera: drawn again whenever the viewport has drawn a frame.
    if (view_)
        connect(view_, &QOpenGLWidget::frameSwapped, this, [this] {
            if (isVisible() && std::any_of(items_.begin(), items_.end(), [](const Item& i) { return i.annotation.anchor == "world"; }))
                update();
        });
    hide();
}

void AnnotationOverlay::setCallouts(const QVector<Callout>& callouts)
{
    std::vector<Item> items;
    for (const Callout& c : callouts) {
        Item item;
        item.annotation.x = c.x;
        item.annotation.y = c.y;
        item.annotation.text = c.text.toStdString();
        item.annotation.anchor = c.viewport ? "viewport" : "window";
        item.text = c.text;
        items.push_back(std::move(item));
    }
    setItems(std::move(items));
}

void AnnotationOverlay::setItems(std::vector<Item> items)
{
    items_ = std::move(items);
    time_ = 0.0;
    if (items_.empty()) {
        hide();
        return;
    }
    setGeometry(host_->rect());
    show();
    raise();
    update();
}

void AnnotationOverlay::setTime(double secondsIntoStep)
{
    time_ = secondsIntoStep;
    if (isVisible())
        update();
}

bool AnnotationOverlay::timed() const
{
    return std::any_of(items_.begin(), items_.end(), [](const Item& i) { return i.annotation.timed(); });
}

double AnnotationOverlay::opacity(int index) const
{
    if (index < 0 || index >= static_cast<int>(items_.size()))
        return 0.0;
    const StepAnnotation& a = items_[static_cast<size_t>(index)].annotation;
    const double t = time_ - a.at;
    if (t < 0.0 || (a.seconds > 0.0 && t > a.seconds))
        return 0.0;
    double o = 1.0;
    if (a.fadeIn > 0.0)
        o = std::min(o, t / a.fadeIn);
    if (a.fadeOut > 0.0 && a.seconds > 0.0)
        o = std::min(o, (a.seconds - t) / a.fadeOut);
    return std::clamp(o, 0.0, 1.0);
}

QString AnnotationOverlay::textOf(int index) const
{
    return index >= 0 && index < static_cast<int>(items_.size()) ? items_[static_cast<size_t>(index)].text : QString();
}

QRect AnnotationOverlay::anchorRect(const Item& item) const
{
    if (item.annotation.anchor == "viewport" && viewport_ && viewport_->isVisible())
        return QRect(viewport_->mapTo(host_, QPoint(0, 0)), viewport_->size());
    return host_->rect();
}

std::optional<QPointF> AnnotationOverlay::toWindow(const Vec3& world) const
{
    if (!view_ || !view_->isVisible())
        return std::nullopt;
    QPointF at;
    if (!view_->project(world, at))
        return std::nullopt;
    return QPointF(view_->mapTo(host_, QPoint(0, 0))) + at;
}

QPoint AnnotationOverlay::calloutPosition(int index) const
{
    if (index < 0 || index >= static_cast<int>(items_.size()))
        return {};
    const Item& item = items_[static_cast<size_t>(index)];
    if (item.annotation.anchor == "world") {
        const auto at = item.point ? toWindow(*item.point) : std::nullopt;
        return at ? at->toPoint() : QPoint();
    }
    const QRect anchor = anchorRect(item);
    return QPoint(anchor.left() + static_cast<int>(item.annotation.x * anchor.width()), anchor.top() + static_cast<int>(item.annotation.y * anchor.height()));
}

bool AnnotationOverlay::anchorVisible(int index) const
{
    if (index < 0 || index >= static_cast<int>(items_.size()))
        return false;
    const Item& item = items_[static_cast<size_t>(index)];
    if (item.annotation.anchor != "world")
        return true;
    return item.point && toWindow(*item.point).has_value();
}

std::optional<QPointF> AnnotationOverlay::targetOf(const Item& item) const
{
    const StepAnnotation& a = item.annotation;
    if (item.toPoint)
        return toWindow(*item.toPoint);
    if (a.to.is_array() && a.to.size() == 2) {
        const QRect anchor = anchorRect(item);
        return QPointF(anchor.left() + a.to[0].get<double>() * anchor.width(), anchor.top() + a.to[1].get<double>() * anchor.height());
    }
    return std::nullopt;
}

void AnnotationOverlay::paintEvent(QPaintEvent*)
{
    // The same look as the callouts of an annotated screenshot.
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont font = painter.font();
    font.setBold(true);
    font.setPixelSize(15);
    painter.setFont(font);
    const QRect bounds = rect();
    int number = 0;
    for (int k = 0; k < static_cast<int>(items_.size()); ++k) {
        const Item& item = items_[static_cast<size_t>(k)];
        const StepAnnotation& a = item.annotation;
        if (a.kind == "callout")
            ++number;  // numbered in order, shown or not
        const double shown = opacity(k);
        if (shown <= 0.0 || !anchorVisible(k))
            continue;
        painter.save();
        painter.setOpacity(shown);
        painter.setFont(font);
        const QPointF at = calloutPosition(k);
        const QColor accent = colourOf(a, kMarker);
        if (a.kind == "callout") {
            painter.setPen(QPen(QColor(255, 255, 255), 2));
            painter.setBrush(accent);
            painter.drawEllipse(at, 14, 14);
            painter.drawText(QRectF(at.x() - 14, at.y() - 14, 28, 28), Qt::AlignCenter, QString::number(number));
            if (!item.text.isEmpty())
                drawLabel(painter, labelBox(painter, at + QPointF(18, 0), item.text, bounds), item.text, colourOf(a, kBox));
        } else if (a.kind == "title") {
            // A title card over the live picture (REQ-CHAT-20261206-009): the title large and spaced, its subtitle
            // beneath, centred on a translucent band across the anchor at the annotation's height. Only text:
            // nothing of the picture under it is drawn or changed.
            const QRect anchor = anchorRect(item);
            QFont big = font;
            big.setPixelSize(std::max(28, anchor.height() / 12));
            big.setLetterSpacing(QFont::PercentageSpacing, 115);
            QFont small = font;
            small.setBold(false);
            small.setPixelSize(std::max(16, anchor.height() / 34));
            const QString subtitle = QString::fromStdString(a.subtitle);
            // Each line fits across the anchor (nine tenths of it): a long title in a narrow viewport is made smaller.
            auto fit = [&](QFont& f, const QString& text, int least) {
                const double wide = QFontMetricsF(f).horizontalAdvance(text), room = 0.9 * anchor.width();
                if (wide > room && wide > 0)
                    f.setPixelSize(std::max(least, int(f.pixelSize() * room / wide)));
            };
            fit(big, item.text, 14);
            if (!subtitle.isEmpty())
                fit(small, subtitle, 10);
            const QFontMetricsF bm(big), sm(small);
            const double pad = 0.6 * sm.height();
            const double h = bm.height() + (subtitle.isEmpty() ? 0.0 : 1.3 * sm.height()) + 2 * pad;
            const QRectF band(anchor.left(), at.y() - 0.5 * h, anchor.width(), h);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0, 0, 0, 150));
            painter.drawRect(band);
            painter.setFont(big);
            painter.setPen(colourOf(a, QColor(255, 255, 255)));
            painter.drawText(QRectF(band.left(), band.top() + pad, band.width(), bm.height()), Qt::AlignCenter, item.text);
            if (!subtitle.isEmpty()) {
                painter.setFont(small);
                painter.setPen(QColor(225, 225, 225));
                painter.drawText(QRectF(band.left(), band.top() + pad + bm.height() + 0.3 * sm.height(), band.width(), sm.height()), Qt::AlignCenter,
                                 subtitle);
            }
        } else if (a.kind == "label" || a.kind == "value" || a.kind == "quantity" || a.kind == "equation") {
            const QRectF box = labelBox(painter, at, item.text, bounds, a.kind == "equation");
            drawLabel(painter, box, item.text, a.kind == "equation" ? QColor(0x20, 0x20, 0x20, 225) : colourOf(a, kBox));
        } else if (a.kind == "arrow" || a.kind == "leader") {
            const auto to = targetOf(item);
            if (to) {
                painter.setPen(QPen(accent, a.kind == "arrow" ? 3 : 1.5));
                painter.drawLine(at, *to);
                if (a.kind == "arrow")
                    drawArrowHead(painter, at, *to, accent);
                else {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(accent);
                    painter.drawEllipse(*to, 4, 4);
                }
            }
            if (!item.text.isEmpty())
                drawLabel(painter, labelBox(painter, at - QPointF(0, 0), item.text, bounds), item.text, colourOf(a, kBox));
        } else if (a.kind == "highlight") {
            QColor fill = accent;
            fill.setAlpha(60);
            painter.setPen(QPen(accent, 2));
            painter.setBrush(fill);
            if (a.anchor == "world" && item.point && view_) {
                // A sphere: its radius where the camera shows it, from a point the radius away across the view.
                const Vec3 across = view_->camera().right() * a.width;
                const auto edge = toWindow(*item.point + across);
                const double r = edge ? std::hypot(edge->x() - at.x(), edge->y() - at.y()) : 8.0;
                painter.drawEllipse(at, r, r);
            } else {
                const QRect anchor = anchorRect(item);
                const QRectF box(at.x() - 0.5 * a.width * anchor.width(), at.y() - 0.5 * a.height * anchor.height(), a.width * anchor.width(), a.height * anchor.height());
                painter.drawRect(box);
            }
            if (!item.text.isEmpty())
                drawLabel(painter, labelBox(painter, at + QPointF(10, -24), item.text, bounds), item.text, colourOf(a, kBox));
        } else if (a.kind == "box" && item.corners.size() == 8) {
            // The object's bounds: its twelve edges where the camera shows them.
            std::vector<std::optional<QPointF>> c;
            for (const Vec3& corner : item.corners)
                c.push_back(toWindow(corner));
            painter.setPen(QPen(accent, 2, Qt::DashLine));
            for (int i = 0; i < 8; ++i)
                for (int bit : {1, 2, 4})
                    if (!(i & bit) && c[static_cast<size_t>(i)] && c[static_cast<size_t>(i | bit)])
                        painter.drawLine(*c[static_cast<size_t>(i)], *c[static_cast<size_t>(i | bit)]);
            if (!item.text.isEmpty() && c[7])
                drawLabel(painter, labelBox(painter, *c[7] + QPointF(6, 0), item.text, bounds), item.text, colourOf(a, kBox));
        } else if (a.kind == "marker") {
            painter.setPen(QPen(accent, 2));
            painter.drawLine(at - QPointF(9, 0), at + QPointF(9, 0));
            painter.drawLine(at - QPointF(0, 9), at + QPointF(0, 9));
            painter.drawEllipse(at, 5, 5);
            // A coordinate marker says where it is: its coordinates, after its text when it has one.
            const QString label = item.point ? (item.text.isEmpty() ? coordinates(*item.point) : item.text + QStringLiteral(" ") + coordinates(*item.point)) : item.text;
            drawLabel(painter, labelBox(painter, at + QPointF(12, -14), label, bounds), label, colourOf(a, kBox));
        } else if (a.kind == "legend") {
            // Swatches and their labels in a box, the title above.
            const QFontMetrics fm = painter.fontMetrics();
            int w = item.text.isEmpty() ? 0 : fm.horizontalAdvance(item.text);
            for (const auto& [colour, label] : a.legend)
                w = std::max(w, 22 + fm.horizontalAdvance(QString::fromStdString(label)));
            const int rows = static_cast<int>(a.legend.size()) + (item.text.isEmpty() ? 0 : 1);
            QRectF box(at.x(), at.y(), w + 16, rows * 20 + 10);
            if (box.right() > bounds.right() - 4)
                box.moveRight(bounds.right() - 4);
            if (box.bottom() > bounds.bottom() - 4)
                box.moveBottom(bounds.bottom() - 4);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0x20, 0x20, 0x20, 210));
            painter.drawRoundedRect(box, 4, 4);
            double y = box.top() + 5;
            painter.setPen(QColor(255, 255, 255));
            if (!item.text.isEmpty()) {
                painter.drawText(QRectF(box.left() + 8, y, w, 20), Qt::AlignVCenter | Qt::AlignLeft, item.text);
                y += 20;
            }
            for (const auto& [colour, label] : a.legend) {
                painter.fillRect(QRectF(box.left() + 8, y + 4, 14, 12), QColor(QString::fromStdString(colour)));
                painter.setPen(QColor(255, 255, 255));
                painter.drawText(QRectF(box.left() + 30, y, w, 20), Qt::AlignVCenter | Qt::AlignLeft, QString::fromStdString(label));
                y += 20;
            }
        }
        painter.restore();
    }
}

bool AnnotationOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == host_ && event->type() == QEvent::Resize && isVisible())
        setGeometry(host_->rect());
    return QWidget::eventFilter(watched, event);
}
