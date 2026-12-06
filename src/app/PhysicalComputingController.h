// The application side of physical computing (REQ-CHAT-20261128-149, RES-PHC-039): the
// Physical Computing Studio's access to PhysicalComputingService through the GUI's own session.
// No physics here.
#pragma once

#include "coupling/ComputingFullWave.h"
#include "foundation/Result.h"
#include "render/FieldLayer.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <nlohmann/json.hpp>

class DocumentController;

class PhysicalComputingController : public QObject {
    Q_OBJECT
public:
    explicit PhysicalComputingController(DocumentController* document, QObject* parent = nullptr);

    // The catalog (kinds, classes, labels, requests) with its example design.
    nlohmann::json catalog() const;
    // The designs kept in the project.
    nlohmann::json designs() const;
    // The validation of a design: {"valid", "issues", "design", "keys", "layers", "realizability"}.
    resonant::Result<nlohmann::json> validate(const nlohmann::json& design);
    // Runs a request in the calling thread (format resonant.physical-computing-result).
    resonant::Result<nlohmann::json> run(const nlohmann::json& request);
    // {"views", "pipeline"} of a result.
    resonant::Result<nlohmann::json> views(const nlohmann::json& result);
    // Keeps a valid design in the project (one undoable step) / removes it.
    resonant::Result<QString> save(const nlohmann::json& design);
    resonant::Result<QString> remove(const QString& id);

    // The Studio's modules (REQ-CHAT-20261128-170, RES-PHC-072, RES-PHC-076): a laboratory study with
    // its measurement plan, a synthetic acquisition (labelled synthetic), a study's experimental
    // workflow, a result exported, the project's programmable structures and a configuration of a
    // device made from one of their saved configurations.
    resonant::Result<nlohmann::json> createExperiment(const nlohmann::json& spec);
    resonant::Result<nlohmann::json> acquire(const nlohmann::json& spec);
    resonant::Result<nlohmann::json> workflow(const QString& studyId);
    resonant::Result<QString> exportResult(const nlohmann::json& result, const QString& format, const nlohmann::json& design = nlohmann::json());
    nlohmann::json structures() const;
    resonant::Result<nlohmann::json> importConfiguration(const nlohmann::json& design, const nlohmann::json& spec);

    // The full-wave field of a result (REQ-CHAT-20261128-152): its recorded frames on a plane,
    // shown in the viewport one at a time - never blended - as the instantaneous pressure on one
    // colour scale for the whole run, so that the field's growth and decay are seen.
    bool setFullWave(const nlohmann::json& fullWaveResult);  // false when it holds no frames
    void clearField();
    QStringList fieldPlanes() const;
    bool selectPlane(const QString& id);
    QString plane() const;
    int frameCount() const;
    double fieldScale() const { return scale_; }  // Pa at the top of the colour scale
    // The top of a plane's colour scale: the 99.9th percentile of |p| over its frames (the source's cells saturate).
    static double fieldScale(const std::vector<std::vector<float>>& frames);
    int frame() const { return frame_; }
    double frameTime() const;  // s, simulated
    void showFrame(int index);
    void setPlaying(bool playing, double framesPerSecond = 15.0);
    bool playing() const { return timer_.isActive(); }
    // While frame-locked (a recording on the frame clock, RES-DEMO-019) the playback does not follow its timer:
    // advancePlayback() moves it by exactly the playback time given, framesPerSecond field frames a second, one
    // recorded frame at a time (REQ-AUTO-20261206-007).
    void setFrameLocked(bool locked);
    bool frameLocked() const { return frameLocked_; }
    void advancePlayback(double playbackSeconds);

signals:
    void modelChanged();
    void fieldChanged(const resonant::render::ComplexFieldGrid& grid, const resonant::render::FieldDisplay& display);
    void frameChanged(double simulatedSeconds);

private:
    DocumentController* document_;
    std::vector<resonant::coupling::FullWavePlane> planes_;
    std::vector<double> times_;
    int plane_ = 0, frame_ = 0;
    double scale_ = 1.0;
    QTimer timer_;
    bool frameLocked_ = false;
    double framesPerSecond_ = 15.0;
    double owedFrames_ = 0.0;  // field frames owed by the playback time given while frame-locked
};
