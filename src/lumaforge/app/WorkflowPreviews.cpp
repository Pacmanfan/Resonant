#include "WorkflowPreviews.h"

#include "ChoiceCatalog.h"
#include "DesignWorkflow.h"
#include "LumaPreferences.h"
#include "LumaTheme.h"

#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

#include <cmath>

namespace lumaforge {

namespace {

QString label(const std::vector<Choice>& choices, const std::string& id)
{
    const Choice* c = findChoice(choices, id);
    return QString::fromStdString(c ? c->label : id);
}

// The processed target as a picture, row 0 at the top (the raster's row 0 is at the bottom),
// lit cells in `ink` over black.
QImage targetImage(const GrayRaster& r, const QColor& ink)
{
    QImage img(std::max(1, r.nx), std::max(1, r.ny), QImage::Format_RGB32);
    img.fill(Qt::black);
    for (int j = 0; j < r.ny; ++j) {
        auto* line = reinterpret_cast<QRgb*>(img.scanLine(r.ny - 1 - j));
        for (int i = 0; i < r.nx; ++i) {
            const double v = std::clamp(r.at(i, j), 0.0, 1.0);
            line[i] = qRgb(int(std::lround(ink.red() * v)), int(std::lround(ink.green() * v)), int(std::lround(ink.blue() * v)));
        }
    }
    return img;
}

// The rectangle of `aspect` (width / height) centred in `area`.
QRectF fittedRect(const QRectF& area, double aspect)
{
    double w = area.width(), h = w / aspect;
    if (h > area.height()) {
        h = area.height();
        w = h * aspect;
    }
    return QRectF(area.center().x() - w / 2, area.center().y() - h / 2, w, h);
}

}  // namespace

TargetPreview::TargetPreview(QWidget* parent) : QWidget(parent)
{
    setAccessibleName(QStringLiteral("Your target"));
    description_ = QStringLiteral("No target yet");
}

void TargetPreview::setProcessed(const ProcessedTarget* target, const QString& problem, bool hasContent)
{
    hasContent_ = hasContent;
    problem_ = problem;
    image_ = QImage();
    aspect_ = 1.0;
    if (target) {
        image_ = targetImage(target->fitted, QColor(0xff, 0xf6, 0xe0));
        aspect_ = target->height > 0 ? target->width / target->height : 1.0;
        QString d = QStringLiteral("The processed target: ") + QString::fromStdString(target->description);
        if (!target->steps.empty())
            d += QStringLiteral(", %1 processing step%2").arg(target->steps.size()).arg(target->steps.size() == 1 ? "" : "s");
        if (target->hasDistribution)
            d += QStringLiteral("; %1% of it lit").arg(std::lround(100.0 * target->distribution.litFraction()));
        else
            d += QStringLiteral("; dark everywhere");
        description_ = d;
    } else if (hasContent) {
        description_ = QStringLiteral("The target cannot be processed: ") + problem;
    } else {
        description_ = QStringLiteral("No target yet");
    }
    setAccessibleDescription(description_);
    update();
}

QImage TargetPreview::render(const ProcessedTarget& target, QSize size)
{
    QImage out(size, QImage::Format_RGB32);
    out.fill(Qt::black);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double aspect = target.height > 0 ? target.width / target.height : 1.0;
    p.drawImage(fittedRect(QRectF(QPointF(0, 0), QSizeF(size)), aspect), targetImage(target.fitted, Qt::white));
    return out;
}

void TargetPreview::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const LumaPalette pal = lumaPalette(currentLumaTheme());
    const QRectF frame = QRectF(rect()).adjusted(1, 1, -1, -1);
    // The target surface: dark, as a projection screen in a dim room.
    p.setPen(QPen(pal.border, 1));
    p.setBrush(QColor(0x05, 0x07, 0x0e));
    p.drawRoundedRect(frame, 10, 10);
    const QRectF area = frame.adjusted(14, 14, -14, -30);
    if (!image_.isNull()) {
        const QRectF r = fittedRect(area, aspect_);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(r, image_);
        // The target's rectangle on the projection surface.
        p.setPen(QPen(pal.muted, 1, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
    } else if (hasContent_) {
        p.setPen(pal.warning);
        p.drawText(area, Qt::AlignCenter | Qt::TextWordWrap, problem_);
    } else {
        p.setPen(pal.muted);
        p.drawText(area, Qt::AlignCenter | Qt::TextWordWrap, QStringLiteral("Your target will appear here.\nType a word, choose a pattern or import an image."));
    }
    p.setPen(pal.muted);
    QFont small = font();
    small.setPointSizeF(std::max(7.0, small.pointSizeF() * 0.85));
    p.setFont(small);
    p.drawText(frame.adjusted(12, 0, -12, -8), Qt::AlignBottom | Qt::AlignLeft,
               QStringLiteral("Your target, processed (not a simulation)"));
}

SetupSchematic::SetupSchematic(QWidget* parent) : QWidget(parent)
{
    setAccessibleName(QStringLiteral("Setup schematic"));
}

void SetupSchematic::setProject(const LumaProject& project, const QString& units)
{
    units_ = units;
    light_ = label(lightPresets(), project.light.preset);
    const std::string arch = project.design.architecture == "recommended" ? recommendArchitecture(project).architecture : project.design.architecture;
    optic_ = label(architectures(), arch);
    reflective_ = arch == "reflective";
    surface_ = label(projectionPresets(), project.projection.preset);
    distance_ = QString::fromStdString(formatLength(project.projection.distance, units.toStdString()));
    size_ = QString::fromStdString(formatLength(project.projection.size, units.toStdString()));
    setAccessibleDescription(QStringLiteral("%1 shines on a %2; the light lands on a %3 %4 away, forming an image %5 wide.")
                                 .arg(light_, optic_.toLower(), surface_.toLower(), distance_, size_));
    update();
}

void SetupSchematic::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const LumaPalette pal = lumaPalette(currentLumaTheme());
    const QRectF frame = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setPen(QPen(pal.border, 1));
    p.setBrush(pal.surface);
    p.drawRoundedRect(frame, 10, 10);
    const double w = frame.width(), h = frame.height();
    const double midY = frame.top() + h * 0.46;
    const double sourceX = frame.left() + w * 0.1, opticX = frame.left() + w * 0.36, screenX = frame.left() + w * 0.88;
    const double beam = h * 0.2;
    // Incoming light (schematic arrows).
    p.setPen(QPen(pal.accentWarm, 1.6));
    for (int i = -1; i <= 1; ++i) {
        const double y = midY + i * beam * 0.8;
        p.drawLine(QPointF(sourceX + 12, y), QPointF(opticX - 8, y));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(pal.accentWarm);
    p.drawEllipse(QPointF(sourceX, midY), 8, 8);
    // The optic.
    QPainterPath optic;
    if (reflective_) {
        optic.moveTo(opticX - 3, midY - beam * 1.4);
        optic.quadTo(opticX + 9, midY, opticX - 3, midY + beam * 1.4);
        p.setPen(QPen(pal.text, 3));
        p.setBrush(Qt::NoBrush);
    } else {
        optic.addRoundedRect(QRectF(opticX - 6, midY - beam * 1.4, 12, beam * 2.8), 3, 3);
        p.setPen(QPen(pal.accent, 1.4));
        p.setBrush(QColor(pal.accent.red(), pal.accent.green(), pal.accent.blue(), 70));
    }
    p.drawPath(optic);
    // Light leaving toward the surface (dashed: where it goes is calculated, not drawn).
    p.setPen(QPen(QColor(pal.accent.red(), pal.accent.green(), pal.accent.blue(), 150), 1.2, Qt::DashLine));
    for (int i = -1; i <= 1; ++i)
        p.drawLine(QPointF(opticX + 8, midY + i * beam * 0.8), QPointF(screenX - 4, midY + i * beam * 1.2));
    // The projection surface.
    p.setPen(QPen(pal.text, 3));
    p.drawLine(QPointF(screenX, midY - beam * 1.8), QPointF(screenX, midY + beam * 1.8));
    // Labels.
    QFont small = font();
    small.setPointSizeF(std::max(7.0, small.pointSizeF() * 0.85));
    p.setFont(small);
    p.setPen(pal.secondary);
    const double labelY = frame.top() + 8;
    p.drawText(QRectF(frame.left() + 6, labelY, w * 0.26, 18), Qt::AlignLeft, light_);
    p.drawText(QRectF(opticX - w * 0.13, labelY, w * 0.26, 18), Qt::AlignHCenter, reflective_ ? QStringLiteral("Mirror") : QStringLiteral("Optic"));
    const QFontMetricsF metrics(small);
    p.drawText(QRectF(screenX - w * 0.42, labelY, w * 0.42 + 4, 18), Qt::AlignRight,
               metrics.elidedText(surface_, Qt::ElideRight, w * 0.42));
    // Distance and size.
    const double dimY = frame.bottom() - 34;
    p.setPen(QPen(pal.muted, 1));
    p.drawLine(QPointF(opticX, dimY), QPointF(screenX, dimY));
    p.drawLine(QPointF(opticX, dimY - 4), QPointF(opticX, dimY + 4));
    p.drawLine(QPointF(screenX, dimY - 4), QPointF(screenX, dimY + 4));
    p.setPen(pal.text);
    p.drawText(QRectF(opticX, dimY - 18, screenX - opticX, 16), Qt::AlignHCenter, distance_);
    p.setPen(pal.secondary);
    p.drawText(QRectF(screenX - w * 0.5, midY + beam * 1.8 + 2, w * 0.5 - 4, 16), Qt::AlignRight, size_ + QStringLiteral(" wide"));
    p.setPen(pal.muted);
    p.drawText(frame.adjusted(10, 0, -10, -6), Qt::AlignBottom | Qt::AlignLeft, QStringLiteral("Schematic, not to scale"));
}

}  // namespace lumaforge
