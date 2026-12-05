// The network editor's map (REQ-CHAT-20261128-178, RES-DPS-032): the nodes of a distributed system
// seen from above (x to the right, y up), the physical couplings as solid lines between the interfaces
// and the information channels as dashed arrows from the source to each destination - two relations
// drawn apart and never merged. A node is selected by clicking it and moved by dragging it; the move is
// reported on release and applied by the panel as one undoable edit. What is drawn is what the panel's
// filter shows (coupling/DistributedAnalysis.h filterNetwork). Nothing here is physics.
#pragma once

#include <QPointF>
#include <QSet>
#include <QString>
#include <QWidget>

#include <nlohmann/json.hpp>

class NetworkView : public QWidget {
    Q_OBJECT
public:
    explicit NetworkView(QWidget* parent = nullptr);

    // The system document and what is shown ({"nodes", "couplings", "channels"} ids; empty: everything).
    void setSystem(const nlohmann::json& system, const nlohmann::json& view = nlohmann::json());
    // A node's operating mode now (from a run), drawn instead of the declared one.
    void setModes(const QMap<QString, QString>& modes);
    void setLabels(bool on);
    void select(const QString& node);
    QString selected() const { return selected_; }

    // What the map draws (computed when the system or the view changes, so it does not depend on a
    // paint having happened): nodes, coupling lines and channel arrows (one per source and destination).
    int drawnCouplings() const { return static_cast<int>(couplings_.size()); }
    int drawnChannels() const { return static_cast<int>(links_.size()); }
    int drawnNodes() const { return static_cast<int>(visible_.size()); }
    QPointF screenOf(const QString& node) const;
    QPointF worldOf(const QPointF& screen) const;

signals:
    void nodeSelected(const QString& node);
    void nodeMoved(const QString& node, double x, double y);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    struct Placed {
        QString id, name, kind, mode;
        double x = 0.0, y = 0.0, z = 0.0;
    };
    void fit();
    void select();  // what is drawn, from the system and the view
    QString nodeAt(const QPointF& screen) const;
    QPointF toScreen(double x, double y) const;

    nlohmann::json system_ = nlohmann::json::object();
    QList<Placed> nodes_;
    QSet<QString> shownNodes_, shownCouplings_, shownChannels_;
    bool filtered_ = false;
    QMap<QString, QString> modes_;
    QString selected_, dragging_;
    QPointF dragAt_, pressAt_;
    bool labels_ = true;
    double minX_ = -1.0, minY_ = -1.0, scale_ = 100.0;
    QStringList visible_;                     // nodes drawn
    QList<QPair<QString, QString>> couplings_;  // coupling lines, node to node
    QList<QPair<QString, QString>> links_;      // channel arrows, source to destination
};
