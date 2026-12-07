#include "DesignWorkspace.h"

#include "ui_CalculateStagePage.h"
#include "ui_DesignWorkspace.h"

#include "CapabilityMatrix.h"
#include "CollapsibleSection.h"
#include "ComparisonView.h"
#include "DesignWorkflow.h"
#include "IrradianceView.h"
#include "LumaDesign.h"
#include "optics/ImageMetrics.h"
#include "LumaProjectController.h"
#include "LumaTheme.h"
#include "OpticalSceneView.h"
#include "SimulationRecord.h"
#include "StagePages.h"

#include <QButtonGroup>
#include <QScrollBar>
#include <QTimer>
#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QListWidgetItem>
#include <QSignalBlocker>

namespace lumaforge {

DesignWorkspace::DesignWorkspace(LumaProjectController* controller, QWidget* parent)
    : QWidget(parent), ui_(std::make_unique<Ui::DesignWorkspace>()), controller_(controller)
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("designWorkspace"));
    setLumaRole(ui_->homeButton, "link");
    setLumaRole(ui_->renameButton, "link");
    setLumaRole(ui_->projectNameLabel, "title");
    setLumaRole(ui_->stateLabel, "caption");
    setLumaRole(ui_->stagePanel, "panel");
    setLumaRole(ui_->stageFrame, "panel");
    setLumaRole(ui_->previewPanel, "panel");
    setLumaRole(ui_->stagesTitle, "section");
    setLumaRole(ui_->progressLabel, "caption");
    setLumaRole(ui_->previewTitle, "section");
    setLumaRole(ui_->explainTitle, "section");
    setLumaRole(ui_->explainLabel, "explain");
    setLumaRole(ui_->physicsLabel, "caption");
    setLumaRole(ui_->nextStepLabel, "explain");
    setLumaRole(ui_->continueButton, "primary");
    setLumaRole(ui_->simulationCaption, "caption");
    setLumaRole(ui_->geometryCaption, "caption");
    setLumaRole(ui_->comparisonCaption, "caption");
    ui_->previewTabs->setTabVisible(ui_->previewTabs->indexOf(ui_->geometryTab), false);
    auto* modes = new QButtonGroup(this);
    modes->addButton(ui_->asSeenButton);
    modes->addButton(ui_->heatmapButton);
    modes->setExclusive(true);
    connect(ui_->asSeenButton, &QPushButton::toggled, this, [this](bool on) {
        if (on)
            ui_->irradianceView->setMode(IrradianceView::Mode::AsSeen);
    });
    connect(ui_->heatmapButton, &QPushButton::toggled, this, [this](bool on) {
        if (on)
            ui_->irradianceView->setMode(IrradianceView::Mode::Heatmap);
    });
    ui_->physicsLabel->setText(QString::fromStdString(physicsStatement()));
    ui_->stageList->setWordWrap(true);
    ui_->stageList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui_->stageList->setTextElideMode(Qt::ElideRight);
    notes_ = new CollapsibleSection(ui_->notesToggle, ui_->notesEdit, QStringLiteral("Notes and observations"), false, this);

    pages_ = {new TargetStagePage(controller_), new LightStagePage(controller_), new ProjectionStagePage(controller_),
              new DesignStagePage(controller_), new CalculateStagePage(controller_), new FabricateStagePage(controller_)};
    for (StagePage* page : pages_)
        ui_->stageStack->addWidget(page);
    connect(static_cast<CalculateStagePage*>(pages_[4]), &CalculateStagePage::showSceneRequested, this, &DesignWorkspace::showSceneRequested);
    connect(static_cast<FabricateStagePage*>(pages_[5]), &FabricateStagePage::geometryShown, this, &DesignWorkspace::showGeometry);
    auto* calculate = static_cast<CalculateStagePage*>(pages_[4]);
    connect(calculate, &CalculateStagePage::comparisonRequested, this, [this] { ui_->previewTabs->setCurrentWidget(ui_->comparisonTab); });
    ui_->conditionLabel->setVisible(false);
    ui_->conditionCombo->setVisible(false);
    connect(ui_->conditionCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (controller_->hasProject())
            refreshComparison(controller_->project());
    });
    connect(calculate, &CalculateStagePage::stageRequested, this, [this](int stage) { showStage(stage); });
    connect(controller_, &LumaProjectController::designFinished, this, [this](bool ok, const QString&) {
        shownDesign_.clear();  // the preliminary rounds give way to the recorded design
        if (controller_->hasProject())
            refreshComparison(controller_->project());
        if (ok)
            ui_->previewTabs->setCurrentWidget(ui_->comparisonTab);
    });
    // While a design is calculated, each round's surface and its traced projection (preliminary).
    connect(controller_, &LumaProjectController::designRoundReady, this, [this] {
        const DesignRoundPreview* r = controller_->designPreview();
        if (!r)
            return;
        DesignImages im;
        im.nx = r->target.nx;
        im.ny = r->target.ny;
        im.width = r->width;
        im.height = r->height;
        im.target = r->target.v;
        im.predicted = r->result.v;
        im.validated = r->result.v;
        im.difference = resonant::optics::differenceMap(r->result, r->target).v;
        im.surfaceNx = r->field.nx;
        im.surfaceNy = r->field.ny;
        im.surfaceWidth = r->field.width;
        im.surfaceHeight = r->field.height;
        im.heights = r->field.z;
        shownDesign_ = "preview";
        ui_->comparisonView->setImages(im, true, QStringLiteral("Preliminary: round %1 of %2").arg(r->round).arg(r->rounds));
        ui_->comparisonCaption->setText(QStringLiteral("Calculating, round %1 of %2: this round's surface and the solver's forward trace of it "
                                                       "(similarity %3, %4 % of the light on the image). The design is then checked by an "
                                                       "independent forward simulation.")
                                            .arg(r->round)
                                            .arg(r->rounds)
                                            .arg(r->metrics.ncc, 0, 'f', 2)
                                            .arg(100.0 * r->efficiency, 0, 'f', 0));
        ui_->previewTabs->setCurrentWidget(ui_->comparisonTab);
    });
    connect(controller_, &LumaProjectController::simulationFinished, this, [this](bool ok, const QString&) {
        if (ok)
            ui_->previewTabs->setCurrentWidget(ui_->simulationTab);
    });
    for (const StageInfo& s : workflowStages()) {
        auto* item = new QListWidgetItem(ui_->stageList);
        item->setData(Qt::UserRole, s.number);
    }

    connect(ui_->stageList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!refreshing_ && row >= 0)
            showStage(row + 1);
    });
    connect(ui_->backButton, &QPushButton::clicked, this, [this] { showStage(shownStage() - 1); });
    connect(ui_->continueButton, &QPushButton::clicked, this, &DesignWorkspace::continueFromStage);
    connect(ui_->homeButton, &QPushButton::clicked, this, &DesignWorkspace::homeRequested);
    connect(ui_->saveButton, &QPushButton::clicked, this, &DesignWorkspace::saveRequested);
    connect(ui_->renameButton, &QPushButton::clicked, this, &DesignWorkspace::renameRequested);
    connect(ui_->notesEdit, &QPlainTextEdit::textChanged, this, [this] {
        if (!refreshing_ && controller_->hasProject() && ui_->notesEdit->toPlainText().toStdString() != controller_->project().notes)
            controller_->call("project.setNotes", {{"text", ui_->notesEdit->toPlainText().toStdString()}});
    });
    connect(controller_, &LumaProjectController::changed, this, &DesignWorkspace::refresh);
    connect(controller_, &LumaProjectController::projectReplaced, this, [this] {
        if (!controller_->hasProject())
            return;
        shownRun_.clear();
        shownDesign_.clear();
        ui_->geometryView->setDrawing({}, false);
        ui_->previewTabs->setTabVisible(ui_->previewTabs->indexOf(ui_->geometryTab), false);
        ui_->previewTabs->setCurrentWidget(ui_->targetTab);
        refresh();
        const LumaProject& p = controller_->project();
        const nlohmann::json* design = latestDesign(p);
        if (p.info.origin.rfind("example:", 0) == 0 && design && designCurrent(p, *design)) {
            // A finished example opens on its result: step 5 with the target beside the
            // simulated image.
            showStage(5);
            ui_->previewTabs->setCurrentWidget(ui_->comparisonTab);
            // Scrolled to the result card once the page's layout has settled.
            QTimer::singleShot(0, this, [this] {
                auto* calculatePage = static_cast<CalculateStagePage*>(page(5));
                if (shownStage() != 5 || !calculatePage || !calculatePage->ui().resultFrame->isVisible())
                    return;
                ui_->stageScroll->widget()->layout()->activate();
                const int y = calculatePage->ui().resultFrame->mapTo(ui_->stageScroll->widget(), QPoint(0, 0)).y();
                ui_->stageScroll->verticalScrollBar()->setValue(std::max(0, y - 12));
            });
        } else {
            showStage(std::min(evaluateWorkflow(p).current, 6));
        }
    });
}

DesignWorkspace::~DesignWorkspace() = default;

void DesignWorkspace::showGeometry()
{
    const GeneratedGeometry* g = controller_->geometry();
    if (!g)
        return;
    ui_->geometryView->setDrawing(geometryDrawing(*g), true);
    QStringList parts;
    for (const auto& s : g->result.solids) {
        const Eigen::Vector4f c = solidRoleColor(s.role);
        parts << QStringLiteral("<span style=\"color:%1\">&#9632;</span> %2")
                     .arg(QColor::fromRgbF(c.x(), c.y(), c.z()).name(), QString::fromStdString(s.label).toHtmlEscaped());
    }
    ui_->geometryCaption->setTextFormat(Qt::RichText);
    ui_->geometryCaption->setText(QStringLiteral("The solids as they will be printed, side by side, optical faces as derived from the design%1: ")
                                      .arg(g->source.blank ? QStringLiteral(" (the unshaped blank)") : QString()) +
                                  parts.join(QStringLiteral(", ")) + QStringLiteral(". Drag to turn, scroll to zoom."));
    ui_->previewTabs->setTabVisible(ui_->previewTabs->indexOf(ui_->geometryTab), true);
    ui_->previewTabs->setCurrentWidget(ui_->geometryTab);
}

IrradianceView* DesignWorkspace::irradianceView() const
{
    return ui_->irradianceView;
}

void DesignWorkspace::refreshSimulation(const LumaProject& p)
{
    const nlohmann::json* run = latestSimulation(p);
    if (!run) {
        shownRun_.clear();
        ui_->irradianceView->clear(QStringLiteral("Not simulated yet. Step 5 traces your light through the optic and shows here where it lands."));
        ui_->simulationCaption->setText(QStringLiteral("Only forward ray traces by the optical engine appear here; the target is never drawn in."));
        return;
    }
    const std::string id = run->value("id", std::string());
    const bool current = simulationCurrent(p, *run);
    if (id == shownRun_ && current == shownRunCurrent_)
        return;
    shownRun_ = id;
    shownRunCurrent_ = current;
    auto image = simulationImage(p, *run);
    if (!image) {
        ui_->irradianceView->clear(QString::fromStdString(image.message()));
        return;
    }
    ui_->irradianceView->setImage(image.value(), current);
    const bool blank = run->value("blank", true);
    ui_->simulationCaption->setText(QStringLiteral("Forward ray trace by the optical engine: %1 rays (%2) through %3. Dashed: where your image belongs.")
                                        .arg(QString::number(run->value("rays", 0)), QString::fromStdString(run->value("quality", std::string())),
                                             blank ? QStringLiteral("the unshaped blank") : QStringLiteral("the designed optic")));
}

void DesignWorkspace::refreshComparison(const LumaProject& p)
{
    if (controller_->designRunning() && shownDesign_ == "preview")
        return;  // the running design's preliminary round stays until it finishes
    const nlohmann::json* design = latestDesign(p);
    if (!design) {
        shownDesign_.clear();
        ui_->comparisonView->clear(QStringLiteral("No design yet. Step 5 calculates the optic from your target; its forward simulation is compared with "
                                                  "the target here."));
        ui_->comparisonCaption->setText(QStringLiteral("The prediction is always a forward ray trace of the designed optic, never the target redrawn."));
        return;
    }
    const std::string id = design->value("id", std::string());
    const bool current = designCurrent(p, *design);
    // A multi-condition design: one picture per light condition, chosen in the combo.
    const nlohmann::json conditions = design->value("conditions", nlohmann::json::array());
    if (id != shownDesign_) {
        const QSignalBlocker block(ui_->conditionCombo);
        ui_->conditionCombo->clear();
        for (const nlohmann::json& c : conditions)
            ui_->conditionCombo->addItem(QString::fromStdString(c.value("name", std::string())));
    }
    const bool several = conditions.size() >= 2;
    ui_->conditionLabel->setVisible(several);
    ui_->conditionCombo->setVisible(several);
    const int condition = several ? std::max(0, ui_->conditionCombo->currentIndex()) : 0;
    if (id == shownDesign_ && current == shownDesignCurrent_ && condition == shownCondition_)
        return;
    shownDesign_ = id;
    shownDesignCurrent_ = current;
    shownCondition_ = condition;
    auto images = designImages(p, *design, condition);
    if (!images) {
        ui_->comparisonView->clear(QString::fromStdString(images.message()));
        return;
    }
    ui_->comparisonView->setImages(images.value(), current);
    const nlohmann::json analysis = design->value("analysis", nlohmann::json::object());
    nlohmann::json metrics = analysis.value("metrics", nlohmann::json::object());
    double efficiency = analysis.value("efficiency", 0.0);
    if (several) {
        const nlohmann::json& c = conditions[std::size_t(condition)];
        metrics = {{"ncc", c.value("ncc", 0.0)}, {"ssim", c.value("ssim", 0.0)}};
        efficiency = c.value("efficiency", 0.0);
    }
    // "design-N-xxxxxxxx": the user sees "Design N".
    QString number = QString::fromStdString(id).section(QLatin1Char('-'), 1, 1);
    ui_->comparisonCaption->setText(
        QStringLiteral("Design %1 (%2 quality)%6. The simulated image is an independent forward ray trace of the designed optic by the optical "
                       "engine, never the target redrawn; in the difference, blue is too little light and red too much. Similarity %3, "
                       "structural similarity %4, %5 % of the light in the image.")
            .arg(number, QString::fromStdString(design->value("quality", std::string())))
            .arg(metrics.value("ncc", 0.0), 0, 'f', 2)
            .arg(metrics.value("ssim", 0.0), 0, 'f', 2)
            .arg(100.0 * efficiency, 0, 'f', 0)
            .arg(several ? QStringLiteral(", under ") + ui_->conditionCombo->currentText() : QString()));
}

int DesignWorkspace::shownStage() const
{
    return ui_->stageStack->currentIndex() + 1;
}

bool DesignWorkspace::showStage(int stage)
{
    if (stage < 1 || stage > 6 || !controller_->hasProject())
        return false;
    const WorkflowStatus status = evaluateWorkflow(controller_->project());
    if (!status.stages[std::size_t(stage - 1)].available)
        return false;
    ui_->stageStack->setCurrentIndex(stage - 1);
    {
        const QSignalBlocker block(ui_->stageList);
        ui_->stageList->setCurrentRow(stage - 1);
    }
    refresh();
    return true;
}

void DesignWorkspace::setUnits(const QString& units)
{
    units_ = units;
    refresh();
}

void DesignWorkspace::setAdvancedMode(bool on)
{
    for (StagePage* page : pages_)
        page->setAdvancedOpen(on);
}

void DesignWorkspace::continueFromStage()
{
    const int stage = shownStage();
    if (stage <= 4) {
        if (controller_->call("workflow.confirm", {{"stage", stage}}).is_null())
            return;
    }
    if (stage < 6)
        showStage(stage + 1);
}

void DesignWorkspace::refresh()
{
    if (!controller_->hasProject())
        return;
    refreshing_ = true;
    const LumaProject& p = controller_->project();
    const WorkflowStatus status = evaluateWorkflow(p);
    ui_->projectNameLabel->setText(QString::fromStdString(p.info.name));
    const QString path = controller_->path();
    QString state = path.isEmpty() ? QStringLiteral("Not saved yet") : QStringLiteral("Saved as %1").arg(QFileInfo(path).fileName());
    if (controller_->modified() && !path.isEmpty())
        state = QStringLiteral("Changed since saved (%1)").arg(QFileInfo(path).fileName());
    if (p.info.origin.rfind("example:", 0) == 0 && path.isEmpty())
        state = QStringLiteral("Your copy of an example, not saved yet");
    ui_->stateLabel->setText(state);
    ui_->stateLabel->setToolTip(QDir::toNativeSeparators(path));

    int done = 0;
    for (const StageStatus& s : status.stages) {
        QListWidgetItem* item = ui_->stageList->item(s.number - 1);
        const StageInfo& info = workflowStages()[std::size_t(s.number - 1)];
        const QString mark = s.complete ? QStringLiteral("✓") : (s.available ? QStringLiteral("●") : QStringLiteral("○"));
        item->setText(QStringLiteral("%1  %2. %3\n      %4").arg(mark).arg(s.number).arg(QString::fromStdString(info.title), QString::fromStdString(s.summary)));
        item->setData(Qt::AccessibleTextRole, QStringLiteral("Step %1, %2: %3").arg(s.number).arg(QString::fromStdString(info.title), QString::fromStdString(s.state)));
        item->setFlags(s.available ? (Qt::ItemIsEnabled | Qt::ItemIsSelectable) : Qt::NoItemFlags);
        item->setToolTip(s.complete ? QStringLiteral("Complete") : (s.available ? QStringLiteral("Needs %1").arg(QString::fromStdString(s.missing))
                                                                                : QStringLiteral("Complete the steps before this one first")));
        done += s.complete ? 1 : 0;
    }
    ui_->progressLabel->setText(QStringLiteral("%1 of 6 steps complete").arg(done));

    const int stage = shownStage();
    for (StagePage* page : pages_)
        page->load(p, units_);
    ui_->backButton->setEnabled(stage > 1);
    const StageStatus& shown = status.stages[std::size_t(stage - 1)];
    if (stage <= 4) {
        ui_->continueButton->setVisible(true);
        ui_->continueButton->setText(QStringLiteral("Continue"));
        ui_->continueButton->setEnabled(stage != 1 || p.target.hasContent());
    } else if (stage == 5) {
        ui_->continueButton->setVisible(true);
        ui_->continueButton->setText(QStringLiteral("Continue"));
        ui_->continueButton->setEnabled(shown.complete);
    } else {
        ui_->continueButton->setVisible(false);
    }
    ui_->nextStepLabel->setText(QString::fromStdString(status.nextStep));

    ui_->targetPreview->setProcessed(controller_->processedTarget(), controller_->targetProblem(), p.target.hasContent());
    refreshSimulation(p);
    refreshComparison(p);
    ui_->schematic->setProject(p, units_);
    QStringList notes;
    const Recommendation r = recommendArchitecture(p);
    if (stage == 4)
        notes << QString::fromStdString(r.why.summary);
    for (const Explanation& e : configurationNotes(p))
        notes << QString::fromStdString(e.summary);
    ui_->explainTitle->setVisible(!notes.isEmpty());
    ui_->explainLabel->setVisible(!notes.isEmpty());
    ui_->explainLabel->setText(notes.join(QStringLiteral("\n\n")));
    if (ui_->notesEdit->toPlainText().toStdString() != p.notes) {
        const QSignalBlocker block(ui_->notesEdit);
        ui_->notesEdit->setPlainText(QString::fromStdString(p.notes));
    }
    refreshing_ = false;
}

}  // namespace lumaforge
