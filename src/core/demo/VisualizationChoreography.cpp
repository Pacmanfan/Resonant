#include "demo/VisualizationChoreography.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::demo {

using json = nlohmann::json;
namespace vis = resonant::visualization;

namespace {

double lerp(double a, double b, double s)
{
    return (1.0 - s) * a + s * b;
}

// A positive size blended geometrically (a uniform-looking change), else linearly.
double grow(double a, double b, double s)
{
    return a > 0.0 && b > 0.0 ? a * std::pow(b / a, s) : lerp(a, b, s);
}

bool sameQuantity(const vis::QuantitySelection& a, const vis::QuantitySelection& b)
{
    // The phase of an instantaneous view may move (it shows the same harmonic field at another instant);
    // everything else selects the values shown.
    return a.derivation == b.derivation && a.component == b.component && a.index == b.index && a.reference == b.reference && a.power == b.power;
}

}  // namespace

Result<LayerTween> planLayerTween(const vis::Layer& from, const vis::Layer& to, double seconds, Easing easing)
{
    using R = Result<LayerTween>;
    if (from.id != to.id)
        return R::failure("a transition changes one layer: '" + from.id + "' is not '" + to.id + "'");
    if (from.dataset != to.dataset)
        return R::failure("a transition never changes the data a layer shows ('" + from.dataset + "' to '" + to.dataset +
                          "'): add a layer for the other dataset and fade between the two");
    if (!sameQuantity(from.quantity, to.quantity))
        return R::failure("a transition never changes the quantity a layer derives from its data: add a layer for the other quantity and fade between the two");
    if (!(seconds >= 0.0 && seconds <= 3600.0))
        return R::failure("a layer transition takes 0 to 3600 seconds");
    LayerTween t{from, to, seconds, easing, {}, {}};
    const auto moves = [&](const char* name, bool changes) {
        if (changes)
            t.interpolated.push_back(name);
    };
    const auto switches = [&](const char* name, bool changes) {
        if (changes)
            t.switched.push_back(name);
    };
    moves("opacity", from.opacity != to.opacity || from.visible != to.visible);
    if (from.visible != to.visible)
        t.interpolated.push_back(to.visible ? "shown" : "hidden");
    const bool fixedRanges = !from.scale.automaticRange && !to.scale.automaticRange;
    moves("range", fixedRanges && (from.scale.minimum != to.scale.minimum || from.scale.maximum != to.scale.maximum));
    switches("range", !fixedRanges && (from.scale.automaticRange != to.scale.automaticRange ||
                                       (!to.scale.automaticRange && (from.scale.minimum != to.scale.minimum || from.scale.maximum != to.scale.maximum))));
    const auto threshold = [&](const char* name, const std::optional<double>& a, const std::optional<double>& b) {
        if (a && b)
            moves(name, *a != *b);
        else
            switches(name, a.has_value() != b.has_value());
    };
    threshold("below", from.scale.below, to.scale.below);
    threshold("above", from.scale.above, to.scale.above);
    moves("scaleOpacity", from.scale.opacity != to.scale.opacity);
    moves("glyphScale", from.glyphScale != to.glyphScale);
    moves("density", from.stride != to.stride);
    if (from.levels.size() == to.levels.size())
        moves("levels", from.levels != to.levels);
    else
        switches("levels", true);
    moves("phase", from.quantity.phase != to.quantity.phase);
    if (from.timeSource == "fixed" && to.timeSource == "fixed")
        moves("fixedTime", from.fixedTime != to.fixedTime);
    else
        switches("timeSource", from.timeSource != to.timeSource || (to.timeSource == "fixed" && from.fixedTime != to.fixedTime));
    switches("colorMap", from.scale.colorMap != to.scale.colorMap);
    switches("scaling", from.scale.scaling != to.scale.scaling);
    switches("bands", from.scale.bands != to.scale.bands);
    switches("technique", from.technique != to.technique);
    switches("quality", from.quality != to.quality);
    switches("name", from.name != to.name);
    return t;
}

vis::Layer LayerTween::at(double time) const
{
    if (!(seconds > 0.0) || time >= seconds)
        return to;
    const double s = ease(easing, std::clamp(time / seconds, 0.0, 1.0));
    vis::Layer l = from;  // discrete settings as they were until the end
    // Visibility: shown at once and faded in; faded out and hidden at the end.
    const double opacityFrom = from.visible ? from.opacity : 0.0;
    const double opacityTo = to.visible ? to.opacity : 0.0;
    l.visible = from.visible || to.visible;
    l.opacity = lerp(opacityFrom, opacityTo, s);
    if (!from.scale.automaticRange && !to.scale.automaticRange) {
        l.scale.minimum = lerp(from.scale.minimum, to.scale.minimum, s);
        l.scale.maximum = lerp(from.scale.maximum, to.scale.maximum, s);
    }
    if (from.scale.below && to.scale.below)
        l.scale.below = lerp(*from.scale.below, *to.scale.below, s);
    if (from.scale.above && to.scale.above)
        l.scale.above = lerp(*from.scale.above, *to.scale.above, s);
    l.scale.opacity = lerp(from.scale.opacity, to.scale.opacity, s);
    l.glyphScale = grow(from.glyphScale, to.glyphScale, s);
    l.stride = std::max(1, static_cast<int>(std::lround(grow(from.stride, to.stride, s))));
    if (from.levels.size() == to.levels.size())
        for (size_t k = 0; k < l.levels.size(); ++k)
            l.levels[k] = lerp(from.levels[k], to.levels[k], s);
    l.quantity.phase = lerp(from.quantity.phase, to.quantity.phase, s);
    if (from.timeSource == "fixed" && to.timeSource == "fixed")
        l.fixedTime = lerp(from.fixedTime, to.fixedTime, s);
    return l;
}

json LayerTween::describe() const
{
    return {{"layer", to.id}, {"seconds", seconds}, {"easing", std::string(toString(easing))}, {"interpolated", interpolated}, {"switched", switched},
            {"from", vis::toJson(from)}, {"to", vis::toJson(to)}};
}

Result<std::vector<vis::Layer>> spotlightTargets(const std::vector<vis::Layer>& layers, const std::vector<std::string>& keep, double dim)
{
    using R = Result<std::vector<vis::Layer>>;
    if (keep.empty())
        return R::failure("a spotlight keeps at least one layer: the phenomenon it shows");
    if (!(dim >= 0.0 && dim < 1.0))
        return R::failure("a spotlight dims the other layers to a fraction from 0 (hidden) to below 1");
    for (const std::string& id : keep)
        if (std::none_of(layers.begin(), layers.end(), [&](const vis::Layer& l) { return l.id == id; }))
            return R::failure("the spotlight keeps the layer '" + id + "', which the stack does not have");
    std::vector<vis::Layer> out = layers;
    for (vis::Layer& l : out) {
        if (std::find(keep.begin(), keep.end(), l.id) != keep.end()) {
            l.visible = true;  // what the spotlight is on is shown
            continue;
        }
        if (!l.visible)
            continue;
        if (dim > 0.0)
            l.opacity *= dim;
        else
            l.visible = false;
    }
    return out;
}

std::size_t frameAtOrBefore(const vis::FieldDataset& d, double time)
{
    if (d.metadata.time.kind != vis::TimeKind::Series || d.frames.size() <= 1)
        return 0;
    std::size_t f = 0;
    for (std::size_t i = 0; i < d.frames.size(); ++i)
        if (d.frames[i].time <= time)
            f = i;
    return f;
}

json SyncReport::toJson() const
{
    json list = json::array();
    for (const ViewReading& v : views) {
        json j = {{"layer", v.layer}, {"dataset", v.dataset}, {"technique", v.technique}, {"timeSource", v.timeSource}};
        if (!v.sourceResult.empty())
            j["sourceResult"] = v.sourceResult;
        if (!v.sourceSolver.empty())
            j["sourceSolver"] = v.sourceSolver;
        if (v.series) {
            j["frame"] = v.frame;
            j["frameTime"] = v.frameTime;
            j["inRange"] = v.inRange;
        }
        list.push_back(j);
    }
    return {{"time", time}, {"views", list}, {"problems", problems}, {"ok", ok()}};
}

SyncReport synchronize(const vis::LayerStack& stack, const vis::DatasetRegistry& registry, double time, const std::string& source, bool allShared)
{
    SyncReport r;
    r.time = time;
    std::string common;  // the first source a view states
    for (const vis::Layer& l : stack.layers()) {
        if (!l.visible)
            continue;
        ViewReading v;
        v.layer = l.id;
        v.dataset = l.dataset;
        v.technique = std::string(vis::toString(l.technique));
        v.timeSource = l.timeSource;
        const auto field = registry.field(l.dataset);
        const auto particles = field ? nullptr : registry.particles(l.dataset);
        if (!field && !particles) {
            r.problems.push_back("the layer '" + l.id + "' reads '" + l.dataset + "', which is not registered");
            r.views.push_back(v);
            continue;
        }
        const vis::Metadata& m = field ? field->metadata : particles->metadata;
        v.sourceResult = m.sourceResult;
        v.sourceSolver = m.sourceSolver;
        if (field && m.time.kind == vis::TimeKind::Series && field->frames.size() > 1) {
            v.series = true;
            const double at = l.timeSource == "fixed" ? l.fixedTime : time;
            v.frame = frameAtOrBefore(*field, at);
            v.frameTime = field->frames[v.frame].time;
            v.inRange = at >= field->frames.front().time - 1e-12 && at <= field->frames.back().time + 1e-12;
            if (l.timeSource != "fixed" && !v.inRange)
                r.problems.push_back("the layer '" + l.id + "' has no frame at " + std::to_string(time) + " s: its series runs from " +
                                     std::to_string(field->frames.front().time) + " to " + std::to_string(field->frames.back().time) + " s");
        }
        if (allShared && l.timeSource == "fixed")
            r.problems.push_back("the layer '" + l.id + "' is fixed at its own time, not the scene's");
        if (!source.empty() && m.sourceResult != source)
            r.problems.push_back("the layer '" + l.id + "' shows '" + (m.sourceResult.empty() ? std::string("an unstated source") : m.sourceResult) +
                                 "', not '" + source + "'");
        if (source.empty() && !m.sourceResult.empty()) {
            if (common.empty())
                common = m.sourceResult;
            else if (m.sourceResult != common)
                r.problems.push_back("the layer '" + l.id + "' shows '" + m.sourceResult + "' while another view shows '" + common + "'");
        }
        r.views.push_back(v);
    }
    if (r.views.empty())
        r.problems.push_back("no visible layer: there is nothing to synchronize");
    return r;
}

bool isChoreography(const std::string& op)
{
    return op == "animate" || op == "spotlight" || op == "sync" || op == "compare" || op == "ensemble";
}

Status validateChoreography(const json& p)
{
    if (!p.is_object())
        return Status::failure("layers parameters are an object");
    const std::string op = p.value("op", std::string());
    static const std::map<std::string, std::set<std::string>> fields = {
        {"animate", {"op", "layer", "set", "seconds", "easing"}},
        {"spotlight", {"op", "layers", "dim", "seconds", "easing", "off"}},
        {"sync", {"op", "time", "source", "allShared", "readouts"}},
        {"compare", {"op", "from", "to", "mode", "seconds", "easing", "labels"}},
        {"ensemble", {"op", "layers", "replace"}}};
    const auto own = fields.find(op);
    if (own == fields.end())
        return Status::failure("unknown visualization choreography '" + op + "'");
    for (const auto& [key, value] : p.items())
        if (!own->second.count(key))
            return Status::failure("the layers operation " + op + " has no parameter '" + key + "'");
    const auto seconds = [&](bool required) -> Status {
        if (!p.contains("seconds"))
            return required ? Status::failure("the layers operation " + op + " takes time: give it seconds") : Status::success();
        if (!p["seconds"].is_number() || p["seconds"].get<double>() < 0.0 || p["seconds"].get<double>() > 3600.0)
            return Status::failure("the layers operation's seconds are from 0 to 3600");
        return Status::success();
    };
    if (p.contains("easing") && !(p["easing"].is_string() && easingFromName(p["easing"].get<std::string>())))
        return Status::failure("the easing is linear, ease-in, ease-out, ease-in-out or smooth");
    const auto names = [](const json& v, size_t least) {
        return v.is_array() && v.size() >= least && std::all_of(v.begin(), v.end(), [](const json& x) { return x.is_string() && !x.get<std::string>().empty(); });
    };
    if (op == "animate") {
        if (!(p.contains("layer") && p["layer"].is_string()) || !(p.contains("set") && p["set"].is_object() && !p["set"].empty()))
            return Status::failure("an animate names its layer and what it sets (set)");
        for (const auto& [key, value] : p["set"].items())
            if (key == "dataset" || key == "quantity" || key == "id")
                return Status::failure("an animate changes how a layer shows its data, never the data itself (" + key + ")");
        return seconds(true);
    }
    if (op == "spotlight") {
        if (p.value("off", false))
            return p.size() <= 4 ? seconds(false) : Status::failure("a spotlight switched off restores what it dimmed: it takes only seconds and easing");
        if (!p.contains("layers") || !names(p["layers"], 1))
            return Status::failure("a spotlight names the layers that show the phenomenon (layers)");
        if (p.contains("dim") && !(p["dim"].is_number() && p["dim"].get<double>() >= 0.0 && p["dim"].get<double>() < 1.0))
            return Status::failure("a spotlight dims the other layers to a fraction from 0 (hidden) to below 1");
        return seconds(false);
    }
    if (op == "sync") {
        if (!(p.contains("time") && p["time"].is_number()))
            return Status::failure("a sync sets one simulation time (time, s)");
        if (p.contains("source") && !(p["source"].is_string() && !p["source"].get<std::string>().empty()))
            return Status::failure("a sync's source is a result's name");
        if (p.contains("allShared") && !p["allShared"].is_boolean())
            return Status::failure("allShared is true or false");
        if (p.contains("readouts")) {
            const json& r = p["readouts"];
            if (!r.is_array() || !std::all_of(r.begin(), r.end(), [](const json& x) {
                    return x.is_array() && x.size() == 3 && std::all_of(x.begin(), x.end(), [](const json& c) { return c.is_number(); });
                }))
                return Status::failure("a sync's readouts are points [x, y, z] (m)");
        }
        return Status::success();
    }
    if (op == "compare") {
        if (!(p.contains("from") && p["from"].is_string() && p.contains("to") && p["to"].is_string()))
            return Status::failure("a comparison goes from one saved state to another (from, to)");
        const std::string mode = p.value("mode", std::string("dissolve"));
        if (mode != "dissolve" && mode != "wipe" && mode != "cut")
            return Status::failure("a comparison is a dissolve, a wipe or a cut");
        if (p.contains("labels") && !names(p["labels"], 2))
            return Status::failure("a comparison's labels are two texts: what each state shows");
        if (p.contains("labels") && p["labels"].size() != 2)
            return Status::failure("a comparison's labels are two texts: what each state shows");
        return seconds(mode != "cut");
    }
    // ensemble: a coordinated combination of layers, added together or not at all
    if (!p.contains("layers") || !p["layers"].is_array() || p["layers"].size() < 2 ||
        !std::all_of(p["layers"].begin(), p["layers"].end(), [](const json& l) { return l.is_object(); }))
        return Status::failure("an ensemble combines at least two layers (layers: resonant.vis-layers layers)");
    for (const json& l : p["layers"])
        if (auto layer = vis::layerFromJson(l); !layer)
            return Status::failure("an ensemble's layer: " + layer.message());
    if (p.contains("replace") && !p["replace"].is_boolean())
        return Status::failure("replace is true or false");
    return Status::success();
}

}  // namespace resonant::demo
