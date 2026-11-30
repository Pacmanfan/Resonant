#include "FieldImageWidget.h"

#include "visualization/FieldSampling.h"

#include <QPainter>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vis = resonant::visualization;
using resonant::Result;
using resonant::Status;
using resonant::Vec3;

namespace {

// The two sampled axes of a planar grid (u, v or w).
std::pair<int, int> planeAxes(const vis::StructuredGrid& g)
{
    int axes[2] = {0, 1}, k = 0;
    const int n[3] = {g.nu, g.nv, g.nw};
    for (int a = 0; a < 3 && k < 2; ++a)
        if (n[a] > 1)
            axes[k++] = a;
    return {axes[0], axes[1]};
}

Vec3 axisOf(const vis::StructuredGrid& g, int a) { return a == 0 ? g.axisU : a == 1 ? g.axisV : g.axisW; }

QString number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return QString::fromLatin1(buffer);
}

Status planarReal(const vis::FieldDataset& d)
{
    if (Status s = d.validate(); !s)
        return s;
    if (d.layout.rank != 0 || d.complex)
        return Status::failure("the image shows a real scalar: derive one first");
    if (d.geometry->kind != vis::GeometryKind::Grid || d.geometry->grid.dimension() != 2)
        return Status::failure("the image shows a dataset on a planar grid");
    return Status::success();
}

}  // namespace

FieldImageWidget::FieldImageWidget(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
}

std::pair<QString, QString> FieldImageWidget::axisLabels(const std::string& frame)
{
    const auto colon = frame.find(": x is ");
    if (colon == std::string::npos)
        return {};
    const std::string rest = frame.substr(colon + 7);
    const auto comma = rest.find(", y ");
    if (comma == std::string::npos)
        return {QString::fromStdString(rest), QString()};
    std::string y = rest.substr(comma + 4);
    if (y.rfind("log10 of the ", 0) == 0)
        y = "log10 " + y.substr(13);
    return {QString::fromStdString(rest.substr(0, comma)), QString::fromStdString(y)};
}

Result<QImage> FieldImageWidget::image(const vis::FieldDataset& d, std::size_t frame, const vis::ColorScale& scale, const vis::ColorMap& map, QSize size)
{
    if (Status s = planarReal(d); !s)
        return Result<QImage>::failure(s.message());
    if (frame >= d.frames.size())
        return Result<QImage>::failure("the dataset has no frame " + std::to_string(frame));
    if (size.width() < 1 || size.height() < 1)
        return Result<QImage>::failure("an image needs a size");
    const vis::StructuredGrid& g = d.geometry->grid;
    const auto [a, b] = planeAxes(g);
    const Vec3 ea = axisOf(g, a), eb = axisOf(g, b);
    QImage out(size, QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    for (int row = 0; row < size.height(); ++row)
        for (int col = 0; col < size.width(); ++col) {
            // Pixel centres across the grid's extent; row 0 at the top (the end of the second axis).
            const double s = (col + 0.5) / size.width(), t = 1.0 - (row + 0.5) / size.height();
            const Vec3 p = g.origin + s * ea + t * eb;
            auto sample = vis::sampleValidated(d, frame, p, 1e-9 * std::max(ea.norm(), eb.norm()));
            if (!sample || !sample.value().inside || !sample.value().valid)
                continue;
            const auto c = vis::colorOf(scale, map, sample.value().values[0].real());
            if (!c)
                continue;
            out.setPixelColor(col, row, QColor::fromRgbF(static_cast<float>((*c)[0]), static_cast<float>((*c)[1]), static_cast<float>((*c)[2]),
                                                         static_cast<float>((*c)[3])));
        }
    return out;
}

Status FieldImageWidget::setDataset(std::shared_ptr<const vis::FieldDataset> dataset, std::size_t frame, const vis::ColorScale& scale, const vis::ColorMap& map)
{
    if (!dataset) {
        clear();
        return Status::success();
    }
    if (Status s = planarReal(*dataset); !s)
        return s;
    if (Status s = scale.validate(); !s)
        return s;
    if (Status s = map.validate(); !s)
        return s;
    dataset_ = std::move(dataset);
    frame_ = frame;
    scale_ = scale;
    map_ = map;
    std::tie(xLabel_, yLabel_) = axisLabels(dataset_->metadata.frame);
    rebuild();
    update();
    return Status::success();
}

void FieldImageWidget::clear()
{
    dataset_.reset();
    image_ = QImage();
    xLabel_.clear();
    yLabel_.clear();
    update();
}

QString FieldImageWidget::titleText() const
{
    if (!dataset_)
        return {};
    const auto& q = dataset_->metadata.quantity;
    return QString::fromStdString(q.name) + (q.unit.empty() || q.unit == "1" ? QString() : " [" + QString::fromStdString(q.unit) + "]");
}

QRect FieldImageWidget::plotRect() const
{
    const int left = 56, right = 12, top = 22, bottom = 38;
    return QRect(left, top, std::max(1, width() - left - right), std::max(1, height() - top - bottom));
}

void FieldImageWidget::rebuild()
{
    if (!dataset_)
        return;
    auto i = image(*dataset_, frame_, scale_, map_, plotRect().size());
    image_ = i ? i.value() : QImage();
}

void FieldImageWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    rebuild();
}

void FieldImageWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), palette().window());
    if (!dataset_ || image_.isNull())
        return;
    const QRect r = plotRect();
    p.drawImage(r.topLeft(), image_);
    p.setPen(palette().windowText().color());
    p.drawRect(r.adjusted(0, 0, -1, -1));
    p.drawText(QRect(0, 2, width(), 18), Qt::AlignHCenter | Qt::AlignVCenter, titleText());
    // The axes' extents, written out.
    const vis::StructuredGrid& g = dataset_->geometry->grid;
    const auto [a, b] = planeAxes(g);
    const Vec3 ea = axisOf(g, a), eb = axisOf(g, b);
    const int ia = std::abs(ea.x()) >= std::abs(ea.y()) ? 0 : 1, ib = std::abs(eb.y()) >= std::abs(eb.x()) ? 1 : 0;
    const double x0 = g.origin[ia], x1 = g.origin[ia] + ea[ia], y0 = g.origin[ib], y1 = g.origin[ib] + eb[ib];
    p.drawText(QRect(r.left() - 4, r.bottom() + 2, 80, 16), Qt::AlignLeft, number(x0));
    p.drawText(QRect(r.right() - 80, r.bottom() + 2, 84, 16), Qt::AlignRight, number(x1));
    p.drawText(QRect(0, r.bottom() - 16, r.left() - 4, 16), Qt::AlignRight, number(y0));
    p.drawText(QRect(0, r.top(), r.left() - 4, 16), Qt::AlignRight, number(y1));
    p.drawText(QRect(r.left(), r.bottom() + 18, r.width(), 16), Qt::AlignHCenter, xLabel_);
    p.save();
    p.translate(12, r.center().y());
    p.rotate(-90);
    p.drawText(QRect(-r.height() / 2, -10, r.height(), 16), Qt::AlignHCenter, yLabel_);
    p.restore();
}
