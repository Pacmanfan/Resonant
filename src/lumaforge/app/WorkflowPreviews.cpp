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

// Draws the target into `area` in `ink` on the current background: the input, never a result.
void drawTarget(QPainter& p, const QRectF& area, const TargetSettings& t, const QImage& image, const QColor& ink)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    const double s = std::min(area.width(), area.height());
    const QPointF c = area.center();
    if (t.kind == "text" && !t.text.empty()) {
        QFont font = p.font();
        font.setBold(true);
        font.setPixelSize(100);
        const QString text = QString::fromStdString(t.text);
        const QFontMetricsF metrics(font);
        const QRectF bounds = metrics.tightBoundingRect(text);
        const double scale = std::min(area.width() * 0.86 / std::max(1.0, bounds.width()), area.height() * 0.7 / std::max(1.0, bounds.height()));
        font.setPixelSize(std::max(6, int(100 * scale)));
        p.setFont(font);
        p.setPen(ink);
        p.drawText(area, Qt::AlignCenter, text);
    } else if (t.kind == "pattern" && !t.pattern.empty()) {
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        if (t.pattern == "spot") {
            p.drawEllipse(c, s * 0.16, s * 0.16);
        } else if (t.pattern == "ring") {
            QPainterPath ring;
            ring.addEllipse(c, s * 0.34, s * 0.34);
            ring.addEllipse(c, s * 0.24, s * 0.24);
            p.drawPath(ring);
        } else if (t.pattern == "rectangle") {
            p.drawRect(QRectF(c.x() - s * 0.32, c.y() - s * 0.22, s * 0.64, s * 0.44));
        } else if (t.pattern == "line") {
            p.drawRect(QRectF(c.x() - s * 0.4, c.y() - s * 0.03, s * 0.8, s * 0.06));
        } else if (t.pattern == "dot-grid") {
            for (int i = -2; i <= 2; ++i)
                for (int j = -2; j <= 2; ++j)
                    p.drawEllipse(QPointF(c.x() + i * s * 0.16, c.y() + j * s * 0.16), s * 0.035, s * 0.035);
        }
    } else if (t.kind == "image" && !image.isNull()) {
        QImage shown = image.convertToFormat(QImage::Format_Grayscale8);
        if (t.mode == "binary") {
            for (int y = 0; y < shown.height(); ++y) {
                uchar* row = shown.scanLine(y);
                for (int x = 0; x < shown.width(); ++x)
                    row[x] = row[x] >= 128 ? 255 : 0;
            }
        }
        const QSizeF fitted = QSizeF(shown.size()).scaled(area.size() * 0.92, Qt::KeepAspectRatio);
        p.drawImage(QRectF(c.x() - fitted.width() / 2, c.y() - fitted.height() / 2, fitted.width(), fitted.height()), shown);
    }
    p.restore();
}

}  // namespace

TargetPreview::TargetPreview(QWidget* parent) : QWidget(parent)
{
    setAccessibleName(QStringLiteral("Your target"));
}

void TargetPreview::setTarget(const TargetSettings& target, const std::map<std::string, std::string>& blobs)
{
    target_ = target;
    image_ = QImage();
    if (target.kind == "image" && !target.image.empty()) {
        auto it = blobs.find(target.image);
        if (it != blobs.end())
            image_.loadFromData(reinterpret_cast<const uchar*>(it->second.data()), int(it->second.size()));
    }
    if (!target.hasContent())
        description_ = QStringLiteral("No target yet");
    else if (target.kind == "text")
        description_ = QStringLiteral("The text \"%1\"").arg(QString::fromStdString(target.text));
    else if (target.kind == "pattern")
        description_ = label(patternChoices(), target.pattern);
    else if (image_.isNull())
        description_ = QStringLiteral("The image %1 (no preview for this file)").arg(QString::fromStdString(target.imageName));
    else
        description_ = QStringLiteral("The image %1, %2 x %3 pixels").arg(QString::fromStdString(target.imageName)).arg(image_.width()).arg(image_.height());
    setAccessibleDescription(description_);
    update();
}

QImage TargetPreview::render(const TargetSettings& target, const std::map<std::string, std::string>& blobs, QSize size)
{
    QImage out(size, QImage::Format_RGB32);
    out.fill(Qt::black);
    QImage decoded;
    if (target.kind == "image")
        if (auto it = blobs.find(target.image); it != blobs.end())
            decoded.loadFromData(reinterpret_cast<const uchar*>(it->second.data()), int(it->second.size()));
    QPainter p(&out);
    drawTarget(p, QRectF(QPointF(0, 0), QSizeF(size)), target, decoded, Qt::white);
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
    if (target_.hasContent()) {
        drawTarget(p, area, target_, image_, QColor(0xff, 0xf6, 0xe0));
        if (target_.kind == "image" && image_.isNull()) {
            p.setPen(pal.secondary);
            p.drawText(area, Qt::AlignCenter | Qt::TextWordWrap,
                       QStringLiteral("%1\n\nNo preview for this file. LumaForge keeps it in the project.").arg(QString::fromStdString(target_.imageName)));
        }
    } else {
        p.setPen(pal.muted);
        p.drawText(area, Qt::AlignCenter | Qt::TextWordWrap, QStringLiteral("Your target will appear here.\nType a word, choose a pattern or import an image."));
    }
    p.setPen(pal.muted);
    QFont small = font();
    small.setPointSizeF(std::max(7.0, small.pointSizeF() * 0.85));
    p.setFont(small);
    p.drawText(frame.adjusted(12, 0, -12, -8), Qt::AlignBottom | Qt::AlignLeft, QStringLiteral("Your target (your input, not a simulation)"));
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
