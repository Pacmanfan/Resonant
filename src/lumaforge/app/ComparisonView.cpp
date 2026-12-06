#include "ComparisonView.h"

#include "visualization/ColorMap.h"

#include <QPainter>

#include <algorithm>
#include <cmath>

namespace lumaforge {

namespace {

QImage grey(int nx, int ny, const std::vector<double>& v, double white)
{
    if (nx <= 0 || ny <= 0 || v.size() != std::size_t(nx) * std::size_t(ny))
        return {};
    QImage out(nx, ny, QImage::Format_RGB32);
    for (int j = 0; j < ny; ++j) {
        auto* row = reinterpret_cast<QRgb*>(out.scanLine(ny - 1 - j));
        for (int i = 0; i < nx; ++i) {
            const double t = white > 0 ? std::clamp(v[std::size_t(j) * nx + i] / white, 0.0, 1.0) : 0.0;
            const int g = int(std::lround(255.0 * std::pow(t, 1.0 / 2.2)));
            row[i] = qRgb(g, g, g);
        }
    }
    return out;
}

double peakOf(const std::vector<double>& v)
{
    return v.empty() ? 0.0 : *std::max_element(v.begin(), v.end());
}

double sumOf(const std::vector<double>& v)
{
    double s = 0;
    for (double x : v)
        s += x;
    return s;
}

}  // namespace

ComparisonView::ComparisonView(QWidget* parent) : QWidget(parent)
{
    setAccessibleName(QStringLiteral("Target and predicted result"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

QImage ComparisonView::renderTarget(const DesignImages& im)
{
    return grey(im.nx, im.ny, im.target, peakOf(im.target));
}

QImage ComparisonView::renderPredicted(const DesignImages& im)
{
    std::vector<double> v = im.validated;
    const double sumV = sumOf(v), sumT = sumOf(im.target);
    for (double& x : v)
        x *= sumV > 0 ? sumT / sumV : 0.0;
    return grey(im.nx, im.ny, v, peakOf(im.target));
}

QImage ComparisonView::renderDifference(const DesignImages& im)
{
    if (im.nx <= 0 || im.ny <= 0 || im.difference.size() != std::size_t(im.nx) * std::size_t(im.ny))
        return {};
    const double range = 0.5 * peakOf(im.target);
    const auto* map = resonant::visualization::findColorMap("blue-white-red");
    QImage out(im.nx, im.ny, QImage::Format_RGB32);
    for (int j = 0; j < im.ny; ++j) {
        auto* row = reinterpret_cast<QRgb*>(out.scanLine(im.ny - 1 - j));
        for (int i = 0; i < im.nx; ++i) {
            const double d = range > 0 ? std::clamp(im.difference[std::size_t(j) * im.nx + i] / range, -1.0, 1.0) : 0.0;
            const double t = 0.5 + 0.5 * d;
            if (map) {
                const auto c = map->at(t);
                row[i] = qRgb(int(std::lround(255 * c.r)), int(std::lround(255 * c.g)), int(std::lround(255 * c.b)));
            } else {
                row[i] = qRgb(int(255 * t), int(255 * (1 - std::abs(d))), int(255 * (1 - t)));
            }
        }
    }
    return out;
}

QImage ComparisonView::renderRelief(const DesignImages& im)
{
    if (im.heights.empty())
        return {};
    const double lo = *std::min_element(im.heights.begin(), im.heights.end());
    std::vector<double> h = im.heights;
    for (double& x : h)
        x -= lo;
    const double hi = peakOf(h);
    QImage out(im.surfaceNx, im.surfaceNy, QImage::Format_RGB32);
    for (int j = 0; j < im.surfaceNy; ++j) {
        auto* row = reinterpret_cast<QRgb*>(out.scanLine(im.surfaceNy - 1 - j));
        for (int i = 0; i < im.surfaceNx; ++i) {
            const int g = hi > 0 ? int(std::lround(255.0 * std::clamp(h[std::size_t(j) * im.surfaceNx + i] / hi, 0.0, 1.0))) : 0;
            row[i] = qRgb(g, g, g);
        }
    }
    return out;
}

void ComparisonView::setImages(const DesignImages& images, bool current, const QString& note)
{
    message_.clear();
    note_ = note;
    current_ = current;
    target_ = renderTarget(images);
    predicted_ = renderPredicted(images);
    difference_ = renderDifference(images);
    relief_ = renderRelief(images);
    imageAspect_ = images.width > 0 && images.height > 0 ? images.width / images.height : 1.0;
    surfaceAspect_ = images.surfaceWidth > 0 && images.surfaceHeight > 0 ? images.surfaceWidth / images.surfaceHeight : 1.0;
    double lo = 0, hi = 0;
    if (!images.heights.empty()) {
        lo = *std::min_element(images.heights.begin(), images.heights.end());
        hi = *std::max_element(images.heights.begin(), images.heights.end());
    }
    reliefMm_ = 1000.0 * (hi - lo);
    update();
}

void ComparisonView::clear(const QString& message)
{
    target_ = predicted_ = difference_ = relief_ = QImage();
    message_ = message;
    note_.clear();
    update();
}

QSize ComparisonView::sizeHint() const
{
    return {520, 520};
}

QSize ComparisonView::minimumSizeHint() const
{
    return {280, 300};
}

void ComparisonView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().color(QPalette::Base));
    if (target_.isNull()) {
        p.setPen(palette().color(QPalette::PlaceholderText));
        p.drawText(rect().adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap, message_);
        return;
    }
    const struct {
        const QImage* image;
        QString caption;
        double aspect;
    } panels[] = {{&target_, QStringLiteral("Your target"), imageAspect_},
                  {&predicted_, QStringLiteral("Simulated"), imageAspect_},
                  {&difference_, QStringLiteral("Difference"), imageAspect_},
                  {&relief_, QStringLiteral("Surface relief, %1 mm").arg(reliefMm_, 0, 'f', 2), surfaceAspect_}};
    const QString footer = !note_.isEmpty() ? note_ : (!current_ ? QStringLiteral("The configuration changed since this design.") : QString());
    const int gap = 10, captionHeight = fontMetrics().height() + 4;
    const int footerHeight = footer.isEmpty() ? 0 : captionHeight;
    const int cellW = (width() - 3 * gap) / 2, cellH = (height() - 3 * gap - footerHeight) / 2;
    for (int k = 0; k < 4; ++k) {
        const QRect cell(gap + (k % 2) * (cellW + gap), gap + (k / 2) * (cellH + gap), cellW, cellH);
        const QRect area = cell.adjusted(0, 0, 0, -captionHeight);
        double w = area.width(), h = w / panels[k].aspect;
        if (h > area.height()) {
            h = area.height();
            w = h * panels[k].aspect;
        }
        const QRectF target(area.x() + 0.5 * (area.width() - w), area.y() + 0.5 * (area.height() - h), w, h);
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        if (!panels[k].image->isNull())
            p.drawImage(target, *panels[k].image);
        p.setPen(QPen(palette().color(QPalette::Mid), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(target);
        p.setPen(palette().color(QPalette::Text));
        p.drawText(QRect(cell.x(), cell.bottom() - captionHeight + 2, cell.width(), captionHeight), Qt::AlignHCenter | Qt::AlignTop,
                   fontMetrics().elidedText(panels[k].caption, Qt::ElideRight, cell.width()));
    }
    if (!footer.isEmpty()) {
        p.setPen(palette().color(QPalette::PlaceholderText));
        p.drawText(rect().adjusted(8, 0, -8, -2), Qt::AlignBottom | Qt::AlignHCenter, fontMetrics().elidedText(footer, Qt::ElideRight, width() - 16));
    }
}

}  // namespace lumaforge
