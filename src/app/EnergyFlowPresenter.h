// The energy ledger in space, in the viewport (REQ-CHAT-20261128-052, RES-ACC-017, ADR-000301): an
// energy scene's datasets (coupling/EnergyLedgerScene) registered with the visualization workspace and
// shown as its layers - a map of one density on the plane through the slab, the flux as arrows, the
// energy's tracers moving at its transport velocity - and the tracers' playback: one loop of the slowest
// crossing in a stated number of seconds on screen (the slow-down is stated), on the wall clock or on a
// clock the caller gives (a recording's frame clock). No physics here.
#pragma once

#include "coupling/EnergyLedgerScene.h"
#include "foundation/Result.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <nlohmann/json.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

class DemoController;
class VisualizationWorkspace;

class EnergyFlowPresenter : public QObject {
    Q_OBJECT
public:
    explicit EnergyFlowPresenter(VisualizationWorkspace& workspace, QObject* parent = nullptr);

    // view: {"map": "em-density" | "converted-density" | "temperature" | "none",
    //        "vectors": "poynting" | "heat-flux" | "none", "tracers": true | false}.
    // Its own layers are replaced; a view without tracers stops the playback; what it shows is returned.
    resonant::Result<nlohmann::json> show(std::shared_ptr<const resonant::coupling::EnergyScene> scene, const nlohmann::json& view);
    void clear();
    const resonant::coupling::EnergyScene* scene() const { return scene_.get(); }
    const std::vector<std::string>& layers() const { return layers_; }

    // Plays the tracers: one loop in `screenSeconds`. With a clock, the time follows it (advanceTo
    // is called by whoever owns the clock); without one, a timer follows the wall clock.
    resonant::Status play(double screenSeconds, bool ownTimer = true);
    void stop();
    bool playing() const { return playing_; }
    // The tracers' time for a reading of the playing clock (seconds since play()).
    void advanceTo(double clockSeconds);
    // A recording's clock: after each frame the next one's time (its run seconds plus one frame); the
    // playback stops with the run.
    void followFrames(DemoController& demos, double framesPerSecond);
    // Seconds on screen for one second of the energy's own time.
    double slowdown() const;
    double sceneTime() const { return sceneTime_; }

signals:
    void changed();

private:
    VisualizationWorkspace& workspace_;
    std::shared_ptr<const resonant::coupling::EnergyScene> scene_;
    std::vector<std::string> layers_;
    QTimer timer_;
    QList<QMetaObject::Connection> frames_;
    double frameStart_ = -1.0;
    QElapsedTimer wall_;
    bool playing_ = false;
    double screenSeconds_ = 0.0;
    double sceneTime_ = 0.0;
};
