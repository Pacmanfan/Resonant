#include "PresentationEditor.h"

#include "CameraDirector.h"
#include "DemoController.h"
#include "TimelineView.h"
#include "ui_PresentationEditor.h"

#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QTimer>

#include <algorithm>

using namespace resonant;
using namespace resonant::demo;

namespace {
QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}
}  // namespace

PresentationEditor::PresentationEditor(DemoController& controller, QWidget* parent)
    : QDialog(parent), ui_(std::make_unique<Ui::PresentationEditor>()), controller_(controller)
{
    ui_->setupUi(this);
    setModal(false);
    connect(ui_->timelineView, &TimelineView::stepSelected, this, [this](int index) { selectStep(index); });
    connect(ui_->timelineView, &TimelineView::scrubbed, this, [this](double t) { scrub(t); });
    connect(ui_->playButton, &QPushButton::clicked, this, [this] { play(); });
    connect(ui_->pauseButton, &QPushButton::clicked, this, [this] { pauseOrResume(); });
    connect(ui_->stopButton, &QPushButton::clicked, this, [this] { stop(); });
    connect(ui_->restartButton, &QPushButton::clicked, this, [this] { restart(); });
    connect(ui_->loopCheck, &QCheckBox::toggled, this, [this](bool on) { setLoop(on); });
    connect(ui_->zoomInButton, &QPushButton::clicked, ui_->timelineView, &TimelineView::zoomIn);
    connect(ui_->zoomOutButton, &QPushButton::clicked, ui_->timelineView, &TimelineView::zoomOut);
    connect(ui_->annotationCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (selected_ < 0 || index < 0 || index >= static_cast<int>(sequence_.steps[static_cast<size_t>(selected_)].annotations.size()))
            return;
        const StepAnnotation& a = sequence_.steps[static_cast<size_t>(selected_)].annotations[static_cast<size_t>(index)];
        ui_->atSpin->setValue(a.at);
        ui_->forSpin->setValue(a.seconds);
    });
    connect(ui_->applyButton, &QPushButton::clicked, this, [this] {
        // The controls' values, applied in turn; the first refusal stops and says why. What the step had is
        // copied first: each edit replaces the sequence.
        if (selected_ < 0)
            return;
        const DemoStep before = sequence_.steps[static_cast<size_t>(selected_)];
        const double duration = ui_->durationSpin->value();
        const QString pace = ui_->paceCombo->currentText();
        const QString paceBefore = qs(before.pace.empty() ? "auto" : before.pace.mode);
        bool ok = true;
        if (duration > 0.0 && !(before.pace.mode == "fixed" && before.pace.seconds == duration))
            ok = setDuration(duration);
        else if (duration <= 0.0 && pace != paceBefore)
            ok = setPace(pace);
        const QString transition = ui_->transitionCombo->currentText();
        const QString transitionBefore = qs(before.transition.kind.empty() ? "none" : before.transition.kind);
        if (ok && (transition != transitionBefore || (transition != QLatin1String("none") && ui_->transitionSpin->value() != before.transition.seconds)))
            ok = setTransition(transition == QLatin1String("none") ? QString() : transition, ui_->transitionSpin->value());
        const int annotation = ui_->annotationCombo->currentIndex();
        if (ok && annotation >= 0 && annotation < static_cast<int>(before.annotations.size()) &&
            (ui_->atSpin->value() != before.annotations[static_cast<size_t>(annotation)].at ||
             ui_->forSpin->value() != before.annotations[static_cast<size_t>(annotation)].seconds))
            ok = positionAnnotation(annotation, ui_->atSpin->value(), ui_->forSpin->value());
        if (ok && ui_->placeSpin->value() != selected_ + 1)
            moveSelectedStep(ui_->placeSpin->value());
    });
    connect(ui_->saveButton, &QPushButton::clicked, this, [this] {
        const QString file = QFileDialog::getSaveFileName(this, tr("Save Sequence"), qs(sequence_.id) + QStringLiteral(".json"), tr("Demonstration sequence (*.json)"));
        if (!file.isEmpty())
            saveAs(file);
    });
    connect(&controller_, &DemoController::stepStarted, this, [this](int index) {
        if (!running_)
            return;
        ui_->timelineView->setSelectedStep(index);
        followRun();
    });
    connect(&controller_, &DemoController::runFinished, this, [this](const QString& status, const QString&) {
        if (!running_)
            return;
        followRun();
        if (!controller_.isRunning())
            running_ = controller_.isLooping() && status == QLatin1String("completed");
        ui_->statusLabel->setText(tr("Presentation %1.").arg(status));
    });
    connect(&controller_, &DemoController::frameCaptured, this, [this] { followRun(); });
    follow_ = new QTimer(this);
    follow_->setInterval(100);
    connect(follow_, &QTimer::timeout, this, &PresentationEditor::followRun);
    follow_->start();
}

PresentationEditor::~PresentationEditor() = default;

TimelineView& PresentationEditor::view()
{
    return *ui_->timelineView;
}

bool PresentationEditor::loadProfile(const QString& id)
{
    const LoadedDemo* d = controller_.library().find(id.toStdString());
    if (!d) {
        ui_->statusLabel->setText(tr("There is no demonstration '%1'.").arg(id));
        return false;
    }
    loadSequence(d->sequence, &d->profile);
    setWindowTitle(tr("Presentation Timeline - %1").arg(qs(d->profile.name)));
    return true;
}

void PresentationEditor::loadSequence(const DemoSequence& sequence, const DemoProfile* profile)
{
    sequence_ = sequence;
    profile_ = profile ? std::optional<DemoProfile>(*profile) : std::nullopt;
    selected_ = -1;
    rebuild();
    selectStep(sequence_.steps.empty() ? -1 : 0);
}

void PresentationEditor::rebuild()
{
    TimelineOptions o;
    o.cameraTimeScale = controller_.cameraDirector().timeScale();
    o.followNarration = controller_.pacing() == DemoController::Pacing::FollowNarration;
    timeline_ = buildTimeline(sequence_, o);
    ui_->timelineView->setTimeline(timeline_);
    ui_->timelineView->setSelectedStep(selected_);
    ui_->placeSpin->setMaximum(std::max<int>(1, static_cast<int>(sequence_.steps.size())));
    ui_->timeLabel->setText(tr("%1 s of %2 s").arg(ui_->timelineView->playhead(), 0, 'f', 1).arg(timeline_.seconds, 0, 'f', 1));
}

bool PresentationEditor::selectStep(int index)
{
    if (index < -1 || index >= static_cast<int>(sequence_.steps.size()))
        return false;
    selected_ = index;
    ui_->timelineView->setSelectedStep(index);
    showSelected();
    return true;
}

void PresentationEditor::showSelected()
{
    const bool any = selected_ >= 0;
    ui_->stepGroup->setEnabled(any);
    ui_->annotationCombo->clear();
    if (!any)
        return;
    const DemoStep& s = sequence_.steps[static_cast<size_t>(selected_)];
    const TimelineStep& t = timeline_.steps[static_cast<size_t>(selected_)];
    ui_->stepLabel->setText(tr("%1. %2 (%3): from %4 s for %5 s%6")
                                .arg(selected_ + 1)
                                .arg(qs(s.id), qs(s.action))
                                .arg(t.start, 0, 'f', 1)
                                .arg(t.seconds, 0, 'f', 1)
                                .arg(t.open ? tr(", then until the %1").arg(qs(t.waitsFor == "calculation" ? "calculations finish" : t.waitsFor == "presenter" ? "presenter goes on"
                                                                                                                                                              : "condition holds"))
                                            : QString()));
    ui_->durationSpin->setValue(s.pace.mode == "fixed" ? s.pace.seconds : 0.0);
    const int pace = ui_->paceCombo->findText(qs(s.pace.empty() ? "auto" : s.pace.mode));
    ui_->paceCombo->setCurrentIndex(pace >= 0 ? pace : 0);
    ui_->transitionCombo->setCurrentIndex(std::max(0, ui_->transitionCombo->findText(qs(s.transition.kind.empty() ? "none" : s.transition.kind))));
    if (!s.transition.empty())
        ui_->transitionSpin->setValue(s.transition.seconds);
    for (const StepAnnotation& a : s.annotations)
        ui_->annotationCombo->addItem(qs(a.kind + (a.text.empty() ? "" : ": " + a.text)));
    ui_->placeSpin->setValue(selected_ + 1);
}

bool PresentationEditor::replace(Result<DemoSequence> edited, const QString& done)
{
    if (!edited) {
        ui_->statusLabel->setText(tr("Not changed: %1").arg(qs(edited.message())));
        return false;
    }
    sequence_ = edited.take();
    rebuild();
    showSelected();
    ui_->statusLabel->setText(done);
    return true;
}

bool PresentationEditor::setDuration(double seconds)
{
    if (selected_ < 0)
        return false;
    const std::string id = sequence_.steps[static_cast<size_t>(selected_)].id;
    return replace(setStepDuration(sequence_, id, seconds),
                   seconds > 0.0 ? tr("%1 is shown for at least %2 s.").arg(qs(id)).arg(seconds) : tr("%1 has its own pace again.").arg(qs(id)));
}

bool PresentationEditor::setPace(const QString& mode)
{
    if (selected_ < 0)
        return false;
    const DemoStep& s = sequence_.steps[static_cast<size_t>(selected_)];
    StepPace pace;
    pace.mode = mode.toStdString();
    if (pace.mode == "fixed")
        pace.seconds = s.pace.mode == "fixed" ? s.pace.seconds : std::max(1.0, ui_->durationSpin->value());
    if (pace.mode == "condition")
        pace.until = s.pace.until;  // a condition is written in the sequence (the vocabulary of expect)
    const std::string id = s.id;
    return replace(setStepPace(sequence_, id, pace), tr("%1 goes on: %2.").arg(qs(id), mode));
}

bool PresentationEditor::setTransition(const QString& kind, double seconds)
{
    if (selected_ < 0)
        return false;
    StepTransition t;
    t.kind = kind.toStdString();
    t.seconds = kind.isEmpty() ? 0.0 : seconds;
    const std::string id = sequence_.steps[static_cast<size_t>(selected_)].id;
    return replace(setStepTransition(sequence_, id, t), kind.isEmpty() ? tr("%1 has no transition.").arg(qs(id))
                                                                         : tr("%1 begins with a %2 of %3 s.").arg(qs(id), kind).arg(seconds));
}

bool PresentationEditor::positionAnnotation(int annotation, double at, double seconds)
{
    if (selected_ < 0)
        return false;
    const std::string id = sequence_.steps[static_cast<size_t>(selected_)].id;
    return replace(demo::positionAnnotation(sequence_, id, annotation, at, seconds),
                   tr("Annotation %1 of %2 shows from %3 s%4.").arg(annotation + 1).arg(qs(id)).arg(at).arg(seconds > 0.0 ? tr(" for %1 s").arg(seconds) : QString()));
}

bool PresentationEditor::moveSelectedStep(int place)
{
    if (selected_ < 0)
        return false;
    const std::string id = sequence_.steps[static_cast<size_t>(selected_)].id;
    if (!replace(moveStep(sequence_, id, place - 1), tr("%1 is now step %2.").arg(qs(id)).arg(place)))
        return false;
    selectStep(place - 1);
    return true;
}

bool PresentationEditor::saveAs(const QString& file)
{
    QFile out(file);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(QByteArray::fromStdString(toJson(sequence_).dump(1) + "\n")) < 0) {
        ui_->statusLabel->setText(tr("The sequence could not be written."));
        return false;
    }
    ui_->statusLabel->setText(tr("Sequence saved as %1.").arg(QFileInfo(file).fileName()));
    return true;
}

bool PresentationEditor::play()
{
    if (controller_.isRunning()) {
        ui_->statusLabel->setText(tr("A demonstration is running."));
        return false;
    }
    running_ = controller_.start(sequence_, profile_ ? &*profile_ : nullptr, true);
    ui_->statusLabel->setText(running_ ? tr("Playing.") : tr("Not started: the sequence was refused (see the log)."));
    return running_;
}

void PresentationEditor::pauseOrResume()
{
    if (!controller_.isRunning())
        return;
    if (controller_.isPaused())
        controller_.resume();
    else
        controller_.pause();
}

void PresentationEditor::stop()
{
    controller_.stop();
}

bool PresentationEditor::restart()
{
    if (controller_.isRunning())
        return false;
    return play();
}

void PresentationEditor::setLoop(bool on)
{
    controller_.setLooping(on);
    if (ui_->loopCheck->isChecked() != on)
        ui_->loopCheck->setChecked(on);
}

void PresentationEditor::scrub(double seconds)
{
    const int step = timeline_.stepAt(seconds);
    ui_->timelineView->setPlayhead(seconds);
    if (step >= 0 && step != selected_)
        selectStep(step);
    // During a run of this sequence, an earlier step is shown again (its view actions; nothing is calculated again).
    if (running_ && controller_.isRunning() && step >= 0 && step < controller_.currentStep())
        controller_.seekStep(step);
    ui_->timeLabel->setText(tr("%1 s of %2 s").arg(seconds, 0, 'f', 1).arg(timeline_.seconds, 0, 'f', 1));
}

void PresentationEditor::followRun()
{
    if (!running_ || !controller_.isRunning())
        return;
    const int step = controller_.currentStep();
    if (step < 0 || step >= static_cast<int>(timeline_.steps.size()))
        return;
    const TimelineStep& t = timeline_.steps[static_cast<size_t>(step)];
    const double into = std::max(0.0, controller_.stepElapsedSeconds());
    const double at = t.start + (t.open ? into : std::min(into, t.seconds));
    ui_->timelineView->setPlayhead(at);
    ui_->timeLabel->setText(tr("%1 s of %2 s").arg(at, 0, 'f', 1).arg(timeline_.seconds, 0, 'f', 1));
}

QString PresentationEditor::statusText() const
{
    return ui_->statusLabel->text();
}
