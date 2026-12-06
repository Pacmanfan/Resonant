#include "StagePages.h"

#include "ui_CalculateStagePage.h"
#include "ui_DesignStagePage.h"
#include "ui_FabricateStagePage.h"
#include "ui_LightStagePage.h"
#include "ui_ProjectionStagePage.h"
#include "ui_TargetStagePage.h"

#include "CapabilityMatrix.h"
#include "CollapsibleSection.h"
#include "DesignWorkflow.h"
#include "LumaProject.h"
#include "LumaProjectController.h"
#include "LumaScene.h"
#include "LumaTheme.h"
#include "SimulationRecord.h"
#include "SourcePresets.h"

#include <QButtonGroup>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QFileDialog>
#include <QListWidget>
#include <QSignalBlocker>
#include <QStandardPaths>

namespace lumaforge {

using nlohmann::json;

namespace {

double unitScaleOf(const QString& units)
{
    if (units == QStringLiteral("cm"))
        return 100.0;
    if (units == QStringLiteral("m"))
        return 1.0;
    return 1000.0;
}

void setSpin(QDoubleSpinBox* spin, double metres, double scale, const QString& units)
{
    const QSignalBlocker block(spin);
    spin->setSuffix(QLatin1Char(' ') + units);
    spin->setDecimals(units == QStringLiteral("m") ? 3 : 1);
    spin->setMinimum(units == QStringLiteral("m") ? 0.001 : (units == QStringLiteral("cm") ? 0.1 : 1.0));
    spin->setMaximum(1000.0 * scale);
    spin->setSingleStep(units == QStringLiteral("m") ? 0.05 : (units == QStringLiteral("cm") ? 5.0 : 10.0));
    spin->setValue(metres * scale);
}

QString text(const std::string& s)
{
    return QString::fromStdString(s);
}

QString choiceLabel(const std::vector<Choice>& choices, const std::string& id)
{
    const Choice* c = findChoice(choices, id);
    return c ? text(c->label) : text(id);
}

void fillCombo(QComboBox* combo, const std::vector<Choice>& choices)
{
    const QSignalBlocker block(combo);
    combo->clear();
    std::string group;
    for (const Choice& c : choices) {
        if (!c.group.empty() && c.group != group && combo->count() > 0)
            combo->insertSeparator(combo->count());
        group = c.group;
        combo->addItem(text(c.label), text(c.id));
        combo->setItemData(combo->count() - 1, text(c.description), Qt::ToolTipRole);
    }
}

void selectCombo(QComboBox* combo, const std::string& id)
{
    const QSignalBlocker block(combo);
    const int index = combo->findData(text(id));
    if (index >= 0)
        combo->setCurrentIndex(index);
}

}  // namespace

void fillChoiceList(QListWidget* list, const std::vector<Choice>& choices)
{
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    const QSignalBlocker block(list);
    list->clear();
    for (const Choice& c : choices) {
        auto* item = new QListWidgetItem(QStringLiteral("%1\n%2").arg(text(c.label), text(c.description)), list);
        item->setData(Qt::UserRole, text(c.id));
        item->setData(Qt::AccessibleTextRole, text(c.label));
        item->setToolTip(text(c.detail.empty() ? c.description : c.detail));
    }
}

void selectChoice(QListWidget* list, const std::string& id)
{
    const QSignalBlocker block(list);
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->data(Qt::UserRole).toString() == text(id)) {
            list->setCurrentRow(i);
            return;
        }
    list->setCurrentRow(-1);
}

// ---- StagePage ----

StagePage::StagePage(int stage, LumaProjectController* controller, QWidget* parent) : QWidget(parent), stage_(stage), controller_(controller) {}

void StagePage::initFrame(QWidget* stepLabel, QWidget* questionLabel, QWidget* helpLabel)
{
    const StageInfo& info = workflowStages()[std::size_t(stage_ - 1)];
    static_cast<QLabel*>(stepLabel)->setText(QStringLiteral("Step %1 of 6 · %2").arg(stage_).arg(text(info.title)));
    static_cast<QLabel*>(questionLabel)->setText(text(info.question));
    static_cast<QLabel*>(helpLabel)->setText(text(info.help));
    setLumaRole(stepLabel, "caption");
    setLumaRole(questionLabel, "title");
    setLumaRole(helpLabel, "subtitle");
}

void StagePage::initAdvanced(QToolButton* toggle, QWidget* body, const QString& title)
{
    setLumaRole(body, "strip");
    advanced_ = new CollapsibleSection(toggle, body, title, false, this);
}

void StagePage::setAdvancedOpen(bool open)
{
    if (advanced_)
        advanced_->setExpanded(open);
}

void StagePage::applySettings(const json& settings)
{
    if (loading_)
        return;
    controller_->call("workflow.update", {{"stage", stage_}, {"settings", settings}});
}

// ---- 1. Target ----

TargetStagePage::TargetStagePage(LumaProjectController* controller, QWidget* parent)
    : StagePage(1, controller, parent), ui_(std::make_unique<Ui::TargetStagePage>())
{
    ui_->setupUi(this);
    initFrame(ui_->stepLabel, ui_->questionLabel, ui_->helpLabel);
    initAdvanced(ui_->advancedToggle, ui_->advancedBody, QStringLiteral("Advanced: target size"));
    setLumaRole(ui_->toneTitle, "section");
    for (QLabel* l : {ui_->noneLabel, ui_->textHint, ui_->imageHint, ui_->advancedNote})
        setLumaRole(l, "caption");
    fillChoiceList(ui_->patternList, patternChoices());

    kinds_ = new QButtonGroup(this);
    kinds_->setExclusive(true);
    kinds_->addButton(ui_->textKindButton, 1);
    kinds_->addButton(ui_->patternKindButton, 2);
    kinds_->addButton(ui_->imageKindButton, 3);
    connect(kinds_, &QButtonGroup::idClicked, this, [this](int id) {
        static const char* names[] = {"none", "text", "pattern", "image"};
        ui_->kindStack->setCurrentIndex(id);
        applySettings({{"kind", names[id]}});
        if (id == 1)
            ui_->textEdit->setFocus();
    });
    connect(ui_->textEdit, &QLineEdit::textEdited, this, [this](const QString& value) { applySettings({{"kind", "text"}, {"text", value.toStdString()}}); });
    connect(ui_->patternList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            applySettings({{"kind", "pattern"}, {"pattern", item->data(Qt::UserRole).toString().toStdString()}});
    });
    connect(ui_->binaryRadio, &QRadioButton::toggled, this, [this](bool on) {
        if (on)
            applySettings({{"mode", "binary"}});
    });
    connect(ui_->grayscaleRadio, &QRadioButton::toggled, this, [this](bool on) {
        if (on)
            applySettings({{"mode", "grayscale"}});
    });
    connect(ui_->widthSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applySettings({{"width", v / unitScale_}}); });
    connect(ui_->heightSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applySettings({{"height", v / unitScale_}}); });
    chooseImage = [this] {
        return QFileDialog::getOpenFileName(this, QStringLiteral("Import an image"),
                                            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
                                            QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.svg)"));
    };
    connect(ui_->importButton, &QPushButton::clicked, this, [this] {
        const QString file = chooseImage ? chooseImage() : QString();
        if (!file.isEmpty())
            this->controller()->call("target.importImage", {{"path", file.toStdString()}});
    });
}

TargetStagePage::~TargetStagePage() = default;

void TargetStagePage::load(const LumaProject& project, const QString& units)
{
    loading_ = true;
    const TargetSettings& t = project.target;
    const int kind = t.kind == "text" ? 1 : t.kind == "pattern" ? 2 : t.kind == "image" ? 3 : 0;
    if (kind > 0) {
        const QSignalBlocker block(kinds_);
        kinds_->button(kind)->setChecked(true);
    } else {
        kinds_->setExclusive(false);
        for (QAbstractButton* b : kinds_->buttons())
            b->setChecked(false);
        kinds_->setExclusive(true);
    }
    ui_->kindStack->setCurrentIndex(kind);
    if (ui_->textEdit->text() != text(t.text)) {
        const QSignalBlocker block(ui_->textEdit);
        ui_->textEdit->setText(text(t.text));
    }
    selectChoice(ui_->patternList, t.pattern);
    ui_->imageNameLabel->setText(t.imageName.empty() ? QStringLiteral("No image imported") : text(t.imageName));
    {
        const QSignalBlocker b1(ui_->binaryRadio), b2(ui_->grayscaleRadio);
        ui_->binaryRadio->setChecked(t.mode != "grayscale");
        ui_->grayscaleRadio->setChecked(t.mode == "grayscale");
    }
    unitScale_ = unitScaleOf(units);
    setSpin(ui_->widthSpin, t.width, unitScale_, units);
    setSpin(ui_->heightSpin, t.height, unitScale_, units);
    loading_ = false;
}

// ---- 2. Light ----

LightStagePage::LightStagePage(LumaProjectController* controller, QWidget* parent)
    : StagePage(2, controller, parent), ui_(std::make_unique<Ui::LightStagePage>())
{
    ui_->setupUi(this);
    initFrame(ui_->stepLabel, ui_->questionLabel, ui_->helpLabel);
    initAdvanced(ui_->advancedToggle, ui_->advancedBody, QStringLiteral("Advanced: the source model"));
    setLumaRole(ui_->lightDetailLabel, "explain");
    setLumaRole(ui_->sourceModelLabel, "caption");
    setLumaRole(ui_->parametersLabel, "caption");
    setLumaRole(ui_->customSourceError, "warning");
    fillChoiceList(ui_->lightList, lightPresets());
    connect(ui_->lightList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            applySettings({{"preset", item->data(Qt::UserRole).toString().toStdString()}});
    });
    connect(ui_->applyCustomSourceButton, &QPushButton::clicked, this, &LightStagePage::applyCustomSource);
}

LightStagePage::~LightStagePage() = default;

QDoubleSpinBox* LightStagePage::parameterSpin(const QString& id) const
{
    for (const auto& [name, spin] : parameters_)
        if (name == id.toStdString())
            return spin;
    return nullptr;
}

void LightStagePage::buildParameters(const std::string& preset)
{
    auto* form = static_cast<QFormLayout*>(ui_->advancedBody->layout());
    for (QWidget* w : parameterRows_) {
        form->removeRow(w);
    }
    parameterRows_.clear();
    parameters_.clear();
    shownPreset_ = preset;
    const LightPreset* p = findLightPreset(preset);
    const bool custom = preset == "custom";
    ui_->customSourceEdit->setVisible(custom);
    ui_->applyCustomSourceButton->setVisible(custom);
    ui_->customSourceError->setVisible(custom);
    if (!p)
        return;
    int row = 1;
    for (const PresetParameter& q : p->parameters) {
        auto* spin = new QDoubleSpinBox(ui_->advancedBody);
        spin->setObjectName(QStringLiteral("param-") + QString::fromStdString(q.id));
        spin->setAccessibleName(text(q.label));
        spin->setToolTip(text(q.help));
        spin->setDecimals(q.decimals);
        spin->setRange(q.minimum / q.scale, q.maximum / q.scale);
        spin->setSingleStep(std::pow(10.0, std::floor(std::log10(std::max(1e-12, (q.maximum - q.minimum) / q.scale))) - 1.0));
        if (!q.unit.empty())
            spin->setSuffix(QLatin1Char(' ') + text(q.unit));
        const std::string id = q.id;
        const double scale = q.scale;
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this, id, scale](double v) {
            if (loading_ || !this->controller()->hasProject())
                return;
            json parameters = this->controller()->project().light.parameters;
            parameters[id] = v * scale;
            applySettings({{"parameters", parameters}});
        });
        auto* label = new QLabel(text(q.label), ui_->advancedBody);
        form->insertRow(row++, label, spin);
        parameterRows_.push_back(spin);
        parameters_.emplace_back(q.id, spin);
    }
}

void LightStagePage::applyCustomSource()
{
    const json source = json::parse(ui_->customSourceEdit->toPlainText().toStdString(), nullptr, false);
    if (source.is_discarded() || !source.is_object()) {
        ui_->customSourceError->setText(QStringLiteral("This is not a JSON object."));
        return;
    }
    LightSettings check = this->controller()->project().light;
    check.preset = "custom";
    check.parameters = {{"source", source}};
    if (Status s = validateLightParameters(check); !s) {
        ui_->customSourceError->setText(text(s.message()));
        return;
    }
    ui_->customSourceError->clear();
    applySettings({{"parameters", check.parameters}});
}

void LightStagePage::load(const LumaProject& project, const QString&)
{
    loading_ = true;
    selectChoice(ui_->lightList, project.light.preset);
    const Choice* c = findChoice(lightPresets(), project.light.preset);
    ui_->lightDetailLabel->setText(c ? text(c->description) : QString());
    ui_->sourceModelLabel->setText(c ? QStringLiteral("How the optical engine models it: ") + text(c->detail) : QString());
    if (shownPreset_ != project.light.preset)
        buildParameters(project.light.preset);
    if (const LightPreset* p = findLightPreset(project.light.preset)) {
        ui_->parametersLabel->setText(text(p->assumptions));
        for (const auto& [id, spin] : parameters_) {
            for (const PresetParameter& q : p->parameters)
                if (q.id == id) {
                    const QSignalBlocker block(spin);
                    spin->setValue(presetValue(*p, project.light, id) / q.scale);
                }
        }
    }
    if (project.light.preset == "custom") {
        const auto it = project.light.parameters.find("source");
        const QString shown = it != project.light.parameters.end() ? QString::fromStdString(it->dump(2)) : QString();
        if (!ui_->customSourceEdit->hasFocus() && ui_->customSourceEdit->toPlainText() != shown && ui_->customSourceError->text().isEmpty())
            ui_->customSourceEdit->setPlainText(shown);
    }
    loading_ = false;
}

// ---- 3. Projection ----

ProjectionStagePage::ProjectionStagePage(LumaProjectController* controller, QWidget* parent)
    : StagePage(3, controller, parent), ui_(std::make_unique<Ui::ProjectionStagePage>())
{
    ui_->setupUi(this);
    initFrame(ui_->stepLabel, ui_->questionLabel, ui_->helpLabel);
    initAdvanced(ui_->advancedToggle, ui_->advancedBody, QStringLiteral("Advanced: about this projection"));
    setLumaRole(ui_->projectionHint, "explain");
    setLumaRole(ui_->projectionDetailLabel, "caption");
    fillChoiceList(ui_->projectionList, projectionPresets());
    connect(ui_->projectionList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            applySettings({{"preset", item->data(Qt::UserRole).toString().toStdString()}});
    });
    connect(ui_->distanceSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applySettings({{"distance", v / unitScale_}}); });
    connect(ui_->sizeSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applySettings({{"size", v / unitScale_}}); });
    connect(ui_->surfaceRadiusSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (loading_ || !this->controller()->hasProject())
            return;
        json advanced = this->controller()->project().projection.advanced;
        advanced["surfaceRadius"] = v / unitScale_;
        applySettings({{"advanced", advanced}});
    });
}

ProjectionStagePage::~ProjectionStagePage() = default;

void ProjectionStagePage::load(const LumaProject& project, const QString& units)
{
    loading_ = true;
    selectChoice(ui_->projectionList, project.projection.preset);
    unitScale_ = unitScaleOf(units);
    setSpin(ui_->distanceSpin, project.projection.distance, unitScale_, units);
    setSpin(ui_->sizeSpin, project.projection.size, unitScale_, units);
    const double ratio = project.projection.distance / std::max(1e-9, project.projection.size);
    ui_->projectionHint->setText(
        QStringLiteral("The image is %1 times smaller than its distance. ").arg(ratio, 0, 'g', 3) +
        (ratio > 20.0 ? QStringLiteral("Far, small images need a very well collimated light (a laser, or the sun with care).")
                      : QStringLiteral("Closer, larger images are easier to make sharp.")));
    const Choice* c = findChoice(projectionPresets(), project.projection.preset);
    ui_->projectionDetailLabel->setText(c ? text(c->detail.empty() ? c->description : c->detail) : QString());
    const bool curved = project.projection.preset == "curved-surface";
    ui_->surfaceRadiusLabel->setVisible(curved);
    ui_->surfaceRadiusSpin->setVisible(curved);
    {
        const QSignalBlocker block(ui_->surfaceRadiusSpin);
        ui_->surfaceRadiusSpin->setSuffix(QLatin1Char(' ') + units);
        ui_->surfaceRadiusSpin->setDecimals(units == QStringLiteral("m") ? 3 : 1);
        ui_->surfaceRadiusSpin->setRange(-20.0 * unitScale_, 20.0 * unitScale_);
        ui_->surfaceRadiusSpin->setSingleStep(0.05 * unitScale_);
        const auto r = project.projection.advanced.find("surfaceRadius");
        ui_->surfaceRadiusSpin->setValue((r != project.projection.advanced.end() && r->is_number() ? r->get<double>() : 0.6) * unitScale_);
    }
    loading_ = false;
}

// ---- 4. Design ----

DesignStagePage::DesignStagePage(LumaProjectController* controller, QWidget* parent)
    : StagePage(4, controller, parent), ui_(std::make_unique<Ui::DesignStagePage>())
{
    ui_->setupUi(this);
    initFrame(ui_->stepLabel, ui_->questionLabel, ui_->helpLabel);
    initAdvanced(ui_->advancedToggle, ui_->advancedBody, QStringLiteral("Advanced: choose the optical object yourself"));
    setLumaRole(ui_->recommendationFrame, "panel");
    setLumaRole(ui_->recommendationTitle, "section");
    setLumaRole(ui_->recommendationLabel, "explain");
    setLumaRole(ui_->whyBody, "strip");
    setLumaRole(ui_->whyLabel, "caption");
    for (QLabel* l : {ui_->materialDetailLabel, ui_->goalDetailLabel, ui_->architectureDetailLabel})
        setLumaRole(l, "caption");
    why_ = new CollapsibleSection(ui_->whyToggle, ui_->whyBody, QStringLiteral("Why?"), false, this);
    fillCombo(ui_->materialCombo, materialChoices());
    fillCombo(ui_->goalCombo, goalChoices());
    fillCombo(ui_->architectureCombo, architectures());
    connect(ui_->materialCombo, &QComboBox::currentIndexChanged, this,
            [this] { applySettings({{"material", ui_->materialCombo->currentData().toString().toStdString()}}); });
    connect(ui_->goalCombo, &QComboBox::currentIndexChanged, this,
            [this] { applySettings({{"goal", ui_->goalCombo->currentData().toString().toStdString()}}); });
    connect(ui_->architectureCombo, &QComboBox::currentIndexChanged, this,
            [this] { applySettings({{"architecture", ui_->architectureCombo->currentData().toString().toStdString()}}); });
    connect(ui_->opticWidthSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applyGeometry("opticWidth", v / 1000.0); });
    connect(ui_->thicknessSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applyGeometry("thickness", v / 1000.0); });
    for (QDoubleSpinBox* spin : {ui_->opticWidthSpin, ui_->thicknessSpin}) {
        spin->setSuffix(QStringLiteral(" mm"));
        spin->setDecimals(1);
    }
    ui_->opticWidthSpin->setRange(5.0, 2000.0);
    ui_->opticWidthSpin->setSingleStep(5.0);
    ui_->thicknessSpin->setRange(0.5, 200.0);
    ui_->thicknessSpin->setSingleStep(0.5);
}

void DesignStagePage::applyGeometry(const char* key, double metres)
{
    if (loading_ || !this->controller()->hasProject())
        return;
    json advanced = this->controller()->project().design.advanced;
    advanced[key] = metres;
    applySettings({{"advanced", advanced}});
}

DesignStagePage::~DesignStagePage() = default;

void DesignStagePage::load(const LumaProject& project, const QString&)
{
    loading_ = true;
    const Recommendation r = recommendArchitecture(project);
    const bool recommended = project.design.architecture == "recommended";
    ui_->recommendationTitle->setText(recommended ? QStringLiteral("Recommended: ") + choiceLabel(architectures(), r.architecture)
                                                  : QStringLiteral("Your choice: ") + choiceLabel(architectures(), project.design.architecture));
    ui_->recommendationLabel->setText(recommended ? text(r.why.summary)
                                                  : QStringLiteral("You chose the optical object yourself. LumaForge would recommend: %1.")
                                                        .arg(choiceLabel(architectures(), r.architecture)));
    QStringList basis;
    for (const std::string& b : r.why.basis)
        basis << QStringLiteral("• ") + text(b);
    ui_->whyLabel->setText(text(r.why.detail) + (basis.isEmpty() ? QString() : QStringLiteral("\n\nBased on:\n") + basis.join(QLatin1Char('\n'))));
    selectCombo(ui_->materialCombo, project.design.material);
    selectCombo(ui_->goalCombo, project.design.goal);
    selectCombo(ui_->architectureCombo, project.design.architecture);
    const Choice* m = findChoice(materialChoices(), project.design.material);
    ui_->materialDetailLabel->setText(m ? text(m->description) + QStringLiteral("\n") + text(m->detail) : QString());
    const Choice* g = findChoice(goalChoices(), project.design.goal);
    ui_->goalDetailLabel->setText(g ? text(g->description) : QString());
    const Choice* a = findChoice(architectures(), project.design.architecture);
    ui_->architectureDetailLabel->setText(a ? text(a->description) : QString());
    const OpticGeometry geometry = opticGeometry(project);
    {
        const QSignalBlocker b1(ui_->opticWidthSpin), b2(ui_->thicknessSpin);
        ui_->opticWidthSpin->setValue(geometry.width * 1000.0);
        ui_->thicknessSpin->setValue(geometry.thickness * 1000.0);
    }
    loading_ = false;
}

// ---- 5. Calculate ----

CalculateStagePage::CalculateStagePage(LumaProjectController* controller, QWidget* parent)
    : StagePage(5, controller, parent), ui_(std::make_unique<Ui::CalculateStagePage>())
{
    ui_->setupUi(this);
    initFrame(ui_->stepLabel, ui_->questionLabel, ui_->helpLabel);
    setLumaRole(ui_->summaryLabel, "explain");
    setLumaRole(ui_->qualityDetailLabel, "caption");
    setLumaRole(ui_->availabilityLabel, "warning");
    setLumaRole(ui_->calculateButton, "primary");
    setLumaRole(ui_->simulateTitle, "section");
    setLumaRole(ui_->simulateExplainLabel, "explain");
    setLumaRole(ui_->simulationResultLabel, "explain");
    setLumaRole(ui_->simulateButton, "primary");
    fillCombo(ui_->qualityCombo, qualityChoices());
    connect(ui_->qualityCombo, &QComboBox::currentIndexChanged, this,
            [this] { applySettings({{"quality", ui_->qualityCombo->currentData().toString().toStdString()}}); });
    connect(ui_->simulateButton, &QPushButton::clicked, this, [this] {
        lastMessage_.clear();
        this->controller()->startSimulation();
        showSimulationState();
    });
    connect(ui_->cancelSimulationButton, &QPushButton::clicked, this->controller(), &LumaProjectController::cancelSimulation);
    connect(ui_->show3dButton, &QPushButton::clicked, this, &CalculateStagePage::showSceneRequested);
    connect(this->controller(), &LumaProjectController::simulationStarted, this, &CalculateStagePage::showSimulationState);
    connect(this->controller(), &LumaProjectController::simulationProgress, this, [this](double f) { ui_->simulationProgress->setValue(int(100 * f)); });
    connect(this->controller(), &LumaProjectController::simulationFinished, this, [this](bool ok, const QString& message) {
        lastMessage_ = ok ? QString() : message;
        showSimulationState();
    });
    connect(this->controller(), &LumaProjectController::failed, this, [this](const QString& message) {
        if (!this->controller()->simulationRunning() && isVisible()) {
            lastMessage_ = message;
            showSimulationState();
        }
    });
}

void CalculateStagePage::showSimulationState()
{
    const bool running = this->controller()->simulationRunning();
    ui_->simulateButton->setEnabled(!running && this->controller()->hasProject());
    ui_->cancelSimulationButton->setVisible(running);
    ui_->cancelSimulationButton->setEnabled(running);
    ui_->simulationProgress->setVisible(running);
    if (running) {
        ui_->simulationProgress->setValue(int(100 * this->controller()->simulationProgressValue()));
        ui_->simulationResultLabel->setText(QStringLiteral("Tracing the light through the optic…"));
        return;
    }
    if (!this->controller()->hasProject())
        return;
    const LumaProject& project = this->controller()->project();
    QStringList lines;
    if (!lastMessage_.isEmpty())
        lines << lastMessage_;
    if (const json* run = latestSimulation(project)) {
        const bool current = simulationCurrent(project, *run);
        if (!current)
            lines << QStringLiteral("The newest simulation was made with an earlier setup. Simulate again to see this one.");
        for (const std::string& l : describeSimulation(*run))
            lines << text(l);
    } else if (lastMessage_.isEmpty()) {
        lines << QStringLiteral("Not simulated yet.");
    }
    ui_->simulationResultLabel->setText(lines.join(QLatin1Char('\n')));
    ui_->show3dButton->setEnabled(true);
}

CalculateStagePage::~CalculateStagePage() = default;

void CalculateStagePage::load(const LumaProject& project, const QString&)
{
    loading_ = true;
    const WorkflowStatus status = evaluateWorkflow(project);
    QStringList lines;
    for (int i = 0; i < 4; ++i)
        lines << QStringLiteral("%1: %2").arg(text(workflowStages()[std::size_t(i)].title), text(status.stages[std::size_t(i)].summary));
    ui_->summaryLabel->setText(lines.join(QLatin1Char('\n')));
    selectCombo(ui_->qualityCombo, project.design.quality);
    const Choice* q = findChoice(qualityChoices(), project.design.quality);
    ui_->qualityDetailLabel->setText(q ? text(q->description) + QStringLiteral(" ") + text(q->detail) : QString());
    const bool ready = status.stages[3].complete || status.current >= 5;
    const bool available = designCalculationAvailable();
    ui_->calculateButton->setEnabled(available && ready);
    ui_->availabilityLabel->setVisible(!available || !ready);
    ui_->availabilityLabel->setText(!available ? QStringLiteral("This version of LumaForge cannot calculate the optical design yet. Your "
                                                                "configuration is kept in the project; save it, and a version with "
                                                                "inverse design calculates it from these settings.")
                                               : QStringLiteral("Complete the first four steps to calculate the design."));
    auto built = buildScene(project);
    ui_->simulateExplainLabel->setText(
        !built ? QStringLiteral("This setup cannot be simulated yet: %1").arg(text(built.message()))
               : (isBlank(built.value().assembly)
                      ? QStringLiteral("Until a design is calculated the optic is an unshaped blank. Simulating traces your light through it "
                                       "with the optical engine and shows where it lands: the starting point a design improves on.")
                      : QStringLiteral("Simulating traces your light through the optic with the optical engine and shows where it lands.")));
    showSimulationState();
    loading_ = false;
}

// ---- 6. Fabricate ----

FabricateStagePage::FabricateStagePage(LumaProjectController* controller, QWidget* parent)
    : StagePage(6, controller, parent), ui_(std::make_unique<Ui::FabricateStagePage>())
{
    ui_->setupUi(this);
    initFrame(ui_->stepLabel, ui_->questionLabel, ui_->helpLabel);
    setLumaRole(ui_->workflowDetailLabel, "explain");
    setLumaRole(ui_->availabilityLabel, "warning");
    fillChoiceList(ui_->workflowList, fabricationChoices());
    connect(ui_->workflowList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            applySettings({{"workflow", item->data(Qt::UserRole).toString().toStdString()}});
    });
}

FabricateStagePage::~FabricateStagePage() = default;

void FabricateStagePage::load(const LumaProject& project, const QString&)
{
    loading_ = true;
    selectChoice(ui_->workflowList, project.fabrication.workflow);
    const Choice* c = findChoice(fabricationChoices(), project.fabrication.workflow);
    ui_->workflowDetailLabel->setText(c ? text(c->detail.empty() ? c->description : c->detail) : QString());
    const bool available = geometryGenerationAvailable() && evaluateWorkflow(project).stages[4].complete;
    ui_->exportButton->setEnabled(available);
    ui_->availabilityLabel->setText(geometryGenerationAvailable()
                                        ? QStringLiteral("Calculate the design first: the physical object is made from the calculated surface.")
                                        : QStringLiteral("This version of LumaForge cannot generate physical geometry yet. Your fabrication "
                                                         "choice is kept in the project."));
    loading_ = false;
}

}  // namespace lumaforge
