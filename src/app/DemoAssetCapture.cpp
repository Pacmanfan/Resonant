// A demonstration's kept assets, captured from a run (RES-DEMO-010, REQ-CHAT-20261128-055, ADR-000320).
#include "DemoAssetCapture.h"

#include "AnnotationOverlay.h"
#include "DemoController.h"
#include "MainWindow.h"
#include "NarrationOverlay.h"
#include "ViewportWidget.h"
#include "demo/Assets.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

namespace {

using resonant::demo::AssetFile;
using resonant::demo::AssetRecord;

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

}  // namespace

DemoAssetCapture::DemoAssetCapture(MainWindow& window, DemoController& demos, const QString& assetsRoot, const QString& id, const QString& previewStep,
                                   QObject* parent)
    : QObject(parent), window_(window), demos_(demos), root_(assetsRoot), id_(id), previewStep_(previewStep)
{
    const resonant::demo::LoadedDemo* demo = demos_.library().find(id_.toStdString());
    if (!demo || demo->sequence.steps.empty()) {
        finish(false, tr("there is no demonstration '%1' with steps").arg(id_));
        return;
    }
    // The step named before, so the preview is captured where it was.
    if (previewStep_.isEmpty()) {
        const auto record = resonant::demo::loadAssetRecord((QDir(folder()).absoluteFilePath(QStringLiteral("assets.json"))).toStdString());
        if (record && !record.value().previewStep.empty())
            previewStep_ = qs(record.value().previewStep);
    }
    if (previewStep_.isEmpty())
        previewStep_ = qs(demo->sequence.steps.back().id);
    const auto& steps = demo->sequence.steps;
    if (std::none_of(steps.begin(), steps.end(), [&](const resonant::demo::DemoStep& s) { return qs(s.id) == previewStep_; })) {
        finish(false, tr("the demonstration %1 has no step '%2'").arg(id_, previewStep_));
        return;
    }
    connect(&demos_, &DemoController::stepFinished, this, &DemoAssetCapture::onStepFinished);
    connect(&demos_, &DemoController::runFinished, this, &DemoAssetCapture::onRunFinished);
}

QString DemoAssetCapture::folder() const
{
    return QDir(root_).absoluteFilePath(id_);
}

void DemoAssetCapture::onStepFinished(int index, bool ok, const QString&)
{
    const auto& steps = demos_.sequence().steps;
    if (!ok || done_ || index < 0 || index >= static_cast<int>(steps.size()) || qs(steps[static_cast<size_t>(index)].id) != previewStep_ ||
        !demos_.profile() || demos_.profile()->id != id_.toStdString())
        return;
    // As a `capture` step takes a screenshot: the application, not the narration or the callouts.
    NarrationOverlay& narration = window_.narrationOverlay();
    const bool narrated = narration.isVisible();
    narration.hide();
    const bool callouts = window_.annotationOverlay().isVisible();
    window_.annotationOverlay().hide();
    for (int k = 0; k < 3; ++k)
        QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    window_.viewport().refresh();
    picture_ = window_.grab().toImage();
    if (callouts)
        window_.annotationOverlay().show();
    if (narrated) {
        narration.show();
        narration.raise();
    }
}

void DemoAssetCapture::onRunFinished(const QString& status, const QString& message)
{
    if (done_)
        return;
    if (status != QLatin1String("completed")) {
        finish(false, tr("the run %1 (%2): no assets written").arg(status, message));
        return;
    }
    if (picture_.isNull()) {
        finish(false, tr("the window could not be captured after step %1: no assets written").arg(previewStep_));
        return;
    }
    const QString problem = write();
    finish(problem.isEmpty(), problem.isEmpty() ? tr("assets written to %1").arg(folder()) : problem);
}

QString DemoAssetCapture::write()
{
    using json = nlohmann::json;
    const resonant::demo::DemoRun& run = demos_.lastRun();
    const resonant::demo::DemoProfile* profile = demos_.profile();
    QDir dir(folder());
    if (!dir.mkpath(QStringLiteral(".")))
        return tr("cannot create %1").arg(folder());
    const QImage preview = picture_.width() > resonant::demo::kPreviewWidth
                               ? picture_.scaledToWidth(resonant::demo::kPreviewWidth, Qt::SmoothTransformation)
                               : picture_;
    const QImage thumbnail = preview.scaledToWidth(resonant::demo::kThumbnailWidth, Qt::SmoothTransformation);
    const QString previewFile = dir.absoluteFilePath(QStringLiteral("preview.png"));
    const QString thumbnailFile = dir.absoluteFilePath(QStringLiteral("thumbnail.png"));
    const QString resultsFile = dir.absoluteFilePath(QStringLiteral("results.json"));
    if (!preview.save(previewFile, "PNG") || !thumbnail.save(thumbnailFile, "PNG"))
        return tr("the preview could not be written into %1").arg(folder());
    {
        QFile out(resultsFile);
        const QByteArray text = QByteArray::fromStdString(resonant::demo::scientificResultSummary(run, profile).dump(1) + "\n");
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(text) != text.size())
            return tr("the result summary could not be written into %1").arg(folder());
    }
    const auto described = [](const QString& path, const char* kind, const char* provenance, const std::string& source, const QImage* image) {
        AssetFile f;
        f.file = QFileInfo(path).fileName().toStdString();
        f.kind = kind;
        f.provenance = provenance;
        f.source = source;
        f.sha256 = resonant::demo::sha256OfFile(path.toStdString());
        f.bytes = static_cast<std::uint64_t>(QFileInfo(path).size());
        if (image) {
            f.width = image->width();
            f.height = image->height();
        }
        return f;
    };
    const std::string step = previewStep_.toStdString();
    AssetRecord record;
    record.demonstration = id_.toStdString();
    record.previewStep = step;
    record.run = resonant::demo::runIdentity(run, profile);
    record.run["window"] = json::array({picture_.width(), picture_.height()});
    record.command = "resonant --run-demo " + record.demonstration + " --demo-assets demos/assets --demo-preview-step " + step;
    record.files.push_back(described(previewFile, "preview", "captured",
                                     "the application's main window after step " + step + " of the run, without the narration and the callouts, " +
                                         std::to_string(picture_.width()) + " x " + std::to_string(picture_.height()) + " pixels scaled to " +
                                         std::to_string(preview.width()) + " wide",
                                     &preview));
    AssetFile thumb = described(thumbnailFile, "thumbnail", "derived", "preview.png scaled to " + std::to_string(thumbnail.width()) + " pixels wide", &thumbnail);
    thumb.derivedFrom = "preview.png";
    record.files.push_back(thumb);
    record.files.push_back(described(resultsFile, "result-summary", "computed",
                                     "the run's manifest: its verification results, the numbers its calculating steps recorded, its exports and "
                                     "screenshots",
                                     nullptr));
    if (const resonant::Status st = record.validate(); !st)
        return qs(st.message());
    QFile out(dir.absoluteFilePath(QStringLiteral("assets.json")));
    const QByteArray text = QByteArray::fromStdString(resonant::demo::toJson(record).dump(1) + "\n");
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(text) != text.size())
        return tr("the asset record could not be written into %1").arg(folder());
    out.close();
    const std::vector<std::string> problems = resonant::demo::checkAssetFolder(record, folder().toStdString());
    return problems.empty() ? QString() : qs(problems.front());
}

void DemoAssetCapture::finish(bool written, const QString& message)
{
    done_ = true;
    written_ = written;
    message_ = message;
    emit finished(written, message);
}
