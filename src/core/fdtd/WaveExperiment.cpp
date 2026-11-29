#include "fdtd/WaveExperiment.h"

#include "acoustics/Components.h"
#include "acoustics/Propagation.h"
#include "acoustics/Settings.h"
#include "project/ProjectSerializer.h"

#include <cmath>

namespace resonant::fdtd {

namespace {

using json = nlohmann::json;

bool readVec3(const json& value, Vec3& out)
{
    if (!value.is_array() || value.size() != 3)
        return false;
    for (const json& x : value)
        if (!x.is_number())
            return false;
    out = Vec3(value[0].get<double>(), value[1].get<double>(), value[2].get<double>());
    return true;
}

std::vector<std::string> strings(const json& value)
{
    std::vector<std::string> out;
    if (value.is_array())
        for (const json& item : value)
            if (item.is_string())
                out.push_back(item.get<std::string>());
    return out;
}

}  // namespace

const WaveConfiguration* WaveExperiment::find(const std::string& idOrRole) const
{
    for (const WaveConfiguration& c : configurations)
        if (c.id == idOrRole)
            return &c;
    for (const WaveConfiguration& c : configurations)
        if (c.role == idOrRole)
            return &c;
    return nullptr;
}

const SceneObject* experimentObject(const Project& project, const std::string& reference)
{
    if (reference.empty())
        return nullptr;
    if (const SceneObject* object = project.scene.find(Id(reference)))
        return object;
    const SceneObject* found = nullptr;
    project.scene.forEach([&](const SceneObject& object) {
        if (!found && object.state.name == reference)
            found = &object;
    });
    return found;
}

Result<WaveExperiment> waveExperimentOf(const Project& project)
{
    using Failure = Result<WaveExperiment>;
    const auto it = project.extensions.find(kWaveExperimentKey);
    if (it == project.extensions.end() || !it->is_object())
        return Failure::failure("the project defines no wave experiment");
    const json& j = *it;
    WaveExperiment e;
    try {
        e.id = j.value("id", std::string());
        e.title = j.value("title", std::string());
        e.summary = j.value("summary", std::string());
        e.region = j.value("region", std::string());
        e.source = j.value("source", std::string());
        e.target = j.value("target", std::string());
        e.targetRadius = j.value("targetRadius", 0.0);
        e.sourceExclusion = j.value("sourceExclusion", 0.0);
        if (j.contains("observation")) {
            const json observation = j["observation"];
            if (!readVec3(observation.value("origin", json()), e.observationOrigin)
                || !readVec3(observation.value("normal", json()), e.observationNormal) || e.observationNormal.norm() == 0.0)
                return Failure::failure("the observation region needs an origin and a normal of three numbers");
            e.observationNormal.normalize();
            e.observationHalfSpace = true;
        }
        if (j.contains("structure")) {
            const json structure = j["structure"];
            readVec3(structure.value("centre", json()), e.structureCentre);
            e.structureRadius = structure.value("radius", 0.0);
        }
        e.cellsPerWavelength = j.value("cellsPerWavelength", 0.0);
        e.travelTime = j.value("travelTime", 0.0);
        e.design = j.value("design", json::object());
        e.fidelity = strings(j.value("fidelity", json::array()));
        const json configurations = j.value("configurations", json::array());
        for (const json& c : configurations) {
            WaveConfiguration configuration;
            configuration.id = c.value("id", std::string());
            configuration.name = c.value("name", configuration.id);
            configuration.role = c.value("role", std::string());
            configuration.description = c.value("description", std::string());
            configuration.show = strings(c.value("show", json::array()));
            configuration.hide = strings(c.value("hide", json::array()));
            if (configuration.id.empty())
                return Failure::failure("a configuration of the wave experiment has no id");
            e.configurations.push_back(std::move(configuration));
        }
    } catch (const json::exception& error) {
        return Failure::failure(std::string("the wave experiment is malformed: ") + error.what());
    }
    if (e.id.empty())
        return Failure::failure("the wave experiment has no id");
    if (!experimentObject(project, e.region))
        return Failure::failure("the wave experiment's region '" + e.region + "' is not in the scene");
    if (!experimentObject(project, e.source))
        return Failure::failure("the wave experiment's source '" + e.source + "' is not in the scene");
    if (!experimentObject(project, e.target))
        return Failure::failure("the wave experiment's target '" + e.target + "' is not in the scene");
    if (!(e.targetRadius > 0.0))
        return Failure::failure("the wave experiment's target region needs a radius");
    if (e.configurations.empty())
        return Failure::failure("the wave experiment has no configuration");
    for (const WaveConfiguration& c : e.configurations)
        if (auto visibility = configurationVisibility(project, c); !visibility)
            return Failure::failure(visibility.message());
    return e;
}

Result<std::vector<std::pair<Id, bool>>> configurationVisibility(const Project& project, const WaveConfiguration& configuration)
{
    std::vector<std::pair<Id, bool>> out;
    for (const bool visible : {false, true})
        for (const std::string& reference : visible ? configuration.show : configuration.hide) {
            const SceneObject* object = experimentObject(project, reference);
            if (!object)
                return Result<std::vector<std::pair<Id, bool>>>::failure("configuration '" + configuration.id + "' names the object '"
                                                                         + reference + "', which is not in the scene");
            out.emplace_back(object->id(), visible);
        }
    return out;
}

Status applyConfiguration(Project& project, const WaveConfiguration& configuration)
{
    auto visibility = configurationVisibility(project, configuration);
    if (!visibility)
        return Status::failure(visibility.message());
    for (const auto& [id, visible] : visibility.value())
        project.scene.find(id)->state.visible = visible;
    return Status::success();
}

Result<MetricsRequest> metricsRequestOf(const Project& project, const WaveExperiment& experiment)
{
    const SceneObject* target = experimentObject(project, experiment.target);
    const SceneObject* source = experimentObject(project, experiment.source);
    if (!target || !source)
        return Result<MetricsRequest>::failure("the wave experiment's source or target is not in the scene");
    MetricsRequest request;
    request.target = transformPoint(project.scene.worldMatrix(*target), Vec3::Zero());
    request.targetRadius = experiment.targetRadius;
    // The experiment's source first (it defines the source-target line), then every other emitter.
    request.sources.push_back(transformPoint(project.scene.worldMatrix(*source), Vec3::Zero()));
    for (const acoustics::PointSource& s : acoustics::collectSources(project.scene))
        if ((s.position - request.sources.front()).norm() > 1e-12)
            request.sources.push_back(s.position);
    request.sourceExclusion = experiment.sourceExclusion;
    // The run's own signal length is added by the metrics when this stays zero; a delayed source ends later.
    double longestDelay = 0.0;
    for (const acoustics::PointSource& s : acoustics::collectSources(project.scene))
        longestDelay = std::max(longestDelay, s.delaySec);
    request.sourceDelay = longestDelay;
    request.observationHalfSpace = experiment.observationHalfSpace;
    request.observationOrigin = experiment.observationOrigin;
    request.observationNormal = experiment.observationNormal;
    return request;
}

Result<PreparedConfiguration> prepareConfiguration(const Project& project, const WaveExperiment& experiment,
                                                   const std::string& configuration, const WaveRunOptions& options)
{
    using Failure = Result<PreparedConfiguration>;
    const WaveConfiguration* chosen = experiment.find(configuration);
    if (!chosen)
        return Failure::failure("the wave experiment has no configuration '" + configuration + "'");
    if (!(std::isfinite(options.frequencyScale) && options.frequencyScale > 0.0))
        return Failure::failure("the frequency scale must be positive");
    auto copy = deserializeProject(serializeProject(project));
    if (!copy)
        return Failure::failure(copy.message());
    Project& p = *copy.value().project;
    PreparedConfiguration out;
    out.configuration = *chosen;
    out.settings = fdtdSettingsOf(p);
    out.medium = acoustics::settingsOf(p).medium;

    // The frequency of every emitter and of the signal.
    out.settings.waveform.frequencyHz *= options.frequencyScale;
    out.settings.waveform.endFrequencyHz *= options.frequencyScale;
    std::vector<Id> emitters;
    p.scene.forEach([&](const SceneObject& object) {
        if (dynamic_cast<const acoustics::EmitterComponent*>(object.state.component.get()))
            emitters.push_back(object.id());
    });
    for (const Id& id : emitters) {
        SceneObject* object = p.scene.find(id);
        auto component = std::make_shared<acoustics::EmitterComponent>(*static_cast<const acoustics::EmitterComponent*>(object->state.component.get()));
        component->settings.frequencyHz *= options.frequencyScale;
        object->state.component = component;
    }
    const SceneObject* source = experimentObject(p, experiment.source);
    if (const auto* emitter = source ? dynamic_cast<const acoustics::EmitterComponent*>(source->state.component.get()) : nullptr) {
        out.frequencyHz = emitter->settings.frequencyHz;
        out.amplitudePa = emitter->settings.amplitudePa;
    }

    // The shared numerical conditions: one cell size and one duration for every configuration.
    if (experiment.cellsPerWavelength > 0.0) {
        double slowest = out.medium.soundSpeed;
        for (const WaveConfiguration& c : experiment.configurations)
            for (const std::string& reference : c.show) {
                const SceneObject* root = experimentObject(p, reference);
                if (!root)
                    continue;
                std::vector<const SceneObject*> stack{root};
                while (!stack.empty()) {
                    const SceneObject* object = stack.back();
                    stack.pop_back();
                    for (const auto& child : object->children())
                        stack.push_back(child.get());
                    const Material* material = object->state.geometry && !object->state.materialId.isNull() ? p.materials.find(object->state.materialId) : nullptr;
                    const PropertyValue* speed = material ? material->property(PhysicsDomain::Acoustic, "soundSpeed") : nullptr;
                    if (speed && speed->value > 0.0)
                        slowest = std::min(slowest, speed->value);
                }
            }
        double highest = 0.0;
        for (const acoustics::PointSource& s : acoustics::collectSources(p.scene)) {
            Waveform w = out.settings.waveform;
            if (w.kind == WaveformKind::Continuous || w.kind == WaveformKind::ToneBurst || w.kind == WaveformKind::GaussianPulse)
                w.frequencyHz = s.frequencyHz;
            highest = std::max(highest, w.highestFrequency());
        }
        if (highest > 0.0)
            out.settings.cellSize = slowest / highest / experiment.cellsPerWavelength;
    }
    if (experiment.travelTime > 0.0 && std::isfinite(out.settings.waveform.length())) {
        Waveform w = out.settings.waveform;
        if (out.frequencyHz > 0.0 && (w.kind == WaveformKind::ToneBurst || w.kind == WaveformKind::GaussianPulse))
            w.frequencyHz = out.frequencyHz;
        out.settings.duration = experiment.travelTime + w.length();
    }

    if (Status status = applyConfiguration(p, *chosen); !status)
        return Failure::failure(status.message());
    const SceneObject* region = experimentObject(p, experiment.region);
    if (options.backend == "cpu") {
        out.settings.compute.backend = compute::ComputeBackend::Cpu;
    } else if (options.backend == "cuda") {
        out.settings.compute.backend = compute::ComputeBackend::Cuda;
    } else if (options.backend == "fastest") {
        // Plan it on the CPU to learn its size, then ask the device whether it can hold it.
        out.settings.compute.backend = compute::ComputeBackend::Cpu;
        const Prepared probe = prepare(p, region->id(), out.medium, out.settings);
        compute::ComputeOptions device = out.settings.compute;
        device.backend = compute::ComputeBackend::Cuda;
        if (probe.plan.allowed && compute::checkBackend(device, probe.plan.stateBytes).ok())
            out.settings.compute.backend = compute::ComputeBackend::Cuda;
    } else if (options.backend != "project") {
        return Failure::failure("unknown backend '" + options.backend + "' (project, cpu, cuda or fastest)");
    }
    out.prepared = prepare(p, region->id(), out.medium, out.settings);
    if (!out.prepared.plan.allowed)
        return Failure::failure(out.prepared.plan.refusal);
    out.metadata.projectId = p.id;
    out.metadata.configuration = {{"experiment", experiment.id}, {"configuration", chosen->id}, {"role", chosen->role},
                                  {"frequencyScale", options.frequencyScale}, {"backendRequest", options.backend}, {"sourceFrequencyHz", out.frequencyHz},
                                  {"sourceAmplitudePaAt1m", out.amplitudePa}};
    out.name = experiment.id + ", " + chosen->name;
    return out;
}

Result<std::shared_ptr<const FdtdResult>> runConfiguration(const Project& project, const WaveExperiment& experiment,
                                                           const std::string& configuration, const WaveRunOptions& options,
                                                           JobContext* context)
{
    auto prepared = prepareConfiguration(project, experiment, configuration, options);
    if (!prepared)
        return Result<std::shared_ptr<const FdtdResult>>::failure(prepared.message());
    PreparedConfiguration c = prepared.take();
    return simulate(c.name, std::move(c.prepared), c.settings, c.medium, std::move(c.metadata), context);
}

}  // namespace resonant::fdtd
