#include "CollapsibleSection.h"

#include "LumaTheme.h"

#include <QToolButton>
#include <QWidget>

namespace lumaforge {

CollapsibleSection::CollapsibleSection(QToolButton* header, QWidget* body, const QString& title, bool expanded, QObject* parent)
    : QObject(parent), header_(header), body_(body), title_(title)
{
    header_->setCheckable(true);
    header_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    header_->setCursor(Qt::PointingHandCursor);
    setLumaRole(header_, "section");
    connect(header_, &QToolButton::toggled, this, [this](bool on) {
        if (on != expanded_)
            setExpanded(on);
    });
    expanded_ = !expanded;  // force the first update
    setExpanded(expanded);
}

void CollapsibleSection::setExpanded(bool expanded)
{
    if (expanded == expanded_)
        return;
    expanded_ = expanded;
    header_->setChecked(expanded);
    header_->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
    header_->setText(title_);
    header_->setAccessibleName(title_ + (expanded ? QStringLiteral(" (expanded)") : QStringLiteral(" (collapsed)")));
    body_->setVisible(expanded);
    emit toggled(expanded);
}

}  // namespace lumaforge
