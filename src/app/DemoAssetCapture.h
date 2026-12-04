// A demonstration's kept assets, captured from a run (RES-DEMO-010, REQ-CHAT-20261128-055,
// ADR-000320; docs/demos/DEMO_ASSETS.md). During the next run of the demonstration it grabs the
// main window after the preview step, as a `capture` step does (the narration and the callouts
// hidden, everything pending drawn). When the run completes it writes the demonstration's asset
// folder: preview.png (the picture, at most kPreviewWidth pixels wide), thumbnail.png (the preview
// at kThumbnailWidth), results.json (the run's scientific result summary) and assets.json (each
// file's kind, provenance, source, size and SHA-256, the run's identity and the command that makes
// them again). A run that fails or is stopped writes nothing.
#pragma once

#include <QImage>
#include <QObject>
#include <QString>

class DemoController;
class MainWindow;

class DemoAssetCapture : public QObject {
    Q_OBJECT
public:
    // `assetsRoot`: the folder that holds every demonstration's asset folder (demos/assets in the
    // source tree). `previewStep`: the step after which the preview is captured; empty: the step
    // the demonstration's asset record names, else its last step.
    DemoAssetCapture(MainWindow& window, DemoController& demos, const QString& assetsRoot, const QString& id, const QString& previewStep = QString(),
                     QObject* parent = nullptr);

    QString previewStep() const { return previewStep_; }
    QString folder() const;  // <assetsRoot>/<id>
    bool done() const { return done_; }
    bool written() const { return written_; }
    QString message() const { return message_; }  // what was written, or why nothing was

signals:
    void finished(bool written, const QString& message);

private:
    void onStepFinished(int index, bool ok, const QString& message);
    void onRunFinished(const QString& status, const QString& message);
    QString write();  // empty: written; else why not
    void finish(bool written, const QString& message);

    MainWindow& window_;
    DemoController& demos_;
    QString root_, id_, previewStep_;
    QImage picture_;
    bool done_ = false, written_ = false;
    QString message_;
};
