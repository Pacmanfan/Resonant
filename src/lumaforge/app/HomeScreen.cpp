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
    setLumaRole(ui_->createLabel, "section");
    for (QToolButton* b : {ui_->newDesignButton, ui_->diffractiveButton, ui_->hologramButton, ui_->hybridButton, ui_->experimentButton,
                           ui_->playgroundButton, ui_->openExampleButton, ui_->openProjectButton, ui_->learnButton, ui_->demoStudioButton}) {
        setLumaRole(b, "action");
        b->setCursor(Qt::PointingHandCursor);
        b->setAccessibleName(b->text().section(QLatin1Char('\n'), 0, 0));
    }
    ui_->physicsLabel->setText(QString::fromStdString(physicsStatement()) +
                               QStringLiteral(" Help > What LumaForge models lists every effect."));
    ui_->versionLabel->setText(QStringLiteral("%1 %2 · built on the RESONANT core %3 and its optical engine")
                                   .arg(QString::fromLatin1(kLumaForgeName), QString::fromLatin1(kLumaForgeVersion),
                                        QString::fromLatin1(resonant::kApplicationVersion)));

    ui_->hologramButton->setToolTip(tr("A computer-generated hologram: an element whose light draws a picture, a portrait or a message in "
                                       "a lens's focal plane or at a distance, designed by Gerchberg-Saxton and checked by an independent "
                                       "propagation."));
    ui_->hybridButton->setToolTip(tr("Lenses and a diffractive plate on one axis, simulated by coupling the engine's rays and waves: each "
                                     "order traced through the real lenses, or a laser's field propagated through them."));
    setLumaRole(ui_->moreLabel, "section");
    ui_->openExampleButton->setToolTip(tr("Explore finished designs and learn from them"));
    ui_->openProjectButton->setToolTip(tr("Continue a design you saved"));
    ui_->learnButton->setToolTip(tr("The guide, the physics and what LumaForge models"));
    ui_->demoStudioButton->setToolTip(tr("Light split, bent into colours and focused by flat structures, computed by wave optics"));
    ui_->playgroundButton->setToolTip(tr("Gratings and zone plates under any light, computed by the optical engine as you change them."));
    connect(ui_->newDesignButton, &QToolButton::clicked, this, &HomeScreen::newDesignRequested);
    connect(ui_->diffractiveButton, &QToolButton::clicked, this, &HomeScreen::diffractiveRequested);
    connect(ui_->hologramButton, &QToolButton::clicked, this, &HomeScreen::hologramRequested);
    connect(ui_->hybridButton, &QToolButton::clicked, this, &HomeScreen::hybridRequested);
    connect(ui_->experimentButton, &QToolButton::clicked, this, &HomeScreen::experimentRequested);
    connect(ui_->playgroundButton, &QToolButton::clicked, this, &HomeScreen::playgroundRequested);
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
    setDesignOpen(false);
}

void HomeScreen::setDesignOpen(bool projectOpen)
{
    ui_->experimentButton->setEnabled(true);
    ui_->experimentButton->setToolTip(projectOpen
                                          ? tr("The Laboratory: experiments of the open design (its prediction, what was made, the files "
                                               "measured and their analysis) and calibration runs of a machine.")
                                          : tr("The Laboratory: experiments are kept in the project of the design that was made; open it "
                                               "or start one to record them. Numerical studies of a design are in Design > Experiment "
                                               "Workspace."));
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
