#include "VisualizationWorkspace.h"

#include "AcousticController.h"
#include "EmController.h"
#include "FdtdController.h"
#include "MainWindow.h"
#include "ViewportWidget.h"
#include "WaveAnimationController.h"

#include "coupling/EngineeredStructureVisualization.h"
#include "coupling/VisualizationAdapters.h"
#include "render/LayerStackRenderer.h"
#include "visualization/Presets.h"

#include <QCryptographicHash>
#include <QFile>
#include <QPointer>

#include <algorithm>

namespace vis = resonant::visualization;
using resonant::Result;
using resonant::Status;
using resonant::Vec3;
using nlohmann::json;

namespace {

std::string str(const json& p, const char* key, const std::string& fallback = {})
{
    return p.contains(key) && p[key].is_string() ? p[key].get<std::string>() : fallback;
}

Vec3 vec(const json& v)
{
    if (!v.is_array() || v.size() != 3)
        return Vec3::Zero();
    return Vec3(v[0].get<double>(), v[1].get<double>(), v[2].get<double>());
}

json readingJson(const vis::ProbeReading& r)
{
    json values = json::array();
    for (std::size_t i = 0; i < r.values.size(); ++i)
        values.push_back({{"label", i < r.labels.size() ? r.labels[i] : std::string()}, {"re", r.values[i].real()}, {"im", r.values[i].imag()}});
    return {{"dataset", r.dataset}, {"quantity", r.quantity}, {"unit", r.unit}, {"valid", r.valid}, {"reason", r.reason},
            {"values", values}, {"time", r.time}, {"source", r.source}};
}

vis::CameraState cameraState(const resonant::render::Camera& c)
{
    vis::CameraState s;
    s.target = c.target;
    s.distance = c.distance;
    s.yaw = c.yaw;
    s.pitch = c.pitch;
    s.verticalFov = c.verticalFov;
    return s;
}

resonant::render::CameraPose poseOf(const vis::CameraState& s)
{
    resonant::render::CameraPose p;
    p.target = s.target;
    p.distance = s.distance;
    p.yaw = s.yaw;
    p.pitch = s.pitch;
    return p;
}

}  // namespace

VisualizationWorkspace::VisualizationWorkspace(QObject* parent) : QObject(parent) {}

VisualizationWorkspace::~VisualizationWorkspace() = default;

void VisualizationWorkspace::attach(ViewportWidget* viewport)
{
    if (viewport_ || !viewport)
        return;
    viewport_ = viewport;
    viewport_->makeCurrent();
    renderer_ = static_cast<resonant::render::LayerStackRenderer*>(
        viewport_->renderer().addLayer(std::make_unique<resonant::render::LayerStackRenderer>()));
    // After a frame that rebuilt layers, what is not drawn and what is left out are current: say so
    // once the frame is done (queued: the callback runs inside the frame).
    QPointer<VisualizationWorkspace> self(this);
    renderer_->setBuiltCallback([self] {
        if (self)
            QMetaObject::invokeMethod(self.data(), [self] { if (self) emit self->layersBuilt(); }, Qt::QueuedConnection);
    });
    viewport_->doneCurrent();
    push();
}

void VisualizationWorkspace::push()
{
    if (renderer_) {
        renderer_->setScene(stack_, registry_);
        renderer_->setTime(time_);
    }
    if (viewport_)
        viewport_->update();
    emit changed();
}

void VisualizationWorkspace::registerField(const std::string& id, std::shared_ptr<const vis::FieldDataset> dataset)
{
    registry_.add(id, std::move(dataset));
    push();
}

void VisualizationWorkspace::registerParticles(const std::string& id, std::shared_ptr<const vis::ParticleDataset> dataset)
{
    registry_.add(id, std::move(dataset));
    push();
}

std::vector<std::string> VisualizationWorkspace::importResults(MainWindow& window)
{
    std::vector<std::string> ids;
    const auto add = [&](const std::string& id, Result<vis::FieldDataset> d) {
        if (!d)
            return;
        registry_.add(id, std::shared_ptr<const vis::FieldDataset>(std::make_shared<const vis::FieldDataset>(d.take())));
        ids.push_back(id);
    };
    if (auto field = window.acoustics().displayedResult())
        add("acoustics/pressure", resonant::coupling::acousticFieldDataset(field));
    if (!window.fullWave().results().empty()) {
        const auto r = window.fullWave().results().back();
        add("full-wave/snapshots", resonant::coupling::fdtdSnapshotDataset(r));
        add("full-wave/peak", resonant::coupling::fdtdStatisticDataset(r, "peak"));
        add("full-wave/harmonic", resonant::coupling::fdtdHarmonicDataset(r));
        add("full-wave/material", resonant::coupling::fdtdMaterialDataset(r));
    }
    if (!window.electromagnetics().results().empty()) {
        const auto r = window.electromagnetics().results().back();
        add("electromagnetics/E", resonant::coupling::emFieldDataset(r, 'E'));
        add("electromagnetics/H", resonant::coupling::emFieldDataset(r, 'H'));
    }
    // The wave experiment's configurations (RES-META-033): each current result's peak pressure, exposure, snapshots and
    // materials in three dimensions, for volumes and isosurfaces. A stale result is not shown as current.
    for (const WaveAnimationController::Slot& slot : window.waveAnimation().entries())
        if (slot.result && !slot.stale) {
            const std::string base = "wave/" + slot.configuration.id;
            add(base + "/peak", resonant::coupling::fdtdStatisticDataset(slot.result, "peak"));
            add(base + "/exposure", resonant::coupling::fdtdStatisticDataset(slot.result, "exposure"));
            add(base + "/snapshots", resonant::coupling::fdtdSnapshotDataset(slot.result));
            add(base + "/material", resonant::coupling::fdtdMaterialDataset(slot.result));
        }
    push();
    return ids;
}

std::vector<std::string> VisualizationWorkspace::registerFocusing(const std::string& prefix, std::shared_ptr<const resonant::fdtd::FocusResult> r,
                                                                   double flowFromX)
{
    namespace c = resonant::coupling;
    std::vector<std::string> ids;
    const auto add = [&](const std::string& id, Result<vis::FieldDataset> d) {
        if (!d)
            return;
        registry_.add(prefix + "/" + id, std::shared_ptr<const vis::FieldDataset>(std::make_shared<const vis::FieldDataset>(d.take())));
        ids.push_back(prefix + "/" + id);
    };
    add("pressure", c::focusPressureDataset(r));
    add("energy", c::focusEnergyDataset(r));
    add("intensity", c::focusIntensityDataset(r));
    add("flow", c::focusFlowDataset(r, flowFromX));
    add("material", c::focusMaterialDataset(r));
    add("propagation", c::focusPropagationDataset(r));
    if (r && r->hasReference) {
        add("gain", c::focusGainDataset(r));
        add("without/pressure", c::focusPressureDataset(r, true));
        add("without/energy", c::focusEnergyDataset(r, true));
        add("without/intensity", c::focusIntensityDataset(r, true));
    }
    // Tracers on every sixteenth cell (20 mm apart on 1.25 mm cells): the engine draws each with a radius of a
    // hundredth of the population's extent, so a denser lattice would hide the field beneath it.
    c::TracerOptions tracerOptions;
    tracerOptions.stride = 16;
    if (auto tracers = c::focusDisplacementTracers(r, tracerOptions)) {
        registry_.add(prefix + "/tracers", std::shared_ptr<const vis::ParticleDataset>(std::make_shared<const vis::ParticleDataset>(tracers.take())));
        ids.push_back(prefix + "/tracers");
    }
    push();
    return ids;
}

Result<std::string> VisualizationWorkspace::addLayer(vis::Layer layer)
{
    auto id = stack_.add(std::move(layer));
    if (id)
        push();
    return id;
}

Status VisualizationWorkspace::updateLayer(const vis::Layer& layer)
{
    Status s = stack_.update(layer);
    if (s)
        push();
    return s;
}

Status VisualizationWorkspace::removeLayer(const std::string& id)
{
    Status s = stack_.remove(id);
    if (s)
        push();
    return s;
}

Status VisualizationWorkspace::setLayerVisible(const std::string& id, bool visible)
{
    Status s = stack_.setVisible(id, visible);
    if (s)
        push();
    return s;
}

Status VisualizationWorkspace::moveLayer(const std::string& id, int index)
{
    Status s = stack_.move(id, index);
    if (s)
        push();
    return s;
}

Status VisualizationWorkspace::setTechnique(const std::string& id, vis::Technique technique)
{
    const vis::Layer* l = stack_.find(id);
    if (!l)
        return Status::failure("no layer '" + id + "'");
    vis::Layer changed = *l;
    changed.technique = technique;
    if (Status s = stack_.check(changed, registry_); !s)
        return s;
    return updateLayer(changed);
}

Result<std::vector<std::string>> VisualizationWorkspace::applyPreset(const std::string& preset, const std::vector<std::string>& datasets)
{
    auto p = vis::applyPreset(preset, registry_, datasets);
    if (!p)
        return Result<std::vector<std::string>>::failure(p.message());
    stack_ = p.value().stack;
    push();
    return p.value().notes;
}

void VisualizationWorkspace::clearLayers()
{
    stack_ = vis::LayerStack();
    push();
}

std::map<std::string, std::string> VisualizationWorkspace::problems() const
{
    return renderer_ ? renderer_->problems() : std::map<std::string, std::string>{};
}

std::map<std::string, std::vector<std::string>> VisualizationWorkspace::notices() const
{
    return renderer_ ? renderer_->notices() : std::map<std::string, std::vector<std::string>>{};
}

std::vector<std::string> VisualizationWorkspace::drawnLayers() const
{
    return renderer_ ? renderer_->drawnLayers() : std::vector<std::string>{};
}

void VisualizationWorkspace::setTime(double seconds)
{
    time_ = seconds;
    push();
}

vis::Probe VisualizationWorkspace::probe(const Vec3& position) const
{
    std::vector<const vis::FieldDataset*> fields;
    std::vector<std::string> seen;
    for (const vis::Layer& l : stack_.layers()) {
        if (!l.visible || std::find(seen.begin(), seen.end(), l.dataset) != seen.end())
            continue;
        if (const auto f = registry_.field(l.dataset)) {
            fields.push_back(f.get());
            seen.push_back(l.dataset);
        }
    }
    return vis::probe(fields, position, time_);
}

void VisualizationWorkspace::addProbe(const Vec3& position)
{
    probes_.push_back(position);
    emit changed();
}

void VisualizationWorkspace::clearProbes()
{
    probes_.clear();
    emit changed();
}

vis::VisualizationConfiguration VisualizationWorkspace::capture(const std::string& name) const
{
    vis::VisualizationConfiguration c;
    c.name = name;
    c.datasets = vis::referencesOf(stack_, registry_);
    c.layers = stack_;
    if (viewport_)
        c.camera = cameraState(viewport_->camera());
    c.probes = probes_;
    c.playback.time = time_;
    return c;
}

Status VisualizationWorkspace::restore(const vis::VisualizationConfiguration& c)
{
    if (const auto missing = c.missing(registry_); !missing.empty()) {
        std::string list;
        for (const std::string& m : missing)
            list += (list.empty() ? "" : ", ") + m;
        return Status::failure("the state needs datasets the workspace does not have (or whose source differs): " + list);
    }
    restoreNotes_ = c.differences(registry_);  // another result of the same simulation: shown, and said
    stack_ = c.layers;
    probes_ = c.probes;
    time_ = c.playback.time;
    if (viewport_)
        poseOf(c.camera).applyTo(viewport_->camera());
    push();
    return Status::success();
}

void VisualizationWorkspace::saveState(const std::string& name)
{
    states_[name] = capture(name);
}

Status VisualizationWorkspace::restoreState(const std::string& name)
{
    const auto it = states_.find(name);
    if (it == states_.end())
        return Status::failure("no saved state '" + name + "'");
    return restore(it->second);
}

std::vector<std::string> VisualizationWorkspace::states() const
{
    std::vector<std::string> out;
    for (const auto& [name, c] : states_)
        out.push_back(name);
    return out;
}

const vis::VisualizationConfiguration* VisualizationWorkspace::state(const std::string& name) const
{
    const auto it = states_.find(name);
    return it == states_.end() ? nullptr : &it->second;
}

Status VisualizationWorkspace::exportState(const std::string& name, const QString& path) const
{
    const auto it = states_.find(name);
    if (it == states_.end())
        return Status::failure("no saved state '" + name + "'");
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return Status::failure("cannot write " + path.toStdString());
    f.write(QByteArray::fromStdString(vis::toJson(it->second).dump(1) + "\n"));
    return Status::success();
}

Result<std::string> VisualizationWorkspace::importState(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return Result<std::string>::failure("cannot read " + path.toStdString());
    const json doc = json::parse(f.readAll().toStdString(), nullptr, false);
    if (doc.is_discarded())
        return Result<std::string>::failure(path.toStdString() + " is not JSON");
    auto c = vis::configurationFromJson(doc);
    if (!c)
        return Result<std::string>::failure(c.message());
    const std::string name = c.value().name.empty() ? path.toStdString() : c.value().name;
    states_[name] = c.take();
    emit changed();
    return name;
}

Status VisualizationWorkspace::beginTransition(const std::string& name, double seconds)
{
    const auto it = states_.find(name);
    if (it == states_.end())
        return Status::failure("no saved state '" + name + "'");
    if (!(seconds >= 0.0))
        return Status::failure("a transition takes a duration of zero or more seconds");
    const resonant::render::CameraPose from = viewport_ ? resonant::render::CameraPose::of(viewport_->camera()) : poseOf(vis::CameraState{});
    vis::VisualizationConfiguration target = it->second;
    const vis::CameraState camera = target.camera;
    if (viewport_)
        target.camera = cameraState(viewport_->camera());  // the camera moves; everything else switches now
    if (Status s = restore(target); !s)
        return s;
    Transition t;
    t.path.add(0.0, from);
    t.path.add(seconds, poseOf(camera));
    transition_ = t;
    if (seconds == 0.0)
        finishTransition();
    return Status::success();
}

void VisualizationWorkspace::advanceTransition(double seconds)
{
    if (!transition_)
        return;
    transition_->at = std::min(transition_->at + std::max(seconds, 0.0), transition_->path.end());
    if (viewport_)
        transition_->path.at(transition_->at).applyTo(viewport_->camera());
    if (transition_->at >= transition_->path.end())
        transition_.reset();
    push();
}

void VisualizationWorkspace::finishTransition()
{
    if (!transition_)
        return;
    advanceTransition(transition_->path.end());
}

Result<QImage> VisualizationWorkspace::screenshot()
{
    if (!viewport_)
        return Result<QImage>::failure("the workspace is not attached to a viewport");
    if (!viewport_->graphicsReady())
        return Result<QImage>::failure("the viewport has no graphics: " + viewport_->graphicsError().toStdString());
    QImage image = viewport_->grabFramebuffer();
    if (image.isNull())
        return Result<QImage>::failure("the viewport gave no frame");
    return image.convertToFormat(QImage::Format_RGB32);
}

QString VisualizationWorkspace::digest(const QImage& image)
{
    const QImage rgb = image.convertToFormat(QImage::Format_RGB32);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (int y = 0; y < rgb.height(); ++y)
        hash.addData(QByteArrayView(reinterpret_cast<const char*>(rgb.constScanLine(y)), rgb.width() * 4));
    return QString::fromLatin1(hash.result().toHex());
}

Status VisualizationWorkspace::demoAction(const json& p, json& result, MainWindow& window)
{
    const std::string op = str(p, "op");
    if (op == "import") {
        const std::string as = str(p, "as");
        if (as.find('/') != std::string::npos)
            return Status::failure("'as' is a plain name, without '/'");
        const auto ids = importResults(window);
        result["datasets"] = ids;
        if (ids.empty())
            return Status::failure("the application holds no result the visualization can show yet");
        // Also under a name of the demonstration's own (REQ-CHAT-20261128-047): a later import replaces
        // "acoustics/pressure", "acoustics/<as>/pressure" keeps this result, so two runs can be shown and compared.
        if (!as.empty()) {
            json named = json::array();
            for (const std::string& id : ids)
                if (const auto slash = id.find('/'); slash != std::string::npos)
                    if (auto field = registry_.field(id)) {
                        const std::string alias = id.substr(0, slash) + "/" + as + id.substr(slash);
                        registry_.add(alias, field);
                        named.push_back(alias);
                    }
            push();
            result["named"] = named;
        }
        return Status::success();
    }
    if (op == "add") {
        auto layer = vis::layerFromJson(p.value("layer", json::object()));
        if (!layer)
            return Status::failure(layer.message());
        if (Status s = stack_.check(layer.value(), registry_); !s)
            return s;
        auto id = addLayer(layer.take());
        if (!id)
            return Status::failure(id.message());
        result["layer"] = id.value();
        return Status::success();
    }
    if (op == "update") {
        const vis::Layer* l = stack_.find(str(p, "layer"));
        if (!l)
            return Status::failure("no layer '" + str(p, "layer") + "'");
        json merged = vis::toJson(*l);
        const json set = p.value("set", json::object());  // named: items() of a temporary would dangle
        for (const auto& [key, value] : set.items())
            merged[key] = value;
        auto changed = vis::layerFromJson(merged);
        if (!changed)
            return Status::failure(changed.message());
        if (Status s = stack_.check(changed.value(), registry_); !s)
            return s;
        return updateLayer(changed.value());
    }
    if (op == "remove")
        return removeLayer(str(p, "layer"));
    if (op == "visible")
        return setLayerVisible(str(p, "layer"), p.value("visible", true));
    if (op == "move")
        return moveLayer(str(p, "layer"), p.value("index", 0));
    if (op == "technique") {
        const auto t = vis::techniqueFromString(str(p, "technique"));
        if (!t)
            return Status::failure("unknown technique '" + str(p, "technique") + "'");
        return setTechnique(str(p, "layer"), *t);
    }
    if (op == "preset") {
        auto notShown = applyPreset(str(p, "preset"), p.value("datasets", std::vector<std::string>{}));
        if (!notShown)
            return Status::failure(notShown.message());
        result["notShown"] = notShown.value();
        result["layers"] = stack_.layers().size();
        return Status::success();
    }
    if (op == "clear") {
        clearLayers();
        return Status::success();
    }
    if (op == "time") {
        setTime(p.value("seconds", 0.0));
        result["time"] = time_;
        return Status::success();
    }
    if (op == "probe") {
        const Vec3 at = vec(p.value("at", json::array()));
        addProbe(at);
        const vis::Probe probed = probe(at);
        json readings = json::array();
        for (const vis::ProbeReading& r : probed.readings)
            readings.push_back(readingJson(r));
        result["readings"] = readings;
        return probed.readings.empty() ? Status::failure("no visible layer shows a field to probe") : Status::success();
    }
    if (op == "save-state") {
        saveState(str(p, "name"));
        result["state"] = str(p, "name");
        return Status::success();
    }
    if (op == "restore-state") {
        Status s = restoreState(str(p, "name"));
        result["notes"] = restoreNotes_;
        return s;
    }
    if (op == "transition") {
        if (Status s = beginTransition(str(p, "name"), p.value("seconds", 1.0)); !s)
            return s;
        // Unattended runs and recordings advance the camera by the demonstration's own clock;
        // here the path is completed so the step ends at the state it names.
        finishTransition();
        return Status::success();
    }
    if (op == "screenshot") {
        auto image = screenshot();
        if (!image)
            return Status::failure(image.message());
        result["digest"] = digest(image.value()).toStdString();
        result["size"] = {image.value().width(), image.value().height()};
        // What the layers drawn in the frame left out to keep within the budget, in the run's record.
        if (const auto left = notices(); !left.empty())
            result["notices"] = left;
        return Status::success();
    }
    return Status::failure("unknown layers operation '" + op + "' (import, add, update, remove, visible, move, technique, preset, clear, time, probe, "
                           "save-state, restore-state, transition, screenshot)");
}
