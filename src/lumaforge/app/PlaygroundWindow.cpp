#include "PlaygroundWindow.h"

#include "ui_PlaygroundWindow.h"

#include "BackgroundTask.h"
#include "CollapsibleSection.h"
#include "DemoViewWidget.h"
#include "DiffractiveDesign.h"
#include "LumaTheme.h"
#include "OpticalSceneView.h"

#include "optics/OpticalMaterialData.h"

#include <QElapsedTimer>
#include <QLabel>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

namespace lumaforge {

using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDegree = kPi / 180.0;

QString esc(const std::string& text)
{
    return QString::fromStdString(text).toHtmlEscaped();
}

}  // namespace

PlaygroundWindow::PlaygroundWindow(QWidget* parent)
    : QWidget(parent, Qt::Window), ui_(std::make_unique<Ui::PlaygroundWindow>()), task_(new BackgroundTask(this)), debounce_(new QTimer(this))
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("playgroundWindow"));
    setLumaRole(ui_->titleLabel, "title");
    setLumaRole(ui_->subtitleLabel, "subtitle");
    setLumaRole(ui_->presetLabel, "section");
    setLumaRole(ui_->presetExplanation, "explain");
    setLumaRole(ui_->statusLabel, "caption");
    advanced_ = new CollapsibleSection(ui_->advancedToggle, ui_->advancedBody, tr("Advanced controls"), false, this);
    model_ = new CollapsibleSection(ui_->modelToggle, ui_->modelLabel, tr("The model and its limits"), false, this);
    // The structure's surface in 3D, kept across results (one graphics context), shown beside the
    // relief view when the result has one.
    surfacePanel_ = new QWidget(this);
    auto* surfaceLayout = new QVBoxLayout(surfacePanel_);
    surfaceLayout->setContentsMargins(0, 0, 0, 0);
    surface_ = new OpticalSceneView(surfacePanel_);
    surface_->setMinimumSize(260, 220);
    surface_->setAccessibleName(tr("The structure's surface in 3D"));
    surfaceLayout->addWidget(surface_, 1);
    surfaceCaption_ = new QLabel(surfacePanel_);
    surfaceCaption_->setWordWrap(true);
    setLumaRole(surfaceCaption_, "caption");
    surfaceLayout->addWidget(surfaceCaption_);
    surfacePanel_->hide();
    ui_->progressBar->setVisible(false);
    ui_->modelToggle->setVisible(false);
    ui_->modelLabel->setVisible(false);
    debounce_->setSingleShot(true);
    debounce_->setInterval(250);

    for (const PlaygroundPreset& p : playgroundPresets())
        ui_->presetCombo->addItem(QString::fromStdString(p.label), QString::fromStdString(p.id));
    ui_->presetCombo->addItem(tr("Your own settings"), QString());
    ui_->elementCombo->addItem(tr("Linear grating"), QStringLiteral("grating"));
    ui_->elementCombo->addItem(tr("Blazed grating"), QStringLiteral("blazed"));
    ui_->elementCombo->addItem(tr("Crossed grating"), QStringLiteral("crossed"));
    ui_->elementCombo->addItem(tr("Radial grating"), QStringLiteral("radial"));
    ui_->elementCombo->addItem(tr("Zone plate (a flat lens)"), QStringLiteral("zone-plate"));
    for (const auto& m : resonant::optics::referenceOpticalMaterials())
        if (m.category == "glass" || m.category == "polymer" || m.category == "crystal")
            ui_->materialCombo->addItem(QString::fromStdString(m.name), QString::fromStdString(m.id));
    ui_->coherenceCombo->addItem(tr("Coherent (a laser)"), QStringLiteral("coherent"));
    ui_->coherenceCombo->addItem(tr("Partially coherent: an LED, a lamp or the sun"), QStringLiteral("partial"));
    ui_->broadbandCombo->addItem(tr("A white LED"), QStringLiteral("white-led"));
    ui_->broadbandCombo->addItem(tr("Sunlight"), QStringLiteral("sunlight"));
    ui_->broadbandCombo->addItem(tr("A halogen lamp"), QStringLiteral("halogen-lamp"));
    ui_->hybridRadio->setToolTip(tr("The engine's rays and waves coupled: a grating's orders traced as rays (any light), or a laser's "
                                    "field through the structure returned as rays."));

    connect(ui_->presetCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (loading_ || index < 0)
            return;
        const QString id = ui_->presetCombo->itemData(index).toString();
        if (!id.isEmpty())
            applyPreset(id);
    });
    for (QDoubleSpinBox* s : {ui_->periodSpin, ui_->orientationSpin, ui_->focalSpin, ui_->phaseSpin, ui_->wavelengthSpin, ui_->incidenceSpin,
                              ui_->distanceSpin, ui_->observationSpin, ui_->designWavelengthSpin, ui_->apertureSpin, ui_->sourceSizeSpin})
        connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { readControls(); });
    for (QComboBox* c : {ui_->elementCombo, ui_->materialCombo, ui_->coherenceCombo, ui_->broadbandCombo})
        connect(c, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { readControls(); });
    for (QRadioButton* r : {ui_->waveRadio, ui_->geometricRadio, ui_->hybridRadio})
        connect(r, &QRadioButton::toggled, this, [this](bool on) {
            if (on)
                readControls();
        });
    connect(ui_->wavelengthSlider, &QSlider::valueChanged, this, [this](int nm) {
        if (!loading_)
            ui_->wavelengthSpin->setValue(nm);
    });
    connect(debounce_, &QTimer::timeout, this, [this] { recompute(); });
    connect(task_, &BackgroundTask::finished, this, &PlaygroundWindow::onFinished);

    const std::vector<PlaygroundPreset>& presets = playgroundPresets();
    if (!presets.empty())
        applyPreset(QString::fromStdString(presets.front().id));
    else
        setSettings(PlaygroundSettings{});
}

PlaygroundWindow::~PlaygroundWindow() = default;

bool PlaygroundWindow::applyPreset(const QString& id)
{
    for (const PlaygroundPreset& p : playgroundPresets())
        if (QString::fromStdString(p.id) == id) {
            {
                QSignalBlocker block(ui_->presetCombo);
                ui_->presetCombo->setCurrentIndex(ui_->presetCombo->findData(id));
            }
            ui_->presetExplanation->setText(QString::fromStdString(p.explanation));
            setSettings(p.settings);
            return true;
        }
    lastError_ = tr("no preset '%1'").arg(id);
    return false;
}

void PlaygroundWindow::setSettings(const PlaygroundSettings& settings)
{
    settings_ = settings;
    showSettings();
    ++generation_;
    recompute();
}

void PlaygroundWindow::showSettings()
{
    loading_ = true;
    const PlaygroundSettings& s = settings_;
    ui_->elementCombo->setCurrentIndex(std::max(0, ui_->elementCombo->findData(QString::fromStdString(s.element))));
    ui_->waveRadio->setChecked(s.optics == "wave");
    ui_->geometricRadio->setChecked(s.optics == "geometric");
    ui_->hybridRadio->setChecked(s.optics == "hybrid");
    ui_->periodSpin->setValue(s.period * 1e6);
    ui_->orientationSpin->setValue(s.orientation / kDegree);
    ui_->focalSpin->setValue(s.focalLength * 1e3);
    ui_->phaseSpin->setValue(s.phaseDepth / kPi);
    ui_->materialCombo->setCurrentIndex(std::max(0, ui_->materialCombo->findData(QString::fromStdString(s.material))));
    ui_->wavelengthSpin->setValue(s.wavelength * 1e9);
    ui_->wavelengthSlider->setValue(static_cast<int>(std::lround(s.wavelength * 1e9)));
    ui_->incidenceSpin->setValue(s.incidence / kDegree);
    ui_->coherenceCombo->setCurrentIndex(std::max(0, ui_->coherenceCombo->findData(s.coherence == "coherent" ? QStringLiteral("coherent")
                                                                                                             : QStringLiteral("partial"))));
    ui_->broadbandCombo->setCurrentIndex(std::max(0, ui_->broadbandCombo->findData(QString::fromStdString(s.light))));
    ui_->sourceSizeSpin->setValue(s.sourceSize / kDegree);
    ui_->distanceSpin->setValue(s.distance * 1e3);
    ui_->observationSpin->setValue(s.observation / kDegree);
    ui_->designWavelengthSpin->setValue(s.designWavelength * 1e9);
    ui_->apertureSpin->setValue(s.aperture * 1e3);
    loading_ = false;
    const bool lens = s.element == "zone-plate";
    const bool radial = s.element == "radial";
    for (QWidget* w : {static_cast<QWidget*>(ui_->periodLabel), static_cast<QWidget*>(ui_->periodSpin)})
        w->setVisible(!lens);
    for (QWidget* w : {static_cast<QWidget*>(ui_->orientationLabel), static_cast<QWidget*>(ui_->orientationSpin)})
        w->setVisible(!lens && !radial);
    for (QWidget* w : {static_cast<QWidget*>(ui_->focalLabel), static_cast<QWidget*>(ui_->focalSpin)})
        w->setVisible(lens);
    ui_->periodLabel->setText(radial ? tr("Period at the rim") : tr("Grating period"));
    // A broadband light replaces the laser's wavelength.
    const bool partial = s.coherence == "partial";
    for (QWidget* w : {static_cast<QWidget*>(ui_->broadbandLabel), static_cast<QWidget*>(ui_->broadbandCombo),
                       static_cast<QWidget*>(ui_->sourceSizeLabel), static_cast<QWidget*>(ui_->sourceSizeSpin)})
        w->setVisible(partial);
    for (QWidget* w : {static_cast<QWidget*>(ui_->wavelengthLabel), static_cast<QWidget*>(ui_->wavelengthSpin),
                       static_cast<QWidget*>(ui_->wavelengthSlider)})
        w->setVisible(!partial);
}

void PlaygroundWindow::readControls()
{
    if (loading_)
        return;
    PlaygroundSettings s = settings_;
    s.element = ui_->elementCombo->currentData().toString().toStdString();
    s.optics = ui_->geometricRadio->isChecked() ? "geometric" : ui_->hybridRadio->isChecked() ? "hybrid" : "wave";
    s.period = ui_->periodSpin->value() * 1e-6;
    s.orientation = ui_->orientationSpin->value() * kDegree;
    s.focalLength = ui_->focalSpin->value() * 1e-3;
    s.phaseDepth = ui_->phaseSpin->value() * kPi;
    s.material = ui_->materialCombo->currentData().toString().toStdString();
    s.wavelength = ui_->wavelengthSpin->value() * 1e-9;
    s.incidence = ui_->incidenceSpin->value() * kDegree;
    s.coherence = ui_->coherenceCombo->currentData().toString().toStdString();
    s.light = ui_->broadbandCombo->currentData().toString().toStdString();
    s.sourceSize = ui_->sourceSizeSpin->value() * kDegree;
    s.distance = ui_->distanceSpin->value() * 1e-3;
    s.observation = ui_->observationSpin->value() * kDegree;
    s.designWavelength = ui_->designWavelengthSpin->value() * 1e-9;
    s.aperture = ui_->apertureSpin->value() * 1e-3;
    {
        QSignalBlocker block(ui_->wavelengthSlider);
        ui_->wavelengthSlider->setValue(static_cast<int>(std::lround(s.wavelength * 1e9)));
    }
    if (s.toJson() == settings_.toJson())
        return;
    settings_ = s;
    {
        QSignalBlocker block(ui_->presetCombo);
        ui_->presetCombo->setCurrentIndex(ui_->presetCombo->count() - 1);
    }
    ui_->presetExplanation->clear();
    showSettings();
    ++generation_;
    fullShown_ = false;
    ui_->statusLabel->setText(tr("Changed; recomputing..."));
    debounce_->start();
}

void PlaygroundWindow::recompute()
{
    debounce_->stop();
    fullShown_ = false;
    if (task_->running())
        return;  // the running calculation's end starts the current settings' preview
    start(true);
}

void PlaygroundWindow::start(bool preview)
{
    pending_ = std::make_shared<std::optional<resonant::Result<PlaygroundResult>>>();
    auto result = pending_;
    const PlaygroundSettings settings = settings_;
    running_ = generation_;
    runningPreview_ = preview;
    ui_->progressBar->setVisible(true);
    ui_->statusLabel->setText(preview ? tr("Computing a quick preview...") : tr("Preview shown; computing the full calculation..."));
    task_->start(tr("Optical Playground"), [result, settings, preview](resonant::compute::ThreadPool* pool) {
        *result = computePlayground(settings, preview, pool);
        return **result ? std::string() : (*result)->message();
    });
}

void PlaygroundWindow::onFinished(bool ok, const QString& message)
{
    const bool current = running_ == generation_;
    if (!current) {
        start(true);  // the settings changed meanwhile
        return;
    }
    if (ok && pending_ && *pending_ && **pending_) {
        result_ = (*pending_)->value();
        lastError_.clear();
        showResult();
        if (runningPreview_) {
            start(false);
            return;
        }
        fullShown_ = true;
        ui_->progressBar->setVisible(false);
        ui_->statusLabel->setText(tr("Computed in %1 s.").arg(result_->seconds, 0, 'f', 2));
        return;
    }
    result_.reset();
    fullShown_ = true;  // nothing more follows for these settings
    lastError_ = ok ? tr("the calculation gave no result") : message;
    ui_->progressBar->setVisible(false);
    ui_->statusLabel->setText(tr("Not computed: %1").arg(lastError_));
    ui_->summaryLabel->setText(tr("<b>Not computed.</b> %1").arg(lastError_.toHtmlEscaped()));
    while (QLayoutItem* it = ui_->viewsGrid->takeAt(0)) {
        if (it->widget() != surfacePanel_)
            delete it->widget();
        delete it;
    }
    surfacePanel_->hide();
    views_.clear();
}

bool PlaygroundWindow::computing() const
{
    return task_->running() || debounce_->isActive() || !fullShown_;
}

bool PlaygroundWindow::waitForResult(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (computing() && timer.elapsed() < milliseconds) {
        if (debounce_->isActive())
            recompute();
        task_->wait(std::max<int>(1, milliseconds - static_cast<int>(timer.elapsed())));
    }
    return !computing();
}

void PlaygroundWindow::showResult()
{
    if (!result_)
        return;
    const PlaygroundResult& r = *result_;
    while (QLayoutItem* it = ui_->viewsGrid->takeAt(0)) {
        if (it->widget() != surfacePanel_)
            delete it->widget();
        delete it;
    }
    surfacePanel_->hide();
    views_.clear();
    // The summary gives the figure of merit and its reference; the model below says what it is.
    QString summary = QStringLiteral("<b>%1</b>").arg(esc(r.summary));
    if (r.values.contains("figure") && r.values["figure"].is_object())
        summary += tr("<br>The figure: the %1.").arg(esc(r.values["figure"].value("name", std::string())));
    if (r.preview)
        summary += tr("<br><i>Preview on a coarser grid; the full calculation follows.</i>");
    ui_->summaryLabel->setText(summary);
    int row = 0, column = 0;
    for (const DemoView& v : r.views) {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* view = new DemoViewWidget;
        view->setView(v);
        layout->addWidget(view, 1);
        auto* caption = new QLabel(tr("%1. Scale: %2.").arg(QString::fromStdString(v.method), QString::fromStdString(v.normalization)));
        caption->setWordWrap(true);
        setLumaRole(caption, "caption");
        layout->addWidget(caption);
        const bool wide = v.kind == "colour" || v.kind == "plot" || (v.kind == "map" && v.nx > 2 * v.ny);
        if (wide && column == 1) {
            ++row;
            column = 0;
        }
        ui_->viewsGrid->addWidget(panel, row, column, 1, wide ? 2 : 1);
        views_.push_back(view);
        if (wide || column == 1) {
            ++row;
            column = 0;
        } else {
            column = 1;
        }
        // The relief in 3D beside its map: the same heights, drawn as the fabrication library's solid.
        if (v.kind == "relief") {
            const resonant::fabrication::MicroRelief relief = reliefFromView(v);
            double used = 0.0;
            SceneDrawing drawing = reliefDrawing(relief, 0.0, &used);
            if (!drawing.meshes.empty()) {
                exaggeration_ = used;
                surface_->setDrawing(std::move(drawing), true);
                surfaceCaption_->setText(tr("The surface in 3D: the relief's heights drawn %1 times their size. Drag to turn it, scroll to "
                                            "zoom.")
                                             .arg(QString::number(used, 'g', 3)));
                ui_->viewsGrid->addWidget(surfacePanel_, row, column, 1, 1);
                surfacePanel_->show();
                if (column == 1) {
                    ++row;
                    column = 0;
                } else {
                    column = 1;
                }
            }
        }
    }
    QString model;
    for (const std::string& s : r.statements)
        model += QStringLiteral("<li>%1</li>").arg(esc(s));
    ui_->modelLabel->setText(model.isEmpty() ? QString() : QStringLiteral("<ul style=\"margin-left:-24px\">%1</ul>").arg(model));
    ui_->modelToggle->setVisible(!model.isEmpty());
    ui_->modelLabel->setVisible(!model.isEmpty() && model_->isExpanded());
}

}  // namespace lumaforge
