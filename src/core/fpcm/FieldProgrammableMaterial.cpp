#include "fpcm/FieldProgrammableMaterial.h"

#include "fpcm/Mechanisms.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <set>

namespace resonant::fpcm {

using nlohmann::json;

namespace {

template <typename T>
using R = Result<T>;

bool oneOf(const std::string& s, const std::vector<std::string>& options)
{
    return std::find(options.begin(), options.end(), s) != options.end();
}

json optional(const std::optional<double>& v)
{
    return v ? json(*v) : json(nullptr);
}

std::optional<double> optionalOf(const json& j, const char* key)
{
    if (j.contains(key) && j[key].is_number())
        return j[key].get<double>();
    return std::nullopt;
}

json sourcedMap(const std::map<std::string, matter::SourcedValue>& m)
{
    json j = json::object();
    for (const auto& [k, v] : m)
        j[k] = v.toJson();
    return j;
}

Status sourcedMapOf(const json& j, std::map<std::string, matter::SourcedValue>& out, const std::string& what)
{
    if (j.is_null())
        return Status::success();
    if (!j.is_object())
        return Status::failure(what + " are an object of named values");
    for (const auto& [k, v] : j.items()) {
        auto parsed = matter::SourcedValue::fromJson(v);
        if (!parsed)
            return Status::failure(what + " '" + k + "': " + parsed.message());
        out[k] = parsed.take();
    }
    return Status::success();
}

Result<materialstate::StateVariable> variableOf(const json& j)
{
    materialstate::StateVariable v;
    if (!j.is_object())
        return R<materialstate::StateVariable>::failure("a state variable is an object");
    v.key = j.value("key", std::string());
    v.label = j.value("label", std::string());
    v.unit = j.value("unit", std::string());
    v.description = j.value("description", std::string());
    const std::string c = j.value("class", std::string("reversible"));
    if (c == "reversible")
        v.kind = materialstate::VariableClass::Reversible;
    else if (c == "irreversible")
        v.kind = materialstate::VariableClass::Irreversible;
    else if (c == "history")
        v.kind = materialstate::VariableClass::History;
    else
        return R<materialstate::StateVariable>::failure("the state variable '" + v.key + "' has the class '" + c +
                                                        "' (reversible, irreversible or history)");
    return v;
}

// FNV-1a, 64 bit: a stable digest of the canonical (sorted-key) JSON text.
std::string digest(const json& j)
{
    std::uint64_t h = 1469598103934665603ull;
    for (unsigned char c : j.dump()) {
        h ^= c;
        h *= 1099511628211ull;
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    return text;
}

}  // namespace

std::string_view toString(ChangeKind kind)
{
    switch (kind) {
    case ChangeKind::Intrinsic: return "intrinsic";
    case ChangeKind::Effective: return "effective";
    case ChangeKind::Geometric: return "geometric";
    case ChangeKind::Configuration: return "configuration";
    }
    return "effective";
}

std::optional<ChangeKind> changeKindFromString(std::string_view text)
{
    for (ChangeKind k : {ChangeKind::Intrinsic, ChangeKind::Effective, ChangeKind::Geometric, ChangeKind::Configuration})
        if (toString(k) == text)
            return k;
    return std::nullopt;
}

std::string_view toString(Envelope e)
{
    switch (e) {
    case Envelope::Validated: return "within the validated operating range";
    case Envelope::DocumentedUnvalidated: return "within a documented but unvalidated range";
    case Envelope::OutsideKnown: return "outside the known operating limits";
    case Envelope::Unsupported: return "physically unsupported";
    }
    return "physically unsupported";
}

const std::vector<std::string>& controlKinds()
{
    static const std::vector<std::string> k = {"electric-potential", "electric-field", "magnetic-field", "temperature", "stress", "current", "shunt-impedance"};
    return k;
}

const std::vector<std::string>& transitionKinds()
{
    static const std::vector<std::string> k = {"instantaneous", "first-order", "threshold", "hysteresis"};
    return k;
}

// --- references, controls, laws, limits ---------------------------------------------------------

json MaterialReference::toJson() const
{
    return {{"source", source}, {"reference", reference}, {"revision", revision}};
}

Result<MaterialReference> MaterialReference::fromJson(const json& j)
{
    if (!j.is_object())
        return R<MaterialReference>::failure("a material reference is an object {source, reference, revision}");
    MaterialReference m;
    m.source = j.value("source", std::string("library"));
    m.reference = j.value("reference", std::string());
    m.revision = j.value("revision", std::string());
    return m;
}

json ControlInput::toJson() const
{
    return {{"id", id}, {"kind", kind}, {"unit", unit}, {"description", description}};
}

json TransitionLaw::toJson() const
{
    return {{"kind", kind}, {"parameters", sourcedMap(parameters)}, {"hysteresisModel", hysteresisModel}, {"reversible", reversible}, {"note", note}};
}

Result<TransitionLaw> TransitionLaw::fromJson(const json& j)
{
    TransitionLaw t;
    if (j.is_null())
        return t;
    if (!j.is_object())
        return R<TransitionLaw>::failure("a transition law is an object");
    t.kind = j.value("kind", std::string("instantaneous"));
    if (Status s = sourcedMapOf(j.value("parameters", json::object()), t.parameters, "the transition parameters"); !s)
        return R<TransitionLaw>::failure(s.message());
    t.hysteresisModel = j.value("hysteresisModel", std::string());
    t.reversible = j.value("reversible", true);
    t.note = j.value("note", std::string());
    return t;
}

json Limit::toJson() const
{
    return {{"quantity", quantity},
            {"unit", unit},
            {"validatedMin", optional(validatedMin)},
            {"validatedMax", optional(validatedMax)},
            {"documentedMin", optional(documentedMin)},
            {"documentedMax", optional(documentedMax)},
            {"hardMin", optional(hardMin)},
            {"hardMax", optional(hardMax)},
            {"source", source}};
}

Result<Limit> Limit::fromJson(const json& j)
{
    if (!j.is_object())
        return R<Limit>::failure("a limit is an object");
    Limit l;
    l.quantity = j.value("quantity", std::string());
    l.unit = j.value("unit", std::string());
    l.validatedMin = optionalOf(j, "validatedMin");
    l.validatedMax = optionalOf(j, "validatedMax");
    l.documentedMin = optionalOf(j, "documentedMin");
    l.documentedMax = optionalOf(j, "documentedMax");
    l.hardMin = optionalOf(j, "hardMin");
    l.hardMax = optionalOf(j, "hardMax");
    l.source = j.value("source", std::string());
    return l;
}

const Limit* OperatingEnvelope::limit(std::string_view quantity) const
{
    for (const auto& l : limits)
        if (l.quantity == quantity)
            return &l;
    return nullptr;
}

Envelope OperatingEnvelope::classify(std::string_view quantity, double value) const
{
    const Limit* l = limit(quantity);
    if (!l || !std::isfinite(value))
        return Envelope::Unsupported;
    auto within = [&](const std::optional<double>& lo, const std::optional<double>& hi) { return (!lo || value >= *lo) && (!hi || value <= *hi); };
    if (!within(l->hardMin, l->hardMax))
        return Envelope::Unsupported;
    const bool validated = l->validatedMin || l->validatedMax;
    if (validated && within(l->validatedMin, l->validatedMax))
        return Envelope::Validated;
    const bool documented = l->documentedMin || l->documentedMax;
    if (documented && within(l->documentedMin, l->documentedMax))
        return Envelope::DocumentedUnvalidated;
    return Envelope::OutsideKnown;
}

json OperatingEnvelope::toJson() const
{
    json a = json::array();
    for (const auto& l : limits)
        a.push_back(l.toJson());
    return a;
}

Result<OperatingEnvelope> OperatingEnvelope::fromJson(const json& j)
{
    OperatingEnvelope e;
    if (j.is_null())
        return e;
    if (!j.is_array())
        return R<OperatingEnvelope>::failure("an operating envelope is an array of limits");
    for (const auto& x : j) {
        auto l = Limit::fromJson(x);
        if (!l)
            return R<OperatingEnvelope>::failure(l.message());
        e.limits.push_back(l.take());
    }
    return e;
}

json CalibrationProfile::toJson() const
{
    return {{"calibration", calibration}, {"datasets", datasets}, {"producedRevision", producedRevision}, {"status", status}};
}

// --- the material ---------------------------------------------------------------------------------

json FieldResponsiveMaterial::toJson() const
{
    json st = json::array(), ctl = json::array();
    for (const auto& v : state)
        st.push_back(v.toJson());
    for (const auto& c : controls)
        ctl.push_back(c.toJson());
    return {{"id", id},
            {"name", name},
            {"material", material.toJson()},
            {"mechanism", mechanism},
            {"state", st},
            {"controls", ctl},
            {"parameters", sourcedMap(parameters)},
            {"transition", transition.toJson()},
            {"envelope", envelope.toJson()},
            {"calibration", calibration.toJson()},
            {"provenance", provenance},
            {"note", note}};
}

std::string FieldResponsiveMaterial::revision() const
{
    json j = toJson();
    j.erase("calibration");  // the calibration's status is a record about the content, the parameters are the content
    return digest(j);
}

Result<FieldResponsiveMaterial> FieldResponsiveMaterial::fromJson(const json& j)
{
    using RM = R<FieldResponsiveMaterial>;
    if (!j.is_object())
        return RM::failure("a field-responsive material is an object");
    FieldResponsiveMaterial m;
    m.id = j.value("id", std::string());
    m.name = j.value("name", std::string());
    if (j.contains("material")) {
        auto r = MaterialReference::fromJson(j["material"]);
        if (!r)
            return RM::failure(r.message());
        m.material = r.take();
    }
    m.mechanism = j.value("mechanism", std::string());
    for (const auto& v : j.value("state", json::array())) {
        auto parsed = variableOf(v);
        if (!parsed)
            return RM::failure(parsed.message());
        m.state.push_back(parsed.take());
    }
    for (const auto& c : j.value("controls", json::array())) {
        if (!c.is_object())
            return RM::failure("a control input is an object");
        m.controls.push_back({c.value("id", std::string()), c.value("kind", std::string()), c.value("unit", std::string()), c.value("description", std::string())});
    }
    if (Status s = sourcedMapOf(j.value("parameters", json::object()), m.parameters, "the parameters"); !s)
        return RM::failure(s.message());
    auto t = TransitionLaw::fromJson(j.value("transition", json()));
    if (!t)
        return RM::failure(t.message());
    m.transition = t.take();
    auto e = OperatingEnvelope::fromJson(j.value("envelope", json()));
    if (!e)
        return RM::failure(e.message());
    m.envelope = e.take();
    if (j.contains("calibration") && j["calibration"].is_object()) {
        const json& c = j["calibration"];
        m.calibration.calibration = c.value("calibration", std::string());
        m.calibration.datasets = c.value("datasets", std::vector<std::string>());
        m.calibration.producedRevision = c.value("producedRevision", std::string());
        m.calibration.status = c.value("status", std::string("uncalibrated"));
    }
    m.provenance = j.value("provenance", std::string("unstated"));
    m.note = j.value("note", std::string());
    return m;
}

Status FieldResponsiveMaterial::validate() const
{
    if (id.empty())
        return Status::failure("a field-responsive material needs an id");
    if (material.reference.empty())
        return Status::failure("'" + id + "' references no material: name the library material or architecture region it is");
    if (!oneOf(material.source, {"library", "architecture", "piezoelectric-catalog"}))
        return Status::failure("'" + id + "': a material reference is to the library, an architecture region or the piezoelectric catalog, not '" +
                               material.source + "'");
    const Mechanism* mech = findMechanism(mechanism);
    if (!mech)
        return Status::failure("'" + id + "' names no known mechanism ('" + mechanism + "'): a property changes with a field only through a stated mechanism");
    std::set<std::string> keys;
    for (const auto& v : state) {
        if (v.key.empty() || !keys.insert(v.key).second)
            return Status::failure("'" + id + "': every state variable needs a unique key");
    }
    std::set<std::string> controlIds;
    for (const auto& c : controls) {
        if (c.id.empty() || !controlIds.insert(c.id).second)
            return Status::failure("'" + id + "': every control input needs a unique id");
        if (!oneOf(c.kind, controlKinds()))
            return Status::failure("'" + id + "': the control '" + c.id + "' is of an unknown kind '" + c.kind + "'");
        if (std::find(mech->controls.begin(), mech->controls.end(), c.kind) == mech->controls.end())
            return Status::failure("'" + id + "': the mechanism '" + mechanism + "' does not respond to " + c.kind +
                                   ": a control the mechanism has no relation for changes nothing");
    }
    if (!oneOf(transition.kind, transitionKinds()))
        return Status::failure("'" + id + "': the transition law '" + transition.kind + "' is not one of instantaneous, first-order, threshold, hysteresis");
    if (transition.kind == "first-order") {
        auto it = transition.parameters.find("tau");
        if (it == transition.parameters.end() || !(it->second.value > 0.0))
            return Status::failure("'" + id + "': a first-order transition needs its time constant tau > 0 (s)");
    }
    if (transition.kind == "hysteresis" && transition.hysteresisModel.empty())
        return Status::failure("'" + id + "': a hysteretic transition names the model that holds its loop");
    for (const auto& l : envelope.limits) {
        if (l.quantity.empty())
            return Status::failure("'" + id + "': a limit names its quantity");
        auto ordered = [](const std::optional<double>& a, const std::optional<double>& b) { return !a || !b || *a <= *b; };
        if (!ordered(l.validatedMin, l.validatedMax) || !ordered(l.documentedMin, l.documentedMax) || !ordered(l.hardMin, l.hardMax))
            return Status::failure("'" + id + "': the limit of " + l.quantity + " has a minimum above its maximum");
        // The validated range lies within the documented one, which lies within the hard limits.
        auto inside = [](const std::optional<double>& inner, const std::optional<double>& lo, const std::optional<double>& hi) {
            return !inner || ((!lo || *inner >= *lo) && (!hi || *inner <= *hi));
        };
        if ((l.documentedMin || l.documentedMax) &&
            (!inside(l.validatedMin, l.documentedMin, l.documentedMax) || !inside(l.validatedMax, l.documentedMin, l.documentedMax)))
            return Status::failure("'" + id + "': the validated range of " + l.quantity + " lies outside its documented range");
        if (!inside(l.documentedMin, l.hardMin, l.hardMax) || !inside(l.documentedMax, l.hardMin, l.hardMax) ||
            !inside(l.validatedMin, l.hardMin, l.hardMax) || !inside(l.validatedMax, l.hardMin, l.hardMax))
            return Status::failure("'" + id + "': a range of " + l.quantity + " goes beyond its hard limit");
    }
    if (!oneOf(calibration.status, {"uncalibrated", "calibrated", "validated"}))
        return Status::failure("'" + id + "': the calibration status is uncalibrated, calibrated or validated");
    if (calibration.status != "uncalibrated" && calibration.calibration.empty())
        return Status::failure("'" + id + "': a calibrated material names its calibration");
    return Status::success();
}

// --- electrodes, channels, regions, snapshots ----------------------------------------------------

json Electrode::toJson() const
{
    return {{"id", id}, {"region", region}, {"face", face}, {"x0", x0}, {"y0", y0}, {"x1", x1}, {"y1", y1}, {"channel", channel}};
}

Result<Electrode> Electrode::fromJson(const json& j)
{
    if (!j.is_object())
        return R<Electrode>::failure("an electrode is an object");
    Electrode e;
    e.id = j.value("id", std::string());
    e.region = j.value("region", std::string());
    e.face = j.value("face", std::string("top"));
    e.x0 = j.value("x0", 0.0);
    e.y0 = j.value("y0", 0.0);
    e.x1 = j.value("x1", 0.0);
    e.y1 = j.value("y1", 0.0);
    e.channel = j.value("channel", std::string());
    return e;
}

json ControlChannel::toJson() const
{
    return {{"id", id}, {"input", input}, {"minimum", optional(minimum)}, {"maximum", optional(maximum)}, {"currentLimit", optional(currentLimit)}, {"note", note}};
}

Result<ControlChannel> ControlChannel::fromJson(const json& j)
{
    if (!j.is_object())
        return R<ControlChannel>::failure("a control channel is an object");
    ControlChannel c;
    c.id = j.value("id", std::string());
    c.input = j.value("input", std::string());
    c.minimum = optionalOf(j, "minimum");
    c.maximum = optionalOf(j, "maximum");
    c.currentLimit = optionalOf(j, "currentLimit");
    c.note = j.value("note", std::string());
    return c;
}

json ProgrammableRegion::toJson() const
{
    json e = json::array();
    for (const auto& x : electrodes)
        e.push_back(x.toJson());
    return {{"id", id},         {"name", name},     {"material", material}, {"object", object}, {"length", length},
            {"width", width},   {"thickness", thickness}, {"cellsX", cellsX}, {"cellsY", cellsY}, {"electrodes", e}};
}

Result<ProgrammableRegion> ProgrammableRegion::fromJson(const json& j)
{
    if (!j.is_object())
        return R<ProgrammableRegion>::failure("a programmable region is an object");
    ProgrammableRegion r;
    r.id = j.value("id", std::string());
    r.name = j.value("name", std::string());
    r.material = j.value("material", std::string());
    r.object = j.value("object", std::string());
    r.length = j.value("length", 0.0);
    r.width = j.value("width", 0.0);
    r.thickness = j.value("thickness", 0.0);
    r.cellsX = j.value("cellsX", 1);
    r.cellsY = j.value("cellsY", 1);
    for (const auto& x : j.value("electrodes", json::array())) {
        auto e = Electrode::fromJson(x);
        if (!e)
            return R<ProgrammableRegion>::failure(e.message());
        r.electrodes.push_back(e.take());
    }
    return r;
}

json StateSnapshot::toJson() const
{
    json c = json::array();
    for (const auto& p : cells) {
        json point = json::object();
        for (const auto& [k, v] : p)
            point[k] = v;
        c.push_back(point);
    }
    return {{"id", id},     {"region", region}, {"kind", kind},     {"materialRevision", materialRevision}, {"modelConfiguration", modelConfiguration},
            {"time", time}, {"cells", c},       {"controls", controls}, {"source", source}};
}

Result<StateSnapshot> StateSnapshot::fromJson(const json& j)
{
    if (!j.is_object())
        return R<StateSnapshot>::failure("a state snapshot is an object");
    StateSnapshot s;
    s.id = j.value("id", std::string());
    s.region = j.value("region", std::string());
    s.kind = j.value("kind", std::string("commanded"));
    s.materialRevision = j.value("materialRevision", std::string());
    s.modelConfiguration = j.value("modelConfiguration", std::string());
    s.time = j.value("time", 0.0);
    s.source = j.value("source", std::string());
    for (const auto& p : j.value("cells", json::array())) {
        if (!p.is_object())
            return R<StateSnapshot>::failure("a cell's state is an object of variables");
        materialstate::PointState point;
        for (const auto& [k, v] : p.items()) {
            if (v.is_number())
                point[k] = {v.get<double>()};
            else if (v.is_array())
                point[k] = v.get<std::vector<double>>();
            else
                return R<StateSnapshot>::failure("the state variable '" + k + "' is a number or an array of numbers");
        }
        s.cells.push_back(std::move(point));
    }
    if (j.contains("controls") && j["controls"].is_object())
        for (const auto& [k, v] : j["controls"].items())
            if (v.is_number())
                s.controls[k] = v.get<double>();
    return s;
}

// --- the workspace ---------------------------------------------------------------------------------

const FieldResponsiveMaterial* Workspace::material(std::string_view id) const
{
    for (const auto& m : materials)
        if (m.id == id)
            return &m;
    return nullptr;
}

const ProgrammableRegion* Workspace::region(std::string_view id) const
{
    for (const auto& r : regions)
        if (r.id == id)
            return &r;
    return nullptr;
}

const ControlChannel* Workspace::channel(std::string_view id) const
{
    for (const auto& c : channels)
        if (c.id == id)
            return &c;
    return nullptr;
}

Status Workspace::validate() const
{
    std::set<std::string> ids;
    for (const auto& m : materials) {
        if (Status s = m.validate(); !s)
            return s;
        if (!ids.insert("material:" + m.id).second)
            return Status::failure("two materials have the id '" + m.id + "'");
    }
    for (const auto& c : channels) {
        if (c.id.empty() || !ids.insert("channel:" + c.id).second)
            return Status::failure("every control channel needs a unique id");
        if (c.minimum && c.maximum && *c.minimum > *c.maximum)
            return Status::failure("the channel '" + c.id + "' has its minimum above its maximum");
    }
    for (const auto& r : regions) {
        if (r.id.empty() || !ids.insert("region:" + r.id).second)
            return Status::failure("every programmable region needs a unique id");
        const FieldResponsiveMaterial* m = material(r.material);
        if (!m)
            return Status::failure("the region '" + r.id + "' names no material of the workspace ('" + r.material + "')");
        if (!(r.length > 0.0) || !(r.width > 0.0) || !(r.thickness > 0.0))
            return Status::failure("the region '" + r.id + "' needs a positive length, width and thickness (m)");
        if (r.cellsX < 1 || r.cellsY < 1 || r.cellCount() > 100000)
            return Status::failure("the region '" + r.id + "' has 1 to 100000 addressable cells");
        std::set<std::string> electrodeIds;
        for (const auto& e : r.electrodes) {
            if (e.id.empty() || !electrodeIds.insert(e.id).second)
                return Status::failure("the region '" + r.id + "': every electrode needs a unique id");
            if (!(e.x1 > e.x0) || !(e.y1 > e.y0) || e.x0 < 0.0 || e.y0 < 0.0 || e.x1 > r.length * (1 + 1e-12) || e.y1 > r.width * (1 + 1e-12))
                return Status::failure("the electrode '" + e.id + "' is not a rectangle inside the region '" + r.id + "'");
            if (e.channel == "ground")
                continue;
            const ControlChannel* c = channel(e.channel);
            if (!c)
                return Status::failure("the electrode '" + e.id + "' is connected to no channel of the workspace ('" + e.channel + "')");
            const auto input = std::find_if(m->controls.begin(), m->controls.end(), [&](const ControlInput& x) { return x.id == c->input; });
            if (input == m->controls.end())
                return Status::failure("the channel '" + c->id + "' drives '" + c->input + "', which is not a control input of the material '" + m->id + "'");
            // A channel's range may not reach beyond the material's hard limit of that input.
            if (const Limit* l = m->envelope.limit(input->kind)) {
                if ((c->maximum && l->hardMax && *c->maximum > *l->hardMax) || (c->minimum && l->hardMin && *c->minimum < *l->hardMin))
                    return Status::failure("the channel '" + c->id + "' allows values beyond the hard limit of " + input->kind + " of '" + m->id + "'");
            }
        }
    }
    for (const auto& s : history) {
        const ProgrammableRegion* r = region(s.region);
        if (!r)
            return Status::failure("the snapshot '" + s.id + "' is of no region of the workspace ('" + s.region + "')");
        if (!oneOf(s.kind, {"commanded", "actual", "measured"}))
            return Status::failure("the snapshot '" + s.id + "' is commanded, actual or measured, not '" + s.kind + "'");
        if (s.materialRevision.empty())
            return Status::failure("the snapshot '" + s.id + "' names no material revision: a state belongs to one definition");
        if (int(s.cells.size()) != r->cellCount())
            return Status::failure("the snapshot '" + s.id + "' has " + std::to_string(s.cells.size()) + " cells, the region '" + r->id + "' " +
                                   std::to_string(r->cellCount()));
        const FieldResponsiveMaterial* m = material(r->material);
        for (const auto& point : s.cells)
            for (const auto& [k, v] : point)
                if (std::none_of(m->state.begin(), m->state.end(), [&](const materialstate::StateVariable& x) { return x.key == k; }))
                    return Status::failure("the snapshot '" + s.id + "' holds '" + k + "', which is not a state variable of '" + m->id + "'");
        for (const auto& [ch, v] : s.controls)
            if (!channel(ch))
                return Status::failure("the snapshot '" + s.id + "' sets the unknown channel '" + ch + "'");
    }
    return Status::success();
}

std::vector<const StateSnapshot*> Workspace::staleSnapshots() const
{
    std::vector<const StateSnapshot*> out;
    for (const auto& s : history) {
        const ProgrammableRegion* r = region(s.region);
        const FieldResponsiveMaterial* m = r ? material(r->material) : nullptr;
        if (!m || s.materialRevision != m->revision())
            out.push_back(&s);
    }
    return out;
}

json Workspace::toJson() const
{
    json m = json::array(), c = json::array(), r = json::array(), h = json::array();
    for (const auto& x : materials)
        m.push_back(x.toJson());
    for (const auto& x : channels)
        c.push_back(x.toJson());
    for (const auto& x : regions)
        r.push_back(x.toJson());
    for (const auto& x : history)
        h.push_back(x.toJson());
    return {{"format", kFormat}, {"version", kSchemaVersion}, {"materials", m}, {"channels", c}, {"regions", r}, {"history", h}};
}

Result<Workspace> Workspace::fromJson(const json& j)
{
    using RW = R<Workspace>;
    if (!j.is_object())
        return RW::failure("the field-programmable materials are an object");
    if (j.value("format", std::string(kFormat)) != kFormat)
        return RW::failure("not a field-programmable materials document");
    if (j.value("version", kSchemaVersion) > kSchemaVersion)
        return RW::failure("the field-programmable materials were written by a newer version (schema " + std::to_string(j.value("version", 0)) + ")");
    Workspace w;
    for (const auto& x : j.value("materials", json::array())) {
        auto m = FieldResponsiveMaterial::fromJson(x);
        if (!m)
            return RW::failure(m.message());
        w.materials.push_back(m.take());
    }
    for (const auto& x : j.value("channels", json::array())) {
        auto c = ControlChannel::fromJson(x);
        if (!c)
            return RW::failure(c.message());
        w.channels.push_back(c.take());
    }
    for (const auto& x : j.value("regions", json::array())) {
        auto r = ProgrammableRegion::fromJson(x);
        if (!r)
            return RW::failure(r.message());
        w.regions.push_back(r.take());
    }
    for (const auto& x : j.value("history", json::array())) {
        auto s = StateSnapshot::fromJson(x);
        if (!s)
            return RW::failure(s.message());
        w.history.push_back(s.take());
    }
    return w;
}

Result<Workspace> workspaceOf(const Project& project)
{
    const auto it = project.extensions.find(kExtension);
    if (it == project.extensions.end())
        return Workspace{};
    return Workspace::fromJson(*it);
}

void storeWorkspace(Project& project, const Workspace& w)
{
    if (w.materials.empty() && w.channels.empty() && w.regions.empty() && w.history.empty()) {
        project.extensions.erase(kExtension);
        return;
    }
    project.extensions[kExtension] = w.toJson();
}

}  // namespace resonant::fpcm
