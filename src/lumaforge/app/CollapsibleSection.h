// Progressive disclosure (REQ-CHAT-20261206-013, RES-LUMA-004): an "Advanced" header button that
// shows or hides the section below it. The forms hold both widgets; this binds them. Sections are
// closed unless Advanced Mode is on, so the default experience stays simple.
#pragma once

#include <QObject>
#include <QString>

class QToolButton;
class QWidget;

namespace lumaforge {

class CollapsibleSection : public QObject {
    Q_OBJECT
public:
    CollapsibleSection(QToolButton* header, QWidget* body, const QString& title, bool expanded, QObject* parent = nullptr);

    bool isExpanded() const { return expanded_; }
    void setExpanded(bool expanded);
    QToolButton* header() const { return header_; }
    QWidget* body() const { return body_; }

signals:
    void toggled(bool expanded);

private:
    QToolButton* header_;
    QWidget* body_;
    QString title_;
    bool expanded_ = false;
};

}  // namespace lumaforge
