#include "NetworkView.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

using nlohmann::json;

namespace {

QColor modeColor(const QString& mode)
{
    if (mode == "autonomous")
        return QColor(46, 139, 87);
    if (mode == "coordinated")
        return QColor(30, 110, 200);
    if (mode == "fallback")
        return QColor(230, 150, 30);
    if (mode == "failed")
        return QColor(200, 40, 40);
    if (mode == "off")
        return QColor(110, 110, 110);
    return QColor(170, 170, 170);  // standby
}

constexpr double kRadius = 9.0;

}  // namespace

NetworkView::NetworkView(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(320, 260);
    setMouseTracking(false);
    setToolTip(tr("Nodes seen from above. Solid lines: physical couplings. Dashed arrows: information channels. Click a node to inspect it, drag it to "
                  "move it (one undoable step)."));
}

void NetworkView::setSystem(const json& system, const json& view)
{
    system_ = system.is_object() ? system : json::object();
    nodes_.clear();
    for (const auto& n : system_.value("nodes", json::array())) {
        Placed p;
        p.id = QString::fromStdString(n.value("identity", json::object()).value("id", std::string()));
        p.name = QString::fromStdString(n.value("name", std::string()));
        p.kind = QString::fromStdString(n.value("kind", std::string()));
        const json control = n.value("control", json::object());
        p.mode = QString::fromStdString(control.value("mode", std::string("standby")));
        const json pos = n.value("position", json::array({0.0, 0.0, 0.0}));
        p.x = pos[0].get<double>();
        p.y = pos[1].get<double>();
        p.z = pos[2].get<double>();
        nodes_.push_back(p);
    }
    filtered_ = view.is_object() && view.contains("nodes");
    shownNodes_.clear();
    shownCouplings_.clear();
    shownChannels_.clear();
    if (filtered_) {
        for (const auto& id : view["nodes"])
            shownNodes_.insert(QString::fromStdString(id.get<std::string>()));
        for (const auto& id : view.value("couplings", json::array()))
            shownCouplings_.insert(QString::fromStdString(id.get<std::string>()));
        for (const auto& id : view.value("channels", json::array()))
            shownChannels_.insert(QString::fromStdString(id.get<std::string>()));
    }
    select();
    fit();
    update();
}

void NetworkView::select()
{
    auto shown = [&](const QString& id) { return !filtered_ || shownNodes_.contains(id); };
    visible_.clear();
    couplings_.clear();
    links_.clear();
    QSet<QString> present;
    for (const auto& n : nodes_) {
        present.insert(n.id);
        if (shown(n.id))
            visible_ << n.id;
    }
    for (const auto& c : system_.value("couplings", json::array())) {
        const QString id = QString::fromStdString(c.value("identity", json::object()).value("id", std::string()));
        const QString a = QString::fromStdString(c.value("from", json::object()).value("node", std::string()));
        const QString b = QString::fromStdString(c.value("to", json::object()).value("node", std::string()));
        if ((filtered_ && !shownCouplings_.contains(id)) || !present.contains(a) || !present.contains(b))
            continue;
        couplings_.append({a, b});
    }
    for (const auto& c : system_.value("channels", json::array())) {
        const QString id = QString::fromStdString(c.value("identity", json::object()).value("id", std::string()));
        if (filtered_ && !shownChannels_.contains(id))
            continue;
        const QString from = QString::fromStdString(c.value("from", std::string()));
        for (const auto& t : c.value("to", json::array())) {
            const QString to = QString::fromStdString(t.get<std::string>());
            if (present.contains(from) && present.contains(to) && shown(from) && shown(to))
                links_.append({from, to});
        }
    }
}

void NetworkView::setModes(const QMap<QString, QString>& modes)
{
    modes_ = modes;
    update();
}

void NetworkView::setLabels(bool on)
{
    labels_ = on;
    update();
}

void NetworkView::select(const QString& node)
{
    selected_ = node;
    update();
}

void NetworkView::fit()
{
    if (nodes_.isEmpty())
        return;
    double x0 = nodes_.front().x, x1 = x0, y0 = nodes_.front().y, y1 = y0;
    for (const auto& n : nodes_) {
        x0 = std::min(x0, n.x);
        x1 = std::max(x1, n.x);
        y0 = std::min(y0, n.y);
        y1 = std::max(y1, n.y);
    }
    const double span = std::max({x1 - x0, y1 - y0, 0.5});
    const double margin = 0.15 * span;
    minX_ = x0 - margin;
    minY_ = y0 - margin;
    const double w = std::max(10.0, static_cast<double>(width()) - 40.0), h = std::max(10.0, static_cast<double>(height()) - 40.0);
    scale_ = std::min(w / (x1 - x0 + 2.0 * margin + 1e-12), h / (y1 - y0 + 2.0 * margin + 1e-12));
}

QPointF NetworkView::toScreen(double x, double y) const { return {20.0 + (x - minX_) * scale_, height() - 20.0 - (y - minY_) * scale_}; }

QPointF NetworkView::worldOf(const QPointF& s) const { return {minX_ + (s.x() - 20.0) / scale_, minY_ + (height() - 20.0 - s.y()) / scale_}; }

QPointF NetworkView::screenOf(const QString& node) const
{
    for (const auto& n : nodes_)
        if (n.id == node)
            return toScreen(n.x, n.y);
    return {};
}

QString NetworkView::nodeAt(const QPointF& screen) const
{
    for (const auto& n : nodes_) {
        if (filtered_ && !shownNodes_.contains(n.id))
            continue;
        if (QLineF(toScreen(n.x, n.y), screen).length() <= kRadius + 3.0)
            return n.id;
    }
    return {};
}

void NetworkView::paintEvent(QPaintEvent*)
{
    fit();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), palette().base());
    QMap<QString, QPointF> at;
    for (const auto& n : nodes_)
        at[n.id] = toScreen(n.x, n.y);
    // Physical couplings: solid.
    p.setPen(QPen(QColor(60, 90, 160), 2.0, Qt::SolidLine));
    for (const auto& [a, b] : couplings_)
        p.drawLine(at[a], at[b]);
    // Information channels: dashed arrows, offset to the side so they never lie on a coupling.
    QPen dashed(QColor(220, 120, 20), 1.4, Qt::DashLine);
    p.setPen(dashed);
    for (const auto& [from, to] : links_) {
        const QPointF a = at[from], b = at[to];
        const QPointF d = b - a;
        const double len = std::hypot(d.x(), d.y());
        if (len < 1.0)
            continue;  // two nodes at one place: no arrow to draw between them
        const QPointF u = d / len, n(-u.y(), u.x());
        const QPointF s0 = a + n * 4.0 + u * kRadius, e = b + n * 4.0 - u * kRadius;
        p.drawLine(s0, e);
        QPainterPath head;
        head.moveTo(e);
        head.lineTo(e - u * 7.0 + n * 3.5);
        head.lineTo(e - u * 7.0 - n * 3.5);
        head.closeSubpath();
        p.fillPath(head, dashed.color());
    }
    // Nodes.
    for (const auto& n : nodes_) {
        if (!visible_.contains(n.id))
            continue;
        const QPointF c = at[n.id];
        const QString mode = modes_.value(n.id, n.mode);
        p.setPen(QPen(Qt::black, n.id == selected_ ? 3.0 : 1.0));
        p.setBrush(modeColor(mode));
        if (n.kind == "signal-processor")
            p.drawRect(QRectF(c.x() - kRadius, c.y() - kRadius, 2 * kRadius, 2 * kRadius));
        else
            p.drawEllipse(c, kRadius, kRadius);
        if (labels_) {
            p.setPen(palette().text().color());
            p.drawText(c + QPointF(kRadius + 3.0, -kRadius), n.id + (mode != n.mode ? QStringLiteral(" (%1)").arg(mode) : QString()));
        }
    }
    // Legend.
    p.setPen(palette().text().color());
    p.drawText(QPointF(8, 14), tr("solid: physical coupling   dashed arrow: information channel   square: controller"));
}

void NetworkView::mousePressEvent(QMouseEvent* event)
{
    const QString id = nodeAt(event->position());
    if (id.isEmpty())
        return;
    selected_ = id;
    dragging_ = id;
    dragAt_ = event->position();
    pressAt_ = event->position();
    update();
    emit nodeSelected(id);
}

void NetworkView::mouseMoveEvent(QMouseEvent* event)
{
    if (dragging_.isEmpty())
        return;
    dragAt_ = event->position();
    for (auto& n : nodes_)
        if (n.id == dragging_) {
            const QPointF w = worldOf(dragAt_);
            n.x = w.x();
            n.y = w.y();
        }
    update();
}

void NetworkView::mouseReleaseEvent(QMouseEvent* event)
{
    if (dragging_.isEmpty())
        return;
    const QString id = dragging_;
    dragging_.clear();
    // A click selects; a drag of more than a few pixels moves the node there.
    if (QLineF(event->position(), pressAt_).length() <= 3.0)
        return;
    const QPointF w = worldOf(event->position());
    emit nodeMoved(id, w.x(), w.y());
}
