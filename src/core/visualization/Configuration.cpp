#include "visualization/Configuration.h"

#include <set>
#include <stdexcept>

namespace resonant::visualization {

using nlohmann::json;

namespace {

json vec(const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); }
Vec3 vecFrom(const json& v)
{
    if (!v.is_array() || v.size() != 3)
        throw std::runtime_error("a position is three numbers");
    return {v[0].get<double>(), v[1].get<double>(), v[2].get<double>()};
}

}  // namespace

std::vector<std::string> VisualizationConfiguration::missing(const DatasetRegistry& registry) const
{
    std::vector<std::string> out;
    for (const DatasetReference& r : datasets) {
        auto f = registry.field(r.id);
        auto p = registry.particles(r.id);
        if (!f && !p) {
            out.push_back(r.id + ": not loaded (" + r.sourceSolver + " / " + r.sourceResult + ")");
            continue;
        }
        const Metadata& m = f ? f->metadata : p->metadata;
        if (m.sourceSolver != r.sourceSolver || m.quantity.name != r.quantity || m.quantity.unit != r.unit)
            out.push_back(r.id + ": the loaded dataset is " + m.quantity.name + " (" + m.quantity.unit + ") from " + m.sourceSolver +
                          ", the configuration was made with " + r.quantity + " (" + r.unit + ") from " + r.sourceSolver);
    }
    return out;
}

std::vector<std::string> VisualizationConfiguration::differences(const DatasetRegistry& registry) const
{
    std::vector<std::string> out;
    for (const DatasetReference& r : datasets) {
        auto f = registry.field(r.id);
        auto p = registry.particles(r.id);
        if (!f && !p)
            continue;
        const Metadata& m = f ? f->metadata : p->metadata;
        if (m.sourceSolver == r.sourceSolver && m.quantity.name == r.quantity && m.quantity.unit == r.unit && m.sourceResult != r.sourceResult)
            out.push_back(r.id + ": shown from " + m.sourceResult + "; the configuration was made with " + r.sourceResult);
    }
    return out;
}

std::vector<DatasetReference> referencesOf(const LayerStack& layers, const DatasetRegistry& registry)
{
    std::vector<DatasetReference> out;
    std::set<std::string> seen;
    for (const Layer& l : layers.layers()) {
        if (l.dataset.empty() || !seen.insert(l.dataset).second)
            continue;
        DatasetReference r;
        r.id = l.dataset;
        auto f = registry.field(l.dataset);
        auto p = registry.particles(l.dataset);
        if (f || p) {
            const Metadata& m = f ? f->metadata : p->metadata;
            r.sourceSolver = m.sourceSolver;
            r.sourceResult = m.sourceResult;
            r.quantity = m.quantity.name;
            r.unit = m.quantity.unit;
        }
        out.push_back(std::move(r));
    }
    return out;
}

json toJson(const VisualizationConfiguration& c)
{
    json datasets = json::array();
    for (const DatasetReference& r : c.datasets)
        datasets.push_back({{"id", r.id}, {"sourceSolver", r.sourceSolver}, {"sourceResult", r.sourceResult}, {"quantity", r.quantity}, {"unit", r.unit}});
    json encodings = json::object();
    for (const auto& [layer, list] : c.encodings) {
        json a = json::array();
        for (const Encoding& e : list)
            a.push_back(toJson(e));
        encodings[layer] = a;
    }
    json transfer = json::object();
    for (const auto& [layer, tf] : c.transferFunctions)
        transfer[layer] = toJson(tf);
    json probes = json::array();
    for (const Vec3& p : c.probes)
        probes.push_back(vec(p));
    json slices = json::array();
    for (const SlicePlane& s : c.slices)
        slices.push_back({{"id", s.id}, {"origin", vec(s.origin)}, {"axisU", vec(s.axisU)}, {"axisV", vec(s.axisV)}, {"nu", s.nu}, {"nv", s.nv}});
    return {{"format", "resonant.vis-configuration"},
            {"version", kConfigurationVersion},
            {"name", c.name},
            {"datasets", datasets},
            {"layers", c.layers.toJson()},
            {"encodings", encodings},
            {"transferFunctions", transfer},
            {"camera",
             {{"target", vec(c.camera.target)}, {"distance", c.camera.distance}, {"yaw", c.camera.yaw}, {"pitch", c.camera.pitch}, {"verticalFov", c.camera.verticalFov}}},
            {"probes", probes},
            {"slices", slices},
            {"playback",
             {{"time", c.playback.time},
              {"speed", c.playback.speed},
              {"playing", c.playback.playing},
              {"loop", c.playback.loop},
              {"reverse", c.playback.reverse},
              {"bookmarks", c.playback.bookmarks}}},
            {"display", c.display},
            {"rendering", c.rendering},
            {"migrations", c.migrations}};
}

Result<VisualizationConfiguration> configurationFromJson(const json& original)
{
    using R = Result<VisualizationConfiguration>;
    if (original.value("format", std::string()) != "resonant.vis-configuration")
        return R::failure("not a resonant.vis-configuration document");
    const int version = original.value("version", 0);
    if (version < 1 || version > kConfigurationVersion)
        return R::failure("configuration version " + std::to_string(version) + " is not supported (this build reads 1.." +
                          std::to_string(kConfigurationVersion) + ")");
    json v = original;
    std::vector<std::string> migrations = v.value("migrations", std::vector<std::string>{});
    if (version == 1) {
        // Version 1 kept the time and the camera at the top level and had no encodings, transfer functions or slices.
        v["playback"] = {{"time", v.value("time", 0.0)}, {"speed", 1.0}, {"playing", false}, {"loop", false}, {"reverse", false}, {"bookmarks", json::object()}};
        v.erase("time");
        v["encodings"] = json::object();
        v["transferFunctions"] = json::object();
        v["slices"] = json::array();
        migrations.push_back("version 1 -> 2: the time moved into the playback; no encodings, transfer functions or slices existed (none added)");
    }
    try {
        VisualizationConfiguration c;
        c.name = v.value("name", std::string());
        for (const json& r : v.value("datasets", json::array()))
            c.datasets.push_back({r.at("id").get<std::string>(), r.value("sourceSolver", std::string()), r.value("sourceResult", std::string()),
                                  r.value("quantity", std::string()), r.value("unit", std::string())});
        auto layers = LayerStack::fromJson(v.at("layers"));
        if (!layers)
            return R::failure(layers.message());
        c.layers = layers.take();
        for (const auto& [layer, list] : v.at("encodings").items()) {
            if (!c.layers.find(layer))
                return R::failure("an encoding names the layer '" + layer + "', which the configuration does not have");
            for (const json& e : list) {
                auto x = encodingFromJson(e);
                if (!x)
                    return R::failure(x.message());
                c.encodings[layer].push_back(x.take());
            }
        }
        for (const auto& [layer, tf] : v.at("transferFunctions").items()) {
            auto t = transferFunctionFromJson(tf);
            if (!t)
                return R::failure(t.message());
            c.transferFunctions[layer] = t.take();
        }
        if (v.contains("camera")) {
            const json cam = v.at("camera");
            c.camera.target = vecFrom(cam.at("target"));
            c.camera.distance = cam.value("distance", 8.0);
            c.camera.yaw = cam.value("yaw", 0.0);
            c.camera.pitch = cam.value("pitch", 0.0);
            c.camera.verticalFov = cam.value("verticalFov", 0.7853981633974483);
        }
        for (const json& p : v.value("probes", json::array()))
            c.probes.push_back(vecFrom(p));
        for (const json& s : v.at("slices"))
            c.slices.push_back({s.value("id", std::string()), vecFrom(s.at("origin")), vecFrom(s.at("axisU")), vecFrom(s.at("axisV")), s.value("nu", 64),
                                s.value("nv", 64)});
        const json pb = v.at("playback");
        c.playback.time = pb.value("time", 0.0);
        c.playback.speed = pb.value("speed", 1.0);
        c.playback.playing = pb.value("playing", false);
        c.playback.loop = pb.value("loop", false);
        c.playback.reverse = pb.value("reverse", false);
        c.playback.bookmarks = pb.value("bookmarks", std::map<std::string, double>{});
        c.display = v.value("display", std::map<std::string, std::string>{});
        c.rendering = v.value("rendering", std::map<std::string, double>{});
        c.migrations = std::move(migrations);
        return c;
    } catch (const std::exception& e) {
        return R::failure(std::string("not a valid configuration: ") + e.what());
    }
}

}  // namespace resonant::visualization
