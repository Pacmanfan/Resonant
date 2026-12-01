#include "programmable/Serialization.h"

#include "programmable/StructureDesign.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <algorithm>

namespace resonant::programmable {

using nlohmann::json;

namespace {

constexpr const char* kProjectFormat = "resonant.programmable-structures";
constexpr int kProjectVersion = 1;

json vec(const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); }

Vec3 readVec(const json& j, const Vec3& fallback = Vec3::Zero())
{
    if (j.is_null())
        return fallback;
    if (!j.is_array() || j.size() != 3)
        throw std::runtime_error("a vector has three numbers");
    return {j.at(0).get<double>(), j.at(1).get<double>(), j.at(2).get<double>()};
}

json transformJson(const Transform& t) { return {{"position", vec(t.position)}, {"rotation", vec(t.rotation)}, {"scale", vec(t.scale)}}; }

Transform readTransform(const json& j)
{
    Transform t;
    if (j.is_null())
        return t;
    t.position = readVec(j.value("position", json()));
    t.rotation = readVec(j.value("rotation", json()));
    t.scale = readVec(j.value("scale", json()), Vec3::Ones());
    return t;
}

json materialJson(const MaterialAssignment& m)
{
    return {{"source", m.source}, {"reference", m.reference}, {"revision", m.revision}, {"note", m.note}};
}

MaterialAssignment readMaterial(const json& j)
{
    MaterialAssignment m;
    if (j.is_null())
        return m;
    m.source = j.value("source", "");
    m.reference = j.value("reference", "");
    m.revision = j.value("revision", "");
    m.note = j.value("note", "");
    return m;
}

template <typename E>
E readEnum(const json& j, const char* key, std::optional<E> (*parse)(const std::string&), E fallback)
{
    if (!j.contains(key))
        return fallback;
    const std::string text = j.at(key).get<std::string>();
    std::optional<E> value = parse(text);
    if (!value)
        throw std::runtime_error(std::string("unknown ") + key + " \"" + text + "\"");
    return *value;
}

json componentJson(const Component& c)
{
    json inertia = json::array();
    for (int r = 0; r < 3; ++r)
        for (int k = 0; k < 3; ++k)
            inertia.push_back(c.mass.inertia(r, k));
    json states = json::array();
    for (const MaterialState& m : c.materialStates)
        states.push_back({{"name", m.name}, {"material", materialJson(m.material)}, {"mechanism", m.mechanism}, {"meaning", m.meaning}});
    json parameters = json::object();
    for (const auto& [key, p] : c.parameters) {
        parameters[key] = {{"value", p.value}, {"unit", p.unit}};
        if (!p.joint.empty())
            parameters[key].update({{"joint", p.joint}, {"gain", p.gain}});
    }
    return {{"id", c.id},
            {"name", c.name},
            {"kind", toString(c.kind)},
            {"frame", transformJson(c.frame)},
            {"shape",
             {{"kind", toString(c.shape.kind)}, {"halfExtents", vec(c.shape.halfExtents)}, {"radius", c.shape.radius}, {"length", c.shape.length}}},
            {"mass", {{"mass", c.mass.mass}, {"centre", vec(c.mass.centre)}, {"inertia", inertia}}},
            {"material", materialJson(c.material)},
            {"materialStates", states},
            {"parameters", parameters},
            {"stowMechanism", c.stowMechanism},
            {"sceneObject", c.sceneObject},
            {"createdIn", c.createdIn}};
}

Component readComponent(const json& j)
{
    Component c;
    c.id = j.at("id").get<std::string>();
    c.name = j.value("name", "");
    c.kind = readEnum(j, "kind", componentKindFromString, ComponentKind::RigidBody);
    c.frame = readTransform(j.value("frame", json()));
    if (const json shape = j.value("shape", json()); !shape.is_null()) {
        c.shape.kind = readEnum(shape, "kind", shapeKindFromString, ShapeKind::None);
        c.shape.halfExtents = readVec(shape.value("halfExtents", json()));
        c.shape.radius = shape.value("radius", 0.0);
        c.shape.length = shape.value("length", 0.0);
    }
    if (const json mass = j.value("mass", json()); !mass.is_null()) {
        c.mass.mass = mass.value("mass", 0.0);
        c.mass.centre = readVec(mass.value("centre", json()));
        if (const json inertia = mass.value("inertia", json()); !inertia.is_null()) {
            if (!inertia.is_array() || inertia.size() != 9)
                throw std::runtime_error("an inertia tensor has nine numbers");
            for (int r = 0; r < 3; ++r)
                for (int k = 0; k < 3; ++k)
                    c.mass.inertia(r, k) = inertia.at(3 * r + k).get<double>();
        }
    }
    c.material = readMaterial(j.value("material", json()));
    const json states = j.value("materialStates", json::array());
    for (const json& m : states)
        c.materialStates.push_back(
            {m.at("name").get<std::string>(), readMaterial(m.value("material", json())), m.value("mechanism", ""), m.value("meaning", "")});
    const json parameters = j.value("parameters", json::object());
    for (const auto& [key, p] : parameters.items())
        c.parameters[key] = {p.at("value").get<double>(), p.value("unit", ""), p.value("joint", ""), p.value("gain", 0.0)};
    c.stowMechanism = j.value("stowMechanism", "");
    c.sceneObject = j.value("sceneObject", "");
    c.createdIn = j.value("createdIn", 0);
    return c;
}

json jointJson(const Joint& j)
{
    return {{"id", j.id},         {"name", j.name},   {"kind", toString(j.kind)}, {"parent", j.parent},
            {"child", j.child},   {"anchor", transformJson(j.anchor)},            {"axis", vec(j.axis)},
            {"lower", j.lower},   {"upper", j.upper}, {"friction", j.friction}, {"damping", j.damping},
            {"mechanism", j.mechanism}};
}

Joint readJoint(const json& j)
{
    Joint x;
    x.id = j.at("id").get<std::string>();
    x.name = j.value("name", "");
    x.kind = readEnum(j, "kind", jointKindFromString, JointKind::Fixed);
    x.parent = j.value("parent", std::string(kGround));
    x.child = j.at("child").get<std::string>();
    x.anchor = readTransform(j.value("anchor", json()));
    x.axis = readVec(j.value("axis", json()), Vec3::UnitZ());
    x.lower = j.value("lower", 0.0);
    x.upper = j.value("upper", 0.0);
    x.friction = j.value("friction", 0.0);
    x.damping = j.value("damping", 0.0);
    x.mechanism = j.value("mechanism", "");
    return x;
}

json connectionJson(const Connection& c)
{
    json states = json::array();
    for (const ConnectionState& s : c.states)
        states.push_back({{"name", s.name},
                          {"engagement", toString(s.engagement)},
                          {"stiffness", s.stiffness},
                          {"damping", s.damping},
                          {"rotationalStiffness", s.rotationalStiffness},
                          {"meaning", s.meaning}});
    return {{"id", c.id},          {"name", c.name},     {"a", c.a},
            {"b", c.b},            {"pointA", vec(c.pointA)}, {"pointB", vec(c.pointB)},
            {"restLength", c.restLength}, {"states", states}, {"mechanism", c.mechanism}};
}

Connection readConnection(const json& j)
{
    Connection c;
    c.id = j.at("id").get<std::string>();
    c.name = j.value("name", "");
    c.a = j.at("a").get<std::string>();
    c.b = j.at("b").get<std::string>();
    c.pointA = readVec(j.value("pointA", json()));
    c.pointB = readVec(j.value("pointB", json()));
    c.restLength = j.value("restLength", 0.0);
    const json states = j.value("states", json::array());
    for (const json& s : states) {
        ConnectionState st;
        st.name = s.at("name").get<std::string>();
        st.engagement = readEnum(s, "engagement", engagementFromString, Engagement::Disconnected);
        st.stiffness = s.value("stiffness", 0.0);
        st.damping = s.value("damping", 0.0);
        st.rotationalStiffness = s.value("rotationalStiffness", 0.0);
        st.meaning = s.value("meaning", "");
        c.states.push_back(std::move(st));
    }
    c.mechanism = j.value("mechanism", "");
    return c;
}

json mechanismJson(const Mechanism& m)
{
    return {{"id", m.id}, {"name", m.name}, {"kind", toString(m.kind)}, {"actuatorModel", m.actuatorModel},
            {"parameters", m.parameters}, {"description", m.description}};
}

Mechanism readMechanism(const json& j)
{
    Mechanism m;
    m.id = j.at("id").get<std::string>();
    m.name = j.value("name", "");
    m.kind = readEnum(j, "kind", mechanismKindFromString, MechanismKind::Manual);
    m.actuatorModel = j.value("actuatorModel", "");
    m.parameters = j.value("parameters", json::object());
    m.description = j.value("description", "");
    return m;
}

json sensorJson(const Sensor& s)
{
    return {{"id", s.id}, {"name", s.name}, {"quantity", s.quantity}, {"target", s.target}, {"unit", s.unit}, {"noise", s.noise}};
}

Sensor readSensor(const json& j)
{
    Sensor s;
    s.id = j.at("id").get<std::string>();
    s.name = j.value("name", "");
    s.quantity = j.value("quantity", "");
    s.target = j.value("target", "");
    s.unit = j.value("unit", "");
    s.noise = j.value("noise", 0.0);
    return s;
}

json constraintJson(const GeometricConstraint& c)
{
    return {{"id", c.id},         {"name", c.name},           {"kind", toString(c.kind)}, {"a", c.a},
            {"b", c.b},           {"pointA", vec(c.pointA)},  {"pointB", vec(c.pointB)},  {"axisA", vec(c.axisA)},
            {"axisB", vec(c.axisB)}, {"value", c.value},      {"meaning", c.meaning}};
}

GeometricConstraint readConstraint(const json& j)
{
    GeometricConstraint c;
    c.id = j.at("id").get<std::string>();
    c.name = j.value("name", "");
    c.kind = readEnum(j, "kind", constraintKindFromString, ConstraintKind::Coincident);
    c.a = j.at("a").get<std::string>();
    c.b = j.at("b").get<std::string>();
    c.pointA = readVec(j.value("pointA", json()));
    c.pointB = readVec(j.value("pointB", json()));
    c.axisA = readVec(j.value("axisA", json()), Vec3::UnitX());
    c.axisB = readVec(j.value("axisB", json()), Vec3::UnitX());
    c.value = j.value("value", 0.0);
    c.meaning = j.value("meaning", "");
    return c;
}

ConfigurationState readState(const json& j)
{
    ConfigurationState s;
    if (j.is_null())
        return s;
    const json joints = j.value("joints", json::object());
    for (const auto& [id, q] : joints.items())
        s.joints[id] = q.get<double>();
    const json connections = j.value("connections", json::object());
    for (const auto& [id, name] : connections.items())
        s.connections[id] = name.get<std::string>();
    const json materials = j.value("materialStates", json::object());
    for (const auto& [id, name] : materials.items())
        s.materialStates[id] = name.get<std::string>();
    const json stowed = j.value("stowed", json::array());
    for (const json& id : stowed)
        s.stowed.insert(id.get<std::string>());
    return s;
}

}  // namespace

json toJson(const Component& c) { return componentJson(c); }
json toJson(const Joint& j) { return jointJson(j); }
json toJson(const Connection& c) { return connectionJson(c); }
json toJson(const Mechanism& m) { return mechanismJson(m); }
json toJson(const GeometricConstraint& c) { return constraintJson(c); }

namespace {

template <typename T, typename F>
Result<T> readItem(const json& document, F read, const char* what)
{
    try {
        if (!document.is_object())
            return Result<T>::failure(std::string("a ") + what + " is an object");
        return read(document);
    } catch (const std::exception& e) {
        return Result<T>::failure(std::string("unreadable ") + what + ": " + e.what());
    }
}

}  // namespace

Result<Component> componentFromJson(const json& d) { return readItem<Component>(d, readComponent, "component"); }
Result<Joint> jointFromJson(const json& d) { return readItem<Joint>(d, readJoint, "joint"); }
Result<Connection> connectionFromJson(const json& d) { return readItem<Connection>(d, readConnection, "connection"); }
Result<Mechanism> mechanismFromJson(const json& d) { return readItem<Mechanism>(d, readMechanism, "mechanism"); }
Result<Sensor> sensorFromJson(const json& d) { return readItem<Sensor>(d, readSensor, "sensor"); }
Result<GeometricConstraint> constraintFromJson(const json& d) { return readItem<GeometricConstraint>(d, readConstraint, "constraint"); }

json toJson(const ConfigurationState& state)
{
    return {{"joints", state.joints}, {"connections", state.connections}, {"materialStates", state.materialStates}, {"stowed", state.stowed}};
}

Result<ConfigurationState> stateFromJson(const json& document)
{
    try {
        if (!document.is_object())
            return Result<ConfigurationState>::failure("a configuration state is an object");
        return readState(document);
    } catch (const std::exception& e) {
        return Result<ConfigurationState>::failure(std::string("unreadable configuration state: ") + e.what());
    }
}

json toJson(const Structure& s)
{
    json components = json::array(), joints = json::array(), connections = json::array(), mechanisms = json::array(),
         sensors = json::array(), configurations = json::array(), transitions = json::array(), history = json::array(),
         constraints = json::array(), allowances = json::array();
    for (const GeometricConstraint& c : s.constraints)
        constraints.push_back(constraintJson(c));
    for (const ContactAllowance& a : s.allowances)
        allowances.push_back({{"a", a.a}, {"b", a.b}, {"reason", a.reason}});
    for (const Component& c : s.components)
        components.push_back(componentJson(c));
    for (const Joint& j : s.joints)
        joints.push_back(jointJson(j));
    for (const Connection& c : s.connections)
        connections.push_back(connectionJson(c));
    for (const Mechanism& m : s.mechanisms)
        mechanisms.push_back(mechanismJson(m));
    for (const Sensor& x : s.sensors)
        sensors.push_back(sensorJson(x));
    for (const Configuration& c : s.configurations)
        configurations.push_back({{"id", c.id}, {"name", c.name}, {"intent", c.intent}, {"state", toJson(c.state)},
                                  {"structureRevision", c.structureRevision}});
    for (const TransitionRecord& t : s.transitions)
        transitions.push_back({{"from", t.from}, {"to", t.to}, {"fidelity", toString(t.fidelity)}, {"cause", t.cause},
                               {"structureRevision", t.structureRevision}, {"details", t.details}});
    for (const RevisionRecord& r : s.history)
        history.push_back({{"revision", r.revision}, {"operation", r.operation}, {"items", r.items}});
    return {{"format", kFormat},
            {"schemaVersion", kSchemaVersion},
            {"id", s.id},
            {"name", s.name},
            {"description", s.description},
            {"revision", s.revision},
            {"components", components},
            {"joints", joints},
            {"connections", connections},
            {"mechanisms", mechanisms},
            {"sensors", sensors},
            {"constraints", constraints},
            {"allowances", allowances},
            {"envelope", s.envelope ? json{{"lower", vec(s.envelope->lower)}, {"upper", vec(s.envelope->upper)}} : json()},
            {"configurations", configurations},
            {"current", toJson(s.current)},
            {"currentConfiguration", s.currentConfiguration},
            {"transitions", transitions},
            {"history", history},
            {"retiredIds", s.retiredIds}};
}

Result<Structure> structureFromJson(const json& document)
{
    using R = Result<Structure>;
    if (!document.is_object() || document.value("format", "") != kFormat)
        return R::failure(std::string("not a programmable structure (format ") + kFormat + " expected)");
    // The schema history of the document, through the project's migration mechanism, one step
    // per version: 1 -> 2 adds the geometric constraints, the contact allowances and the
    // envelope (none in a version-1 structure) and the connections' rest lengths (0: the
    // attachment points together, as version 1 read them).
    static const MigrationSteps steps{{1, [](json& d) {
                                           d["constraints"] = json::array();
                                           d["allowances"] = json::array();
                                           d["envelope"] = nullptr;
                                           if (d.contains("connections") && d["connections"].is_array())
                                               for (json& c : d["connections"])
                                                   c["restLength"] = 0.0;
                                           return Status::success();
                                       }},
                                      // 2 -> 3: joint friction and damping (none in a version-2 structure).
                                      {2, [](json& d) {
                                           if (d.contains("joints") && d["joints"].is_array())
                                               for (json& j : d["joints"]) {
                                                   j["friction"] = 0.0;
                                                   j["damping"] = 0.0;
                                               }
                                           return Status::success();
                                       }},
                                      // 3 -> 4: parameters may be driven by a joint (none in a version-3 structure).
                                      {3, [](json&) { return Status::success(); }}};
    json migrated = document;
    std::vector<std::string> notes;
    if (Status st = migrateDocument(migrated, steps, kSchemaVersion, notes); !st)
        return R::failure("programmable structure: " + st.message());
    const json& doc = migrated;
    Structure s;
    try {
        s.id = doc.at("id").get<std::string>();
        s.name = doc.value("name", "");
        s.description = doc.value("description", "");
        s.revision = doc.value("revision", 0);
        for (const json& c : doc.value("components", json::array()))
            s.components.push_back(readComponent(c));
        for (const json& j : doc.value("joints", json::array()))
            s.joints.push_back(readJoint(j));
        for (const json& c : doc.value("connections", json::array()))
            s.connections.push_back(readConnection(c));
        for (const json& m : doc.value("mechanisms", json::array()))
            s.mechanisms.push_back(readMechanism(m));
        for (const json& x : doc.value("sensors", json::array()))
            s.sensors.push_back(readSensor(x));
        for (const json& c : doc.value("constraints", json::array()))
            s.constraints.push_back(readConstraint(c));
        for (const json& a : doc.value("allowances", json::array()))
            s.allowances.push_back({a.at("a").get<std::string>(), a.at("b").get<std::string>(), a.value("reason", "")});
        if (const json envelope = doc.value("envelope", json()); !envelope.is_null())
            s.envelope = Envelope{readVec(envelope.at("lower")), readVec(envelope.at("upper"))};
        for (const json& c : doc.value("configurations", json::array()))
            s.configurations.push_back({c.at("id").get<std::string>(), c.value("name", ""), c.value("intent", ""),
                                        readState(c.value("state", json())), c.value("structureRevision", 0)});
        s.current = readState(doc.value("current", json()));
        s.currentConfiguration = doc.value("currentConfiguration", "");
        for (const json& t : doc.value("transitions", json::array())) {
            TransitionRecord r;
            r.from = t.value("from", "");
            r.to = t.value("to", "");
            r.fidelity = readEnum(t, "fidelity", transitionFidelityFromString, TransitionFidelity::Idealized);
            r.cause = t.value("cause", "");
            r.structureRevision = t.value("structureRevision", 0);
            r.details = t.value("details", json::object());
            s.transitions.push_back(std::move(r));
        }
        for (const json& h : doc.value("history", json::array()))
            s.history.push_back({h.value("revision", 0), h.value("operation", ""), h.value("items", std::vector<std::string>{})});
        for (const json& id : doc.value("retiredIds", json::array()))
            s.retiredIds.insert(id.get<std::string>());
    } catch (const std::exception& e) {
        return R::failure(std::string("unreadable programmable structure: ") + e.what());
    }
    if (const ValidationReport report = validateDesign(s); !report.valid())
        return R::failure("invalid programmable structure " + s.id + ": " + report.summary());
    return s;
}

Result<std::vector<Structure>> structuresOf(const Project& project)
{
    using R = Result<std::vector<Structure>>;
    std::vector<Structure> out;
    if (!project.extensions.is_object() || !project.extensions.contains(kExtensionKey))
        return out;
    const json& ext = project.extensions.at(kExtensionKey);
    if (!ext.is_object() || ext.value("format", "") != kProjectFormat)
        return R::failure(std::string("the project's ") + kExtensionKey + " data is not " + kProjectFormat);
    if (ext.value("version", 0) > kProjectVersion)
        return R::failure("the project's programmable structures are of a newer version than this build reads");
    const json structures = ext.value("structures", json::array());
    for (const json& doc : structures) {
        auto s = structureFromJson(doc);
        if (!s)
            return R::failure(s.message());
        out.push_back(s.take());
    }
    return out;
}

Status storeStructure(Project& project, const Structure& structure)
{
    if (const ValidationReport report = validateDesign(structure); !report.valid())
        return Status::failure("store refused: " + report.summary());
    auto existing = structuresOf(project);
    if (!existing)
        return Status::failure(existing.message());
    std::vector<Structure> all = existing.take();
    auto it = std::find_if(all.begin(), all.end(), [&](const Structure& s) { return s.id == structure.id; });
    if (it == all.end())
        all.push_back(structure);
    else
        *it = structure;
    json docs = json::array();
    for (const Structure& s : all)
        docs.push_back(toJson(s));
    project.extensions[kExtensionKey] = {{"format", kProjectFormat}, {"version", kProjectVersion}, {"structures", docs}};
    return Status::success();
}

Status removeStructure(Project& project, const std::string& id)
{
    auto existing = structuresOf(project);
    if (!existing)
        return Status::failure(existing.message());
    std::vector<Structure> all = existing.take();
    const auto before = all.size();
    all.erase(std::remove_if(all.begin(), all.end(), [&](const Structure& s) { return s.id == id; }), all.end());
    if (all.size() == before)
        return Status::failure("remove refused: no programmable structure " + id);
    json docs = json::array();
    for (const Structure& s : all)
        docs.push_back(toJson(s));
    project.extensions[kExtensionKey] = {{"format", kProjectFormat}, {"version", kProjectVersion}, {"structures", docs}};
    return Status::success();
}

}  // namespace resonant::programmable
