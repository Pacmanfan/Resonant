#include "DemoStudioPanel.h"

#include "DemoController.h"
#include "PresentationEditor.h"
#include "ui_DemoStudioPanel.h"

#include "demo/Assets.h"
#include "demo/Narration.h"
#include "demo/Recording.h"
#include "demo/RunState.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QSignalBlocker>
#include <QUrl>

#include <algorithm>
#include <QMessageBox>
#include <QRegularExpression>

using namespace resonant::demo;

namespace {
QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}
QString esc(const std::string& s)
{
    return QString::fromStdString(s).toHtmlEscaped();
}
}  // namespace

DemoStudioPanel::DemoStudioPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::DemoStudioPanel>())
{
    ui_->setupUi(this);
    connect(ui_->profileList, &QListWidget::currentRowChanged, this, &DemoStudioPanel::showProfile);
    connect(ui_->profileList, &QListWidget::currentRowChanged, this, &DemoStudioPanel::applyExportDefaults);
    connect(ui_->stepsList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!controller_)
            return;
        const LoadedDemo* d = controller_->library().find(selectedProfile().toStdString());
        if (d && row >= 0 && row < static_cast<int>(d->sequence.steps.size()))
            ui_->notesView->setPlainText(qs(notesText(d->sequence.steps[static_cast<size_t>(row)])));
    });
    connect(ui_->runButton, &QPushButton::clicked, this, [this] { run(ui_->attendedCheck->isChecked(), ui_->presenterCheck->isChecked()); });
    connect(ui_->nextButton, &QPushButton::clicked, this, [this] {
        if (controller_)
            controller_->next();
    });
    connect(ui_->pauseButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        if (controller_->isPaused())
            controller_->resume();
        else
            controller_->pause();
    });
    connect(ui_->backButton, &QPushButton::clicked, this, [this] {
        if (controller_)
            controller_->back();
    });
    connect(ui_->runTourButton, &QPushButton::clicked, this, [this] { runTour(ui_->attendedCheck->isChecked(), ui_->presenterCheck->isChecked()); });
    connect(ui_->goToBookmarkButton, &QPushButton::clicked, this, [this] { goToBookmark(ui_->bookmarkCombo->currentData().toString()); });
    connect(ui_->timelineButton, &QPushButton::clicked, this, [this] { openTimeline(); });
    connect(ui_->checkButton, &QPushButton::clicked, this, [this] { check(); });
    connect(ui_->saveBookmarkButton, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString name = QInputDialog::getText(this, tr("Save Camera View"), tr("Name of the view:"), QLineEdit::Normal, QString(), &ok);
        if (ok && !name.trimmed().isEmpty())
            saveBookmark(name);
    });
    connect(ui_->stopButton, &QPushButton::clicked, this, [this] {
        if (controller_)
            controller_->stop();
    });
    connect(ui_->restartButton, &QPushButton::clicked, this, [this] {
        if (controller_ && (!confirm_ || confirm_()))
            controller_->restart();
    });
    connect(ui_->exportButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        const QString path = QFileDialog::getSaveFileName(this, tr("Export Run Manifest"), controller_->manifestPath(), tr("JSON (*.json)"));
        if (!path.isEmpty())
            ui_->statusLabel->setText(controller_->exportManifest(path) ? tr("Manifest written to %1").arg(QFileInfo(path).fileName())
                                                                        : tr("The manifest could not be written."));
    });
    // Demonstration packages (RES-DEMO-030): export with the user's authorization asked for what needs
    // it, import after a check.
    connect(ui_->exportPackageButton, &QPushButton::clicked, this, [this] {
        if (!controller_ || selectedProfile().isEmpty())
            return;
        const QString parent = QFileDialog::getExistingDirectory(this, tr("Export Demonstration Package Into"));
        if (parent.isEmpty())
            return;
        const QString folder = QDir(parent).absoluteFilePath(selectedProfile() + QStringLiteral("-package"));
        bool includePrivate = false;
        QString authorization;
        if (auto plan = controller_->planPackage(selectedProfile()); plan && !plan.value().needingAuthorization().empty()) {
            QStringList files;
            for (const resonant::demo::PackageAsset* a : plan.value().needingAuthorization())
                files << QStringLiteral("%1 (%2%3)").arg(qs(a->path), qs(a->role), a->redistributable ? QString() : tr(", not redistributable"));
            const auto answer = QMessageBox::question(
                this, tr("Include Your Own Files?"),
                tr("These files are your own or may not be passed on:\n\n%1\n\nInclude them in the package only if you are authorized to "
                   "share them. Otherwise they are listed in the package's manifest and left out.")
                    .arg(files.join(QLatin1Char('\n'))),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            includePrivate = answer == QMessageBox::Yes;
            if (includePrivate)
                authorization = tr("authorized by the user in Demo Studio");
        }
        exportPackage(folder, includePrivate, authorization);
    });
    connect(ui_->importPackageButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        const QString folder = QFileDialog::getExistingDirectory(this, tr("Import Demonstration Package"));
        if (folder.isEmpty())
            return;
        if (!importPackage(folder) && statusText().contains(QStringLiteral("already imported")) &&
            QMessageBox::question(this, tr("Replace the Demonstration?"), tr("This demonstration is already imported. Replace it with the package?")) ==
                QMessageBox::Yes)
            importPackage(folder, true);
    });
    // The recording's line: one line that never makes the panel (and so the main window) taller or
    // wider; the whole text is its tooltip.
    ui_->recordingStatusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    ui_->recordingStatusLabel->setFixedHeight(ui_->recordingStatusLabel->fontMetrics().height() + 2);
    refreshRecordingProfiles();
    updateButtons();
}

void DemoStudioPanel::refreshRecordingProfiles()
{
    // The recording profiles (RES-DEMO-020; those of reusable components after the built-in ones, RES-DEMO-029), or
    // the window as it is. The choice is kept while the profile still exists.
    const QString chosen = ui_->recordingProfileCombo->currentData().toString();
    const QSignalBlocker block(ui_->recordingProfileCombo);
    ui_->recordingProfileCombo->clear();
    ui_->recordingProfileCombo->addItem(tr("As the window is: its size, the wall clock"), QString());
    for (const resonant::demo::RecordingProfile& p : resonant::demo::allRecordingProfiles()) {
        ui_->recordingProfileCombo->addItem(tr("%1: %2 x %3, %4 fps, %5 clock").arg(qs(p.name)).arg(p.width).arg(p.height).arg(p.fps).arg(qs(p.clock)), qs(p.id));
        ui_->recordingProfileCombo->setItemData(ui_->recordingProfileCombo->count() - 1, qs(p.purpose), Qt::ToolTipRole);
    }
    ui_->recordingProfileCombo->setCurrentIndex(std::max(0, ui_->recordingProfileCombo->findData(chosen)));
}

DemoStudioPanel::~DemoStudioPanel() = default;

void DemoStudioPanel::setController(DemoController* controller)
{
    controller_ = controller;
    connect(controller_, &DemoController::stateChanged, this, &DemoStudioPanel::updateButtons);
    connect(controller_, &DemoController::libraryReloaded, this, &DemoStudioPanel::refresh);
    connect(controller_, &DemoController::recordingProgress, this, &DemoStudioPanel::updateRecordingStatus);
    connect(controller_, &DemoController::runStarted, this, [this] {
        showProfile();
        ui_->statusLabel->setText(tr("Running..."));
    });
    connect(controller_, &DemoController::stepStarted, this, [this](int index) {
        markStep(index, QStringLiteral("▶"));
        ui_->stepsList->setCurrentRow(index);
    });
    connect(controller_, &DemoController::stepFinished, this, [this](int index, bool ok, const QString& message) {
        markStep(index, ok ? QStringLiteral("✓") : QStringLiteral("✗"));
        if (!ok)
            ui_->statusLabel->setText(tr("Step %1 failed: %2").arg(index + 1).arg(message));
    });
    connect(controller_, &DemoController::waitingForPresenter, this, [this](int, const QString& text) {
        ui_->statusLabel->setText(tr("Waiting for Next: %1").arg(text));
    });
    connect(controller_, &DemoController::runFinished, this, [this](const QString& status, const QString& message) {
        QString text = message.isEmpty() ? tr("Finished: %1. Manifest: %2").arg(status, QFileInfo(controller_->manifestPath()).fileName())
                                         : tr("Finished: %1 (%2)").arg(status, message);
        // A video that was asked for is reported either way: written, or why not.
        const nlohmann::json& video = controller_->lastRun().video;
        if (video.value("status", std::string()) == "written")
            text += tr(" Video: %1.").arg(QFileInfo(controller_->videoPath()).fileName());
        else if (!video.empty())
            text += tr(" No video: %1.").arg(QString::fromStdString(video.value("reason", std::string())));
        ui_->statusLabel->setText(text);
        summarizeRecording();
    });
    connect(controller_, &DemoController::tourFinished, this, [this](const QString& status, const QString& message) {
        QString text = message.isEmpty() ? tr("Tour finished: %1. Manifest: %2").arg(status, QFileInfo(controller_->tourManifestPath()).fileName())
                                         : tr("Tour finished: %1 (%2)").arg(status, message);
        const nlohmann::json video = controller_->lastTour().value("video", nlohmann::json::object());
        if (video.value("status", std::string()) == "written")
            text += tr(" Video: %1.").arg(QString::fromStdString(video.value("file", std::string())));
        else if (!video.empty())
            text += tr(" No tour video: %1.").arg(QString::fromStdString(video.value("reason", std::string())));
        ui_->statusLabel->setText(text);
    });
    refresh();
}

void DemoStudioPanel::refresh()
{
    const QString selected = selectedProfile();
    ui_->profileList->clear();
    if (!controller_)
        return;
    for (const LoadedDemo& d : controller_->library().demos) {
        QString label = qs(d.profile.name);
        if (d.profile.status != "available")
            label += QStringLiteral(" (%1)").arg(qs(d.profile.status));
        auto* item = new QListWidgetItem(label);
        item->setData(Qt::UserRole, qs(d.profile.id));
        item->setToolTip(qs(d.profile.description));
        ui_->profileList->addItem(item);
    }
    const QString tour = ui_->tourCombo->currentData().toString();
    ui_->tourCombo->clear();
    for (const DemoTour& t : controller_->library().tours) {
        ui_->tourCombo->addItem(tr("%1 (%2 demonstrations)").arg(qs(t.name)).arg(t.entries.size()), qs(t.id));
        ui_->tourCombo->setItemData(ui_->tourCombo->count() - 1, qs(t.description), Qt::ToolTipRole);
    }
    selectTour(tour);
    refreshBookmarks();
    refreshRecordingProfiles();
    // Which voice a run would get, said before it starts.
    const VoiceTools tools = controller_->voiceTools();
    ui_->voiceCheck->setText(!tools.voiceCommand.empty() ? tr("Speak the narration (recorded voice-over, else the voice engine '%1')").arg(qs(tools.voiceEngine))
                             : tools.synthesizer.empty() ? tr("Speak the narration (recorded voice-overs only: no voice engine is configured or installed)")
                                                         : tr("Speak the narration (recorded voice-over, else synthesized by espeak-ng)"));
    ui_->recordCheck->setText(tools.encoder.empty() ? tr("Record a narrated video of the run (ffmpeg is not installed: frames and clips only)")
                                                    : tr("Record a narrated video of the run"));
    if (!controller_->library().errors.empty()) {
        QStringList errors;
        for (const auto& e : controller_->library().errors)
            errors.append(qs(e));
        ui_->statusLabel->setText(tr("Not loaded: %1").arg(errors.join(QStringLiteral("; "))));
    }
    if (!selectProfile(selected) && ui_->profileList->count() > 0)
        ui_->profileList->setCurrentRow(0);
}

void DemoStudioPanel::refreshBookmarks()
{
    const QString current = ui_->bookmarkCombo->currentData().toString();
    ui_->bookmarkCombo->clear();
    if (!controller_)
        return;
    QStringList seen;
    const std::vector<CameraBookmark> all = controller_->cameraBookmarks();
    // The last of an id is the one used (the user's replaces a bundled one): list each id once, as it is used.
    for (auto it = all.rbegin(); it != all.rend(); ++it) {
        const QString id = qs(it->id);
        if (seen.contains(id))
            continue;
        seen.prepend(id);
    }
    for (const QString& id : seen) {
        const CameraBookmark* b = findBookmark(all, id.toStdString());
        const QString label = b->name.empty() ? id : qs(b->name);
        ui_->bookmarkCombo->addItem(b->origin == "user" ? tr("%1 (yours)").arg(label) : label, id);
        ui_->bookmarkCombo->setItemData(ui_->bookmarkCombo->count() - 1, qs(b->description), Qt::ToolTipRole);
    }
    const int index = ui_->bookmarkCombo->findData(current);
    if (index >= 0)
        ui_->bookmarkCombo->setCurrentIndex(index);
}

QString DemoStudioPanel::check()
{
    if (!controller_)
        return {};
    const resonant::demo::LoadedDemo* d = controller_->library().find(selectedProfile().toStdString());
    if (!d)
        return {};
    applyOptions();
    const QString summary = QString::fromStdString(controller_->validate(d->sequence, &d->profile).summary());
    ui_->statusLabel->setText(summary);
    return summary;
}

PresentationEditor* DemoStudioPanel::openTimeline()
{
    if (!controller_)
        return nullptr;
    if (!editor_)
        editor_ = new PresentationEditor(*controller_, this);
    if (!editor_->loadProfile(selectedProfile()))
        return editor_;
    editor_->show();
    editor_->raise();
    return editor_;
}

QStringList DemoStudioPanel::bookmarkIds() const
{
    QStringList out;
    for (int k = 0; k < ui_->bookmarkCombo->count(); ++k)
        out.append(ui_->bookmarkCombo->itemData(k).toString());
    return out;
}

bool DemoStudioPanel::goToBookmark(const QString& id)
{
    if (!controller_)
        return false;
    QString error;
    if (!controller_->goToBookmark(id, 2.0, &error)) {
        ui_->statusLabel->setText(tr("Camera: %1").arg(error));
        return false;
    }
    const int index = ui_->bookmarkCombo->findData(id);
    if (index >= 0)
        ui_->bookmarkCombo->setCurrentIndex(index);
    ui_->statusLabel->setText(tr("Camera: moving to %1").arg(ui_->bookmarkCombo->currentText()));
    return true;
}

bool DemoStudioPanel::saveBookmark(const QString& name)
{
    if (!controller_)
        return false;
    // The id from the name: lower case, words joined by hyphens.
    QString id = name.trimmed().toLower();
    id.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    id.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (id.isEmpty())
        id = QStringLiteral("view");
    QString error;
    if (!controller_->saveCameraBookmark(id, name.trimmed(), &error)) {
        ui_->statusLabel->setText(tr("Camera view not saved: %1").arg(error));
        return false;
    }
    refreshBookmarks();
    const int index = ui_->bookmarkCombo->findData(id);
    if (index >= 0)
        ui_->bookmarkCombo->setCurrentIndex(index);
    ui_->statusLabel->setText(tr("Camera view saved as %1").arg(name.trimmed()));
    return true;
}

QStringList DemoStudioPanel::profileIds() const
{
    QStringList out;
    for (int k = 0; k < ui_->profileList->count(); ++k)
        out.append(ui_->profileList->item(k)->data(Qt::UserRole).toString());
    return out;
}

bool DemoStudioPanel::selectProfile(const QString& id)
{
    for (int k = 0; k < ui_->profileList->count(); ++k)
        if (ui_->profileList->item(k)->data(Qt::UserRole).toString() == id) {
            ui_->profileList->setCurrentRow(k);
            return true;
        }
    return false;
}

QString DemoStudioPanel::selectedProfile() const
{
    const auto* item = ui_->profileList->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

void DemoStudioPanel::showProfile()
{
    ui_->stepsList->clear();
    ui_->notesView->clear();
    if (!controller_)
        return;
    const LoadedDemo* d = controller_->library().find(selectedProfile().toStdString());
    if (!d) {
        ui_->profileView->clear();
        return;
    }
    const DemoProfile& p = d->profile;
    const auto list = [](const std::vector<std::string>& items) {
        QString out;
        for (const auto& s : items)
            out += QStringLiteral("<li>%1</li>").arg(esc(s));
        return out.isEmpty() ? QString() : QStringLiteral("<ul>%1</ul>").arg(out);
    };
    QString html = QStringLiteral("<h3>%1</h3><p>%2</p><p><b>Status:</b> %3 &nbsp; <b>Domain:</b> %4 &nbsp; <b>Audience:</b> %5 &nbsp; "
                                  "<b>About</b> %6 min</p>")
                       .arg(esc(p.name), esc(p.description), esc(p.status), esc(p.domain), esc(p.audience))
                       .arg(p.durationMinutes, 0, 'f', 0);
    // Its preview (RES-DEMO-010): the thumbnail kept in demos/assets/<id>/ and where it comes from.
    if (const auto record = loadAssetRecord(d->root / "demos" / "assets" / p.id / "assets.json"); record) {
        if (const AssetFile* thumb = record.value().find("thumbnail")) {
            const QString file = qs((d->root / "demos" / "assets" / p.id / thumb->file).string());
            html += QStringLiteral("<p><img src=\"%1\" width=\"%2\"/><br/><small>Preview: the application after step %3 of a run on %4 "
                                   "(captured from the application; demos/assets/%5)</small></p>")
                        .arg(QUrl::fromLocalFile(file).toString(), QString::number(thumb->width), esc(record.value().previewStep),
                             esc(record.value().run.value("startedUtc", std::string()).substr(0, 10)), esc(p.id));
        }
    }
    html += QStringLiteral("<p><b>Problem:</b> %1</p><p><b>You configure:</b> %2</p><p><b>Resonant calculates:</b> %3</p>"
                           "<p><b>What it means:</b> %4</p><p><b>Inspect it:</b> %5</p><p><b>Why it matters:</b> %6</p>"
                           "<p><b>Assumptions and limits:</b> %7</p>")
                .arg(esc(p.story.problem), esc(p.story.configure), esc(p.story.calculate), esc(p.story.meaning), esc(p.story.inspect),
                     esc(p.story.value), esc(p.story.assumptions));
    // The definition (RES-DEMO-022), where the profile gives it.
    if (!p.objective.empty())
        html += QStringLiteral("<p><b>Scientific objective:</b> %1</p>").arg(esc(p.objective));
    if (!p.learningObjectives.empty())
        html += QStringLiteral("<p><b>You will learn:</b></p>") + list(p.learningObjectives);
    if (!p.capabilities.empty()) {
        QStringList caps;
        for (const std::string& c : p.capabilities)
            caps << esc(c);
        html += QStringLiteral("<p><b>Physics it needs:</b> %1</p>").arg(caps.join(QStringLiteral(", ")));
    }
    if (!p.geometry.empty())
        html += QStringLiteral("<p><b>Geometry:</b></p>") + list(p.geometry);
    if (!p.materials.empty())
        html += QStringLiteral("<p><b>Materials:</b></p>") + list(p.materials);
    if (!p.expected.empty())
        html += QStringLiteral("<p><b>Expected results:</b></p>") + list(p.expected);
    if (!p.verification.empty()) {
        std::vector<std::string> checks;
        for (const VerificationCriterion& c : p.verification) {
            const auto bound = [](const std::optional<double>& v, const char* none) {
                return v ? QString::number(*v, 'g', 6).toStdString() : std::string(none);
            };
            checks.push_back((c.description.empty() ? c.id : c.description) + ": " + bound(c.min, "-inf") + " .. " + bound(c.max, "+inf") +
                             (c.unit.empty() ? std::string() : " " + c.unit));
        }
        html += QStringLiteral("<p><b>Numbers checked when it runs</b> (a number outside its range fails the run):</p>") + list(checks);
    }
    if (p.budgetSeconds > 0.0)
        html += QStringLiteral("<p><b>Time limit when run unattended:</b> %1 s</p>").arg(p.budgetSeconds, 0, 'f', 0);
    if (!p.remaining.empty())
        html += QStringLiteral("<p><b>Not yet part of this demonstration:</b></p>") + list(p.remaining);
    if (!p.project.empty())
        html += QStringLiteral("<p><b>Project:</b> <code>%1</code></p>").arg(esc(p.project));
    // Its datasets with their origin, its version, and where it comes from (RES-DEMO-030).
    if (!p.datasets.empty()) {
        std::vector<std::string> datasets;
        for (const DatasetReference& data : p.datasets)
            datasets.push_back((data.file.empty() ? data.description : data.file) + " (" + data.origin + ")");
        html += QStringLiteral("<p><b>Datasets:</b></p>") + list(datasets);
    }
    QString version = tr("Version %1 (sequence %2)").arg(esc(p.profileVersion), esc(d->sequence.version));
    if (p.migration.migrated())
        version += tr("; written in profile format %1 and read through the migration to format %2").arg(p.migration.from).arg(p.migration.to);
    if (d->origin == "imported")
        version += tr("; imported from a demonstration package");
    html += QStringLiteral("<p><b>%1</b></p>").arg(version);
    if (!p.migration.warnings.empty())
        html += QStringLiteral("<p><b>To check after the migration:</b></p>") + list(p.migration.warnings);
    ui_->profileView->setHtml(html);
    for (const DemoStep& s : d->sequence.steps)
        ui_->stepsList->addItem(QStringLiteral("   %1  %2").arg(qs(s.id), qs(s.description.empty() ? s.action : s.description)));
    updateButtons();
}

void DemoStudioPanel::markStep(int index, const QString& state)
{
    if (index < 0 || index >= ui_->stepsList->count())
        return;
    QListWidgetItem* item = ui_->stepsList->item(index);
    item->setText(state + item->text().mid(1));
}

int DemoStudioPanel::stepRows() const
{
    return ui_->stepsList->count();
}

QString DemoStudioPanel::stepText(int row) const
{
    return row >= 0 && row < ui_->stepsList->count() ? ui_->stepsList->item(row)->text() : QString();
}

bool DemoStudioPanel::exportPackage(const QString& folder, bool includePrivate, const QString& authorization)
{
    if (!controller_ || selectedProfile().isEmpty())
        return false;
    auto manifest = controller_->exportPackage(selectedProfile(), folder, includePrivate, authorization);
    if (!manifest) {
        ui_->statusLabel->setText(tr("The package was not written: %1").arg(qs(manifest.message())));
        return false;
    }
    const auto& excluded = manifest.value()["excluded"];
    QString text = tr("Package written to %1: %2 files").arg(QFileInfo(folder).fileName()).arg(manifest.value()["assets"].size());
    if (!excluded.empty()) {
        QStringList left;
        for (const auto& e : excluded)
            left << qs(e.value("path", std::string()));
        text += tr("; left out (see its package.json): %1").arg(left.join(QStringLiteral(", ")));
    }
    ui_->statusLabel->setText(text + QLatin1Char('.'));
    return true;
}

bool DemoStudioPanel::importPackage(const QString& folder, bool replace)
{
    if (!controller_)
        return false;
    auto id = controller_->importPackage(folder, replace);
    if (!id) {
        ui_->statusLabel->setText(tr("Not imported: %1").arg(qs(id.message())));
        return false;
    }
    selectProfile(id.value());
    ui_->statusLabel->setText(tr("Imported the demonstration %1.").arg(id.value()));
    return true;
}

QString DemoStudioPanel::profileText() const
{
    return ui_->profileView->toPlainText();
}

QString DemoStudioPanel::statusText() const
{
    return ui_->statusLabel->text();
}

bool DemoStudioPanel::run(bool attended, bool presenter)
{
    if (!controller_ || controller_->isRunning())
        return false;
    if (confirm_ && !confirm_())
        return false;
    showProfile();
    applyOptions();
    if (presenter && presenter_)
        presenter_(true);
    const bool started = controller_->startProfile(selectedProfile(), attended);
    if (!started) {
        // Refused before the run (RES-DEMO-028): what is missing, named; otherwise the Console says why.
        const resonant::demo::ValidationReport& report = controller_->lastValidation();
        ui_->statusLabel->setText(!report.ok() && report.demonstration == selectedProfile().toStdString()
                                      ? tr("Not started. %1").arg(QString::fromStdString(report.summary()))
                                      : tr("The demonstration could not start (see the Console)."));
        if (presenter && presenter_)
            presenter_(false);
    }
    return started;
}

void DemoStudioPanel::applyOptions()
{
    const int p = ui_->paceCombo->currentIndex();
    controller_->setPacing(p == 0 ? DemoController::Pacing::WaitForNext : p == 1 ? DemoController::Pacing::FollowNarration : DemoController::Pacing::None);
    controller_->setVoice(ui_->voiceCheck->isChecked());
    controller_->setVideo(ui_->recordCheck->isChecked());
    // A recording profile applies to a recorded run; the defaults come back when none is chosen.
    const QString id = ui_->recordingProfileCombo->currentData().toString();
    const resonant::demo::RecordingProfile* profile =
        ui_->recordCheck->isChecked() && !id.isEmpty() ? resonant::demo::findRecordingProfile(id.toStdString()) : nullptr;
    if (profile || profileApplied_)
        controller_->setRecordingProfile(profile);
    profileApplied_ = profile != nullptr;
    controller_->setPackage(ui_->recordCheck->isChecked() && ui_->packageCheck->isChecked());
}

bool DemoStudioPanel::selectRecordingProfile(const QString& id)
{
    const int k = ui_->recordingProfileCombo->findData(id);
    if (k < 0)
        return false;
    ui_->recordingProfileCombo->setCurrentIndex(k);
    return true;
}

QString DemoStudioPanel::recordingProfile() const
{
    return ui_->recordingProfileCombo->currentData().toString();
}

void DemoStudioPanel::setPackage(bool on)
{
    ui_->packageCheck->setChecked(on);
}

QString DemoStudioPanel::recordingStatusText() const
{
    return recordingText_;
}

void DemoStudioPanel::setRecordingLine(const QString& text)
{
    recordingText_ = text;
    const QStringList lines = text.split(QLatin1Char('\n'));
    ui_->recordingStatusLabel->setText(lines.size() > 1 ? tr("%1 (%2 problem(s): see the tooltip)").arg(lines.front()).arg(lines.size() - 1) : text);
    ui_->recordingStatusLabel->setToolTip(text);
}

void DemoStudioPanel::updateRecordingStatus()
{
    // What the recording is doing. While frames are taken on the frame clock the panel shows only what
    // that clock decides (it may be in the picture, and the machine's speed would change its pixels);
    // the wall-clock figures follow in the summary and on the command line.
    if (!controller_)
        return;
    const DemoController::RecordingStatus& s = controller_->recordingStatus();
    QStringList parts;
    if (s.recording) {
        parts << tr("Recording: frame %1 of about %2").arg(s.frame).arg(s.targetFrames) << tr("%1 s of picture").arg(s.pictureSeconds, 0, 'f', 1);
        if (s.simulationSeconds >= 0.0)
            parts << tr("simulated time %1 ms").arg(s.simulationSeconds * 1e3, 0, 'g', 4);
        if (controller_->clock() == resonant::demo::RecordingClock::Wall)
            parts << tr("%1 s elapsed").arg(s.recordingSeconds, 0, 'f', 0) << tr("%1 ms per frame").arg(s.renderMilliseconds, 0, 'f', 0);
        parts << tr("%1 MB of frames").arg(static_cast<double>(s.outputBytes) / 1e6, 0, 'f', 1);
    } else if (s.encoding)
        parts << tr("Encoding the video: %1 %").arg(100.0 * s.encodedFraction, 0, 'f', 0) << tr("%1 MB").arg(static_cast<double>(s.outputBytes) / 1e6, 0, 'f', 1);
    else
        return;  // the summary of the finished recording stays
    QString text = parts.join(QStringLiteral(" - "));
    for (const QString& e : s.errors)
        text += QLatin1Char('\n') + tr("Problem: %1").arg(e);
    setRecordingLine(text);
}

void DemoStudioPanel::summarizeRecording()
{
    // The finished recording: frames, picture, how long it took, the checked video, the package, problems.
    const nlohmann::json& r = controller_->lastRun().recording;
    if (r.empty()) {
        setRecordingLine(QString());
        return;
    }
    const nlohmann::json d = r.value("diagnostics", nlohmann::json::object());
    QString text = tr("Recorded %1 frames in %2 s (%3 ms per frame on average)")
                       .arg(d.value("frames", 0))
                       .arg(d.value("wallSeconds", 0.0), 0, 'f', 0)
                       .arg(d.value("renderMillisecondsMean", 0.0), 0, 'f', 0);
    const nlohmann::json& video = controller_->lastRun().video;
    const nlohmann::json checked = video.value("validated", nlohmann::json::object());
    if (video.value("status", std::string()) == "written")
        text += checked.value("ok", false) ? tr("; the video was checked: %1 x %2, %3 fps, %4 s")
                                                 .arg(checked["size"][0].get<int>())
                                                 .arg(checked["size"][1].get<int>())
                                                 .arg(checked.value("fps", 0.0))
                                                 .arg(checked.value("seconds", 0.0), 0, 'f', 1)
                                           : tr("; the video was not confirmed: %1").arg(qs(checked.value("reason", checked.value("problems", nlohmann::json::array()).dump())));
    const nlohmann::json& package = controller_->lastRun().package;
    if (!package.empty())
        text += tr("; package: %1").arg(qs(package.value("status", std::string())));
    text += QLatin1Char('.');
    for (const auto& e : r.value("errors", nlohmann::json::array()))
        text += QLatin1Char('\n') + tr("Problem: %1").arg(qs(e.get<std::string>()));
    setRecordingLine(text);
}

void DemoStudioPanel::setPace(int pace)
{
    ui_->paceCombo->setCurrentIndex(pace);
}

int DemoStudioPanel::pace() const
{
    return ui_->paceCombo->currentIndex();
}

void DemoStudioPanel::setVoice(bool on)
{
    ui_->voiceCheck->setChecked(on);
}

void DemoStudioPanel::setRecording(bool on)
{
    ui_->recordCheck->setChecked(on);
}

QStringList DemoStudioPanel::tourIds() const
{
    QStringList out;
    for (int k = 0; k < ui_->tourCombo->count(); ++k)
        out.append(ui_->tourCombo->itemData(k).toString());
    return out;
}

bool DemoStudioPanel::selectTour(const QString& id)
{
    const int k = ui_->tourCombo->findData(id);
    if (k < 0)
        return false;
    ui_->tourCombo->setCurrentIndex(k);
    return true;
}

bool DemoStudioPanel::runTour(bool attended, bool presenter)
{
    if (!controller_ || controller_->isRunning() || controller_->tourActive() || ui_->tourCombo->currentIndex() < 0)
        return false;
    if (confirm_ && !confirm_())
        return false;
    applyOptions();
    if (presenter && presenter_)
        presenter_(true);
    const bool started = controller_->startTour(ui_->tourCombo->currentData().toString(), attended);
    if (!started) {
        ui_->statusLabel->setText(tr("The tour could not start (see the Console)."));
        if (presenter && presenter_)
            presenter_(false);
    }
    return started;
}

void DemoStudioPanel::updateButtons()
{
    const bool running = controller_ && controller_->isRunning();
    const bool tour = controller_ && controller_->tourActive();
    ui_->runButton->setEnabled(!running && !tour && !selectedProfile().isEmpty());
    ui_->runTourButton->setEnabled(!running && !tour && ui_->tourCombo->count() > 0);
    ui_->checkButton->setEnabled(!running && !tour && !selectedProfile().isEmpty());
    ui_->backButton->setEnabled(controller_ && controller_->canGoBack());
    if (controller_ && controller_->isAssembling())
        ui_->statusLabel->setText(tr("Assembling the video..."));
    ui_->nextButton->setEnabled(running && (controller_->isWaitingForPresenter() || controller_->isHolding() || controller_->isPaused()));
    ui_->pauseButton->setEnabled(running);
    ui_->pauseButton->setText(controller_ && controller_->isPaused() ? tr("Resume") : tr("Pause"));
    ui_->stopButton->setEnabled(running);
    ui_->restartButton->setEnabled(!running && controller_ && !controller_->sequence().steps.empty());
    ui_->exportButton->setEnabled(controller_ && !controller_->manifestPath().isEmpty());
    // The run's explicit state (RES-DEMO-023), and how it is executed while it runs.
    if (controller_) {
        const std::string_view name = toString(controller_->state());
        QString state = QString::fromLatin1(name.data(), static_cast<qsizetype>(name.size())).replace(QLatin1Char('-'), QLatin1Char(' '));
        if (running && !controller_->lastRun().mode.empty())
            state += QStringLiteral(" (%1)").arg(qs(controller_->lastRun().mode));
        ui_->stateLabel->setText(tr("State: %1").arg(state));
    }
}

QString DemoStudioPanel::stateText() const
{
    return ui_->stateLabel->text();
}

void DemoStudioPanel::applyExportDefaults()
{
    // A profile's export configuration preselects the recording profile and the package; the
    // choices made here afterwards are what a run uses (RES-DEMO-022).
    if (!controller_)
        return;
    const LoadedDemo* d = controller_->library().find(selectedProfile().toStdString());
    if (!d || d->profile.exportConfig.empty())
        return;
    if (!d->profile.exportConfig.recordingProfile.empty())
        selectRecordingProfile(qs(d->profile.exportConfig.recordingProfile));
    ui_->packageCheck->setChecked(d->profile.exportConfig.package);
}
