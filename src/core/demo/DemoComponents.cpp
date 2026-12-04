#include "demo/DemoComponents.h"

#include "demo/DemoAuthoring.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>

namespace resonant::demo {

using json = nlohmann::json;

const std::vector<std::string>& componentKinds()
{
    static const std::vector<std::string> kinds = {"camera-sequence", "visualization-preset", "presentation-sequence",
                                                   "annotation-set",  "recording-profile",    "data-display"};
    return kinds;
}

namespace {

bool stepKind(const std::string& kind)
{
    return kind == "camera-sequence" || kind == "presentation-sequence" || kind == "data-display";
}

bool validId(const std::string& id)
{
    return !id.empty() && id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos;
}

// Every "${name}" a JSON value mentions.
void mentioned(const json& j, std::set<std::string>& names)
{
    if (j.is_string()) {
        const std::string& s = j.get_ref<const std::string&>();
        for (size_t at = s.find("${"); at != std::string::npos; at = s.find("${", at + 2)) {
            const size_t end = s.find('}', at + 2);
            if (end == std::string::npos)
                break;
            names.insert(s.substr(at + 2, end - at - 2));
        }
    } else if (j.is_array() || j.is_object()) {
        for (const json& v : j)
            mentioned(v, names);
    }
}

std::string textOf(const json& v)
{
    return v.is_string() ? v.get<std::string>() : v.dump();
}

json substitute(const json& j, const json& values)
{
    if (j.is_string()) {
        const std::string& s = j.get_ref<const std::string&>();
        if (s.size() > 3 && s.rfind("${", 0) == 0 && s.back() == '}' && s.find("${", 2) == std::string::npos) {
            const std::string name = s.substr(2, s.size() - 3);
            if (values.contains(name))
                return values[name];
        }
        std::string out;
        size_t from = 0;
        for (size_t at = s.find("${"); at != std::string::npos; at = s.find("${", from)) {
            const size_t end = s.find('}', at + 2);
            if (end == std::string::npos)
                break;
            const std::string name = s.substr(at + 2, end - at - 2);
            out += s.substr(from, at - from);
            out += values.contains(name) ? textOf(values[name]) : s.substr(at, end - at + 1);
            from = end + 1;
        }
        out += s.substr(from);
        return out;
    }
    if (j.is_array()) {
        json out = json::array();
        for (const json& v : j)
            out.push_back(substitute(v, values));
        return out;
    }
    if (j.is_object()) {
        json out = json::object();
        for (auto it = j.begin(); it != j.end(); ++it)
            out[it.key()] = substitute(it.value(), values);
        return out;
    }
    return j;
}

json sequenceDoc(const json& steps)
{
    return {{"format", kSequenceFormat}, {"version", kFormatVersion}, {"id", "component"}, {"steps", steps}};
}

}  // namespace

Status DemoComponent::validate() const
{
    if (!validId(id))
        return Status::failure("a component's id is lower-case letters, digits and hyphens ('" + id + "')");
    const auto& kinds = componentKinds();
    if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end())
        return Status::failure(id + ": unknown component kind '" + kind + "'");
    if (name.empty())
        return Status::failure(id + ": a component needs a name");
    std::set<std::string> declared;
    for (const ComponentParameter& p : parameters) {
        if (p.name.empty() || p.name.find_first_of("${} ") != std::string::npos)
            return Status::failure(id + ": a parameter's name is a word");
        if (!declared.insert(p.name).second)
            return Status::failure(id + ": the parameter '" + p.name + "' is declared twice");
    }
    std::set<std::string> used;
    mentioned(body, used);
    for (const std::string& u : used)
        if (!declared.count(u))
            return Status::failure(id + ": the body uses ${" + u + "}, which is not a declared parameter");
    // The body of its kind, checked with every parameter at a value of its own (defaults, else a placeholder).
    json probe = json::object();
    for (const ComponentParameter& p : parameters)
        probe[p.name] = !p.defaultValue.is_null() ? p.defaultValue : !p.example.is_null() ? p.example : json("parameter-" + p.name);
    const json filled = substitute(body, probe);
    if (stepKind(kind)) {
        if (!filled.contains("steps") || !filled["steps"].is_array() || filled["steps"].empty())
            return Status::failure(id + ": a " + kind + " has steps");
        for (const json& s : filled["steps"])
            if (s.is_object() && s.value("action", std::string()) == "use")
                return Status::failure(id + ": a component's steps do not use other components");
        if (kind == "camera-sequence")
            for (const json& s : filled["steps"])
                if (!s.is_object() || s.value("action", std::string()) != "camera")
                    return Status::failure(id + ": every step of a camera sequence is a camera step");
        // Steps of a component may read results of the sequence that uses it (a data display's numbers): each step
        // is checked on its own here; whether what it reads comes before it is checked once the sequence is expanded.
        std::set<std::string> stepIds;
        for (const json& s : filled["steps"]) {
            auto parsed = stepFromJson(s);
            if (!parsed)
                return Status::failure(id + ": " + parsed.message());
            if (!stepIds.insert(parsed.value().id).second)
                return Status::failure(id + ": the step id '" + parsed.value().id + "' is used twice");
        }
    } else if (kind == "visualization-preset") {
        const json p = filled.value("params", json());
        const std::string action = filled.value("action", std::string("layers"));
        if (!p.is_object() || (action != "layers" && action != "visualization"))
            return Status::failure(id + ": a visualization preset has `action` (layers or visualization) and `params`");
        auto parsed = sequenceFromJson(sequenceDoc(json::array({{{"id", "preset"}, {"action", action}, {"params", p}}})));
        if (!parsed)
            return Status::failure(id + ": " + parsed.message());
        if (Status st = parsed.value().validate(); !st)
            return Status::failure(id + ": " + st.message());
    } else if (kind == "annotation-set") {
        if (!filled.contains("annotations") || !filled["annotations"].is_array() || filled["annotations"].empty())
            return Status::failure(id + ": an annotation set has annotations");
        for (const json& a : filled["annotations"]) {
            auto parsed = annotationFromJson(a);
            if (!parsed)
                return Status::failure(id + ": " + parsed.message());
            if (parsed.value().kind == "set")
                return Status::failure(id + ": an annotation set does not use other sets");
        }
    } else if (kind == "recording-profile") {
        DemoComponent c = *this;
        c.body = filled;
        if (auto r = recordingProfileOf(c); !r)
            return Status::failure(r.message());
    }
    return Status::success();
}

Result<DemoComponent> componentFromJson(const json& input)
{
    using R = Result<DemoComponent>;
    // Its version, through the migrations (RES-DEMO-030): an older file is read as the current version.
    json j = input;
    auto migration = migrateDocument(j, kComponentFormat);
    if (!migration)
        return R::failure(migration.message());
    try {
        DemoComponent c;
        c.id = j.at("id").get<std::string>();
        c.kind = j.at("kind").get<std::string>();
        c.name = j.value("name", c.id);
        c.description = j.value("description", std::string());
        c.version = j.value("componentVersion", std::string("1"));
        const json parameters = j.value("parameters", json::object());  // named: items() of a temporary would dangle
        if (!parameters.is_object())
            return R::failure(c.id + ": a component's parameters are an object of name: {description, default}");
        for (const auto& [name, p] : parameters.items()) {
            ComponentParameter param;
            param.name = name;
            param.description = p.is_object() ? p.value("description", std::string()) : std::string();
            param.defaultValue = p.is_object() && p.contains("default") ? p["default"] : json();
            param.example = p.is_object() && p.contains("example") ? p["example"] : json();
            c.parameters.push_back(std::move(param));
        }
        for (const char* part : {"steps", "params", "action", "annotations", "profile"})
            if (j.contains(part))
                c.body[part] = j[part];
        if (Status st = c.validate(); !st)
            return R::failure(st.message());
        c.sha256 = sha256OfText(input.dump());
        c.migration = migration.take();
        return c;
    } catch (const std::exception& e) {
        return R::failure(std::string("the component cannot be read: ") + e.what());
    }
}

json toJson(const DemoComponent& c)
{
    json j = {{"format", kComponentFormat}, {"version", kComponentFormatVersion}, {"id", c.id}, {"kind", c.kind}, {"name", c.name}};
    if (!c.description.empty())
        j["description"] = c.description;
    if (c.version != "1")
        j["componentVersion"] = c.version;
    if (!c.parameters.empty()) {
        json params = json::object();
        for (const ComponentParameter& p : c.parameters) {
            json one = json::object();
            if (!p.description.empty())
                one["description"] = p.description;
            if (!p.defaultValue.is_null())
                one["default"] = p.defaultValue;
            if (!p.example.is_null())
                one["example"] = p.example;
            params[p.name] = one;
        }
        j["parameters"] = params;
    }
    for (auto it = c.body.begin(); it != c.body.end(); ++it)
        j[it.key()] = it.value();
    return j;
}

const DemoComponent* ComponentLibrary::find(const std::string& id) const
{
    for (auto it = components.rbegin(); it != components.rend(); ++it)
        if (it->id == id)
            return &*it;
    return nullptr;
}

void ComponentLibrary::add(DemoComponent c)
{
    std::erase_if(components, [&](const DemoComponent& other) { return other.id == c.id; });
    components.push_back(std::move(c));
}

void loadComponents(ComponentLibrary& library, const std::filesystem::path& folder, const std::string& origin)
{
    std::error_code error;
    if (!std::filesystem::is_directory(folder, error))
        return;
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error))
        if (entry.path().extension() == ".json")
            files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    for (const auto& file : files) {
        try {
            std::ifstream in(file);
            auto c = componentFromJson(json::parse(in));
            if (!c) {
                library.errors.push_back(file.filename().string() + ": " + c.message());
                continue;
            }
            c.value().origin = origin;
            library.add(c.take());
        } catch (const std::exception& e) {
            library.errors.push_back(file.filename().string() + ": " + e.what());
        }
    }
}

std::filesystem::path packageComponentFolder(const LoadedDemo& demo)
{
    return demo.root / "demos" / "components";
}

ComponentLibrary componentLibraryFor(const LoadedDemo& demo, const ComponentLibrary& base)
{
    ComponentLibrary library = base;
    if (demo.origin != "imported" || demo.root.empty())
        return library;
    ComponentLibrary own;
    loadComponents(own, packageComponentFolder(demo), "package");
    for (const std::string& e : own.errors)
        library.errors.push_back(demo.profile.id + " (its package): " + e);
    for (DemoComponent& c : own.components)
        library.add(std::move(c));
    return library;
}

Result<json> instantiate(const DemoComponent& c, const json& with)
{
    if (!with.is_object())
        return Result<json>::failure("the parameters of the component '" + c.id + "' are an object");
    json values = json::object();
    for (const ComponentParameter& p : c.parameters)
        if (!p.defaultValue.is_null())
            values[p.name] = p.defaultValue;
    for (const auto& [name, value] : with.items()) {
        if (std::none_of(c.parameters.begin(), c.parameters.end(), [&](const ComponentParameter& p) { return p.name == name; }))
            return Result<json>::failure("the component '" + c.id + "' has no parameter '" + name + "'");
        values[name] = value;
    }
    for (const ComponentParameter& p : c.parameters)
        if (!values.contains(p.name))
            return Result<json>::failure("the component '" + c.id + "' needs the parameter '" + p.name + "'" +
                                         (p.description.empty() ? std::string() : " (" + p.description + ")"));
    return substitute(c.body, values);
}

json ComponentUse::toJson() const
{
    json j = {{"step", step}, {"component", component}, {"kind", kind}, {"origin", origin}, {"sha256", sha256}, {"version", version}, {"steps", steps}};
    if (!with.empty())
        j["with"] = with;
    return j;
}

bool usesComponents(const DemoSequence& sequence)
{
    for (const DemoStep& s : sequence.steps) {
        if (s.action == "use")
            return true;
        for (const StepAnnotation& a : s.annotations)
            if (a.kind == "set")
                return true;
    }
    return false;
}

Result<DemoSequence> expandComponents(const DemoSequence& sequence, const ComponentLibrary& library, std::vector<ComponentUse>* uses,
                                      std::vector<int>* origin)
{
    using R = Result<DemoSequence>;
    if (origin) {
        origin->clear();
        for (size_t k = 0; k < sequence.steps.size(); ++k)
            origin->push_back(static_cast<int>(k));
    }
    if (!usesComponents(sequence))
        return sequence;
    if (origin)
        origin->clear();
    DemoSequence out = sequence;
    out.steps.clear();
    int written = -1;
    const auto componentOf = [&](const std::string& step, const std::string& id, const std::vector<std::string>& kinds) -> Result<const DemoComponent*> {
        const DemoComponent* c = library.find(id);
        if (!c)
            return Result<const DemoComponent*>::failure(sequence.id + "/" + step + ": no component '" + id + "' (neither bundled, the user's nor a package's)");
        if (std::find(kinds.begin(), kinds.end(), c->kind) == kinds.end())
            return Result<const DemoComponent*>::failure(sequence.id + "/" + step + ": the component '" + id + "' is a " + c->kind + ", which cannot be used here");
        return c;
    };
    for (const DemoStep& s : sequence.steps) {
        ++written;
        // Annotation sets first: a step's annotations of kind `set` become the set's annotations.
        DemoStep step = s;
        step.annotations.clear();
        for (const StepAnnotation& a : s.annotations) {
            if (a.kind != "set") {
                step.annotations.push_back(a);
                continue;
            }
            const std::string id = a.set;
            auto c = componentOf(s.id, id, {"annotation-set"});
            if (!c)
                return R::failure(c.message());
            auto body = instantiate(*c.value(), a.with);
            if (!body)
                return R::failure(sequence.id + "/" + s.id + ": " + body.message());
            for (const json& j : body.value()["annotations"]) {
                auto parsed = annotationFromJson(j);
                if (!parsed)
                    return R::failure(sequence.id + "/" + s.id + ": " + id + ": " + parsed.message());
                step.annotations.push_back(parsed.take());
            }
            if (uses)
                uses->push_back({s.id, id, c.value()->kind, c.value()->origin, c.value()->sha256, c.value()->version, a.with, {s.id}});
        }
        if (s.action != "use") {
            out.steps.push_back(std::move(step));
            if (origin)
                origin->push_back(written);
            continue;
        }
        const std::string id = s.params.value("component", std::string());
        const json with = s.params.value("with", json::object());
        auto c = componentOf(s.id, id, {"camera-sequence", "presentation-sequence", "data-display", "visualization-preset"});
        if (!c)
            return R::failure(c.message());
        auto body = instantiate(*c.value(), with);
        if (!body)
            return R::failure(sequence.id + "/" + s.id + ": " + body.message());
        json steps = json::array();
        if (c.value()->kind == "visualization-preset")
            steps.push_back({{"id", "preset"}, {"action", body.value().value("action", std::string("layers"))}, {"params", body.value()["params"]}});
        else
            steps = body.value()["steps"];
        ComponentUse use{s.id, id, c.value()->kind, c.value()->origin, c.value()->sha256, c.value()->version, with, {}};
        // The component's own steps are renamed "<use>.<id>", and so are its references to them (a number shown, a
        // verification); references to other steps are the using sequence's.
        std::set<std::string> own;
        for (const json& j : steps)
            own.insert(j.value("id", std::string("step")));
        const auto renamed = [&](json& holder) {
            if (holder.is_object() && holder.contains("step") && holder["step"].is_string() && own.count(holder["step"].get<std::string>()))
                holder["step"] = s.id + "." + holder["step"].get<std::string>();
        };
        bool first = true;
        for (json j : steps) {
            j["id"] = s.id + "." + j.value("id", std::string("step"));
            if (j.value("action", std::string()) == "verify" && j.contains("params"))
                renamed(j["params"]);
            if (j.contains("annotations") && j["annotations"].is_array())
                for (json& a : j["annotations"])
                    if (a.is_object() && a.contains("value"))
                        renamed(a["value"]);
            auto parsed = stepFromJson(j);
            if (!parsed)
                return R::failure(sequence.id + "/" + s.id + ": " + id + ": " + parsed.message());
            DemoStep d = parsed.take();
            // The use step's own presentation goes with its first step: narration, caption, notes, annotations, pace and transition.
            if (first) {
                if (!step.narration.empty() && d.narration.empty())
                    d.narration = step.narration;
                if (!step.caption.empty() && d.caption.empty()) {
                    d.caption = step.caption;
                    d.provenance = step.provenance;
                }
                if (!step.description.empty() && d.description.empty())
                    d.description = step.description;
                if (!step.notes.empty() || !step.notesParts.empty()) {
                    d.notes = step.notes;
                    d.notesParts = step.notesParts;
                }
                d.annotations.insert(d.annotations.end(), step.annotations.begin(), step.annotations.end());
                if (!step.transition.empty())
                    d.transition = step.transition;
                first = false;
            }
            use.steps.push_back(d.id);
            out.steps.push_back(std::move(d));
            if (origin)
                origin->push_back(written);
        }
        if (!step.pace.empty() && !use.steps.empty())
            out.steps.back().pace = step.pace;
        if (uses)
            uses->push_back(std::move(use));
    }
    if (Status st = out.validate(); !st)
        return R::failure("with its components: " + st.message());
    return out;
}

PresentationTimeline buildComponentTimeline(const DemoSequence& sequence, const ComponentLibrary& library, const TimelineOptions& options)
{
    std::vector<int> origin;
    auto expanded = expandComponents(sequence, library, nullptr, &origin);
    if (!expanded || !usesComponents(sequence))
        return buildTimeline(sequence, options);
    TimelineOptions o = options;
    o.narrationSeconds.clear();  // per written step; the expansion's own reading times are used
    const PresentationTimeline e = buildTimeline(expanded.value(), o);
    PresentationTimeline t;
    t.seconds = e.seconds;
    for (size_t w = 0; w < sequence.steps.size(); ++w) {
        const DemoStep& s = sequence.steps[w];
        TimelineStep st;
        st.index = static_cast<int>(w);
        st.id = s.id;
        st.action = s.action;
        st.pace = s.pace.empty() ? "auto" : s.pace.mode;
        bool first = true;
        for (size_t k = 0; k < e.steps.size(); ++k) {
            if (origin[k] != static_cast<int>(w))
                continue;
            const TimelineStep& x = e.steps[k];
            if (first)
                st.start = x.start;
            first = false;
            st.seconds += x.seconds;
            if (x.open && !st.open) {
                st.open = true;
                st.waitsFor = x.waitsFor;
            }
        }
        t.steps.push_back(st);
        const std::string label = s.action == "use" ? s.id + " (" + s.params.value("component", std::string()) + ")" : s.id + " (" + s.action + ")";
        t.items.push_back({TimelineLane::Steps, st.index, label, st.start, st.seconds, st.open, st.waitsFor, -1, s.transition.kind});
    }
    for (const TimelineItem& i : e.items) {
        if (i.lane == TimelineLane::Steps)
            continue;
        TimelineItem m = i;
        m.step = origin[static_cast<size_t>(i.step)];
        // An annotation's index is the written step's only where nothing was expanded into it.
        const DemoStep& s = sequence.steps[static_cast<size_t>(m.step)];
        if (s.action == "use" || std::any_of(s.annotations.begin(), s.annotations.end(), [](const StepAnnotation& a) { return a.kind == "set"; }))
            m.annotation = -1;
        t.items.push_back(m);
    }
    return t;
}

Result<RecordingProfile> recordingProfileOf(const DemoComponent& c)
{
    using R = Result<RecordingProfile>;
    if (c.kind != "recording-profile")
        return R::failure(c.id + ": not a recording profile");
    const json p = c.body.value("profile", json::object());
    if (!p.is_object())
        return R::failure(c.id + ": a recording profile component has a `profile`");
    try {
        RecordingProfile r;
        r.id = c.id;
        r.name = c.name;
        r.purpose = c.description;
        r.width = p.value("width", r.width);
        r.height = p.value("height", r.height);
        r.fps = p.value("fps", r.fps);
        const json e = p.value("encoder", json::object());
        r.encoder.crf = e.value("crf", r.encoder.crf);
        r.encoder.bitrateKbps = e.value("bitrateKbps", r.encoder.bitrateKbps);
        r.encoder.preset = e.value("preset", r.encoder.preset);
        r.encoder.audioKbps = e.value("audioKbps", r.encoder.audioKbps);
        r.antialiasing = p.value("antialiasing", r.antialiasing);
        r.renderQuality = p.value("renderQuality", r.renderQuality);
        r.clock = p.value("clock", r.clock);
        r.composition = p.value("composition", r.composition);
        if (Status st = r.validate(); !st)
            return R::failure(c.id + ": " + st.message());
        return r;
    } catch (const std::exception& ex) {
        return R::failure(c.id + ": the recording profile cannot be read: " + ex.what());
    }
}

Result<DemoComponent> componentFromSteps(const std::string& id, const std::string& kind, const std::string& name, const std::vector<DemoStep>& steps)
{
    using R = Result<DemoComponent>;
    if (steps.empty())
        return R::failure("a component is made of at least one step");
    DemoComponent c;
    c.id = id;
    c.kind = kind;
    c.name = name;
    if (kind == "visualization-preset") {
        const DemoStep& s = steps.front();
        if (s.action != "layers" && s.action != "visualization")
            return R::failure("a visualization preset is made from a layers or visualization step");
        c.body = {{"action", s.action}, {"params", s.params}};
    } else if (stepKind(kind)) {
        DemoSequence probe;
        probe.id = "component";
        probe.steps = steps;
        json list = toJson(probe)["steps"];
        c.body = {{"steps", list}};
    } else {
        return R::failure("a " + kind + " is not made from steps");
    }
    if (Status st = c.validate(); !st)
        return R::failure(st.message());
    c.sha256 = sha256OfText(toJson(c).dump());
    return c;
}

Result<DemoComponent> componentFromAnnotations(const std::string& id, const std::string& name, const std::vector<StepAnnotation>& annotations)
{
    using R = Result<DemoComponent>;
    if (annotations.empty())
        return R::failure("an annotation set has at least one annotation");
    DemoComponent c;
    c.id = id;
    c.kind = "annotation-set";
    c.name = name;
    json list = json::array();
    for (const StepAnnotation& a : annotations)
        list.push_back(toJson(a));
    c.body = {{"annotations", list}};
    if (Status st = c.validate(); !st)
        return R::failure(st.message());
    c.sha256 = sha256OfText(toJson(c).dump());
    return c;
}

}  // namespace resonant::demo
