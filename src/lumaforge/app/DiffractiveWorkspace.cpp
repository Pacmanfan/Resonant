#include "DiffractiveWorkspace.h"

#include "ui_DiffractiveWorkspace.h"

#include "BackgroundTask.h"
#include "CollapsibleSection.h"
#include "DemoViewWidget.h"
#include "LumaProjectController.h"
#include "LumaTheme.h"

#include "ColourDesign.h"
#include "ConditionDesign.h"
#include "HologramPictures.h"
#include "fabrication/ProcessFeasibility.h"
#include "optics/OpticalMaterialData.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QListWidgetItem>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <cmath>

namespace lumaforge {

using nlohmann::json;
namespace fab = resonant::fabrication;

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180.0;

struct SourceChoice {
    const char* label;
    double wavelength;  // [m]; 0: the user's own
};

const SourceChoice kLightPresets[] = {
    {"Red laser pointer or He-Ne laser (633 nm)", 633e-9},
    {"Green laser (532 nm)", 532e-9},
    {"Blue laser (450 nm)", 450e-9},
    {"Near-infrared laser diode (850 nm)", 850e-9},
    {"Another wavelength", 0.0},
};

const char* const kStepTitles[] = {"Goal", "Light", "Conditions", "Structure", "Simulate", "Process", "Feasibility", "Geometry"};

QString percent(double fraction)
{
    return QStringLiteral("%1 %").arg(100.0 * fraction, 0, 'f', fraction < 0.1 ? 2 : 1);
}

QString esc(const std::string& text)
{
    return QString::fromStdString(text).toHtmlEscaped();
}

QString bullets(const std::vector<std::string>& lines)
{
    QString html;
    for (const std::string& l : lines)
        html += QStringLiteral("<li>%1</li>").arg(esc(l));
    return html.isEmpty() ? QString() : QStringLiteral("<ul style=\"margin-left:-24px\">%1</ul>").arg(html);
}

QTableWidgetItem* cell(const QString& text)
{
    auto* it = new QTableWidgetItem(text);
    it->setToolTip(text);
    return it;
}

QString classificationTitle(const std::string& c)
{
    if (c == "feasible")
        return QStringLiteral("Feasible");
    if (c == "feasible-reduced")
        return QStringLiteral("Feasible, with reduced optical performance");
    if (c == "experimental")
        return QStringLiteral("Experimental: beyond what this process has demonstrated");
    if (c == "not-supported")
        return QStringLiteral("Not supported by this process");
    return QStringLiteral("Insufficient data to decide");
}

QString limitText(const fab::ProcessLimit& limit, double scale, const char* unit)
{
    auto one = [&](const fab::ProfileValue& v) {
        return v.known() ? QStringLiteral("%1 %2 (%3)").arg(v.value * scale, 0, 'g', 3).arg(QLatin1String(unit), QString::fromStdString(v.basis))
                         : QStringLiteral("unknown");
    };
    QString text = one(limit.nominal);
    if (limit.demonstrated.known())
        text += QStringLiteral("; demonstrated ") + one(limit.demonstrated);
    return text;
}

// A view and its caption in a grid of two columns.
DemoViewWidget* addView(QGridLayout* grid, const DemoView& v, int& row, int& column)
{
    auto* panel = new QWidget;
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* view = new DemoViewWidget;
    view->setView(v);
    layout->addWidget(view, 1);
    auto* caption = new QLabel(QStringLiteral("%1. Scale: %2.").arg(QString::fromStdString(v.method), QString::fromStdString(v.normalization)));
    caption->setWordWrap(true);
    setLumaRole(caption, "caption");
    layout->addWidget(caption);
    const bool wide = v.kind == "colour" || v.kind == "plot" || (v.kind == "map" && v.nx > 2 * v.ny);
    if (wide && column == 1) {
        ++row;
        column = 0;
    }
    grid->addWidget(panel, row, column, 1, wide ? 2 : 1);
    if (wide || column == 1) {
        ++row;
        column = 0;
    } else {
        column = 1;
    }
    return view;
}

void clearGrid(QGridLayout* grid)
{
    while (QLayoutItem* it = grid->takeAt(0)) {
        delete it->widget();
        delete it;
    }
}

}  // namespace

DiffractiveWorkspace::DiffractiveWorkspace(LumaProjectController* controller, QWidget* parent)
    : QWidget(parent), ui_(std::make_unique<Ui::DiffractiveWorkspace>()), controller_(controller),
      simulateTask_(new BackgroundTask(this)), assessTask_(new BackgroundTask(this))
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("diffractiveWorkspace"));
    setLumaRole(ui_->titleLabel, "title");
    setLumaRole(ui_->stepsLabel, "section");
    setLumaRole(ui_->stepsNote, "caption");
    setLumaRole(ui_->homeButton, "link");
    setLumaRole(ui_->nextButton, "primary");
    setLumaRole(ui_->calculateButton, "primary");
    setLumaRole(ui_->assessButton, "primary");
    for (QPushButton* b : {ui_->calculateButton, ui_->assessButton, ui_->exportButton})
        b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    for (QLabel* l : {ui_->goalHeading, ui_->lightHeading, ui_->conditionsHeading, ui_->structureHeading, ui_->simulateHeading,
                      ui_->processHeading, ui_->feasibilityHeading, ui_->exportHeading})
        setLumaRole(l, "title");
    for (QLabel* l : {ui_->goalIntro, ui_->lightIntro, ui_->conditionsIntro, ui_->processIntro})
        setLumaRole(l, "subtitle");
    for (QLabel* l : {ui_->goalExplanation, ui_->structureReason, ui_->processDetails})
        setLumaRole(l, "explain");
    for (QLabel* l : {ui_->simulateStatus, ui_->feasibilityStatus, ui_->exportedLabel, ui_->alternativesLabel})
        setLumaRole(l, "caption");
    setLumaRole(ui_->structureTitle, "section");
    setLumaRole(ui_->conditionsError, "warning");
    advanced_ = new CollapsibleSection(ui_->conditionsAdvancedToggle, ui_->conditionsAdvanced, tr("Advanced conditions"), false, this);
    notes_ = new CollapsibleSection(ui_->structureNotesToggle, ui_->structureNotes, tr("Validity and what to watch"), false, this);
    model_ = new CollapsibleSection(ui_->modelToggle, ui_->modelLabel, tr("The model and its limitations"), false, this);
    ui_->simulateProgress->setVisible(false);
    ui_->feasibilityProgress->setVisible(false);
    ui_->ordersTable->setColumnCount(4);
    ui_->ordersTable->setHorizontalHeaderLabels({tr("Order"), tr("Angle"), tr("Computed efficiency"), tr("Scalar theory")});
    ui_->ordersTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui_->ordersTable->verticalHeader()->setVisible(false);
    ui_->checksTable->setColumnCount(5);
    ui_->checksTable->setHorizontalHeaderLabels({tr("Check"), tr("The relief needs"), tr("The process"), tr("Result"), tr("Why")});
    ui_->checksTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    ui_->checksTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    ui_->checksTable->verticalHeader()->setVisible(false);
    populate();

    connect(ui_->homeButton, &QPushButton::clicked, this, &DiffractiveWorkspace::homeRequested);
    connect(ui_->saveButton, &QPushButton::clicked, this, &DiffractiveWorkspace::saveRequested);
    connect(ui_->playgroundButton, &QPushButton::clicked, this, &DiffractiveWorkspace::playgroundRequested);
    connect(ui_->fabricationButton, &QPushButton::clicked, this, &DiffractiveWorkspace::fabricationRequested);
    connect(ui_->laboratoryButton, &QPushButton::clicked, this, &DiffractiveWorkspace::laboratoryRequested);
    connect(ui_->advancedButton, &QPushButton::clicked, this, &DiffractiveWorkspace::advancedRequested);
    connect(ui_->stepList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row < StepCount && row != ui_->stepStack->currentIndex())
            showStep(row);
        // Step 9 is the Laboratory's window: opened, and the list stays on the step shown.
        if (row == StepCount) {
            QSignalBlocker block(ui_->stepList);
            ui_->stepList->setCurrentRow(ui_->stepStack->currentIndex());
            emit laboratoryRequested();
        }
    });
    connect(ui_->backButton, &QPushButton::clicked, this, [this] { showStep(currentStep() - 1); });
    connect(ui_->nextButton, &QPushButton::clicked, this, [this] { showStep(currentStep() + 1); });
    connect(ui_->goalList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (!item || loading_)
            return;
        const DiffractiveGoal* g = findDiffractiveGoal(item->data(Qt::UserRole).toString().toStdString());
        if (!g)
            return;
        ui_->goalExplanation->setText(QString::fromStdString(g->explanation));
        if (g->available && g->id != design_.goal && (isTwoImagesGoal(g->id) || isColourGoal(g->id))) {
            // Two pictures on one surface, and colour from structure, start from their own designs
            // (REQ-CHAT-20261206-026): their conditions differ from a single-wavelength element's.
            DiffractiveDesign fresh = isTwoImagesGoal(g->id) ? defaultTwoImagesDesign() : defaultColourDesign();
            fresh.process = design_.process;
            design_ = fresh;
            store();
            invalidate(tr("The goal changed: calculate it."));
            showDesign();
            return;
        }
        if (g->available && g->id != design_.goal) {
            design_.goal = g->id;
            design_.customStructure = g->id == "custom";
            if (g->id == "beam-shape") {
                // A shape the lens's focal plane cannot hold is sized to it; the controls show it.
                if (const resonant::Status ok = validateDiffractiveDesign(design_); !ok && ok.message().rfind("the shape", 0) == 0)
                    design_.shape = fittedBeamShape(design_, design_.shape.kind);
                showDesign();
            }
            if (isHologramGoal(g->id)) {
                // A picture starts as a phase hologram in a lens's focal plane, designed by
                // Gerchberg-Saxton, the subsystem's validated algorithm.
                if (g->id == "image") {
                    design_.hologram.encoding = "phase";
                    design_.hologram.plane = "lens";
                }
                if (design_.algorithm == "auto")
                    design_.algorithm = "gerchberg-saxton";
                showDesign();
            }
            applyControls();
            // The goal's own controls, even when its conditions are not yet valid.
            showDesign();
        }
    });
    connect(ui_->lightPresetCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (loading_ || index < 0)
            return;
        const double w = ui_->lightPresetCombo->itemData(index).toDouble();
        if (w > 0.0) {
            QSignalBlocker block(ui_->wavelengthSpin);
            ui_->wavelengthSpin->setValue(w * 1e9);
        }
        ui_->wavelengthSpin->setEnabled(w <= 0.0);
        applyControls();
    });
    for (QDoubleSpinBox* s : {ui_->wavelengthSpin, ui_->waistSpin, ui_->incidenceSpin, ui_->deflectionSpin, ui_->focalSpin, ui_->separationSpin,
                              ui_->periodSpin, ui_->apertureSpin, ui_->environmentSpin, ui_->shapeSizeSpin, ui_->shapeWidthSpin})
        connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { applyControls(); });
    for (QSpinBox* s : {ui_->beamsSpin, ui_->spokesSpin, ui_->chargeSpin, ui_->spotCountSpin})
        connect(s, qOverload<int>(&QSpinBox::valueChanged), this, [this] { applyControls(); });
    for (QComboBox* c : {ui_->beamCombo, ui_->primitiveCombo, ui_->modeCombo, ui_->materialCombo, ui_->levelsCombo, ui_->shapeCombo,
                         ui_->algorithmCombo, ui_->samplesCombo})
        connect(c, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { applyControls(); });
    for (QDoubleSpinBox* s : {ui_->pictureWidthSpin, ui_->pictureHeightSpin, ui_->pictureXSpin, ui_->pictureYSpin, ui_->distanceSpin})
        connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { applyControls(); });
    for (QComboBox* c : {ui_->pictureCombo, ui_->encodingCombo, ui_->planeCombo, ui_->initialCombo})
        connect(c, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { applyControls(); });
    connect(ui_->pictureTextEdit, &QLineEdit::editingFinished, this, [this] { applyControls(); });
    // Two pictures, one surface, and colour from structure (REQ-CHAT-20261206-026).
    for (QDoubleSpinBox* s : {ui_->twoAngleSpin, ui_->secondWavelengthSpin, ui_->secondDistanceSpin, ui_->colourPeriodSpin,
                              ui_->colourOrientationSpin, ui_->colourDepthSpin, ui_->lightAngleSpin, ui_->viewAngleSpin, ui_->sourceSizeSpin})
        connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { applyControls(); });
    for (QComboBox* c : {ui_->twoConditionCombo, ui_->secondPictureCombo, ui_->colourKindCombo, ui_->colourProfileCombo, ui_->coatingCombo,
                         ui_->illuminantCombo})
        connect(c, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { applyControls(); });
    connect(ui_->secondTextEdit, &QLineEdit::editingFinished, this, [this] { applyControls(); });
    connect(ui_->pictureFileButton, &QPushButton::clicked, this, [this] {
        const QString file = QFileDialog::getOpenFileName(this, tr("Choose a picture"), QDir::homePath(),
                                                          tr("Images (*.png *.jpg *.jpeg *.bmp *.pgm *.ppm *.tif *.tiff)"));
        if (!file.isEmpty() && !setPictureFile(file)) {
            ui_->conditionsError->setText(tr("Not read: %1.").arg(lastError_));
            ui_->conditionsError->setVisible(true);
        }
    });
    connect(ui_->calculateButton, &QPushButton::clicked, this, [this] { calculate(); });
    connect(ui_->processList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (!item || loading_)
            return;
        selectProcess(item->data(Qt::UserRole).toString());
    });
    connect(ui_->assessButton, &QPushButton::clicked, this, [this] { assess(); });
    connect(ui_->exportButton, &QPushButton::clicked, this, &DiffractiveWorkspace::chooseExport);
    connect(simulateTask_, &BackgroundTask::finished, this, [this](bool ok, const QString& message) {
        const bool wasPreview = fullPending_;
        if (ok && simulateResult_ && *simulateResult_ && **simulateResult_) {
            simulation_ = (*simulateResult_)->value();
            // A beam shaper's phase, computed by the full calculation, is kept with the design.
            if (simulation_->designed && simulation_->designed->toJson() != design_.toJson()) {
                design_ = *simulation_->designed;
                store();
                showStructure();
            }
            showSimulation();
        } else {
            fullPending_ = false;
            lastError_ = ok ? tr("the calculation gave no result") : message;
            ui_->simulateProgress->setVisible(false);
            ui_->calculateButton->setEnabled(true);
            ui_->simulateStatus->setText(tr("Not calculated: %1").arg(lastError_));
            return;
        }
        if (wasPreview) {
            fullPending_ = false;
            startCalculation(false);
            return;
        }
        ui_->simulateProgress->setVisible(false);
        ui_->calculateButton->setEnabled(true);
        refreshStepList();
    });
    connect(assessTask_, &BackgroundTask::finished, this, [this](bool ok, const QString& message) {
        ui_->feasibilityProgress->setVisible(false);
        ui_->assessButton->setEnabled(!design_.process.empty());
        if (ok && assessResult_ && *assessResult_ && **assessResult_) {
            assessment_ = (*assessResult_)->value();
            showAssessment();
        } else {
            lastError_ = ok ? tr("the assessment gave no result") : message;
            ui_->feasibilityStatus->setText(tr("Not assessed: %1").arg(lastError_));
        }
        refreshStepList();
    });
    invalidate({});
    showStep(Goal);
}

DiffractiveWorkspace::~DiffractiveWorkspace() = default;

void DiffractiveWorkspace::populate()
{
    loading_ = true;
    for (int i = 0; i < StepCount; ++i)
        ui_->stepList->addItem(QStringLiteral("%1   %2").arg(i + 1).arg(tr(kStepTitles[i])));
    auto* experiment = new QListWidgetItem(tr("9   Experiment  ↗"), ui_->stepList);
    experiment->setToolTip(tr("The Laboratory: an experiment from this design with its prediction, what was made, the files measured "
                              "and their analysis against the prediction; calibration runs of the machine."));
    for (const DiffractiveGoal& g : diffractiveGoals()) {
        auto* item = new QListWidgetItem(g.available ? QString::fromStdString(g.label)
                                                     : tr("%1\n      arrives with phase %2").arg(QString::fromStdString(g.label)).arg(g.phase),
                                         ui_->goalList);
        item->setData(Qt::UserRole, QString::fromStdString(g.id));
        item->setToolTip(QString::fromStdString(g.explanation));
        if (!g.available)
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled & ~Qt::ItemIsSelectable);
    }
    for (const SourceChoice& p : kLightPresets)
        ui_->lightPresetCombo->addItem(tr(p.label), p.wavelength);
    ui_->beamCombo->addItem(tr("Plane wave (an expanded, collimated beam)"), QStringLiteral("plane"));
    ui_->beamCombo->addItem(tr("Gaussian beam (a laser's own beam)"), QStringLiteral("gaussian"));
    ui_->primitiveCombo->addItem(tr("Linear grating"), QStringLiteral("linear-grating"));
    ui_->primitiveCombo->addItem(tr("Blazed grating"), QStringLiteral("blazed-grating"));
    ui_->primitiveCombo->addItem(tr("Crossed grating (a grid of spots)"), QStringLiteral("crossed-grating"));
    ui_->primitiveCombo->addItem(tr("Concentric rings"), QStringLiteral("concentric-grating"));
    ui_->primitiveCombo->addItem(tr("Radial spokes"), QStringLiteral("radial-grating"));
    ui_->modeCombo->addItem(tr("Passes through the surface (transmission)"), QStringLiteral("transmission"));
    ui_->modeCombo->addItem(tr("Reflects from the surface (reflection)"), QStringLiteral("reflection"));
    for (const auto& m : resonant::optics::referenceOpticalMaterials())
        if (m.category == "glass" || m.category == "polymer" || m.category == "crystal")
            ui_->materialCombo->addItem(QString::fromStdString(m.name), QString::fromStdString(m.id));
    ui_->levelsCombo->addItem(tr("2 levels (binary)"), 2);
    ui_->levelsCombo->addItem(tr("4 levels"), 4);
    ui_->levelsCombo->addItem(tr("8 levels"), 8);
    ui_->levelsCombo->addItem(tr("16 levels"), 16);
    ui_->levelsCombo->addItem(tr("Continuous (kinoform)"), 0);
    ui_->shapeCombo->addItem(tr("Ring"), QStringLiteral("ring"));
    ui_->shapeCombo->addItem(tr("Top hat (a uniformly lit disc)"), QStringLiteral("top-hat"));
    ui_->shapeCombo->addItem(tr("Rectangle"), QStringLiteral("rectangle"));
    ui_->shapeCombo->addItem(tr("Line"), QStringLiteral("line"));
    ui_->shapeCombo->addItem(tr("Grid of spots"), QStringLiteral("spots"));
    ui_->algorithmCombo->addItem(tr("Both in turn (recommended)"), QStringLiteral("auto"));
    ui_->algorithmCombo->addItem(tr("Iterative Fourier transform (Gerchberg-Saxton)"), QStringLiteral("gerchberg-saxton"));
    ui_->algorithmCombo->addItem(tr("Adjoint gradient (L-BFGS)"), QStringLiteral("adjoint-gradient"));
    for (int cells : {64, 128, 256})
        ui_->samplesCombo->addItem(tr("%1 × %1").arg(cells), cells);
    ui_->pictureCombo->addItem(tr("Text"), QStringLiteral("text"));
    for (const BuiltInPicture& p : builtInPictures()) {
        ui_->pictureCombo->addItem(QString::fromStdString(p.name), QString::fromStdString(p.id));
        ui_->pictureCombo->setItemData(ui_->pictureCombo->count() - 1, QString::fromStdString(p.description), Qt::ToolTipRole);
    }
    ui_->pictureCombo->addItem(tr("An image file"), QStringLiteral("file"));
    ui_->encodingCombo->addItem(tr("Phase only: a relief, all of the light passes (recommended)"), QStringLiteral("phase"));
    ui_->encodingCombo->addItem(tr("Complex: amplitude and phase (a modulator)"), QStringLiteral("complex"));
    ui_->encodingCombo->addItem(tr("Amplitude only: a grey mask, with a twin picture"), QStringLiteral("amplitude"));
    ui_->planeCombo->addItem(tr("In the focal plane of a lens (Fourier hologram)"), QStringLiteral("lens"));
    ui_->planeCombo->addItem(tr("At a distance, without a lens (Fresnel hologram)"), QStringLiteral("fresnel"));
    ui_->twoConditionCombo->addItem(tr("The light's angle: one picture for each of two lights"), QStringLiteral("angle"));
    ui_->twoConditionCombo->addItem(tr("The colour: one picture for each of two wavelengths"), QStringLiteral("wavelength"));
    ui_->twoConditionCombo->addItem(tr("The distance: one picture in each of two planes (no lens)"), QStringLiteral("distance"));
    ui_->secondPictureCombo->addItem(tr("Text"), QStringLiteral("text"));
    for (const BuiltInPicture& p : builtInPictures()) {
        ui_->secondPictureCombo->addItem(QString::fromStdString(p.name), QString::fromStdString(p.id));
        ui_->secondPictureCombo->setItemData(ui_->secondPictureCombo->count() - 1, QString::fromStdString(p.description), Qt::ToolTipRole);
    }
    ui_->colourKindCombo->addItem(tr("A grating: diffraction (a hologram foil, a CD)"), QStringLiteral("grating"));
    ui_->colourKindCombo->addItem(tr("A thin film: interference (a soap bubble)"), QStringLiteral("thin-film"));
    ui_->colourProfileCombo->addItem(tr("Sinusoidal"), QStringLiteral("sinusoidal"));
    ui_->colourProfileCombo->addItem(tr("Binary"), QStringLiteral("binary"));
    ui_->colourProfileCombo->addItem(tr("Blazed (sawtooth)"), QStringLiteral("blazed"));
    for (const ColourIlluminant& i : colourIlluminants()) {
        ui_->illuminantCombo->addItem(QString::fromStdString(i.label), QString::fromStdString(i.id));
        ui_->illuminantCombo->setItemData(ui_->illuminantCombo->count() - 1, QString::fromStdString(i.model), Qt::ToolTipRole);
    }
    ui_->initialCombo->addItem(tr("Smooth (less speckle)"), QStringLiteral("quadratic"));
    ui_->initialCombo->addItem(tr("Random (a diffuse hologram)"), QStringLiteral("random"));
    for (const fab::ProcessProfile& p : fab::genericProcessProfiles()) {
        auto* item = new QListWidgetItem(QString::fromStdString(p.name), ui_->processList);
        item->setData(Qt::UserRole, QString::fromStdString(p.id));
        item->setToolTip(QString::fromStdString(p.description));
    }
    loading_ = false;
}

void DiffractiveWorkspace::refresh()
{
    if (!controller_->hasProject())
        return;
    const json got = controller_->call("diffractive.get");
    if (got.is_null())
        return;
    auto d = diffractiveDesignFromJson(got.value("design", json::object()));
    if (!d) {
        lastError_ = QString::fromStdString(d.message());
        return;
    }
    const bool other = controller_->project().info.id != shownProject_;
    shownProject_ = controller_->project().info.id;
    ui_->titleLabel->setText(controller_->displayName());
    if (!other && d.value().toJson() == design_.toJson())
        return;  // what this page wrote, or nothing new
    const bool changed = !other;
    design_ = d.take();
    if (changed)
        invalidate(tr("The design was changed elsewhere: calculate it again."));
    showDesign();
    if (other) {
        invalidate({});
        showStep(Goal);
    }
}

void DiffractiveWorkspace::showDesign()
{
    loading_ = true;
    const DiffractiveDesign& d = design_;
    ui_->stepsLabel->setText(isHologramGoal(d.goal)   ? tr("Computer-generated hologram")
                             : isTwoImagesGoal(d.goal) ? tr("Two pictures, one surface")
                             : isColourGoal(d.goal)    ? tr("Colour from structure")
                                                       : tr("Diffractive surface"));
    for (int i = 0; i < ui_->goalList->count(); ++i)
        if (ui_->goalList->item(i)->data(Qt::UserRole).toString().toStdString() == d.goal) {
            ui_->goalList->setCurrentRow(i);
            if (const DiffractiveGoal* g = findDiffractiveGoal(d.goal))
                ui_->goalExplanation->setText(QString::fromStdString(g->explanation));
        }
    int preset = ui_->lightPresetCombo->count() - 1;
    for (int i = 0; i + 1 < ui_->lightPresetCombo->count(); ++i)
        if (std::abs(ui_->lightPresetCombo->itemData(i).toDouble() - d.wavelength) < 1e-12)
            preset = i;
    ui_->lightPresetCombo->setCurrentIndex(preset);
    ui_->wavelengthSpin->setValue(d.wavelength * 1e9);
    ui_->wavelengthSpin->setEnabled(preset == ui_->lightPresetCombo->count() - 1);
    ui_->beamCombo->setCurrentIndex(std::max(0, ui_->beamCombo->findData(QString::fromStdString(d.beam))));
    ui_->waistSpin->setValue(d.beamWaist * 1e3);
    ui_->incidenceSpin->setValue(d.incidence / kDegree);
    ui_->deflectionSpin->setValue(d.deflection / kDegree);
    ui_->focalSpin->setValue(d.focalLength * 1e3);
    ui_->beamsSpin->setValue(d.beams);
    ui_->separationSpin->setValue(d.separation / kDegree);
    ui_->apertureSpin->setValue(d.aperture * 1e3);
    ui_->modeCombo->setCurrentIndex(std::max(0, ui_->modeCombo->findData(QString::fromStdString(d.mode))));
    ui_->materialCombo->setCurrentIndex(std::max(0, ui_->materialCombo->findData(QString::fromStdString(d.material))));
    int levels = ui_->levelsCombo->findData(d.levels);
    if (levels < 0) {
        ui_->levelsCombo->addItem(tr("%1 levels").arg(d.levels), d.levels);
        levels = ui_->levelsCombo->count() - 1;
    }
    ui_->levelsCombo->setCurrentIndex(levels);
    ui_->environmentSpin->setValue(d.environmentIndex);
    ui_->chargeSpin->setValue(d.charge);
    ui_->shapeCombo->setCurrentIndex(std::max(0, ui_->shapeCombo->findData(QString::fromStdString(d.shape.kind))));
    const std::string& kind = d.shape.kind;
    ui_->shapeSizeSpin->setValue(1e3 * (kind == "rectangle" ? d.shape.width
                                        : kind == "line"    ? d.shape.length
                                        : kind == "spots"   ? d.shape.spacing
                                                            : d.shape.radius));
    ui_->shapeWidthSpin->setValue(1e3 * (kind == "rectangle" ? d.shape.height : d.shape.thickness));
    ui_->spotCountSpin->setValue(static_cast<int>(d.shape.count));
    ui_->algorithmCombo->setCurrentIndex(std::max(0, ui_->algorithmCombo->findData(QString::fromStdString(d.algorithm))));
    int cells = ui_->samplesCombo->findData(d.samples);
    if (cells < 0) {
        ui_->samplesCombo->addItem(tr("%1 × %1").arg(d.samples), d.samples);
        cells = ui_->samplesCombo->count() - 1;
    }
    ui_->samplesCombo->setCurrentIndex(cells);
    {
        const DiffractiveHologram& h = d.hologram;
        const std::string pictureKind = h.picture.value("kind", std::string());
        const QString picture = pictureKind == "text"      ? QStringLiteral("text")
                                : pictureKind == "builtin" ? QString::fromStdString(h.picture.value("name", std::string()))
                                                           : QStringLiteral("file");
        ui_->pictureCombo->setCurrentIndex(std::max(0, ui_->pictureCombo->findData(picture)));
        if (pictureKind == "text")
            ui_->pictureTextEdit->setText(QString::fromStdString(h.picture.value("text", std::string())));
        ui_->pictureFileName->setText(pictureKind == "text" || pictureKind == "builtin" ? tr("No image chosen")
                                                                          : QString::fromStdString(pictureDescription(h.picture)));
        ui_->pictureWidthSpin->setValue(100.0 * h.width);
        ui_->pictureHeightSpin->setValue(100.0 * h.height);
        ui_->pictureXSpin->setValue(100.0 * h.centreX);
        ui_->pictureYSpin->setValue(100.0 * h.centreY);
        ui_->encodingCombo->setCurrentIndex(std::max(0, ui_->encodingCombo->findData(QString::fromStdString(h.encoding))));
        ui_->planeCombo->setCurrentIndex(std::max(0, ui_->planeCombo->findData(QString::fromStdString(h.plane))));
        ui_->distanceSpin->setValue(h.distance * 1e3);
        ui_->initialCombo->setCurrentIndex(std::max(0, ui_->initialCombo->findData(QString::fromStdString(h.initial))));
    }
    {
        const DiffractiveTwoImages& t = d.twoImages;
        ui_->twoConditionCombo->setCurrentIndex(std::max(0, ui_->twoConditionCombo->findData(QString::fromStdString(t.condition))));
        const std::string secondKind = t.picture.value("kind", std::string());
        ui_->secondPictureCombo->setCurrentIndex(std::max(
            0, ui_->secondPictureCombo->findData(secondKind == "text" ? QStringLiteral("text")
                                                                      : QString::fromStdString(t.picture.value("name", std::string("star"))))));
        if (secondKind == "text")
            ui_->secondTextEdit->setText(QString::fromStdString(t.picture.value("text", std::string())));
        ui_->twoAngleSpin->setValue(t.angle / kDegree);
        ui_->secondWavelengthSpin->setValue(t.wavelength * 1e9);
        ui_->secondDistanceSpin->setValue(t.distance * 1e3);
        const DiffractiveColour& c = d.colour;
        ui_->colourKindCombo->setCurrentIndex(std::max(0, ui_->colourKindCombo->findData(QString::fromStdString(c.kind))));
        // A grating's coating is a metal; a film is a transparent layer.
        ui_->coatingCombo->clear();
        for (const auto& m : resonant::optics::referenceOpticalMaterials())
            if ((c.kind == "grating" && m.category == "metal") ||
                (c.kind == "thin-film" && (m.category == "liquid" || m.category == "polymer" || m.category == "glass")))
                ui_->coatingCombo->addItem(QString::fromStdString(m.name), QString::fromStdString(m.id));
        ui_->coatingCombo->setCurrentIndex(std::max(0, ui_->coatingCombo->findData(QString::fromStdString(c.coating))));
        ui_->colourPeriodSpin->setValue(c.period * 1e6);
        ui_->colourOrientationSpin->setValue(c.orientation / kDegree);
        ui_->colourProfileCombo->setCurrentIndex(std::max(0, ui_->colourProfileCombo->findData(QString::fromStdString(c.profile))));
        ui_->colourDepthSpin->setValue(c.depth * 1e9);
        ui_->illuminantCombo->setCurrentIndex(std::max(0, ui_->illuminantCombo->findData(QString::fromStdString(c.illuminant))));
        ui_->lightAngleSpin->setValue(c.lightAngle / kDegree);
        ui_->viewAngleSpin->setValue(c.viewAngle / kDegree);
        ui_->sourceSizeSpin->setValue(c.sourceSize / kDegree);
    }
    if (d.customStructure) {
        ui_->primitiveCombo->setCurrentIndex(std::max(0, ui_->primitiveCombo->findData(QString::fromStdString(d.structure.primitive))));
        ui_->periodSpin->setValue(d.structure.period * 1e6);
        if (d.structure.spokes > 0)
            ui_->spokesSpin->setValue(d.structure.spokes);
    }
    for (int i = 0; i < ui_->processList->count(); ++i)
        if (ui_->processList->item(i)->data(Qt::UserRole).toString().toStdString() == d.process)
            ui_->processList->setCurrentRow(i);
    loading_ = false;

    // The conditions the goal needs, and nothing else.
    const std::string& goal = d.goal;
    const bool custom = d.customStructure || goal == "custom";
    const bool radial = custom && ui_->primitiveCombo->currentData().toString() == QStringLiteral("radial-grating");
    const bool vortex = goal == "vortex", shaper = goal == "beam-shape";
    const bool cgh = goal == "hologram";
    const bool two = isTwoImagesGoal(goal), colour = isColourGoal(goal), grating = colour && d.colour.kind == "grating";
    const std::string twoKind = d.twoImages.condition;
    // The two-images goal shares the hologram's picture controls for its first picture.
    const bool holo = isHologramGoal(goal) || two;
    const bool phaseOnly = !holo || d.hologram.encoding == "phase";
    const bool lens = goal == "focus" || vortex || shaper || (holo && d.hologram.plane == "lens");
    const QString picture = ui_->pictureCombo->currentData().toString();
    const bool secondText = ui_->secondPictureCombo->currentData().toString() == QStringLiteral("text");
    const std::vector<std::pair<QWidget*, bool>> shown = {
        {ui_->twoConditionLabel, two},                         {ui_->twoConditionCombo, two},
        {ui_->secondPictureLabel, two},                        {ui_->secondPictureCombo, two},
        {ui_->secondTextLabel, two && secondText},             {ui_->secondTextEdit, two && secondText},
        {ui_->twoAngleLabel, two && twoKind == "angle"},       {ui_->twoAngleSpin, two && twoKind == "angle"},
        {ui_->secondWavelengthLabel, two && twoKind == "wavelength"},
        {ui_->secondWavelengthSpin, two && twoKind == "wavelength"},
        {ui_->secondDistanceLabel, two && twoKind == "distance"},
        {ui_->secondDistanceSpin, two && twoKind == "distance"},
        {ui_->colourKindLabel, colour},                        {ui_->colourKindCombo, colour},
        {ui_->colourPeriodLabel, grating},                     {ui_->colourPeriodSpin, grating},
        {ui_->colourOrientationLabel, grating},                {ui_->colourOrientationSpin, grating},
        {ui_->colourProfileLabel, grating},                    {ui_->colourProfileCombo, grating},
        {ui_->colourDepthLabel, colour},                       {ui_->colourDepthSpin, colour},
        {ui_->coatingLabel, colour && (!grating || d.mode == "reflection")},
        {ui_->coatingCombo, colour && (!grating || d.mode == "reflection")},
        {ui_->illuminantLabel, colour},                        {ui_->illuminantCombo, colour},
        {ui_->lightAngleLabel, colour},                        {ui_->lightAngleSpin, colour},
        {ui_->viewAngleLabel, colour},                         {ui_->viewAngleSpin, colour},
        {ui_->sourceSizeLabel, colour},                        {ui_->sourceSizeSpin, colour},
        {ui_->apertureLabel, !colour},                         {ui_->apertureSpin, !colour},
        {ui_->lightPresetLabel, !colour},                      {ui_->lightPresetCombo, !colour},
        {ui_->wavelengthLabel, !colour},                       {ui_->wavelengthSpin, !colour},
        {ui_->beamLabel, !colour},                             {ui_->beamCombo, !colour},
        {ui_->incidenceLabel, !colour && !two},                {ui_->incidenceSpin, !colour && !two},
        {ui_->deflectionLabel, goal == "grating" && !custom},  {ui_->deflectionSpin, goal == "grating" && !custom},
        {ui_->focalLabel, lens},                               {ui_->focalSpin, lens},
        {ui_->chargeLabel, vortex},                            {ui_->chargeSpin, vortex},
        {ui_->shapeLabel, shaper},                             {ui_->shapeCombo, shaper},
        {ui_->shapeSizeLabel, shaper},                         {ui_->shapeSizeSpin, shaper},
        {ui_->shapeWidthLabel, shaper && kind != "top-hat"},   {ui_->shapeWidthSpin, shaper && kind != "top-hat"},
        {ui_->spotCountLabel, shaper && kind == "spots"},      {ui_->spotCountSpin, shaper && kind == "spots"},
        {ui_->algorithmLabel, shaper || (holo && phaseOnly && !two)},
        {ui_->algorithmCombo, shaper || (holo && phaseOnly && !two)},
        {ui_->samplesLabel, shaper || holo},                   {ui_->samplesCombo, shaper || holo},
        {ui_->pictureLabel, holo},                             {ui_->pictureCombo, holo},
        {ui_->pictureTextLabel, holo && picture == QStringLiteral("text")},
        {ui_->pictureTextEdit, holo && picture == QStringLiteral("text")},
        {ui_->pictureFileLabel, holo && picture == QStringLiteral("file")},
        {ui_->pictureFileRow, holo && picture == QStringLiteral("file")},
        {ui_->pictureSizeLabel, holo},                         {ui_->pictureSizeRow, holo},
        {ui_->picturePositionLabel, holo && !two},             {ui_->picturePositionRow, holo && !two},
        {ui_->encodingLabel, cgh},                             {ui_->encodingCombo, cgh},
        {ui_->planeLabel, cgh},                                {ui_->planeCombo, cgh},
        {ui_->distanceLabel, (cgh || two) && d.hologram.plane == "fresnel"},
        {ui_->distanceSpin, (cgh || two) && d.hologram.plane == "fresnel"},
        {ui_->initialLabel, holo && phaseOnly && !two},        {ui_->initialCombo, holo && phaseOnly && !two},
        {ui_->beamsLabel, goal == "split"},                    {ui_->beamsSpin, goal == "split"},
        {ui_->separationLabel, goal == "split"},               {ui_->separationSpin, goal == "split"},
        {ui_->primitiveLabel, custom},                         {ui_->primitiveCombo, custom},
        {ui_->periodLabel, custom && !radial},                 {ui_->periodSpin, custom && !radial},
        {ui_->spokesLabel, radial},                            {ui_->spokesSpin, radial},
        {ui_->waistLabel, d.beam == "gaussian" && !colour},    {ui_->waistSpin, d.beam == "gaussian" && !colour},
        {ui_->materialLabel, d.mode == "transmission" && !(colour && !grating)},
        {ui_->materialCombo, d.mode == "transmission" && !(colour && !grating)},
        {ui_->levelsLabel, !custom && phaseOnly && !colour},   {ui_->levelsCombo, !custom && phaseOnly && !colour},
    };
    for (const auto& [w, on] : shown)
        w->setVisible(on);
    ui_->focalLabel->setText(goal == "focus" ? tr("Focal length") : tr("Lens focal length"));
    ui_->pictureLabel->setText(two ? tr("First picture") : tr("Picture"));
    ui_->distanceLabel->setText(two ? tr("First plane") : tr("Distance"));
    ui_->colourDepthLabel->setText(grating ? tr("Relief depth") : tr("Film thickness"));
    ui_->coatingLabel->setText(grating ? tr("Coating") : tr("Film material"));
    if (lightIntro_.isEmpty())
        lightIntro_ = ui_->lightIntro->text();
    ui_->lightIntro->setText(colour ? tr("Colour comes from broadband light: the light, its angle and its size are chosen with the "
                                         "conditions, and the colour is computed over the whole visible spectrum.")
                                    : lightIntro_);
    ui_->samplesLabel->setText(holo ? tr("Hologram cells") : tr("Element cells"));
    ui_->shapeSizeLabel->setText(kind == "ring"        ? tr("Ring radius")
                                 : kind == "top-hat"   ? tr("Disc radius")
                                 : kind == "rectangle" ? tr("Width")
                                 : kind == "line"      ? tr("Length")
                                                       : tr("Spacing of the spots"));
    ui_->shapeWidthLabel->setText(kind == "rectangle" ? tr("Height") : kind == "spots" ? tr("Spot diameter") : tr("Width of the line"));
    if (kind == "ring")
        ui_->shapeWidthLabel->setText(tr("Width of the ring"));
    ui_->conditionsIntro->setText(goal == "grating"  ? tr("Where should the light go? The grating sends it into its first order at this angle.")
                                  : goal == "focus" ? tr("Where should the light focus? A flat lens of rings brings it to a point at this distance.")
                                  : goal == "split" ? tr("Into how many beams, and how far apart? The beams come out with equal power.")
                                  : vortex          ? tr("How many turns should the light's phase make around the axis? A lens after the "
                                                         "plate shows the vortex as a ring with a dark core.")
                                  : shaper          ? tr("What shape should the light take? It is made in the focal plane of a lens after "
                                                         "the element; the sizes are measured there.")
                                  : goal == "image" ? tr("What picture should the light draw? A laser through the element draws it in the "
                                                         "focal plane of a lens (or on a distant wall); its size and place are shares of "
                                                         "that window, %1 mm wide.")
                                                          .arg(hologramWindow(d) * 1e3, 0, 'g', 3)
                                  : two && twoKind == "angle"
                                      ? (twoImagesAngleRange(d).possible
                                             ? tr("Which two pictures? One element shows the first with the light from one side and the "
                                                  "second with the light from the other: the angle between the lights must lie between "
                                                  "%1° and %2° for this element.")
                                                   .arg(twoImagesAngleRange(d).minimum / kDegree, 0, 'f', 2)
                                                   .arg(twoImagesAngleRange(d).maximum / kDegree, 0, 'f', 2)
                                             : tr("Which two pictures? These pictures are too large for two angles on this element: make "
                                                  "them smaller or use more cells."))
                                  : two && twoKind == "wavelength"
                                      ? tr("Which two pictures? One element shows the first in the design wavelength's light and the "
                                           "second in the other colour: its relief is several waves deep, so that each colour sees its own "
                                           "phase.")
                                  : two ? tr("Which two pictures? Without a lens, one element forms the first picture in one plane and the "
                                             "second in a farther plane: each is blurred in the other's plane.")
                                  : colour && grating
                                      ? tr("What colour, from where? A grating sends each colour its own way: the colour seen depends on "
                                           "where the light comes from and where you look from.")
                                  : colour ? tr("What colour? A thin film reflects the colours its two faces reinforce: the colour changes "
                                                "with the film's thickness and the viewing angle.")
                                  : cgh             ? tr("What picture, and where? The hologram forms it in a lens's focal plane or at a "
                                                         "distance without a lens; its size and place are shares of that window, %1 mm "
                                                         "wide.")
                                                          .arg(hologramWindow(d) * 1e3, 0, 'g', 3)
                                                    : tr("Choose a structure and its period; LumaForge calculates what it does."));
    showStructure();
    refreshStepList();
}

void DiffractiveWorkspace::applyControls()
{
    if (loading_)
        return;
    DiffractiveDesign d = design_;
    d.wavelength = ui_->wavelengthSpin->value() * 1e-9;
    d.beam = ui_->beamCombo->currentData().toString().toStdString();
    d.beamWaist = ui_->waistSpin->value() * 1e-3;
    d.incidence = ui_->incidenceSpin->value() * kDegree;
    d.deflection = ui_->deflectionSpin->value() * kDegree;
    d.focalLength = ui_->focalSpin->value() * 1e-3;
    d.beams = ui_->beamsSpin->value();
    d.separation = ui_->separationSpin->value() * kDegree;
    d.aperture = ui_->apertureSpin->value() * 1e-3;
    d.mode = ui_->modeCombo->currentData().toString().toStdString();
    d.material = ui_->materialCombo->currentData().toString().toStdString();
    d.levels = ui_->levelsCombo->currentData().toInt();
    d.environmentIndex = ui_->environmentSpin->value();
    d.charge = ui_->chargeSpin->value();
    if (d.goal == "beam-shape") {
        d.algorithm = ui_->algorithmCombo->currentData().toString().toStdString();
        d.samples = ui_->samplesCombo->currentData().toInt();
        const std::string kind = ui_->shapeCombo->currentData().toString().toStdString();
        if (kind != d.shape.kind) {
            // Another shape starts at a size the focal plane holds.
            d.shape = fittedBeamShape(d, kind);
        } else {
            // The two sizes mean what the shape makes of them (the others keep their values).
            const double size = ui_->shapeSizeSpin->value() * 1e-3, width = ui_->shapeWidthSpin->value() * 1e-3;
            if (d.shape.kind == "rectangle") {
                d.shape.width = size;
                d.shape.height = width;
            } else {
                (d.shape.kind == "line" ? d.shape.length : d.shape.kind == "spots" ? d.shape.spacing : d.shape.radius) = size;
                d.shape.thickness = width;
            }
            d.shape.count = static_cast<std::size_t>(ui_->spotCountSpin->value());
        }
    }
    if (isHologramGoal(d.goal)) {
        DiffractiveHologram& h = d.hologram;
        d.algorithm = ui_->algorithmCombo->currentData().toString().toStdString();
        d.samples = ui_->samplesCombo->currentData().toInt();
        const QString picture = ui_->pictureCombo->currentData().toString();
        const std::string kind = h.picture.value("kind", std::string());
        if (picture == QStringLiteral("file") && (kind == "text" || kind == "builtin")) {
            // The image comes with its file (setPictureFile): until then the design keeps its picture.
            ui_->pictureFileLabel->setVisible(true);
            ui_->pictureFileRow->setVisible(true);
            ui_->conditionsError->setText(tr("Choose an image file for the picture."));
            ui_->conditionsError->setVisible(true);
            return;
        }
        h.width = ui_->pictureWidthSpin->value() / 100.0;
        h.height = ui_->pictureHeightSpin->value() / 100.0;
        if (picture == QStringLiteral("text")) {
            if (kind != "text")
                h.height = std::min(h.height, h.width / 3.0);  // from a picture to a message: a strip of text
            const QString text = ui_->pictureTextEdit->text().trimmed();
            h.picture = {{"kind", "text"}, {"text", text.isEmpty() ? std::string("LUMA") : text.toStdString()}, {"weight", "bold"}};
        } else if (picture != QStringLiteral("file")) {
            if (kind == "text")
                h.height = h.width;  // from a message back to a square picture
            h.picture = {{"kind", "builtin"}, {"name", picture.toStdString()}};
        }
        h.centreX = ui_->pictureXSpin->value() / 100.0;
        h.centreY = ui_->pictureYSpin->value() / 100.0;
        const std::string encoding = d.goal == "image" ? std::string("phase") : ui_->encodingCombo->currentData().toString().toStdString();
        if (encoding == "amplitude" && h.encoding != "amplitude") {
            // A mask's picture goes into one quadrant, clear of its twin and of the halo on the axis.
            h.width = std::min(h.width, 0.14);
            h.height = std::min(h.height, 0.14);
            h.centreX = h.centreY = 0.24;
        }
        h.encoding = encoding;
        const std::string plane = d.goal == "image" ? std::string("lens") : ui_->planeCombo->currentData().toString().toStdString();
        const bool toFresnel = plane == "fresnel" && h.plane != "fresnel";
        h.plane = plane;
        h.distance = ui_->distanceSpin->value() * 1e-3;
        h.initial = ui_->initialCombo->currentData().toString().toStdString();
        if (toFresnel) {
            // A picture at a distance starts where its cells can form it: the nearest distance,
            // rounded up to the next 10 cm.
            const double nearest = hologramNearestDistance(d);
            if (std::isfinite(nearest) && h.distance < nearest)
                h.distance = std::min(100.0, std::ceil(nearest * 10.0 + 1e-9) / 10.0);
        }
    }
    if (isTwoImagesGoal(d.goal)) {
        DiffractiveHologram& h = d.hologram;
        DiffractiveTwoImages& t = d.twoImages;
        d.samples = ui_->samplesCombo->currentData().toInt();
        const QString first = ui_->pictureCombo->currentData().toString();
        if (first == QStringLiteral("text")) {
            const QString text = ui_->pictureTextEdit->text().trimmed();
            h.picture = {{"kind", "text"}, {"text", text.isEmpty() ? std::string("A") : text.toStdString()}, {"weight", "bold"}};
        } else if (first != QStringLiteral("file")) {
            h.picture = {{"kind", "builtin"}, {"name", first.toStdString()}};
        }
        h.width = ui_->pictureWidthSpin->value() / 100.0;
        h.height = ui_->pictureHeightSpin->value() / 100.0;
        const QString second = ui_->secondPictureCombo->currentData().toString();
        if (second == QStringLiteral("text")) {
            const QString text = ui_->secondTextEdit->text().trimmed();
            t.picture = {{"kind", "text"}, {"text", text.isEmpty() ? std::string("B") : text.toStdString()}, {"weight", "bold"}};
        } else {
            t.picture = {{"kind", "builtin"}, {"name", second.toStdString()}};
        }
        const std::string condition = ui_->twoConditionCombo->currentData().toString().toStdString();
        if (condition != t.condition) {
            // Two planes have no lens; the other conditions picture in a lens's focal plane.
            h.plane = condition == "distance" ? "fresnel" : "lens";
            if (condition == "distance") {
                h.distance = 0.1;
                t.distance = 0.2;
            }
        } else {
            h.distance = ui_->distanceSpin->value() * 1e-3;
            t.distance = ui_->secondDistanceSpin->value() * 1e-3;
        }
        t.condition = condition;
        t.angle = ui_->twoAngleSpin->value() * kDegree;
        t.wavelength = ui_->secondWavelengthSpin->value() * 1e-9;
    }
    if (isColourGoal(d.goal)) {
        DiffractiveColour& c = d.colour;
        const std::string kind = ui_->colourKindCombo->currentData().toString().toStdString();
        if (kind != c.kind) {
            // A film starts as a soap film 350 nm thick; a grating as the default foil.
            const DiffractiveColour base = defaultColourDesign().colour;
            c = base;
            c.kind = kind;
            if (kind == "thin-film") {
                c.coating = "water";
                c.depth = 350e-9;
            }
        } else {
            c.period = ui_->colourPeriodSpin->value() * 1e-6;
            c.orientation = ui_->colourOrientationSpin->value() * kDegree;
            c.profile = ui_->colourProfileCombo->currentData().toString().toStdString();
            c.depth = ui_->colourDepthSpin->value() * 1e-9;
            if (ui_->coatingCombo->count() > 0)
                c.coating = ui_->coatingCombo->currentData().toString().toStdString();
            c.illuminant = ui_->illuminantCombo->currentData().toString().toStdString();
            c.lightAngle = ui_->lightAngleSpin->value() * kDegree;
            c.viewAngle = ui_->viewAngleSpin->value() * kDegree;
            c.sourceSize = ui_->sourceSizeSpin->value() * kDegree;
        }
    }
    d.customStructure = d.goal == "custom";
    if (d.customStructure) {
        resonant::optics::DiffractiveStructure s;
        s.primitive = ui_->primitiveCombo->currentData().toString().toStdString();
        s.period = ui_->periodSpin->value() * 1e-6;
        s.period2 = s.period;
        s.spokes = ui_->spokesSpin->value();
        s.designWavelength = d.wavelength;
        s.phaseDepth = s.primitive == "blazed-grating" ? 2.0 * 3.14159265358979323846 : 3.14159265358979323846;
        s.profile = s.primitive == "blazed-grating" ? "blazed" : "binary";
        d.structure = s;
    }
    if (const resonant::Status ok = validateDiffractiveDesign(d); !ok) {
        ui_->conditionsError->setText(tr("Not applied: %1.").arg(QString::fromStdString(ok.message())));
        ui_->conditionsError->setVisible(true);
        return;
    }
    // A beam shaper's phase is computed when the design is calculated (step 5), in the background:
    // until then the design keeps its last phase, marked as designed for another problem.
    auto designed = d.goal == "beam-shape" || isHologramGoal(d.goal) || isTwoImagesGoal(d.goal) ? resonant::Result<DiffractiveDesign>(d)
                                                                                                 : withRecommendedStructure(d);
    if (!designed) {
        ui_->conditionsError->setText(tr("Not applied: %1.").arg(QString::fromStdString(designed.message())));
        ui_->conditionsError->setVisible(true);
        return;
    }
    ui_->conditionsError->clear();
    ui_->conditionsError->setVisible(false);
    const bool changed = designed.value().toJson() != design_.toJson();
    design_ = designed.take();
    if (!changed)
        return;
    store();
    invalidate(tr("The design changed: calculate it again."));
    showDesign();
}

void DiffractiveWorkspace::store()
{
    controller_->call("diffractive.set", {{"design", design_.toJson()}});
    ui_->titleLabel->setText(controller_->displayName());
}

void DiffractiveWorkspace::showStructure()
{
    auto rec = recommendStructure(design_);
    if (!rec) {
        ui_->structureTitle->setText(tr("No structure"));
        ui_->structureReason->setText(QString::fromStdString(rec.message()));
        ui_->structureEfficiency->clear();
        ui_->structureNotes->clear();
        return;
    }
    const StructureRecommendation& r = rec.value();
    ui_->structureTitle->setText(design_.customStructure ? tr("Your structure: %1").arg(QString::fromStdString(r.title))
                                                         : tr("Recommended: %1").arg(QString::fromStdString(r.title)));
    ui_->structureReason->setText(QString::fromStdString(r.reason));
    ui_->structureEfficiency->setText(r.expectedEfficiency > 0.0
                                          ? tr("Scalar theory expects %1 of the light where the goal wants it; step 5 calculates it.")
                                                .arg(percent(r.expectedEfficiency))
                                          : tr("Step 5 calculates where the light goes."));
    ui_->structureNotes->setText(bullets(r.notes) +
                                 tr("<p>%1</p>").arg(esc(resonant::optics::structurePrimitiveSummary(r.structure.primitive))));
}

void DiffractiveWorkspace::invalidate(const QString& why)
{
    simulation_.reset();
    assessment_.reset();
    clearGrid(ui_->simulateViewsGrid);
    clearGrid(ui_->feasibilityViewsGrid);
    clearGrid(ui_->reliefGrid);
    views_.clear();
    ui_->simulateSummary->setText(why.isEmpty() ? tr("Not calculated yet.") : why.toHtmlEscaped());
    ui_->simulateStatus->clear();
    ui_->ordersTable->setRowCount(0);
    ui_->ordersTable->setVisible(false);
    ui_->modelLabel->clear();
    ui_->modelToggle->setVisible(false);
    ui_->modelLabel->setVisible(false);
    ui_->classificationLabel->setText(design_.process.empty() ? tr("Choose a process in step 6 first.") : tr("Not assessed yet."));
    ui_->degradationLabel->clear();
    ui_->checksTable->setRowCount(0);
    ui_->checksTable->setVisible(false);
    ui_->alternativesLabel->clear();
    ui_->feasibilityStatus->clear();
    ui_->assessButton->setEnabled(!design_.process.empty() && !assessTask_->running());
    ui_->inspectionLabel->clear();
    ui_->exportedLabel->clear();
    refreshStepList();
}

bool DiffractiveWorkspace::calculate()
{
    if (!controller_->hasProject()) {
        lastError_ = tr("no design is open");
        return false;
    }
    if (simulateTask_->running()) {
        lastError_ = tr("a calculation is already running");
        return false;
    }
    lastError_.clear();
    fullPending_ = true;
    startCalculation(true);
    return true;
}

void DiffractiveWorkspace::startCalculation(bool preview)
{
    simulateResult_ = std::make_shared<std::optional<resonant::Result<DiffractiveSimulation>>>();
    auto result = simulateResult_;
    const DiffractiveDesign design = design_;
    ui_->calculateButton->setEnabled(false);
    ui_->simulateProgress->setVisible(true);
    if (design.goal == "beam-shape")
        ui_->simulateStatus->setText(preview ? tr("Designing a quick preview of the phase, then propagating it independently...")
                                             : tr("Preview shown; designing the element on all its cells..."));
    else if (isHologramGoal(design.goal))
        ui_->simulateStatus->setText(preview ? tr("Computing a quick preview of the hologram, then reconstructing it independently...")
                                             : tr("Preview shown; computing the hologram on all its cells and its sensitivities..."));
    else if (isTwoImagesGoal(design.goal))
        ui_->simulateStatus->setText(preview ? tr("Designing a quick preview for both conditions, then propagating it under each...")
                                             : tr("Preview shown; designing for both conditions, and each picture alone for comparison..."));
    else if (isColourGoal(design.goal))
        ui_->simulateStatus->setText(tr("Integrating the colour over the visible spectrum at each angle..."));
    else
        ui_->simulateStatus->setText(preview ? tr("Calculating a quick preview with the wave optics engine...")
                                             : tr("Preview shown; calculating on the full grid..."));
    simulateTask_->start(tr("Diffractive simulation"), [result, design, preview](resonant::compute::ThreadPool* pool) {
        *result = simulateDiffractive(design, preview, pool);
        return **result ? std::string() : (*result)->message();
    });
}

bool DiffractiveWorkspace::calculating() const
{
    return simulateTask_->running() || fullPending_;
}

bool DiffractiveWorkspace::waitForCalculation(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (calculating() && timer.elapsed() < milliseconds)
        simulateTask_->wait(std::max<int>(1, milliseconds - static_cast<int>(timer.elapsed())));
    return !calculating();
}

void DiffractiveWorkspace::showSimulation()
{
    if (!simulation_)
        return;
    const DiffractiveSimulation& s = *simulation_;
    clearGrid(ui_->simulateViewsGrid);
    views_.clear();
    QString summary = QStringLiteral("<b>%1</b>").arg(esc(s.summary));
    // The summary gives the figure of merit and its reference; for a focus, say what it measures.
    if (s.layout == "aperture" && s.focalLength > 0.0)
        summary += tr("<br>The figure: the %1.").arg(esc(s.figureName));
    if (s.layout == "aperture" && s.focalLength > 0.0)
        summary += tr("<br>Focus found at %1 mm; the spot's radius %2 µm (diffraction limit %3 µm).")
                       .arg(s.focalLength * 1e3, 0, 'f', 2)
                       .arg(s.spotRadius * 1e6, 0, 'f', 2)
                       .arg(s.airyRadius * 1e6, 0, 'f', 2);
    if (s.uniformity >= 0.0)
        summary += tr("<br>Uniformity of the beams (weakest over strongest): %1.").arg(s.uniformity, 0, 'f', 3);
    summary += s.preview ? tr("<br><i>Preview on a coarser grid (%1 × %2 samples); the full calculation follows.</i>").arg(s.nx).arg(s.ny)
                         : tr("<br>%1 × %2 samples at %3 µm, computed in %4 s.")
                               .arg(s.nx)
                               .arg(s.ny)
                               .arg(s.pitch * 1e6, 0, 'g', 3)
                               .arg(s.seconds, 0, 'f', 2);
    if (!s.results.empty())
        summary += bullets(s.results);
    ui_->simulateSummary->setText(summary);
    ui_->simulateStatus->setText(s.preview ? tr("Preview shown; calculating on the full grid...") : tr("Calculated."));
    int row = 0, column = 0;
    for (const DemoView& v : s.views)
        views_.push_back(addView(ui_->simulateViewsGrid, v, row, column));
    // The orders: the strongest first, at most twelve.
    std::vector<DiffractiveOrder> orders;
    for (const DiffractiveOrder& o : s.orders)
        if (o.propagating)
            orders.push_back(o);
    std::sort(orders.begin(), orders.end(), [](const DiffractiveOrder& a, const DiffractiveOrder& b) { return a.efficiency > b.efficiency; });
    if (orders.size() > 12)
        orders.resize(12);
    ui_->ordersTable->setRowCount(static_cast<int>(orders.size()));
    const bool twoD = std::any_of(orders.begin(), orders.end(), [](const DiffractiveOrder& o) { return o.my != 0; });
    for (std::size_t k = 0; k < orders.size(); ++k) {
        const DiffractiveOrder& o = orders[k];
        const int i = static_cast<int>(k);
        ui_->ordersTable->setItem(i, 0, cell(twoD ? QStringLiteral("(%1, %2)").arg(o.mx).arg(o.my) : QString::number(o.mx)));
        ui_->ordersTable->setItem(i, 1, cell(twoD ? QStringLiteral("%1°, %2°").arg(o.angleX / kDegree, 0, 'f', 2).arg(o.angleY / kDegree, 0, 'f', 2)
                                                  : QStringLiteral("%1°").arg(o.angleX / kDegree, 0, 'f', 2)));
        ui_->ordersTable->setItem(i, 2, cell(percent(o.efficiency)));
        ui_->ordersTable->setItem(i, 3, cell(o.reference >= 0.0 ? percent(o.reference) : tr("no closed form")));
    }
    ui_->ordersTable->setVisible(!orders.empty());
    std::vector<std::string> model = s.statements;
    model.insert(model.end(), s.limitations.begin(), s.limitations.end());
    ui_->modelLabel->setText(bullets(model));
    ui_->modelToggle->setVisible(true);
    ui_->modelLabel->setVisible(model_->isExpanded());
}

bool DiffractiveWorkspace::selectProcess(const QString& id)
{
    const auto& library = fab::genericProcessProfiles();
    if (!fab::findProcessProfile(library, id.toStdString())) {
        lastError_ = tr("no process '%1'").arg(id);
        return false;
    }
    for (int i = 0; i < ui_->processList->count(); ++i)
        if (ui_->processList->item(i)->data(Qt::UserRole).toString() == id && ui_->processList->currentRow() != i) {
            QSignalBlocker block(ui_->processList);
            ui_->processList->setCurrentRow(i);
        }
    if (design_.process != id.toStdString()) {
        design_.process = id.toStdString();
        store();
        assessment_.reset();
        clearGrid(ui_->feasibilityViewsGrid);
        ui_->classificationLabel->setText(tr("Not assessed yet."));
        ui_->degradationLabel->clear();
        ui_->checksTable->setRowCount(0);
        ui_->checksTable->setVisible(false);
        ui_->alternativesLabel->clear();
    }
    ui_->assessButton->setEnabled(!assessTask_->running());
    showProcess();
    refreshStepList();
    return true;
}

void DiffractiveWorkspace::showProcess()
{
    const fab::ProcessProfile* p = fab::findProcessProfile(fab::genericProcessProfiles(), design_.process);
    if (!p) {
        ui_->processDetails->setText(tr("Choose the process the surface would be made with."));
        return;
    }
    QString html = QStringLiteral("<b>%1</b><br>%2<table cellspacing=\"4\">").arg(esc(p->name), esc(p->description));
    auto row = [&html](const QString& label, const QString& value) {
        html += QStringLiteral("<tr><td>%1</td><td>%2</td></tr>").arg(label, value.toHtmlEscaped());
    };
    row(tr("Smallest feature"), limitText(p->minFeature, 1e6, "µm"));
    row(tr("Smallest gap"), limitText(p->minGap, 1e6, "µm"));
    row(tr("Deepest relief"), limitText(p->maxDepth, 1e6, "µm"));
    row(tr("Depth resolution"), limitText(p->depthStep, 1e6, "µm"));
    row(tr("Steepest wall"), limitText(p->maxSlope, 1.0 / kDegree, "°"));
    row(tr("Largest part"), limitText(p->workingArea, 1e3, "mm"));
    row(tr("Levels"), p->continuousRelief ? tr("continuous relief") : p->maxLevels > 0 ? tr("%1 in one process").arg(p->maxLevels) : tr("any"));
    QStringList materials;
    for (const std::string& m : p->materials)
        materials << QString::fromStdString(m);
    if (!materials.isEmpty())
        row(tr("Materials"), materials.join(QStringLiteral(", ")));
    html += QStringLiteral("</table>") + bullets(p->limitations);
    ui_->processDetails->setText(html);
}

bool DiffractiveWorkspace::assess()
{
    if (design_.process.empty()) {
        lastError_ = tr("choose a process first");
        return false;
    }
    if (assessTask_->running()) {
        lastError_ = tr("an assessment is already running");
        return false;
    }
    const fab::ProcessProfile* p = fab::findProcessProfile(fab::genericProcessProfiles(), design_.process);
    if (!p) {
        lastError_ = tr("no process '%1'").arg(QString::fromStdString(design_.process));
        return false;
    }
    lastError_.clear();
    assessResult_ = std::make_shared<std::optional<resonant::Result<FabricationAssessment>>>();
    auto result = assessResult_;
    const DiffractiveDesign design = design_;
    const fab::ProcessProfile process = *p;
    ui_->assessButton->setEnabled(false);
    ui_->feasibilityProgress->setVisible(true);
    ui_->feasibilityStatus->setText(tr("Checking the relief and simulating it as the process would make it..."));
    assessTask_->start(tr("Fabrication feasibility"), [result, design, process](resonant::compute::ThreadPool* pool) {
        *result = assessFabrication(design, process, fab::genericProcessProfiles(), false, pool);
        return **result ? std::string() : (*result)->message();
    });
    return true;
}

bool DiffractiveWorkspace::assessing() const
{
    return assessTask_->running();
}

bool DiffractiveWorkspace::waitForAssessment(int milliseconds)
{
    return assessTask_->wait(milliseconds);
}

void DiffractiveWorkspace::showAssessment()
{
    if (!assessment_)
        return;
    const FabricationAssessment& a = *assessment_;
    const fab::ProcessAssessment& pa = a.assessment;
    ui_->classificationLabel->setText(QStringLiteral("<b>%1</b><br>%2").arg(classificationTitle(pa.classification), esc(pa.summary)));
    QString name = QString::fromStdString(a.figureName);
    if (!name.isEmpty())
        name[0] = name[0].toUpper();
    QString degradation = tr("%1: <b>%2</b> for the ideal relief, <b>%3</b> as the process would make it (both computed by the same "
                             "model on the same grid).")
                              .arg(name.toHtmlEscaped(), percent(a.ideal), percent(a.made));
    degradation += a.changes.empty() ? QStringLiteral("<br>") : bullets(a.changes);
    degradation += QStringLiteral("<i>%1</i>").arg(esc(a.tile));
    ui_->degradationLabel->setText(degradation);
    clearGrid(ui_->feasibilityViewsGrid);
    int row = 0, column = 0;
    addView(ui_->feasibilityViewsGrid, a.idealRelief, row, column);
    addView(ui_->feasibilityViewsGrid, a.madeRelief, row, column);
    if (!a.madeChange.values.empty())
        addView(ui_->feasibilityViewsGrid, a.madeChange, row, column);  // the feasibility overlay (REQ-CHAT-20261206-029)
    ui_->checksTable->setRowCount(static_cast<int>(pa.checks.size()));
    for (std::size_t k = 0; k < pa.checks.size(); ++k) {
        const fab::FeasibilityCheck& c = pa.checks[k];
        const bool large = c.unit == "m" && std::max(c.required, c.limit) >= 1e-3;  // a part's size: in millimetres
        const double scale = c.unit == "m" ? (large ? 1e3 : 1e6) : c.unit == "rad" ? 1.0 / kDegree : 1.0;
        const QString unit = c.unit == "m"     ? (large ? QStringLiteral(" mm") : QStringLiteral(" µm"))
                             : c.unit == "rad" ? QStringLiteral("°")
                                               : QStringLiteral(" ") + QString::fromStdString(c.unit);
        const int i = static_cast<int>(k);
        ui_->checksTable->setItem(i, 0, cell(QString::fromStdString(c.label)));
        ui_->checksTable->setItem(i, 1, cell(QString::number(c.required * scale, 'g', 3) + unit));
        ui_->checksTable->setItem(i, 2, cell(c.limit > 0.0 ? QStringLiteral("%1%2 (%3)").arg(QString::number(c.limit * scale, 'g', 3), unit,
                                                                                            QString::fromStdString(c.basis))
                                                           : tr("unknown")));
        ui_->checksTable->setItem(i, 3, cell(c.result == "pass"                  ? tr("Within the limit")
                                             : c.result == "beyond-demonstrated" ? tr("Beyond the demonstrated")
                                             : c.result == "fail"                ? tr("Beyond the limit")
                                                                                 : tr("Unknown")));
        ui_->checksTable->setItem(i, 4, cell(QString::fromStdString(c.explanation)));
    }
    ui_->checksTable->setVisible(true);
    QStringList alternatives;
    for (const std::string& id : pa.alternatives)
        if (const fab::ProcessProfile* p = fab::findProcessProfile(fab::genericProcessProfiles(), id))
            alternatives << QString::fromStdString(p->name);
    ui_->alternativesLabel->setText(alternatives.isEmpty() ? QString()
                                                           : tr("Processes of the library that could make it: %1.").arg(alternatives.join(QStringLiteral("; "))));
    ui_->feasibilityStatus->setText(tr("Assessed against %1.").arg(QString::fromStdString(pa.processName)));
}

void DiffractiveWorkspace::showRelief()
{
    clearGrid(ui_->reliefGrid);
    auto relief = diffractiveRelief(design_, true);
    if (!relief) {
        ui_->inspectionLabel->setText(tr("No relief: %1").arg(esc(relief.message())));
        ui_->exportButton->setEnabled(false);
        return;
    }
    const fab::ReliefInspection in = fab::inspectRelief(relief.value());
    QString text = QStringLiteral("<b>%1</b>").arg(esc(in.summary));
    text += tr("<br>Depth %1 µm; %2; the narrowest feature %3 µm and gap %4 µm.")
                .arg(in.depth * 1e6, 0, 'g', 3)
                .arg(in.levelCount > 0 ? tr("%1 levels").arg(in.levelCount) : tr("a continuous relief"))
                .arg(in.smallestFeature * 1e6, 0, 'g', 3)
                .arg(in.smallestGap * 1e6, 0, 'g', 3);
    ui_->inspectionLabel->setText(text);
    int row = 0, column = 0;
    addView(ui_->reliefGrid, reliefView(relief.value(), "relief", "The relief (heights at the design wavelength)"), row, column);
    ui_->masksCheck->setEnabled(in.levelCount >= 2);
    ui_->exportButton->setEnabled(true);
}

QStringList DiffractiveWorkspace::exportGeometry(const QString& directory)
{
    json formats = json::array();
    if (ui_->pngCheck->isChecked())
        formats.push_back("png");
    if (ui_->csvCheck->isChecked())
        formats.push_back("csv");
    if (ui_->masksCheck->isChecked() && ui_->masksCheck->isEnabled())
        formats.push_back("masks");
    if (ui_->meshCheck->isChecked())
        formats.push_back("stl-binary");
    if (formats.empty()) {
        lastError_ = tr("choose at least one format");
        ui_->exportedLabel->setText(lastError_);
        return {};
    }
    QDir().mkpath(directory);
    const json r = controller_->call("diffractive.relief", {{"directory", directory.toStdString()}, {"formats", formats}});
    if (r.is_null()) {
        lastError_ = controller_->lastError();
        ui_->exportedLabel->setText(tr("Not written: %1").arg(lastError_));
        return {};
    }
    QStringList files;
    for (const json& f : r.value("files", json::array()))
        files << QString::fromStdString(f.get<std::string>());
    ui_->exportedLabel->setText(tr("Wrote %n file(s) to %1.", nullptr, static_cast<int>(files.size())).arg(QDir::toNativeSeparators(directory)));
    return files;
}

void DiffractiveWorkspace::chooseExport()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Write the fabrication geometry into"), QDir::homePath());
    if (!dir.isEmpty())
        exportGeometry(dir);
}

void DiffractiveWorkspace::showStep(int step)
{
    step = std::clamp(step, 0, static_cast<int>(StepCount) - 1);
    ui_->stepStack->setCurrentIndex(step);
    {
        QSignalBlocker block(ui_->stepList);
        ui_->stepList->setCurrentRow(step);
    }
    ui_->backButton->setEnabled(step > 0);
    ui_->nextButton->setEnabled(step + 1 < StepCount);
    ui_->nextButton->setText(step + 1 < StepCount ? tr("Next: %1").arg(tr(kStepTitles[step + 1])) : tr("Next"));
    if (step == Simulate && !simulation_ && !calculating() && controller_->hasProject())
        calculate();
    if (step == Process)
        showProcess();
    if (step == Geometry)
        showRelief();
}

int DiffractiveWorkspace::currentStep() const
{
    return ui_->stepStack->currentIndex();
}

bool DiffractiveWorkspace::setPictureFile(const QString& path)
{
    if (!isHologramGoal(design_.goal) && !isTwoImagesGoal(design_.goal)) {
        lastError_ = tr("only a picture, a hologram or two pictures on one surface take an image");
        return false;
    }
    auto picture = pictureFromImageFile(path.toStdString(), 160, false);
    if (!picture) {
        lastError_ = QString::fromStdString(picture.message());
        return false;
    }
    DiffractiveDesign d = design_;
    d.hologram.picture = picture.value();
    // The picture's own shape, at the larger of its present sides.
    const double nx = picture.value().at("nx").get<double>(), ny = picture.value().at("ny").get<double>();
    const double side = std::max(d.hologram.width, d.hologram.height);
    d.hologram.width = nx >= ny ? side : side * nx / ny;
    d.hologram.height = nx >= ny ? side * ny / nx : side;
    if (const resonant::Status ok = validateDiffractiveDesign(d); !ok) {
        lastError_ = QString::fromStdString(ok.message());
        return false;
    }
    design_ = d;
    store();
    invalidate(tr("The picture changed: calculate it again."));
    showDesign();
    ui_->conditionsError->clear();
    ui_->conditionsError->setVisible(false);
    return true;
}

bool DiffractiveWorkspace::setGoal(const QString& id)
{
    const DiffractiveGoal* g = findDiffractiveGoal(id.toStdString());
    if (!g || !g->available) {
        lastError_ = g ? tr("the goal '%1' arrives with phase %2").arg(QString::fromStdString(g->label)).arg(g->phase) : tr("no goal '%1'").arg(id);
        return false;
    }
    for (int i = 0; i < ui_->goalList->count(); ++i)
        if (ui_->goalList->item(i)->data(Qt::UserRole).toString() == id)
            ui_->goalList->setCurrentRow(i);
    return design_.goal == id.toStdString();
}

void DiffractiveWorkspace::refreshStepList()
{
    // A tick on the steps done: the structure chosen, calculated, a process chosen, assessed.
    const bool done[StepCount] = {true, true, true, true, simulation_ && !simulation_->preview, !design_.process.empty(), assessment_.has_value(),
                                  false};
    for (int i = 0; i < StepCount && i < ui_->stepList->count(); ++i) {
        QString text = QStringLiteral("%1   %2").arg(i + 1).arg(tr(kStepTitles[i]));
        if (i >= Simulate && done[i])
            text += QStringLiteral("   ✓");
        ui_->stepList->item(i)->setText(text);
    }
}

}  // namespace lumaforge
