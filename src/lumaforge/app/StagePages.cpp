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
#include "LumaFabrication.h"
#include "LumaScene.h"
#include "LumaTheme.h"
#include "SimulationRecord.h"
#include "SourcePresets.h"
#include "TargetPipeline.h"
#include "TargetProcessing.h"

#include <QApplication>
#include <QVariant>
#include <QSlider>
#include <QStackedWidget>
#include <QComboBox>
#include <QButtonGroup>
#include <QCheckBox>
#include <QSpinBox>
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

#include <algorithm>
#include <cmath>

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
    initAdvanced(ui_->advancedToggle, ui_->advancedBody, QStringLiteral("Advanced: target size and definition"));
    setLumaRole(ui_->adjustBody, "strip");
    adjust_ = new CollapsibleSection(ui_->adjustToggle, ui_->adjustBody, QStringLiteral("Adjust the picture"), false, this);
    setLumaRole(ui_->toneTitle, "section");
    setLumaRole(ui_->assessmentFrame, "card");
    setLumaRole(ui_->assessmentTitle, "section");
    setLumaRole(ui_->findingsLabel, "explain");
    setLumaRole(ui_->definitionError, "warning");
    setLumaRole(ui_->adjustNoteLabel, "warning");
    for (QLabel* l : {ui_->noneLabel, ui_->textHint, ui_->imageHint, ui_->advancedNote, ui_->assessmentNote, ui_->stepsLabel, ui_->customLabel,
                      ui_->definitionLabel})
        setLumaRole(l, "caption");
    fillChoiceList(ui_->patternList, patternChoices());
    struct Item {
        const char* label;
        QVariant value;
    };
    for (const Item& i : {Item{"The picture's own", 0.0}, Item{"Square (1:1)", 1.0}, Item{"4:3", 4.0 / 3.0}, Item{"3:2", 1.5},
                          Item{"16:9", 16.0 / 9.0}, Item{"2:1", 2.0}, Item{"Portrait 3:4", 0.75}, Item{"Portrait 2:3", 2.0 / 3.0}})
        ui_->aspectCombo->addItem(QString::fromUtf8(i.label), i.value);
    ui_->aspectFitCombo->addItem(QStringLiteral("by cropping"), QStringLiteral("crop"));
    ui_->aspectFitCombo->addItem(QStringLiteral("by adding dark edges"), QStringLiteral("pad"));
    ui_->channelCombo->addItem(QStringLiteral("Brightness as the eye sees it"), QStringLiteral("luminance"));
    ui_->channelCombo->addItem(QStringLiteral("Average of red, green and blue"), QStringLiteral("average"));
    ui_->channelCombo->addItem(QStringLiteral("The red channel"), QStringLiteral("red"));
    ui_->channelCombo->addItem(QStringLiteral("The green channel"), QStringLiteral("green"));
    ui_->channelCombo->addItem(QStringLiteral("The blue channel"), QStringLiteral("blue"));
    ui_->fitCombo->addItem(QStringLiteral("Keep its shape (dark edges)"), QStringLiteral("contain"));
    ui_->fitCombo->addItem(QStringLiteral("Stretch to fill the target"), QStringLiteral("stretch"));
    for (const char* w : {"light", "regular", "bold", "black"})
        ui_->weightCombo->addItem(QString::fromLatin1(w).replace(0, 1, QString::fromLatin1(w).left(1).toUpper()), QString::fromLatin1(w));

    // The stack is as tall as the page shown, not as the tallest page (the pattern list).
    auto fitStack = [this](int current) {
        for (int k = 0; k < ui_->kindStack->count(); ++k) {
            const QSizePolicy::Policy policy = k == current ? QSizePolicy::Preferred : QSizePolicy::Ignored;
            ui_->kindStack->widget(k)->setSizePolicy(policy, policy);
        }
        ui_->kindStack->updateGeometry();
    };
    connect(ui_->kindStack, &QStackedWidget::currentChanged, this, fitStack);
    fitStack(ui_->kindStack->currentIndex());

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
        if (!item || loading_)
            return;
        const std::string id = item->data(Qt::UserRole).toString().toStdString();
        json settings = {{"kind", "pattern"}, {"pattern", id}};
        // A pattern of shades (a glow, a gradient) is a grayscale target.
        if (const Choice* c = findChoice(patternChoices(), id); c && c->group == "grayscale")
            settings["mode"] = "grayscale";
        applySettings(settings);
    });
    connect(ui_->binaryRadio, &QRadioButton::toggled, this, [this](bool on) {
        if (on)
            applySettings({{"mode", "binary"}});
    });
    connect(ui_->grayscaleRadio, &QRadioButton::toggled, this, [this](bool on) {
        if (on) {
            // A grey target records no threshold.
            PictureAdjustments a;
            if (adjustmentsOf(this->controller()->project().target.processing, a))
                applySettings({{"mode", "grayscale"}, {"processing", a.processing(sourceWidth_, sourceHeight_, false)}});
            else
                applySettings({{"mode", "grayscale"}});
        }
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

    // The picture adjustments: every control records the whole pipeline again.
    auto adjusted = [this] {
        if (!loading_)
            applyAdjustments();
    };
    connect(ui_->invertCheck, &QCheckBox::toggled, this, adjusted);
    connect(ui_->brightnessSlider, &QSlider::valueChanged, this, adjusted);
    connect(ui_->contrastSlider, &QSlider::valueChanged, this, adjusted);
    connect(ui_->gammaSpin, &QDoubleSpinBox::valueChanged, this, adjusted);
    connect(ui_->thresholdSlider, &QSlider::valueChanged, this, adjusted);
    connect(ui_->angleSpin, &QDoubleSpinBox::valueChanged, this, adjusted);
    connect(ui_->mirrorLeftRightCheck, &QCheckBox::toggled, this, adjusted);
    connect(ui_->mirrorTopBottomCheck, &QCheckBox::toggled, this, adjusted);
    for (QSpinBox* spin : {ui_->cropLeftSpin, ui_->cropRightSpin, ui_->cropTopSpin, ui_->cropBottomSpin, ui_->resolutionSpin})
        connect(spin, &QSpinBox::valueChanged, this, adjusted);
    for (QComboBox* combo : {ui_->aspectCombo, ui_->aspectFitCombo, ui_->channelCombo})
        connect(combo, &QComboBox::currentIndexChanged, this, adjusted);
    auto turn = [this](double by) {
        double a = std::fmod(ui_->angleSpin->value() + by, 360.0);
        if (a > 180.0)
            a -= 360.0;
        if (a <= -180.0)
            a += 360.0;
        ui_->angleSpin->setValue(a);  // records the pipeline
    };
    connect(ui_->rotateLeftButton, &QPushButton::clicked, this, [turn] { turn(90.0); });
    connect(ui_->rotateRightButton, &QPushButton::clicked, this, [turn] { turn(-90.0); });
    connect(ui_->resetAdjustmentsButton, &QPushButton::clicked, this, [this] { applySettings({{"processing", json::array()}}); });

    connect(ui_->fitCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!loading_)
            applySettings({{"fit", ui_->fitCombo->currentData().toString().toStdString()}});
    });
    connect(ui_->weightCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!loading_)
            applySettings({{"weight", ui_->weightCombo->currentData().toString().toStdString()}});
    });
    connect(ui_->applyDefinitionButton, &QPushButton::clicked, this, &TargetStagePage::applyDefinition);

    QPushButton* buttons[] = {ui_->adjustButton1, ui_->adjustButton2, ui_->adjustButton3};
    for (int k = 0; k < 3; ++k)
        connect(buttons[k], &QPushButton::clicked, this, [this, k] {
            if (k < int(adjustments_.size()))
                this->controller()->call("workflow.update", adjustments_[std::size_t(k)].change);
        });
}

TargetStagePage::~TargetStagePage() = default;

void TargetStagePage::setAdvancedOpen(bool open)
{
    StagePage::setAdvancedOpen(open);
    if (adjust_)
        adjust_->setExpanded(open);
}

void TargetStagePage::applyAdjustments()
{
    if (!controller()->hasProject())
        return;
    PictureAdjustments a;
    a.channel = ui_->channelCombo->currentData().toString().toStdString();
    a.cutLeft = ui_->cropLeftSpin->value() / 100.0;
    a.cutRight = ui_->cropRightSpin->value() / 100.0;
    a.cutTop = ui_->cropTopSpin->value() / 100.0;
    a.cutBottom = ui_->cropBottomSpin->value() / 100.0;
    a.rotate = ui_->angleSpin->value();
    a.mirrorLeftRight = ui_->mirrorLeftRightCheck->isChecked();
    a.mirrorTopBottom = ui_->mirrorTopBottomCheck->isChecked();
    a.aspect = ui_->aspectCombo->currentData().toDouble();
    a.aspectFit = ui_->aspectFitCombo->currentData().toString().toStdString();
    a.resizeWidth = ui_->resolutionSpin->value();
    a.invert = ui_->invertCheck->isChecked();
    a.brightness = ui_->brightnessSlider->value() / 100.0;
    a.contrast = ui_->contrastSlider->value() / 100.0;
    a.gamma = ui_->gammaSpin->value();
    a.threshold = ui_->thresholdSlider->value() / 100.0;
    const bool binary = controller()->project().target.mode != "grayscale";
    applySettings({{"processing", a.processing(sourceWidth_, sourceHeight_, binary)}});
}

void TargetStagePage::loadAdjustments(const TargetSettings& t)
{
    PictureAdjustments a;
    const bool canonical = adjustmentsOf(t.processing, a);
    if (!canonical)
        a = PictureAdjustments();
    const QSignalBlocker b1(ui_->invertCheck), b2(ui_->brightnessSlider), b3(ui_->contrastSlider), b4(ui_->gammaSpin), b5(ui_->thresholdSlider),
        b6(ui_->angleSpin), b7(ui_->mirrorLeftRightCheck), b8(ui_->mirrorTopBottomCheck), b9(ui_->cropLeftSpin), b10(ui_->cropRightSpin),
        b11(ui_->cropTopSpin), b12(ui_->cropBottomSpin), b13(ui_->resolutionSpin), b14(ui_->aspectCombo), b15(ui_->aspectFitCombo),
        b16(ui_->channelCombo);
    bool inverted = a.invert;
    if (!canonical)
        for (const json& step : t.processing)
            inverted = inverted != (step.value("op", std::string()) == "invert");
    ui_->invertCheck->setChecked(inverted);
    ui_->invertCheck->setEnabled(canonical);
    ui_->brightnessSlider->setValue(int(std::lround(a.brightness * 100.0)));
    ui_->contrastSlider->setValue(int(std::lround(a.contrast * 100.0)));
    ui_->gammaSpin->setValue(a.gamma);
    ui_->thresholdSlider->setValue(int(std::lround(a.threshold * 100.0)));
    ui_->thresholdSlider->setEnabled(t.mode != "grayscale");
    ui_->thresholdLabel->setEnabled(t.mode != "grayscale");
    ui_->angleSpin->setValue(a.rotate);
    ui_->mirrorLeftRightCheck->setChecked(a.mirrorLeftRight);
    ui_->mirrorTopBottomCheck->setChecked(a.mirrorTopBottom);
    ui_->cropLeftSpin->setValue(int(std::lround(a.cutLeft * 100.0)));
    ui_->cropRightSpin->setValue(int(std::lround(a.cutRight * 100.0)));
    ui_->cropTopSpin->setValue(int(std::lround(a.cutTop * 100.0)));
    ui_->cropBottomSpin->setValue(int(std::lround(a.cutBottom * 100.0)));
    ui_->resolutionSpin->setValue(a.resizeWidth);
    int aspect = -1;
    for (int k = 0; k < ui_->aspectCombo->count(); ++k)
        if (std::abs(ui_->aspectCombo->itemData(k).toDouble() - a.aspect) < 1e-6)
            aspect = k;
    if (aspect < 0) {
        ui_->aspectCombo->addItem(QStringLiteral("%1 : 1").arg(a.aspect, 0, 'g', 4), a.aspect);
        aspect = ui_->aspectCombo->count() - 1;
    }
    ui_->aspectCombo->setCurrentIndex(aspect);
    ui_->aspectFitCombo->setCurrentIndex(std::max(0, ui_->aspectFitCombo->findData(QString::fromStdString(a.aspectFit))));
    ui_->aspectFitCombo->setEnabled(a.aspect > 0);
    ui_->channelCombo->setCurrentIndex(std::max(0, ui_->channelCombo->findData(QString::fromStdString(a.channel))));
    // Grey conversion means something for a colour picture only.
    const bool colour = t.kind == "image" && !QString::fromStdString(t.image).endsWith(QStringLiteral(".svg"));
    ui_->channelCombo->setEnabled(colour);
    ui_->channelLabel->setEnabled(colour);
    for (QWidget* w : std::initializer_list<QWidget*>{ui_->brightnessSlider, ui_->contrastSlider, ui_->gammaSpin, ui_->rotateLeftButton,
                                                      ui_->rotateRightButton, ui_->angleSpin, ui_->mirrorLeftRightCheck, ui_->mirrorTopBottomCheck,
                                                      ui_->cropLeftSpin, ui_->cropRightSpin, ui_->cropTopSpin, ui_->cropBottomSpin, ui_->aspectCombo,
                                                      ui_->resolutionSpin})
        w->setEnabled(t.hasContent());
    QStringList steps;
    for (const json& step : t.processing)
        steps << text(describeStep(step));
    ui_->stepsLabel->setText(steps.isEmpty() ? QStringLiteral("No adjustments: the target is used as read.")
                                             : QStringLiteral("Applied, in this order: ") + steps.join(QStringLiteral(", ")) + QLatin1Char('.'));
    ui_->adjustNoteLabel->setVisible(!canonical);
    ui_->adjustNoteLabel->setText(canonical ? QString()
                                            : QStringLiteral("These steps were recorded outside this window. Changing a control here replaces "
                                                             "them with the controls' settings; Undo all adjustments removes them."));
}

void TargetStagePage::showAssessment(const LumaProject& project)
{
    assessment_.reset();
    adjustments_.clear();
    QPushButton* buttons[] = {ui_->adjustButton1, ui_->adjustButton2, ui_->adjustButton3};
    for (QPushButton* b : buttons)
        b->setVisible(false);
    ui_->assessmentFrame->setVisible(project.target.hasContent());
    if (!project.target.hasContent())
        return;
    const ProcessedTarget* t = controller()->processedTarget();
    if (!t) {
        setLumaRole(ui_->verdictLabel, "warning");
        ui_->verdictLabel->setText(QStringLiteral("LumaForge cannot read this target."));
        ui_->findingsLabel->setText(controller()->targetProblem());
        return;
    }
    assessment_ = std::make_unique<TargetAssessment>(assessTarget(t->fitted, project));
    const TargetAssessment& a = *assessment_;
    if (a.verdict == "achievable") {
        setLumaRole(ui_->verdictLabel, "explain");
        ui_->verdictLabel->setText(QStringLiteral("Yes. A passive optic can form this target with your setup."));
    } else if (a.verdict == "limited") {
        setLumaRole(ui_->verdictLabel, "warning");
        ui_->verdictLabel->setText(QStringLiteral("Partly. Some of it will not come out as drawn."));
    } else {
        setLumaRole(ui_->verdictLabel, "warning");
        ui_->verdictLabel->setText(QStringLiteral("Not with this setup."));
    }
    QStringList findings;
    for (const std::string& f : a.findings)
        findings << QStringLiteral("• ") + text(f);
    ui_->findingsLabel->setText(findings.join(QLatin1Char('\n')));
    ui_->findingsLabel->setVisible(!findings.isEmpty());
    adjustments_ = a.adjustments;
    for (std::size_t k = 0; k < adjustments_.size() && k < 3; ++k) {
        buttons[k]->setText(text(adjustments_[k].label));
        buttons[k]->setToolTip(text(adjustments_[k].why));
        buttons[k]->setVisible(true);
    }
}

void TargetStagePage::applyDefinition()
{
    const json definition = json::parse(ui_->definitionEdit->toPlainText().toStdString(), nullptr, false);
    if (definition.is_discarded() || !definition.is_object()) {
        ui_->definitionError->setText(QStringLiteral("This is not a JSON object."));
        return;
    }
    ui_->definitionError->clear();
    const json result = controller()->call("workflow.update", {{"stage", 1}, {"settings", {{"kind", "custom"}, {"definition", definition}}}});
    if (result.is_null())
        ui_->definitionError->setText(controller()->lastError());
}

void TargetStagePage::load(const LumaProject& project, const QString& units)
{
    loading_ = true;
    const TargetSettings& t = project.target;
    const int kind = t.kind == "text" ? 1 : t.kind == "pattern" ? 2 : t.kind == "image" ? 3 : t.kind == "custom" ? 4 : 0;
    if (kind > 0 && kind < 4) {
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
    {
        const QSignalBlocker block(ui_->patternList);
        selectChoice(ui_->patternList, t.pattern);
    }
    ui_->imageNameLabel->setText(t.imageName.empty() ? QStringLiteral("No image imported") : text(t.imageName));
    {
        const QSignalBlocker b1(ui_->binaryRadio), b2(ui_->grayscaleRadio);
        ui_->binaryRadio->setChecked(t.mode != "grayscale");
        ui_->grayscaleRadio->setChecked(t.mode == "grayscale");
    }
    unitScale_ = unitScaleOf(units);
    setSpin(ui_->widthSpin, t.width, unitScale_, units);
    setSpin(ui_->heightSpin, t.height, unitScale_, units);

    const ProcessedTarget* processed = controller()->processedTarget();
    sourceWidth_ = processed ? processed->sourceWidth : 0;
    sourceHeight_ = processed ? processed->sourceHeight : 0;
    if (t.kind == "custom")
        ui_->customLabel->setText(QStringLiteral("A custom definition: %1. Edit it under Advanced.")
                                      .arg(processed ? text(processed->description) : QStringLiteral("it cannot be drawn")));
    loadAdjustments(t);

    {
        const QSignalBlocker b1(ui_->fitCombo), b2(ui_->weightCombo);
        ui_->fitCombo->setCurrentIndex(std::max(0, ui_->fitCombo->findData(QString::fromStdString(t.fit))));
        ui_->weightCombo->setCurrentIndex(std::max(0, ui_->weightCombo->findData(QString::fromStdString(t.weight))));
    }
    ui_->fitLabel->setVisible(t.kind == "image");
    ui_->fitCombo->setVisible(t.kind == "image");
    ui_->weightLabel->setVisible(t.kind == "text");
    ui_->weightCombo->setVisible(t.kind == "text");
    const QString definition = t.definition.empty() ? QString() : QString::fromStdString(t.definition.dump(2));
    if (!ui_->definitionEdit->hasFocus() && ui_->definitionError->text().isEmpty() && ui_->definitionEdit->toPlainText() != definition)
        ui_->definitionEdit->setPlainText(definition);

    showAssessment(project);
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
    auto* simpleForm = static_cast<QFormLayout*>(ui_->simpleBody->layout());
    for (QWidget* w : parameterRows_) {
        if (simpleForm->indexOf(w) >= 0)
            simpleForm->removeRow(w);
        else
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
    ui_->simpleBody->setVisible(p && std::any_of(p->parameters.begin(), p->parameters.end(), [](const PresetParameter& q) { return q.simple; }));
    if (!p)
        return;
    int row = 1;
    for (const PresetParameter& q : p->parameters) {
        QWidget* owner = q.simple ? ui_->simpleBody : ui_->advancedBody;
        auto* spin = new QDoubleSpinBox(owner);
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
        auto* label = new QLabel(text(q.label), owner);
        label->setBuddy(spin);
        if (q.simple)
            simpleForm->addRow(label, spin);
        else
            form->insertRow(row++, label, spin);
        // Shown with their section now, not at the next pass of the event loop.
        label->setVisible(true);
        spin->setVisible(true);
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
    initAdvanced(ui_->advancedToggle, ui_->advancedBody, QStringLiteral("Advanced"));
    setLumaRole(ui_->workflowDetailLabel, "explain");
    setLumaRole(ui_->availabilityLabel, "warning");
    setLumaRole(ui_->generateButton, "primary");
    setLumaRole(ui_->generateStateLabel, "caption");
    setLumaRole(ui_->exportStateLabel, "caption");
    for (QLabel* title : {ui_->solidsTitle, ui_->stepsTitle, ui_->geometryQualityTitle, ui_->surfaceQualityTitle, ui_->exportTitle})
        setLumaRole(title, "section");
    for (QLabel* body : {ui_->solidsLabel, ui_->stepsLabel, ui_->geometryQualityLabel, ui_->surfaceQualityLabel, ui_->changesLabel})
        setLumaRole(body, "explain");
    fillChoiceList(ui_->workflowList, fabricationChoices());
    connect(ui_->workflowList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            applySettings({{"workflow", item->data(Qt::UserRole).toString().toStdString()}});
    });

    for (const auto& f : resonant::fabrication::meshFormats()) {
        auto* item = new QListWidgetItem(QStringLiteral("%1 (.%2, %3)").arg(text(f.name), text(f.extension), text(f.units)), ui_->formatList);
        item->setData(Qt::UserRole, text(f.id));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(f.format == resonant::fabrication::MeshFormat::StlBinary ? Qt::Checked : Qt::Unchecked);
    }
    connect(ui_->formatList, &QListWidget::itemChanged, this, [this] { showGeometryState(); });

    ui_->subdivisionsSpin->setRange(1, 8);
    ui_->shrinkageSpin->setRange(0.0, 10.0);
    ui_->shrinkageSpin->setDecimals(2);
    ui_->shrinkageSpin->setSingleStep(0.1);
    ui_->shrinkageSpin->setSuffix(QStringLiteral(" %"));
    for (QDoubleSpinBox* spin : {ui_->moldWallSpin, ui_->moldBaseSpin}) {
        spin->setRange(0.5, 50.0);
        spin->setDecimals(1);
        spin->setSingleStep(0.5);
        spin->setSuffix(QStringLiteral(" mm"));
    }
    connect(ui_->subdivisionsSpin, &QSpinBox::valueChanged, this, [this](int v) { applyAdvanced("subdivisions", v); });
    connect(ui_->shrinkageSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applyAdvanced("shrinkage", v / 100.0); });
    connect(ui_->moldWallSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applyAdvanced("moldWall", v / 1000.0); });
    connect(ui_->moldBaseSpin, &QDoubleSpinBox::valueChanged, this, [this](double v) { applyAdvanced("moldBase", v / 1000.0); });
    const std::pair<QCheckBox*, const char*> checks[] = {{ui_->overflowCheck, "overflowChannels"},
                                                         {ui_->coverPostsCheck, "coverPosts"},
                                                         {ui_->supportBaseCheck, "supportBase"},
                                                         {ui_->registrationKeysCheck, "registrationKeys"},
                                                         {ui_->moldBoxCheck, "moldBox"}};
    for (const auto& [box, key] : checks)
        connect(box, &QCheckBox::toggled, this, [this, key = key](bool on) { applyAdvanced(key, on); });

    connect(ui_->generateButton, &QPushButton::clicked, this, [this] {
        lastMessage_.clear();
        lastExport_.clear();
        this->controller()->startGeometry();
        showGeometryState();
    });
    connect(ui_->exportButton, &QPushButton::clicked, this, &FabricateStagePage::exportGeometry);
    connect(this->controller(), &LumaProjectController::geometryStarted, this, &FabricateStagePage::showGeometryState);
    connect(this->controller(), &LumaProjectController::geometryFinished, this, [this](bool ok, const QString& message) {
        lastMessage_ = ok ? QString() : message;
        showGeometryState();
        if (ok)
            emit geometryShown();
    });
    chooseFolder_ = [this] {
        return QFileDialog::getExistingDirectory(this, QStringLiteral("Export the geometry into a folder"),
                                                 QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    };
    showGeometryState();
}

FabricateStagePage::~FabricateStagePage() = default;

void FabricateStagePage::applyAdvanced(const char* key, const json& value)
{
    if (loading_ || !this->controller()->hasProject())
        return;
    json advanced = this->controller()->project().fabrication.advanced;
    if (!advanced.is_object())
        advanced = json::object();
    advanced[key] = value;
    applySettings({{"advanced", advanced}});
}

QStringList FabricateStagePage::chosenFormats() const
{
    QStringList out;
    for (int i = 0; i < ui_->formatList->count(); ++i)
        if (ui_->formatList->item(i)->checkState() == Qt::Checked)
            out << ui_->formatList->item(i)->data(Qt::UserRole).toString();
    return out;
}

void FabricateStagePage::load(const LumaProject& project, const QString&)
{
    loading_ = true;
    selectChoice(ui_->workflowList, project.fabrication.workflow);
    const Choice* c = findChoice(fabricationChoices(), project.fabrication.workflow);
    ui_->workflowDetailLabel->setText(c ? text(c->detail.empty() ? c->description : c->detail) : QString());
    if (auto o = fabricationOptions(project)) {
        const resonant::fabrication::FabricationOptions& v = o.value();
        const QSignalBlocker b1(ui_->subdivisionsSpin), b2(ui_->shrinkageSpin), b3(ui_->moldWallSpin), b4(ui_->moldBaseSpin);
        const QSignalBlocker b5(ui_->overflowCheck), b6(ui_->coverPostsCheck), b7(ui_->supportBaseCheck), b8(ui_->registrationKeysCheck),
            b9(ui_->moldBoxCheck);
        ui_->subdivisionsSpin->setValue(v.subdivisions);
        ui_->shrinkageSpin->setValue(100.0 * v.shrinkage);
        ui_->moldWallSpin->setValue(1000.0 * v.moldWall);
        ui_->moldBaseSpin->setValue(1000.0 * v.moldBase);
        ui_->overflowCheck->setChecked(v.overflowChannels);
        ui_->coverPostsCheck->setChecked(v.coverPosts);
        ui_->supportBaseCheck->setChecked(v.supportBase);
        ui_->registrationKeysCheck->setChecked(v.registrationKeys);
        ui_->moldBoxCheck->setChecked(v.moldBox);
    }
    const bool negative = project.fabrication.workflow != "positive-master";
    for (QWidget* w : {static_cast<QWidget*>(ui_->overflowCheck), static_cast<QWidget*>(ui_->coverPostsCheck),
                       static_cast<QWidget*>(ui_->moldBaseSpin)})
        w->setEnabled(negative);
    for (QWidget* w : {ui_->supportBaseCheck, ui_->registrationKeysCheck, ui_->moldBoxCheck})
        w->setEnabled(!negative);
    showGeometryState();
    loading_ = false;
}

namespace {

QString millimetres(double metres, int decimals = 1)
{
    return QString::number(metres * 1000.0, 'f', decimals) + QStringLiteral(" mm");
}

QString bulletList(const json& lines)
{
    QStringList out;
    for (const json& l : lines)
        if (l.is_string())
            out << QStringLiteral("• ") + QString::fromStdString(l.get<std::string>());
    return out.join(QLatin1Char('\n'));
}

}  // namespace

void FabricateStagePage::showGeometryState()
{
    LumaProjectController* c = this->controller();
    const bool running = c->geometryRunning();
    if (!c->hasProject()) {
        ui_->generateButton->setEnabled(false);
        ui_->resultFrame->setVisible(false);
        return;
    }
    const LumaProject& project = c->project();
    const bool chosen = project.fabrication.workflow != "none";
    auto source = fabricationSource(project);
    if (!source) {
        ui_->designStateLabel->setText(QStringLiteral("This optic cannot be made into geometry: %1").arg(text(source.message())));
        setLumaRole(ui_->designStateLabel, "warning");
    } else if (source.value().blank) {
        ui_->designStateLabel->setText(QStringLiteral("No design has been calculated yet, so the optic is still the unshaped blank: geometry made "
                                                      "now does not form your image. You can make it to try the workflow, your printer and "
                                                      "your mold; calculate the design (step 5) before you make the real object."));
        setLumaRole(ui_->designStateLabel, "warning");
    } else {
        ui_->designStateLabel->setText(QStringLiteral("The geometry is derived from the designed optic (%1): its optical faces are the "
                                                      "design's surfaces, traced and checked.")
                                           .arg(text(source.value().componentId)));
        setLumaRole(ui_->designStateLabel, "explain");
    }
    ui_->generateButton->setEnabled(!running && chosen && source);
    ui_->generateButton->setText(c->geometry() ? QStringLiteral("Generate again") : QStringLiteral("Generate geometry"));
    ui_->availabilityLabel->setVisible(!chosen);
    ui_->availabilityLabel->setText(QStringLiteral("Choose how you want to make the object to generate its geometry."));
    if (running)
        ui_->generateStateLabel->setText(QStringLiteral("Deriving the solids, checking them and tracing the optical surfaces…"));
    else
        ui_->generateStateLabel->setText(lastMessage_);

    const GeneratedGeometry* g = c->geometry();
    ui_->resultFrame->setVisible(g != nullptr);
    if (!g)
        return;
    const bool current = c->geometryCurrent();
    const json summary = g->summary();
    QStringList solids;
    for (const json& s : summary["solids"]) {
        const json& size = s["size"];
        solids << QStringLiteral("• %1: %2 x %3 x %4, %5 triangles, %6")
                      .arg(QString::fromStdString(s.value("label", std::string())), millimetres(size[0].get<double>()),
                           millimetres(size[1].get<double>()), millimetres(size[2].get<double>()))
                      .arg(s.value("triangles", 0))
                      .arg(s.value("valid", false) ? QStringLiteral("closed and valid") : QStringLiteral("NOT VALID (see below)"));
    }
    if (!current)
        solids.prepend(QStringLiteral("The design or the fabrication settings changed after this geometry was generated: generate it again "
                                      "before you export."));
    if (g->source.blank)
        solids.prepend(QStringLiteral("The unshaped blank: it does not form your image."));
    ui_->solidsLabel->setText(solids.join(QLatin1Char('\n')));
    QStringList steps;
    int n = 1;
    for (const json& st : summary["steps"])
        steps << QStringLiteral("%1. %2").arg(n++).arg(QString::fromStdString(st.get<std::string>()));
    ui_->stepsLabel->setText(steps.join(QLatin1Char('\n')));
    ui_->geometryQualityLabel->setText(summary["geometryWarnings"].empty()
                                           ? QStringLiteral("Every solid is closed, manifold, consistently oriented and free of self-intersections.")
                                           : bulletList(summary["geometryWarnings"]));
    QStringList surface;
    for (const json& s : summary["solids"])
        for (const json& t : s["opticalSurfaces"])
            surface << QStringLiteral("• %1, %2 face: within %3 of the design at its samples, %4 between them (tolerance %5).")
                           .arg(QString::fromStdString(s.value("label", std::string())), QString::fromStdString(t.value("face", std::string())),
                                millimetres(t.value("nodeDeviation", 0.0), 4), millimetres(t.value("samplingDeviation", 0.0), 4),
                                millimetres(t.value("tolerance", 0.0), 4));
    const QString warnings = bulletList(summary["surfaceWarnings"]);
    if (!warnings.isEmpty())
        surface << warnings;
    ui_->surfaceQualityLabel->setText(surface.join(QLatin1Char('\n')));
    ui_->changesLabel->setText(summary["intendedChanges"].empty()
                                   ? QStringLiteral("No change was made to the optical surface: the geometry follows the design exactly at its samples.")
                                   : QStringLiteral("Intended changes:\n") + bulletList(summary["intendedChanges"]));
    ui_->exportButton->setEnabled(current && !running && !chosenFormats().isEmpty());
    ui_->exportStateLabel->setText(lastExport_);
}

void FabricateStagePage::exportGeometry()
{
    const QStringList formats = chosenFormats();
    if (formats.isEmpty())
        return;
    const QString folder = chooseFolder_ ? chooseFolder_() : QString();
    if (folder.isEmpty())
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const json entry = this->controller()->exportGeometry(folder, formats);
    QApplication::restoreOverrideCursor();
    if (entry.is_null()) {
        lastExport_ = QStringLiteral("Not exported: %1").arg(this->controller()->lastError());
    } else {
        lastExport_ = QStringLiteral("Wrote %1 file(s) to %2, each read back and checked, with the fabrication report.")
                          .arg(entry["files"].size())
                          .arg(QString::fromStdString(entry.value("directory", std::string())));
    }
    showGeometryState();
}

}  // namespace lumaforge
