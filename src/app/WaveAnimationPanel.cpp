#include "WaveAnimationPanel.h"

#include "WaveAnimationController.h"
#include "ui_WaveAnimationPanel.h"

#include <QFile>
#include <QFileDialog>
#include <QSignalBlocker>

using namespace resonant;

namespace {
const double kSpeeds[] = {0.25, 0.5, 1.0, 2.0, 4.0};
}

WaveAnimationPanel::WaveAnimationPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::WaveAnimationPanel>())
{
    ui_->setupUi(this);
    ui_->speedCombo->setCurrentIndex(2);
    QFont mono(QStringLiteral("monospace"));
    mono.setStyleHint(QFont::Monospace);
    ui_->metricsText->setFont(mono);
    ui_->metricsText->setMinimumHeight(260);
}

WaveAnimationPanel::~WaveAnimationPanel() = default;

QString WaveAnimationPanel::metricsText() const
{
    return ui_->metricsText->toPlainText();
}

QString WaveAnimationPanel::statusText() const
{
    return ui_->statusLabel->text();
}

void WaveAnimationPanel::setController(WaveAnimationController* controller)
{
    controller_ = controller;
    WaveAnimationController* c = controller_;
    connect(c, &WaveAnimationController::changed, this, &WaveAnimationPanel::refresh);
    connect(c, &WaveAnimationController::statusChanged, this, [this, c] {
        ui_->statusLabel->setText(c->statusText());
        ui_->progressBar->setValue(static_cast<int>(1000.0 * c->progress()));
        ui_->cancelButton->setEnabled(c->isPreparing());
        ui_->prepareButton->setEnabled(c->hasExperiment() && !c->isPreparing());
    });
    connect(c, &WaveAnimationController::frameChanged, this, &WaveAnimationPanel::refreshFrame);

    connect(ui_->launchButton, &QPushButton::clicked, this, &WaveAnimationPanel::demonstrationRequested);
    connect(ui_->prepareButton, &QPushButton::clicked, this, [this, c] {
        ui_->planLabel->setText(c->planText());  // what is about to be calculated, before it starts
        c->prepare();
    });
    connect(ui_->cancelButton, &QPushButton::clicked, c, &WaveAnimationController::cancel);
    connect(ui_->resolutionCombo, &QComboBox::currentIndexChanged, this, [this, c](int index) {
        if (!updating_)
            c->setFrequencyScale(index == 1 ? 0.5 : 1.0);
    });
    connect(ui_->backendCombo, &QComboBox::currentIndexChanged, this, [this, c](int index) {
        static const char* const names[] = {"project", "cpu", "cuda", "fastest"};
        if (!updating_ && index >= 0 && index < 4)
            c->setBackend(QString::fromLatin1(names[index]));
    });
    connect(ui_->showButton, &QPushButton::toggled, this, [this, c](bool on) {
        if (!updating_)
            c->setActive(on);
    });
    connect(ui_->playButton, &QPushButton::toggled, this, [this, c](bool on) {
        if (updating_)
            return;
        if (on) {
            if (!c->isActive())
                c->setActive(true);
            c->play();
        } else {
            c->pause();
        }
    });
    connect(ui_->restartButton, &QPushButton::clicked, c, &WaveAnimationController::restart);
    connect(ui_->stepBackButton, &QPushButton::clicked, this, [c] { c->step(-1); });
    connect(ui_->stepForwardButton, &QPushButton::clicked, this, [c] { c->step(+1); });
    connect(ui_->timeSlider, &QSlider::valueChanged, this, [this, c](int value) {
        if (!updating_)
            c->setSimulationTime(c->duration() * value / 1000.0);
    });
    connect(ui_->speedCombo, &QComboBox::currentIndexChanged, this, [this, c](int index) {
        if (!updating_ && index >= 0 && index < 5)
            c->setSpeed(kSpeeds[index]);
    });
    connect(ui_->modeCombo, &QComboBox::currentIndexChanged, this, [this, c](int index) {
        if (!updating_)
            c->setMode(static_cast<WaveAnimationController::Mode>(index));
    });
    connect(ui_->quantityCombo, &QComboBox::currentIndexChanged, this, [this, c](int index) {
        if (!updating_)
            c->setQuantity(static_cast<WaveAnimationController::Quantity>(index));
    });
    connect(ui_->configurationCombo, &QComboBox::currentIndexChanged, this, [this, c](int index) {
        if (!updating_)
            c->setShownSlot(index);
    });
    connect(ui_->sideBySideCheck, &QCheckBox::toggled, this, [this, c](bool on) {
        if (!updating_)
            c->setLayout(on ? WaveAnimationController::Layout::SideBySide : WaveAnimationController::Layout::Single);
    });
    connect(ui_->materialSlider, &QSlider::valueChanged, this, [this, c](int value) {
        if (!updating_)
            c->setMaterialOpacity(value / 100.0);
    });
    connect(ui_->fieldCheck, &QCheckBox::toggled, this, [this, c](bool on) {
        if (!updating_)
            c->setFieldVisible(on);
    });
    connect(ui_->cutAwayCheck, &QCheckBox::toggled, this, [this, c](bool on) {
        if (!updating_)
            c->setCutAway(on);
    });
    connect(ui_->crossSectionCheck, &QCheckBox::toggled, this, [this, c](bool on) {
        if (!updating_)
            c->setCrossSection(on);
    });
    connect(ui_->choreographyCheck, &QCheckBox::toggled, this, [this, c](bool on) {
        if (!updating_)
            c->setChoreography(on);
    });
    const auto report = [this](const Status& status) {
        if (!status)
            ui_->statusLabel->setText(QString::fromStdString(status.message()));
    };
    connect(ui_->frequencySpin, &QDoubleSpinBox::valueChanged, this, [this, c, report](double kHz) {
        if (!updating_)
            report(c->setSourceFrequency(kHz * 1e3));
    });
    connect(ui_->amplitudeSpin, &QDoubleSpinBox::valueChanged, this, [this, c, report](double pascal) {
        if (!updating_)
            report(c->setSourceAmplitude(pascal));
    });
    connect(ui_->targetSpin, &QDoubleSpinBox::valueChanged, this, [this, c, report](double mm) {
        if (updating_)
            return;
        Vec3 p = c->targetPosition();
        p.x() = mm * 1e-3;
        report(c->setTargetPosition(p));
    });
    connect(ui_->inspectCheck, &QCheckBox::toggled, this, [this, c](bool on) {
        if (!updating_)
            c->setInspectionVisible(on);
    });
    for (QDoubleSpinBox* spin : {ui_->inspectXSpin, ui_->inspectYSpin, ui_->inspectZSpin})
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this, c] {
            if (!updating_)
                c->setInspectionPoint(Vec3(ui_->inspectXSpin->value(), ui_->inspectYSpin->value(), ui_->inspectZSpin->value()) * 1e-3);
        });
    connect(ui_->exportButton, &QPushButton::clicked, this, [this, c] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export the report"), QStringLiteral("wave-experiment.json"),
                                                          QStringLiteral("JSON (*.json)"));
        if (path.isEmpty())
            return;
        QFile file(path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            file.write(QByteArray::fromStdString(c->report().dump(2)));
        else
            ui_->statusLabel->setText(QStringLiteral("The report could not be written."));
    });
    refresh();
}

void WaveAnimationPanel::refresh()
{
    if (!controller_)
        return;
    WaveAnimationController* c = controller_;
    updating_ = true;
    const bool has = c->hasExperiment();
    for (QWidget* w : {static_cast<QWidget*>(ui_->calculationGroup), static_cast<QWidget*>(ui_->playbackGroup), static_cast<QWidget*>(ui_->viewGroup),
                       static_cast<QWidget*>(ui_->parameterGroup), static_cast<QWidget*>(ui_->inspectGroup), static_cast<QWidget*>(ui_->metricsGroup)})
        w->setEnabled(has);
    ui_->summaryLabel->setText(has ? QString::fromStdString(c->experiment()->id + ": " + c->experiment()->summary)
                                   : QStringLiteral("The open project defines no wave experiment (%1). The demonstration opens the "
                                                    "LWE-1 reference study.").arg(c->experimentProblem()));
    ui_->statusLabel->setText(c->statusText());
    ui_->progressBar->setValue(static_cast<int>(1000.0 * c->progress()));
    ui_->prepareButton->setEnabled(has && !c->isPreparing());
    ui_->prepareButton->setText(c->hasResults() && !c->isCurrent() ? QStringLiteral("Recalculate") : QStringLiteral("Calculate"));
    ui_->cancelButton->setEnabled(c->isPreparing());
    ui_->resolutionCombo->setCurrentIndex(c->frequencyScale() == 1.0 ? 0 : 1);
    ui_->backendCombo->setCurrentIndex(c->backend() == QLatin1String("cpu") ? 1 : c->backend() == QLatin1String("cuda") ? 2
                                       : c->backend() == QLatin1String("fastest") ? 3 : 0);
    const bool results = c->hasResults();
    for (QWidget* w : {static_cast<QWidget*>(ui_->showButton), static_cast<QWidget*>(ui_->playButton), static_cast<QWidget*>(ui_->restartButton),
                       static_cast<QWidget*>(ui_->stepBackButton), static_cast<QWidget*>(ui_->stepForwardButton), static_cast<QWidget*>(ui_->timeSlider),
                       static_cast<QWidget*>(ui_->exportButton)})
        w->setEnabled(results);
    ui_->showButton->setChecked(c->isActive());
    ui_->playButton->setChecked(c->isPlaying());
    ui_->playButton->setText(c->isPlaying() ? QStringLiteral("Pause") : QStringLiteral("Play"));
    ui_->modeCombo->setCurrentIndex(static_cast<int>(c->mode()));
    ui_->quantityCombo->setCurrentIndex(static_cast<int>(c->quantity()));
    if (ui_->configurationCombo->count() != static_cast<int>(c->entries().size())) {
        ui_->configurationCombo->clear();
        for (const auto& slot : c->entries())
            ui_->configurationCombo->addItem(QString::fromStdString(slot.configuration.name));
    }
    ui_->configurationCombo->setCurrentIndex(c->shownSlot());
    ui_->configurationCombo->setEnabled(c->layout() == WaveAnimationController::Layout::Single);
    ui_->sideBySideCheck->setChecked(c->layout() == WaveAnimationController::Layout::SideBySide);
    ui_->materialSlider->setValue(static_cast<int>(std::lround(100.0 * c->materialOpacity())));
    ui_->fieldCheck->setChecked(c->fieldVisible());
    ui_->cutAwayCheck->setChecked(c->cutAway());
    ui_->crossSectionCheck->setChecked(c->crossSection());
    ui_->choreographyCheck->setChecked(c->choreography());
    for (int i = 0; i < 5; ++i)
        if (kSpeeds[i] == c->speed())
            ui_->speedCombo->setCurrentIndex(i);
    if (has) {
        ui_->frequencySpin->setValue(c->sourceFrequency() * 1e-3);
        ui_->amplitudeSpin->setValue(c->sourceAmplitude());
        ui_->targetSpin->setValue(c->targetPosition().x() * 1e3);
        ui_->inspectXSpin->setValue(c->inspectionPoint().x() * 1e3);
        ui_->inspectYSpin->setValue(c->inspectionPoint().y() * 1e3);
        ui_->inspectZSpin->setValue(c->inspectionPoint().z() * 1e3);
    }
    ui_->inspectCheck->setChecked(c->inspectionVisible());

    // What was measured, per configuration, with the state of each result.
    QString text;
    for (const auto& slot : c->entries()) {
        text += QString::fromStdString(slot.configuration.name) + QStringLiteral("\n");
        if (!slot.result) {
            text += QStringLiteral("  not calculated\n\n");
            continue;
        }
        if (slot.stale)
            text += QStringLiteral("  LAST VALID RESULT - the project changed since\n");
        text += QStringLiteral("  ") + c->originText(static_cast<int>(&slot - c->entries().data())) + QStringLiteral("\n");
        const auto& m = slot.metrics;
        if (!m.valid) {
            text += QStringLiteral("  ") + QString::fromStdString(m.problem) + QStringLiteral("\n\n");
            continue;
        }
        const auto& r = *slot.result;
        text += QStringLiteral("  peak pressure            %1 Pa at (%2, %3, %4) mm\n").arg(m.peak, 0, 'g', 4).arg(m.peakPoint.x() * 1e3, 0, 'f', 1)
                    .arg(m.peakPoint.y() * 1e3, 0, 'f', 1).arg(m.peakPoint.z() * 1e3, 0, 'f', 1);
        text += QStringLiteral("  ... from the target      %1 mm\n").arg(m.peakToTarget * 1e3, 0, 'f', 1);
        text += QStringLiteral("  target, largest |p|      %1 Pa\n").arg(m.targetPeak, 0, 'g', 4);
        text += QStringLiteral("  target, mean peak |p|    %1 Pa\n").arg(m.targetMeanPeak, 0, 'g', 4);
        text += QStringLiteral("  target, exposure         %1 Pa² s\n").arg(m.targetMeanExposure, 0, 'g', 4);
        text += QStringLiteral("  share of plane exposure  %1 (uniform field: %2)\n").arg(m.concentration, 0, 'g', 3).arg(m.targetAreaShare, 0, 'g', 3);
        text += QStringLiteral("  spot width (x, y, z)     %1, %2, %3 mm\n").arg(m.focalWidth[0] * 1e3, 0, 'f', 1).arg(m.focalWidth[1] * 1e3, 0, 'f', 1).arg(m.focalWidth[2] * 1e3, 0, 'f', 1);
        text += m.hasSidelobe ? QStringLiteral("  highest sidelobe         %1 dB at %2 mm\n").arg(m.sidelobeLevel, 0, 'f', 1).arg(m.sidelobeRadius * 1e3, 0, 'f', 1)
                              : QStringLiteral("  highest sidelobe         none inside the region\n");
        text += QStringLiteral("  energy: peak %1 µJ, left at the end %2, residual %3\n").arg(m.energyPeak * 1e6, 0, 'g', 4).arg(m.energyFinalFraction, 0, 'e', 1).arg(m.energyGrowth, 0, 'e', 1);
        text += QStringLiteral("  solver: %1 s, %2×%3×%4 cells of %5 mm, %6 steps; shown at every %7 cell\n\n")
                    .arg(r.output.elapsedSeconds, 0, 'f', 1).arg(r.plan.nx).arg(r.plan.ny).arg(r.plan.nz).arg(r.plan.dx * 1e3, 0, 'f', 3).arg(r.output.steps)
                    .arg(r.output.snapshotStride);
    }
    ui_->metricsText->setPlainText(text);
    updating_ = false;
    refreshFrame();
}

void WaveAnimationPanel::refreshFrame()
{
    if (!controller_)
        return;
    WaveAnimationController* c = controller_;
    const double duration = c->duration();
    {
        const QSignalBlocker block(ui_->timeSlider);
        ui_->timeSlider->setValue(duration > 0.0 ? static_cast<int>(std::lround(1000.0 * c->simulationTime() / duration)) : 0);
    }
    ui_->timeLabel->setText(duration > 0.0 ? QStringLiteral("simulated time %1 of %2 µs  ·  %3")
                                                 .arg(c->simulationTime() * 1e6, 0, 'f', 1).arg(duration * 1e6, 0, 'f', 1).arg(c->stageText())
                                           : QString());
    if (c->inspectionVisible()) {
        QString text;
        for (size_t s = 0; s < c->entries().size(); ++s)
            if (const auto p = c->inspectedPressure(static_cast<int>(s)))
                text += QStringLiteral("%1: p = %2 Pa now, %3 Pa at most during the run\n")
                            .arg(QString::fromStdString(c->entries()[s].configuration.name)).arg(*p, 0, 'f', 2).arg(c->inspectedPeak(static_cast<int>(s)).value_or(0.0), 0, 'f', 2);
        ui_->inspectLabel->setText(text.isEmpty() ? QStringLiteral("The point lies outside the simulated region.") : text.trimmed());
    } else {
        ui_->inspectLabel->clear();
    }
    if (c->isPlaying() != ui_->playButton->isChecked()) {
        const QSignalBlocker block(ui_->playButton);
        ui_->playButton->setChecked(c->isPlaying());
        ui_->playButton->setText(c->isPlaying() ? QStringLiteral("Pause") : QStringLiteral("Play"));
    }
}
