#include "HomeScreen.h"

#include "ui_HomeScreen.h"

#include "CapabilityMatrix.h"
#include "LumaTheme.h"
#include "LumaVersion.h"

#include "foundation/Version.h"

#include <QFileInfo>
#include <QListWidgetItem>

namespace lumaforge {

HomeScreen::HomeScreen(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::HomeScreen>())
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("homeScreen"));
    setLumaRole(ui_->titleLabel, "hero");
    setLumaRole(ui_->taglineLabel, "tagline");
    setLumaRole(ui_->introLabel, "subtitle");
    setLumaRole(ui_->recentPanel, "panel");
    setLumaRole(ui_->recentTitle, "section");
    setLumaRole(ui_->recentEmptyLabel, "caption");
    setLumaRole(ui_->physicsTitle, "section");
    setLumaRole(ui_->physicsLabel, "caption");
    setLumaRole(ui_->versionLabel, "caption");
    setLumaRole(ui_->clearRecentButton, "link");
    for (QToolButton* b : {ui_->newDesignButton, ui_->openExampleButton, ui_->openProjectButton, ui_->learnButton, ui_->demoStudioButton}) {
        setLumaRole(b, "action");
        b->setCursor(Qt::PointingHandCursor);
        b->setAccessibleName(b->text().section(QLatin1Char('\n'), 0, 0));
    }
    ui_->physicsLabel->setText(QString::fromStdString(physicsStatement()) +
                               QStringLiteral(" Help > What LumaForge models lists every effect."));
    ui_->versionLabel->setText(QStringLiteral("%1 %2 · built on the RESONANT core %3 and its optical engine")
                                   .arg(QString::fromLatin1(kLumaForgeName), QString::fromLatin1(kLumaForgeVersion),
                                        QString::fromLatin1(resonant::kApplicationVersion)));

    connect(ui_->newDesignButton, &QToolButton::clicked, this, &HomeScreen::newDesignRequested);
    connect(ui_->openExampleButton, &QToolButton::clicked, this, &HomeScreen::examplesRequested);
    connect(ui_->openProjectButton, &QToolButton::clicked, this, &HomeScreen::openRequested);
    connect(ui_->learnButton, &QToolButton::clicked, this, &HomeScreen::learnRequested);
    connect(ui_->demoStudioButton, &QToolButton::clicked, this, &HomeScreen::demoStudioRequested);
    connect(ui_->clearRecentButton, &QPushButton::clicked, this, &HomeScreen::clearRecentRequested);
    connect(ui_->recentList, &QListWidget::itemActivated, this, [this](QListWidgetItem* item) {
        if (item && (item->flags() & Qt::ItemIsEnabled))
            emit recentRequested(item->data(Qt::UserRole).toString());
    });
    setRecentProjects({});
}

HomeScreen::~HomeScreen() = default;

void HomeScreen::setRecentProjects(const QStringList& paths)
{
    ui_->recentList->clear();
    for (const QString& path : paths) {
        const QFileInfo info(path);
        const bool exists = info.exists();
        QString name = info.completeBaseName();
        if (name.isEmpty())
            name = info.fileName();
        auto* item = new QListWidgetItem(exists ? QStringLiteral("%1\n%2").arg(name, info.absolutePath())
                                                : QStringLiteral("%1 (missing)\n%2").arg(name, info.absolutePath()),
                                         ui_->recentList);
        item->setData(Qt::UserRole, path);
        item->setToolTip(path);
        if (!exists)
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
    }
    const bool empty = paths.isEmpty();
    ui_->recentList->setVisible(!empty);
    ui_->recentEmptyLabel->setVisible(empty);
    ui_->clearRecentButton->setVisible(!empty);
}

}  // namespace lumaforge
