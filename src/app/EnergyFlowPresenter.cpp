#include "EnergyFlowPresenter.h"

#include "DemoController.h"
#include "VisualizationWorkspace.h"

#include "visualization/VisualizationScene.h"

#include <cmath>
#include <map>

using nlohmann::json;
using resonant::Result;
using resonant::Status;
namespace vis = resonant::visualization;

EnergyFlowPresenter::EnergyFlowPresenter(VisualizationWorkspace& workspace, QObject* parent) : QObject(parent), workspace_(workspace)
{
    timer_.setInterval(33);
    connect(&timer_, &QTimer::timeout, this, [this] { advanceTo(wall_.elapsed() / 1000.0); });
}

void EnergyFlowPresenter::clear()
{
    stop();
    for (const std::string& id : layers_)
        workspace_.removeLayer(id);
    layers_.clear();
    emit changed();
}

Result<json> EnergyFlowPresenter::show(std::shared_ptr<const resonant::coupling::EnergyScene> scene, const json& view)
{
    using R = Result<json>;
    if (!scene)
        return R::failure("there is no energy scene to show");
    static const std::map<std::string, std::string> maps = {
        {"em-density", "energy/em-density"}, {"converted-density", "energy/converted-density"}, {"temperature", "energy/temperature"}};
    static const std::map<std::string, std::string> vectors = {{"poynting", "energy/poynting"}, {"heat-flux", "energy/heat-flux"}};
    const std::string map = view.value("map", std::string("em-density")), arrows = view.value("vectors", std::string("poynting"));
    if (map != "none" && !maps.contains(map))
        return R::failure("unknown energy map '" + map + "' (em-density, converted-density, temperature, none)");
    if (arrows != "none" && !vectors.contains(arrows))
        return R::failure("unknown energy vectors '" + arrows + "' (poynting, heat-flux, none)");
    const auto has = [&](const std::string& id) {
        for (const auto& f : scene->fields)
            if (f.id == id)
                return true;
        return false;
    };
    if ((map != "none" && !has(maps.at(map))) || (arrows != "none" && !has(vectors.at(arrows))))
        return R::failure("the scene of '" + scene->system + "' has no such dataset (its system has no thermal domain?)");
    // The scene's datasets under their ids; earlier ones of another scene are replaced.
    for (const auto& f : scene->fields)
        workspace_.registerField(f.id, std::make_shared<const vis::FieldDataset>(f));
    workspace_.registerParticles(scene->tracers.id, std::make_shared<const vis::ParticleDataset>(scene->tracers));
    for (const std::string& id : layers_)
        workspace_.removeLayer(id);
    layers_.clear();
    scene_ = std::move(scene);
    json shown = json::array();
    const auto add = [&](vis::Layer layer) -> Status {
        auto id = workspace_.addLayer(std::move(layer));
        if (!id)
            return Status::failure(id.message());
        layers_.push_back(id.value());
        shown.push_back(id.value());
        return Status::success();
    };
    if (map != "none") {
        vis::Layer l;
        l.name = "energy map: " + map;
        l.technique = vis::Technique::ColorMap;
        l.dataset = maps.at(map);
        l.scale.colorMap = "viridis";
        l.opacity = 0.85;
        if (Status s = add(l); !s)
            return R::failure(s.message());
    }
    if (arrows != "none") {
        vis::Layer l;
        l.name = "energy flux: " + arrows;
        l.technique = vis::Technique::Glyphs;
        l.dataset = vectors.at(arrows);
        l.stride = 1;  // the scene's arrows are on a grid of their own
        if (const auto it = scene_->glyphScales.find(l.dataset); it != scene_->glyphScales.end())
            l.glyphScale = it->second;
        l.scale.colorMap = "gray";
        if (Status s = add(l); !s)
            return R::failure(s.message());
    }
    if (!view.value("tracers", false))
        stop();  // nothing left to play
    if (view.value("tracers", false)) {
        vis::Layer l;
        l.name = "energy tracers";
        l.technique = vis::Technique::Particles;
        l.dataset = scene_->tracers.id;
        if (Status s = add(l); !s)
            return R::failure(s.message());
    }
    emit changed();
    return json{{"system", scene_->system}, {"map", map}, {"vectors", arrows}, {"tracers", view.value("tracers", false)}, {"layers", shown}};
}

Status EnergyFlowPresenter::play(double screenSeconds, bool ownTimer)
{
    if (!scene_ || !(scene_->loopSeconds > 0.0))
        return Status::failure("show an energy scene first");
    if (!(screenSeconds > 0.0))
        return Status::failure("a loop takes a positive number of seconds on screen");
    screenSeconds_ = screenSeconds;
    playing_ = true;
    advanceTo(0.0);
    if (ownTimer) {
        wall_.start();
        timer_.start();
    }
    return Status::success();
}

void EnergyFlowPresenter::stop()
{
    timer_.stop();
    for (const auto& c : frames_)
        disconnect(c);
    frames_.clear();
    frameStart_ = -1.0;
    playing_ = false;
}

void EnergyFlowPresenter::followFrames(DemoController& demos, double framesPerSecond)
{
    if (!(framesPerSecond > 0.0))
        return;
    for (const auto& c : frames_)
        disconnect(c);
    frames_.clear();
    frameStart_ = -1.0;
    frames_.append(connect(&demos, &DemoController::frameCaptured, this, [this, framesPerSecond](int, double seconds) {
        if (frameStart_ < 0.0)
            frameStart_ = seconds;
        advanceTo(seconds - frameStart_ + 1.0 / framesPerSecond);
    }));
    frames_.append(connect(&demos, &DemoController::runFinished, this, [this] { stop(); }));
}

void EnergyFlowPresenter::advanceTo(double clockSeconds)
{
    if (!playing_ || !scene_)
        return;
    const double loops = clockSeconds / screenSeconds_;
    sceneTime_ = (loops - std::floor(loops)) * scene_->loopSeconds;
    workspace_.setTime(sceneTime_);
}

double EnergyFlowPresenter::slowdown() const
{
    return scene_ && scene_->loopSeconds > 0.0 && screenSeconds_ > 0.0 ? screenSeconds_ / scene_->loopSeconds : 0.0;
}
