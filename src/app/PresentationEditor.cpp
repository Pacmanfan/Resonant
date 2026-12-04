#include "PresentationEditor.h"

#include "CameraDirector.h"
#include "DemoController.h"
#include "TimelineView.h"
#include "demo/DemoAuthoring.h"
#include "demo/DemoComponents.h"
#include "demo/Recording.h"
#include "ui_PresentationEditor.h"

#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QSignalBlocker>
#include <QTimer>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::demo;

namespace {
QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

using json = nlohmann::json;

constexpr double kPi = 3.14159265358979323846;

QString lines(const std::vector<std::string>& list)
{
    QStringList out;
    for (const std::string& l : list)
        out << qs(l);
    return out.join(QLatin1Char('\n'));
}

std::vector<std::string> listOf(const QString& text)
{
    std::vector<std::string> out;
    for (const QString& l : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts))
        if (!l.trimmed().isEmpty())
            out.push_back(l.trimmed().toStdString());
    return out;
}

QString dumped(const json& j)
{
    return j.is_null() || (j.is_object() && j.empty()) || (j.is_array() && j.empty()) ? QString() : qs(j.dump(1));
}

// A JSON text of a field (empty: `empty`), or why it cannot be read.
std::optional<json> parsed(const QString& text, const json& empty, QString& error, const QString& what)
{
    if (text.trimmed().isEmpty())
        return empty;
    json j = json::parse(text.toStdString(), nullptr, false);
    if (j.is_discarded()) {
        error = QStringLiteral("%1 is not valid JSON").arg(what);
        return std::nullopt;
    }
    return j;
}

QString keyText(const json& k)
{
    QStringList parts;
    parts << QStringLiteral("%1 s").arg(k.value("time", 0.0), 0, 'f', 2);
    if (k.contains("bookmark"))
        parts << QStringLiteral("bookmark %1").arg(qs(k["bookmark"].get<std::string>()));
    if (k.contains("object"))
        parts << QStringLiteral("frames %1").arg(qs(k["object"].get<std::string>()));
    if (k.contains("yaw") && k.contains("pitch"))
        parts << QStringLiteral("yaw %1, pitch %2").arg(k["yaw"].get<double>(), 0, 'f', 1).arg(k["pitch"].get<double>(), 0, 'f', 1);
    if (k.contains("distance"))
        parts << QStringLiteral("%1 m").arg(k["distance"].get<double>(), 0, 'g', 4);
    if (k.contains("fov"))
        parts << QStringLiteral("fov %1").arg(k["fov"].get<double>(), 0, 'f', 1);
    return parts.join(QStringLiteral(", "));
}
}  // namespace

PresentationEditor::PresentationEditor(DemoController& controller, QWidget* parent)
    : QDialog(parent), ui_(std::make_unique<Ui::PresentationEditor>()), controller_(controller)
{
    ui_->setupUi(this);
    setModal(false);
    // The authoring workspace's choices (RES-DEMO-028).
    for (const std::string& action : stepActions())
        ui_->addActionCombo->addItem(qs(action));
    for (const std::string& provenance : captionProvenances())
        ui_->provenanceCombo->addItem(qs(provenance));
    for (const auto& [domain, quantities] : visualizationQuantities())
        ui_->domainCombo->addItem(qs(domain));
    const auto fillQuantities = [this] {
        ui_->quantityCombo->clear();
        for (const auto& [domain, quantities] : visualizationQuantities())
            if (qs(domain) == ui_->domainCombo->currentText())
                for (const std::string& q : quantities)
                    ui_->quantityCombo->addItem(qs(q));
    };
    fillQuantities();
    connect(ui_->domainCombo, &QComboBox::currentIndexChanged, this, fillQuantities);
    refreshComponents();
    connect(&controller_, &DemoController::libraryReloaded, this, [this] {
        refreshComponents();
        rebuild();
    });
    const auto describeRecording = [this] {
        const RecordingProfile* r = findRecordingProfile(ui_->recordingProfileCombo->currentData().toString().toStdString());
        ui_->recordingInfoLabel->setText(r ? tr("%1: %2 x %3 at %4 frames per second, the %5 clock, the %6 layout.")
                                                 .arg(qs(r->purpose))
                                                 .arg(r->width)
                                                 .arg(r->height)
                                                 .arg(r->fps)
                                                 .arg(qs(r->clock), qs(r->composition))
                                           : tr("No default: the recording is made as chosen in Demo Studio."));
    };
    describeRecording();
    connect(ui_->recordingProfileCombo, &QComboBox::currentIndexChanged, this, describeRecording);
    connect(ui_->addStepButton, &QPushButton::clicked, this, [this] { addStep(ui_->addActionCombo->currentText()); });
    connect(ui_->useComponentButton, &QPushButton::clicked, this, [this] { useComponent(ui_->componentCombo->currentData().toString()); });
    connect(ui_->saveComponentButton, &QPushButton::clicked, this, [this] {
        const DemoStep* s = selectedStepData();
        if (!s)
            return;
        // The kinds this step can be saved as: by its action, or its annotations as a set.
        QStringList kinds;
        if (s->action == "camera")
            kinds << QStringLiteral("camera-sequence");
        if (s->action == "layers" || s->action == "visualization")
            kinds << QStringLiteral("visualization-preset");
        if (s->action != "use")
            kinds << QStringLiteral("presentation-sequence") << QStringLiteral("data-display");
        if (!s->annotations.empty())
            kinds << QStringLiteral("annotation-set");
        if (kinds.isEmpty())
            return;
        bool ok = false;
        const QString kind = QInputDialog::getItem(this, tr("Save as Component"), tr("Kind:"), kinds, 0, false, &ok);
        if (!ok)
            return;
        const QString id = QInputDialog::getText(this, tr("Save as Component"), tr("Id (lower-case letters, digits and hyphens):"), QLineEdit::Normal,
                                                 qs(s->id), &ok);
        if (!ok || id.isEmpty())
            return;
        const QString name = QInputDialog::getText(this, tr("Save as Component"), tr("Name:"), QLineEdit::Normal, id, &ok);
        if (ok)
            saveAsComponent(id, kind, name);
    });
    connect(ui_->duplicateStepButton, &QPushButton::clicked, this, [this] { duplicateStep(); });
    connect(ui_->removeStepButton, &QPushButton::clicked, this, [this] { removeStep(); });
    connect(ui_->newDemonstrationButton, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString id = QInputDialog::getText(this, tr("New Demonstration"), tr("Id (lower-case letters, digits and hyphens):"), QLineEdit::Normal,
                                                 QStringLiteral("my-demonstration"), &ok);
        if (!ok || id.isEmpty())
            return;
        const QString name = QInputDialog::getText(this, tr("New Demonstration"), tr("Name:"), QLineEdit::Normal, id, &ok);
        if (ok)
            newDemonstration(id, name);
    });
    connect(ui_->applyContentButton, &QPushButton::clicked, this, &PresentationEditor::applyContent);
    connect(ui_->applyNotesButton, &QPushButton::clicked, this, &PresentationEditor::applyNotes);
    connect(ui_->applyProfileButton, &QPushButton::clicked, this, &PresentationEditor::applyProfile);
    connect(ui_->addKeyButton, &QPushButton::clicked, this, [this] { addCameraKeyFromView(ui_->keyTimeSpin->value() > 0.0 ? ui_->keyTimeSpin->value() : -1.0); });
    connect(ui_->setKeyButton, &QPushButton::clicked, this, [this] { setCameraKeyFromView(ui_->keyList->currentRow()); });
    connect(ui_->removeKeyButton, &QPushButton::clicked, this, [this] { removeCameraKey(ui_->keyList->currentRow()); });
    connect(ui_->viewKeyButton, &QPushButton::clicked, this, [this] { showCameraKey(ui_->keyList->currentRow()); });
    connect(ui_->keyList, &QListWidget::itemDoubleClicked, this, [this] { showCameraKey(ui_->keyList->currentRow()); });
    connect(ui_->applyVisualizationButton, &QPushButton::clicked, this,
            [this] { setVisualization(ui_->domainCombo->currentText(), ui_->quantityCombo->currentText(), ui_->animateCheck->isChecked()); });
    connect(ui_->useLayersButton, &QPushButton::clicked, this, [this] { useWorkspaceLayers(); });
    connect(ui_->applyRecordingButton, &QPushButton::clicked, this,
            [this] { setRecordingDefaults(ui_->recordingProfileCombo->currentData().toString(), ui_->packageCheck->isChecked()); });
    connect(ui_->validateButton, &QPushButton::clicked, this, [this] { validate(); });
    connect(ui_->saveProfileButton, &QPushButton::clicked, this, [this] {
        if (!profile_)
            return;
        const QString file = QFileDialog::getSaveFileName(this, tr("Save Profile"), qs(profile_->id) + QStringLiteral(".json"), tr("Demonstration profile (*.json)"));
        if (!file.isEmpty())
            saveProfileAs(file);
    });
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
        if (ok && !before.narration.empty() && ui_->narrationDelaySpin->value() != before.narration.delay)
            ok = setNarrationDelay(ui_->narrationDelaySpin->value());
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
        // The run's step is one of the expanded sequence (RES-DEMO-029): the written step it comes from is shown.
        ui_->timelineView->setSelectedStep(index >= 0 && index < static_cast<int>(origin_.size()) ? origin_[static_cast<size_t>(index)] : index);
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
    setWindowTitle(tr("Demonstration Authoring - %1").arg(qs(d->profile.name)));
    return true;
}

void PresentationEditor::loadSequence(const DemoSequence& sequence, const DemoProfile* profile)
{
    sequence_ = sequence;
    profile_ = profile ? std::optional<DemoProfile>(*profile) : std::nullopt;
    selected_ = -1;
    refreshComponents();  // an imported demonstration offers its package's components too
    rebuild();
    selectStep(sequence_.steps.empty() ? -1 : 0);
    showProfile();
    ui_->validationTree->clear();
    ui_->validationSummaryLabel->clear();
}

void PresentationEditor::rebuild()
{
    TimelineOptions o;
    o.cameraTimeScale = controller_.cameraDirector().timeScale();
    o.followNarration = controller_.pacing() == DemoController::Pacing::FollowNarration;
    // A use of a reusable component lasts as long as the steps it becomes (RES-DEMO-029); a run plays those steps.
    origin_.clear();
    auto expanded = expandComponents(sequence_, controller_.componentsOf(profile_ ? profile_->id : std::string()), nullptr, &origin_);
    runTimeline_ = buildTimeline(expanded ? expanded.value() : sequence_, o);
    if (!expanded) {
        origin_.clear();
        for (size_t k = 0; k < sequence_.steps.size(); ++k)
            origin_.push_back(static_cast<int>(k));
    }
    timeline_ = buildComponentTimeline(sequence_, controller_.componentsOf(profile_ ? profile_->id : std::string()), o);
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
    showContent();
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
    ui_->narrationDelaySpin->setEnabled(!s.narration.empty());
    ui_->narrationDelaySpin->setValue(s.narration.delay);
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
    // Checked before it runs (RES-DEMO-028): a demonstration with errors is not played.
    const ValidationReport report = validate();
    if (!report.ok()) {
        ui_->authorTabs->setCurrentWidget(ui_->validationTab);
        ui_->statusLabel->setText(tr("Not played: %1").arg(qs(report.summary())));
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
    // The run's steps are the expanded sequence's: a written step is its first one there.
    int runStep = -1;
    for (size_t k = 0; k < origin_.size() && runStep < 0; ++k)
        if (origin_[k] == step)
            runStep = static_cast<int>(k);
    if (running_ && controller_.isRunning() && runStep >= 0 && runStep < controller_.currentStep())
        controller_.seekStep(runStep);
    ui_->timeLabel->setText(tr("%1 s of %2 s").arg(seconds, 0, 'f', 1).arg(timeline_.seconds, 0, 'f', 1));
}

void PresentationEditor::followRun()
{
    if (!running_ || !controller_.isRunning())
        return;
    const int step = controller_.currentStep();
    if (step < 0 || step >= static_cast<int>(runTimeline_.steps.size()))
        return;
    const TimelineStep& t = runTimeline_.steps[static_cast<size_t>(step)];
    const double into = std::max(0.0, controller_.stepElapsedSeconds());
    const double at = t.start + (t.open ? into : std::min(into, t.seconds));
    ui_->timelineView->setPlayhead(at);
    ui_->timeLabel->setText(tr("%1 s of %2 s").arg(at, 0, 'f', 1).arg(timeline_.seconds, 0, 'f', 1));
}

QString PresentationEditor::statusText() const
{
    return ui_->statusLabel->text();
}

// --- Authoring (RES-DEMO-028, REQ-CHAT-20261128-044) ------------------------------------------------

const DemoStep* PresentationEditor::selectedStepData() const
{
    return selected_ >= 0 && selected_ < static_cast<int>(sequence_.steps.size()) ? &sequence_.steps[static_cast<size_t>(selected_)] : nullptr;
}

void PresentationEditor::showContent()
{
    const DemoStep* s = selectedStepData();
    for (QWidget* w : {static_cast<QWidget*>(ui_->contentTab), static_cast<QWidget*>(ui_->notesTab)})
        w->setEnabled(s != nullptr);
    ui_->duplicateStepButton->setEnabled(s != nullptr);
    ui_->removeStepButton->setEnabled(s != nullptr && sequence_.steps.size() > 1);
    ui_->keyList->clear();
    if (!s) {
        ui_->cameraInfoLabel->setText(tr("Select a camera step to edit its keyframes."));
        return;
    }
    // Content.
    ui_->idEdit->setText(qs(s->id));
    ui_->actionValueLabel->setText(qs(s->action));
    ui_->descriptionEdit->setText(qs(s->description));
    ui_->timeoutSpin->setValue(s->timeoutSeconds);
    ui_->continueCheck->setChecked(s->onFailure == FailureBehaviour::Continue);
    ui_->captionEdit->setText(qs(s->caption));
    ui_->provenanceCombo->setCurrentIndex(std::max(0, ui_->provenanceCombo->findText(qs(s->provenance.empty() ? "computed" : s->provenance))));
    ui_->narrationEdit->setPlainText(qs(s->narration.text));
    ui_->paramsEdit->setPlainText(qs(s->params.dump(1)));
    ui_->expectEdit->setPlainText(dumped(s->expect));
    json annotations = json::array();
    for (const StepAnnotation& a : s->annotations)
        annotations.push_back(toJson(a));
    ui_->annotationsEdit->setPlainText(dumped(annotations));
    // Notes.
    ui_->notesEdit->setPlainText(qs(s->notes));
    ui_->talkingPointsEdit->setPlainText(lines(s->notesParts.talkingPoints));
    ui_->explanationEdit->setPlainText(qs(s->notesParts.explanation));
    ui_->keyResultsEdit->setPlainText(lines(s->notesParts.keyResults));
    ui_->warningsEdit->setPlainText(lines(s->notesParts.warnings));
    ui_->notesSecondsSpin->setValue(s->notesParts.narrationSeconds);
    // Camera keyframes.
    const bool camera = s->action == "camera";
    for (QWidget* w : {static_cast<QWidget*>(ui_->addKeyButton), static_cast<QWidget*>(ui_->setKeyButton), static_cast<QWidget*>(ui_->removeKeyButton),
                       static_cast<QWidget*>(ui_->viewKeyButton), static_cast<QWidget*>(ui_->keyList), static_cast<QWidget*>(ui_->keyTimeSpin)})
        w->setEnabled(camera);
    for (const json& k : cameraKeys(*s))
        ui_->keyList->addItem(keyText(k));
    if (!camera)
        ui_->cameraInfoLabel->setText(tr("%1 is not a camera step: add a camera step to give it keyframes.").arg(qs(s->id)));
    else if (ui_->keyList->count() == 0)
        ui_->cameraInfoLabel->setText(tr("%1 moves the camera without keyframes (%2). Adding a key from the view makes it a keyframe track.")
                                          .arg(qs(s->id), qs(s->params.value("op", std::string("a pose")))));
    else
        ui_->cameraInfoLabel->setText(tr("%1 is a keyframe track of %2 keys: the camera passes through each key at its time.").arg(qs(s->id)).arg(ui_->keyList->count()));
    // Visualization.
    const bool visual = s->action == "visualization";
    for (QWidget* w : {static_cast<QWidget*>(ui_->domainCombo), static_cast<QWidget*>(ui_->quantityCombo), static_cast<QWidget*>(ui_->animateCheck),
                       static_cast<QWidget*>(ui_->applyVisualizationButton)})
        w->setEnabled(visual);
    if (visual) {
        ui_->domainCombo->setCurrentIndex(std::max(0, ui_->domainCombo->findText(qs(s->params.value("domain", std::string("acoustics"))))));
        ui_->quantityCombo->setCurrentIndex(std::max(0, ui_->quantityCombo->findText(qs(s->params.value("quantity", std::string())))));
        ui_->animateCheck->setChecked(s->params.value("animate", false));
    }
}

void PresentationEditor::showProfile()
{
    const bool any = profile_.has_value();
    ui_->demonstrationTab->setEnabled(any);
    ui_->recordingTab->setEnabled(any);
    if (!any)
        return;
    const DemoProfile& p = *profile_;
    ui_->profileNameEdit->setText(qs(p.name));
    ui_->profileStatusCombo->setCurrentIndex(std::max(0, ui_->profileStatusCombo->findText(qs(p.status))));
    ui_->profileDescriptionEdit->setText(qs(p.description));
    ui_->audienceEdit->setText(qs(p.audience));
    ui_->profileDomainEdit->setText(qs(p.domain));
    ui_->objectiveEdit->setText(qs(p.objective));
    ui_->learningEdit->setPlainText(lines(p.learningObjectives));
    ui_->limitationsEdit->setPlainText(lines(p.limitations));
    ui_->projectEdit->setText(qs(p.project));
    ui_->workspaceEdit->setText(qs(p.workspace));
    ui_->initialCameraEdit->setText(p.camera.empty() ? QString() : qs(p.camera.dump()));
    ui_->initialVisualizationEdit->setText(p.visualization.empty() ? QString() : qs(p.visualization.dump()));
    ui_->simulationEdit->setText(p.simulation.empty() ? QString() : qs(p.simulation.dump()));
    ui_->budgetSpin->setValue(p.budgetSeconds);
    ui_->durationMinutesSpin->setValue(p.durationMinutes);
    ui_->recordingProfileCombo->setCurrentIndex(std::max(0, ui_->recordingProfileCombo->findData(qs(p.exportConfig.recordingProfile))));
    ui_->packageCheck->setChecked(p.exportConfig.package);
}

bool PresentationEditor::newDemonstration(const QString& id, const QString& name)
{
    auto draft = demo::newDemonstration(id.trimmed().toStdString(), name.trimmed().toStdString());
    if (!draft) {
        ui_->statusLabel->setText(tr("Not created: %1").arg(qs(draft.message())));
        return false;
    }
    DemoDraft d = draft.take();
    loadSequence(d.sequence, &d.profile);
    setWindowTitle(tr("Demonstration Authoring - %1").arg(qs(d.profile.name)));
    ui_->statusLabel->setText(tr("A new demonstration '%1': add its steps, then save its sequence and its profile.").arg(id));
    return true;
}

bool PresentationEditor::addStep(const QString& action)
{
    const DemoStep step = stepTemplate(action.toStdString(), sequence_);
    const int at = selected_ < 0 ? static_cast<int>(sequence_.steps.size()) : selected_ + 1;
    if (!replace(insertStep(sequence_, at, step), tr("%1 added as step %2: edit its parameters under Content.").arg(qs(step.id)).arg(at + 1)))
        return false;
    selectStep(at);
    return true;
}

bool PresentationEditor::duplicateStep()
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    const std::string id = s->id;
    const int at = selected_ + 1;
    if (!replace(demo::duplicateStep(sequence_, id), tr("%1 copied.").arg(qs(id))))
        return false;
    selectStep(at);
    return true;
}

bool PresentationEditor::removeStep()
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    const std::string id = s->id;
    const int at = selected_;
    if (!replace(demo::removeStep(sequence_, id), tr("%1 removed.").arg(qs(id))))
        return false;
    selectStep(std::min(at, static_cast<int>(sequence_.steps.size()) - 1));
    return true;
}

bool PresentationEditor::editStep(const json& step)
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    auto content = stepFromJson(step);
    if (!content) {
        ui_->statusLabel->setText(tr("Not changed: %1").arg(qs(content.message())));
        return false;
    }
    const std::string id = s->id;
    const std::string renamed = content.value().id;
    if (!replace(replaceStep(sequence_, id, content.value()), tr("%1 changed.").arg(qs(renamed))))
        return false;
    // The profile's checks follow a renamed step.
    if (profile_ && renamed != id)
        for (VerificationCriterion& c : profile_->verification)
            if (c.step == id)
                c.step = renamed;
    return true;
}

void PresentationEditor::applyContent()
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return;
    QString error;
    const auto params = parsed(ui_->paramsEdit->toPlainText(), json::object(), error, tr("The parameters"));
    const auto expect = params ? parsed(ui_->expectEdit->toPlainText(), json::object(), error, tr("The expected state")) : std::nullopt;
    const auto annotations = expect ? parsed(ui_->annotationsEdit->toPlainText(), json::array(), error, tr("The annotations")) : std::nullopt;
    if (!annotations) {
        ui_->statusLabel->setText(tr("Not changed: %1.").arg(error));
        return;
    }
    json j = stepToJson(*s);
    j["id"] = ui_->idEdit->text().trimmed().toStdString();
    j["description"] = ui_->descriptionEdit->text().toStdString();
    j["timeoutSeconds"] = ui_->timeoutSpin->value();
    j["onFailure"] = ui_->continueCheck->isChecked() ? "continue" : "stop";
    j["params"] = *params;
    if (expect->empty())
        j.erase("expect");
    else
        j["expect"] = *expect;
    if (annotations->empty())
        j.erase("annotations");
    else
        j["annotations"] = *annotations;
    const QString caption = ui_->captionEdit->text().trimmed();
    if (caption.isEmpty())
        j.erase("caption");
    else
        j["caption"] = {{"text", caption.toStdString()}, {"provenance", ui_->provenanceCombo->currentText().toStdString()}};
    const std::string narration = ui_->narrationEdit->toPlainText().trimmed().toStdString();
    if (narration.empty())
        j.erase("narration");
    else if (j.contains("narration") && j["narration"].is_object())
        j["narration"]["text"] = narration;
    else
        j["narration"] = narration;
    editStep(j);
}

bool PresentationEditor::setNotes(const QString& text, const StepNotes& parts)
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    const std::string id = s->id;
    return replace(setStepNotes(sequence_, id, text.toStdString(), parts), tr("The presenter notes of %1 changed.").arg(qs(id)));
}

void PresentationEditor::applyNotes()
{
    StepNotes parts;
    parts.talkingPoints = listOf(ui_->talkingPointsEdit->toPlainText());
    parts.explanation = ui_->explanationEdit->toPlainText().trimmed().toStdString();
    parts.keyResults = listOf(ui_->keyResultsEdit->toPlainText());
    parts.warnings = listOf(ui_->warningsEdit->toPlainText());
    parts.narrationSeconds = ui_->notesSecondsSpin->value();
    setNotes(ui_->notesEdit->toPlainText().trimmed(), parts);
}

bool PresentationEditor::setNarrationDelay(double seconds)
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    const std::string id = s->id;
    return replace(positionNarration(sequence_, id, seconds), tr("The narration of %1 begins %2 s into it.").arg(qs(id)).arg(seconds));
}

bool PresentationEditor::addCameraKeyFromView(double time)
{
    const DemoStep* s = selectedStepData();
    if (!s || s->action != "camera") {
        ui_->statusLabel->setText(tr("Not changed: select a camera step (or add one) to give it keyframes."));
        return false;
    }
    std::vector<json> keys = cameraKeys(*s);
    if (time < 0.0)
        time = (keys.empty() ? 0.0 : keys.back().value("time", 0.0)) + 2.0;
    keys.push_back(cameraKey(time, controller_.viewportCamera()));
    const std::string id = s->id;
    return replace(setCameraKeys(sequence_, id, keys), tr("A key at %1 s of %2: the camera as the viewport shows it.").arg(time).arg(qs(id)));
}

bool PresentationEditor::setCameraKeyFromView(int key)
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    std::vector<json> keys = cameraKeys(*s);
    if (key < 0 || key >= static_cast<int>(keys.size())) {
        ui_->statusLabel->setText(tr("Not changed: select a key."));
        return false;
    }
    json k = cameraKey(keys[static_cast<size_t>(key)].value("time", 0.0), controller_.viewportCamera());
    for (const char* kept : {"transition", "easing"})
        if (keys[static_cast<size_t>(key)].contains(kept))
            k[kept] = keys[static_cast<size_t>(key)][kept];
    keys[static_cast<size_t>(key)] = k;
    const std::string id = s->id;
    return replace(setCameraKeys(sequence_, id, keys), tr("Key %1 of %2 takes the viewport's camera.").arg(key + 1).arg(qs(id)));
}

bool PresentationEditor::removeCameraKey(int key)
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    std::vector<json> keys = cameraKeys(*s);
    if (key < 0 || key >= static_cast<int>(keys.size())) {
        ui_->statusLabel->setText(tr("Not changed: select a key."));
        return false;
    }
    keys.erase(keys.begin() + key);
    const std::string id = s->id;
    if (keys.empty()) {
        ui_->statusLabel->setText(tr("Not changed: a keyframe track keeps at least one key (remove the step instead)."));
        return false;
    }
    return replace(setCameraKeys(sequence_, id, keys), tr("Key %1 of %2 removed.").arg(key + 1).arg(qs(id)));
}

bool PresentationEditor::showCameraKey(int key)
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    const std::vector<json> keys = cameraKeys(*s);
    if (key < 0 || key >= static_cast<int>(keys.size()))
        return false;
    const json& k = keys[static_cast<size_t>(key)];
    if (!k.contains("yaw") || !k.contains("pitch") || !k.contains("distance") || !k.contains("target")) {
        ui_->statusLabel->setText(tr("Key %1 frames a bookmark or an object: Play shows it in its place.").arg(key + 1));
        return false;
    }
    CameraState c = controller_.viewportCamera();
    c.yaw = k["yaw"].get<double>() * kPi / 180.0;
    c.pitch = k["pitch"].get<double>() * kPi / 180.0;
    c.distance = k["distance"].get<double>();
    c.target = Vec3(k["target"][0].get<double>(), k["target"][1].get<double>(), k["target"][2].get<double>());
    if (k.contains("fov"))
        c.fov = k["fov"].get<double>() * kPi / 180.0;
    controller_.showCamera(c);
    ui_->statusLabel->setText(tr("The viewport shows key %1 of %2.").arg(key + 1).arg(qs(s->id)));
    return true;
}

bool PresentationEditor::setVisualization(const QString& domain, const QString& quantity, bool animate)
{
    const DemoStep* s = selectedStepData();
    if (!s || s->action != "visualization") {
        ui_->statusLabel->setText(tr("Not changed: select a visualization step (or add one)."));
        return false;
    }
    json params = {{"domain", domain.toStdString()}, {"quantity", quantity.toStdString()}};
    if (animate)
        params["animate"] = true;
    const std::string id = s->id;
    return replace(setStepParams(sequence_, id, params), tr("%1 shows the %2 %3.").arg(qs(id), domain, quantity));
}

bool PresentationEditor::useWorkspaceLayers()
{
    const json layers = controller_.workspaceLayers();
    if (layers.empty()) {
        ui_->statusLabel->setText(tr("Not changed: the visualization workspace shows no layers."));
        return false;
    }
    const std::vector<json> state = visualizationState(layers);
    const DemoStep* s = selectedStepData();
    DemoSequence edited = sequence_;
    int at = selected_ < 0 ? static_cast<int>(sequence_.steps.size()) : selected_ + 1;
    size_t from = 0;
    if (s && s->action == "layers") {
        // The selected layers step takes the first part of the state.
        auto changed = setStepParams(edited, s->id, state.front());
        if (!changed)
            return replace(std::move(changed), QString());
        edited = changed.take();
        from = 1;
    }
    for (size_t k = from; k < state.size(); ++k) {
        DemoStep step = stepTemplate("layers", edited);
        step.params = state[k];
        auto added = insertStep(edited, at, step);
        if (!added)
            return replace(std::move(added), QString());
        edited = added.take();
        ++at;
    }
    if (!replace(edited, tr("The workspace's %1 layer(s) are restored at step %2.").arg(layers.size()).arg(at)))
        return false;
    selectStep(at - 1);
    return true;
}

bool PresentationEditor::editProfile(const json& changes)
{
    if (!profile_) {
        ui_->statusLabel->setText(tr("Not changed: this sequence has no profile (start a new demonstration to give it one)."));
        return false;
    }
    auto edited = demo::editProfile(*profile_, changes);
    if (!edited) {
        ui_->statusLabel->setText(tr("Not changed: %1").arg(qs(edited.message())));
        return false;
    }
    profile_ = edited.take();
    showProfile();
    ui_->statusLabel->setText(tr("The demonstration's profile changed."));
    return true;
}

void PresentationEditor::applyProfile()
{
    QString error;
    const auto camera = parsed(ui_->initialCameraEdit->text(), json::object(), error, tr("The initial camera"));
    const auto visualization = camera ? parsed(ui_->initialVisualizationEdit->text(), json::object(), error, tr("The initial visualization")) : std::nullopt;
    const auto simulation = visualization ? parsed(ui_->simulationEdit->text(), json::object(), error, tr("The simulation")) : std::nullopt;
    if (!simulation) {
        ui_->statusLabel->setText(tr("Not changed: %1.").arg(error));
        return;
    }
    json changes = {{"name", ui_->profileNameEdit->text().trimmed().toStdString()},
                    {"status", ui_->profileStatusCombo->currentText().toStdString()},
                    {"description", ui_->profileDescriptionEdit->text().toStdString()},
                    {"audience", ui_->audienceEdit->text().toStdString()},
                    {"domain", ui_->profileDomainEdit->text().toStdString()},
                    {"learningObjectives", listOf(ui_->learningEdit->toPlainText())},
                    {"limitations", listOf(ui_->limitationsEdit->toPlainText())},
                    {"project", ui_->projectEdit->text().trimmed().toStdString()},
                    {"workspace", ui_->workspaceEdit->text().trimmed().toStdString()},
                    {"camera", *camera},
                    {"visualization", *visualization},
                    {"simulation", *simulation},
                    {"durationMinutes", ui_->durationMinutesSpin->value()}};
    const std::string objective = ui_->objectiveEdit->text().trimmed().toStdString();
    changes["objective"] = objective.empty() ? json() : json(objective);
    changes["timing"] = ui_->budgetSpin->value() > 0.0 ? json{{"budgetSeconds", ui_->budgetSpin->value()}} : json();
    editProfile(changes);
}

bool PresentationEditor::setRecordingDefaults(const QString& recordingProfile, bool package)
{
    const json config = recordingProfile.isEmpty() && !package ? json() : json{{"recordingProfile", recordingProfile.toStdString()}, {"package", package}};
    return editProfile({{"export", config}});
}

bool PresentationEditor::saveProfileAs(const QString& file)
{
    if (!profile_)
        return false;
    QFile out(file);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(QByteArray::fromStdString(toJson(*profile_).dump(1) + "\n")) < 0) {
        ui_->statusLabel->setText(tr("The profile could not be written."));
        return false;
    }
    ui_->statusLabel->setText(tr("Profile saved as %1.").arg(QFileInfo(file).fileName()));
    return true;
}

ValidationReport PresentationEditor::validate()
{
    ValidationReport report = controller_.validate(sequence_, profile_ ? &*profile_ : nullptr);
    showValidation(report);
    return report;
}

void PresentationEditor::showValidation(const ValidationReport& report)
{
    ui_->validationTree->clear();
    ui_->validationSummaryLabel->setText(qs(report.summary()));
    for (const ValidationIssue& i : report.issues)
        new QTreeWidgetItem(ui_->validationTree, {qs(i.severity), qs(i.category), qs(i.step), qs(i.message)});
    for (int c = 0; c < 3; ++c)
        ui_->validationTree->resizeColumnToContents(c);
}

// --- Reusable components (RES-DEMO-029, REQ-CHAT-20261128-045) ---------------------------------------

void PresentationEditor::refreshComponents()
{
    const QString component = ui_->componentCombo->currentData().toString();
    ui_->componentCombo->clear();
    for (const DemoComponent& c : controller_.componentsOf(profile_ ? profile_->id : std::string()).components) {
        if (c.kind == "annotation-set" || c.kind == "recording-profile")
            continue;  // used by an annotation, and by a recording
        ui_->componentCombo->addItem(tr("%1 (%2)").arg(qs(c.name), qs(c.kind)), qs(c.id));
        ui_->componentCombo->setItemData(ui_->componentCombo->count() - 1, qs(c.description), Qt::ToolTipRole);
    }
    ui_->componentCombo->setCurrentIndex(std::max(0, ui_->componentCombo->findData(component)));
    const QString recording = ui_->recordingProfileCombo->currentData().toString();
    const QSignalBlocker block(ui_->recordingProfileCombo);
    ui_->recordingProfileCombo->clear();
    ui_->recordingProfileCombo->addItem(tr("(none: chosen in Demo Studio)"), QString());
    for (const RecordingProfile& r : allRecordingProfiles())
        ui_->recordingProfileCombo->addItem(qs(r.name), qs(r.id));
    ui_->recordingProfileCombo->setCurrentIndex(std::max(0, ui_->recordingProfileCombo->findData(recording)));
}

bool PresentationEditor::useComponent(const QString& id)
{
    const DemoComponent* c = controller_.componentsOf(profile_ ? profile_->id : std::string()).find(id.toStdString());
    if (!c) {
        ui_->statusLabel->setText(tr("Not changed: there is no component '%1'.").arg(id));
        return false;
    }
    if (c->kind == "annotation-set" || c->kind == "recording-profile") {
        ui_->statusLabel->setText(tr("Not changed: a %1 is not a step (an annotation set is an annotation of kind set; a recording profile is chosen for a recording).")
                                      .arg(qs(c->kind)));
        return false;
    }
    DemoStep step = stepTemplate("use", sequence_);
    step.id = stepTemplate(id.toStdString(), sequence_).id;  // "<component>-<n>"
    step.params = {{"component", c->id}};
    // The parameters it needs, to be written under Content (with).
    json with = json::object();
    for (const ComponentParameter& p : c->parameters)
        if (p.defaultValue.is_null())
            with[p.name] = "";
    if (!with.empty())
        step.params["with"] = with;
    const int at = selected_ < 0 ? static_cast<int>(sequence_.steps.size()) : selected_ + 1;
    if (!replace(insertStep(sequence_, at, step),
                 with.empty() ? tr("%1 uses the component '%2'.").arg(qs(step.id), id)
                              : tr("%1 uses the component '%2': give its parameters under Content (with).").arg(qs(step.id), id)))
        return false;
    selectStep(at);
    return true;
}

bool PresentationEditor::saveAsComponent(const QString& id, const QString& kind, const QString& name)
{
    const DemoStep* s = selectedStepData();
    if (!s)
        return false;
    auto component = kind == QLatin1String("annotation-set") ? componentFromAnnotations(id.toStdString(), name.toStdString(), s->annotations)
                                                              : componentFromSteps(id.toStdString(), kind.toStdString(), name.toStdString(), {*s});
    if (!component) {
        ui_->statusLabel->setText(tr("Not saved: %1").arg(qs(component.message())));
        return false;
    }
    QString error;
    if (!controller_.saveComponent(component.value(), &error)) {
        ui_->statusLabel->setText(tr("Not saved: %1").arg(error));
        return false;
    }
    ui_->statusLabel->setText(tr("Saved as the component '%1' (%2) among your components.").arg(id, kind));
    return true;
}
