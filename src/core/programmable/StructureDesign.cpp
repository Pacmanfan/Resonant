#include "programmable/StructureDesign.h"

#include "programmable/Configurations.h"

#include "foundation/Dimensions.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <map>
#include <set>
#include <sstream>

namespace resonant::programmable {

namespace {

bool finite(const Vec3& v) { return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z()); }

bool rigid(const Transform& t) { return finite(t.position) && finite(t.rotation) && t.scale == Vec3::Ones(); }

std::string number(double value)
{
    std::ostringstream out;
    out << value;
    return out.str();
}

bool withinLimits(double q, double lower, double upper)
{
    const double slack = 1e-12 * std::max({1.0, std::abs(lower), std::abs(upper)});
    return q >= lower - slack && q <= upper + slack;
}

const char* jointUnit(const Joint& joint) { return joint.kind == JointKind::Revolute ? "rad" : "m"; }

double defaultCoordinate(const Joint& joint) { return std::clamp(0.0, joint.lower, joint.upper); }

bool hasId(const Structure& s, const std::string& id) { return s.usesId(id); }

std::string generatedId(const Structure& s, const std::string& prefix)
{
    for (int n = 1;; ++n) {
        std::string id = prefix + "-" + std::to_string(n);
        if (!hasId(s, id) && !s.retiredIds.count(id))
            return id;
    }
}

// Validates the candidate, then makes it the structure's next revision.
Status commit(Structure& structure, Structure candidate, const std::string& operation, std::vector<std::string> items)
{
    const ValidationReport report = validateDesign(candidate);
    if (!report.valid())
        return Status::failure(operation + " refused: " + report.summary());
    candidate.revision = structure.revision + 1;
    candidate.history.push_back({candidate.revision, operation, std::move(items)});
    structure = std::move(candidate);
    return Status::success();
}

// Puts the current state of every item whose value no longer fits the design at its
// default; returns the items it reset (for the history).
std::vector<std::string> fitCurrentState(Structure& s)
{
    std::vector<std::string> reset;
    for (const Joint& joint : s.joints) {
        if (joint.kind == JointKind::Fixed) {
            if (s.current.joints.erase(joint.id))
                reset.push_back(joint.id);
            continue;
        }
        auto it = s.current.joints.find(joint.id);
        if (it == s.current.joints.end() || !std::isfinite(it->second) || !withinLimits(it->second, joint.lower, joint.upper)) {
            s.current.joints[joint.id] = defaultCoordinate(joint);
            reset.push_back(joint.id);
        }
    }
    for (auto it = s.current.joints.begin(); it != s.current.joints.end();)
        if (!s.joint(it->first)) {
            reset.push_back(it->first);
            it = s.current.joints.erase(it);
        } else {
            ++it;
        }
    for (const Connection& c : s.connections) {
        if (c.states.size() <= 1) {
            if (s.current.connections.erase(c.id))
                reset.push_back(c.id);
            continue;
        }
        auto it = s.current.connections.find(c.id);
        const bool known = it != s.current.connections.end()
                           && std::any_of(c.states.begin(), c.states.end(), [&](const ConnectionState& st) { return st.name == it->second; });
        if (!known) {
            s.current.connections[c.id] = c.states.front().name;
            reset.push_back(c.id);
        }
    }
    for (auto it = s.current.connections.begin(); it != s.current.connections.end();)
        if (!s.connection(it->first)) {
            reset.push_back(it->first);
            it = s.current.connections.erase(it);
        } else {
            ++it;
        }
    for (const Component& c : s.components) {
        if (c.materialStates.empty()) {
            if (s.current.materialStates.erase(c.id))
                reset.push_back(c.id);
        } else {
            auto it = s.current.materialStates.find(c.id);
            const bool known = it != s.current.materialStates.end()
                               && std::any_of(c.materialStates.begin(), c.materialStates.end(),
                                              [&](const MaterialState& m) { return m.name == it->second; });
            if (!known) {
                s.current.materialStates[c.id] = c.materialStates.front().name;
                reset.push_back(c.id);
            }
        }
        if (c.stowMechanism.empty() && s.current.stowed.erase(c.id))
            reset.push_back(c.id);
    }
    for (auto it = s.current.materialStates.begin(); it != s.current.materialStates.end();)
        if (!s.component(it->first)) {
            reset.push_back(it->first);
            it = s.current.materialStates.erase(it);
        } else {
            ++it;
        }
    for (auto it = s.current.stowed.begin(); it != s.current.stowed.end();)
        if (!s.component(*it)) {
            reset.push_back(*it);
            it = s.current.stowed.erase(it);
        } else {
            ++it;
        }
    return reset;
}

Status commitFitted(Structure& structure, Structure candidate, const std::string& operation, const std::string& item)
{
    std::vector<std::string> items{item};
    for (const std::string& reset : fitCurrentState(candidate))
        if (reset != item)
            items.push_back("current state of " + reset + " set to its default");
    if (!candidate.currentConfiguration.empty()
        && matchingConfiguration(candidate, candidate.current) != std::optional<std::string>(candidate.currentConfiguration))
        candidate.currentConfiguration.clear();
    return commit(structure, std::move(candidate), operation, std::move(items));
}

template <typename T>
T* findMutable(std::vector<T>& items, const std::string& id)
{
    auto it = std::find_if(items.begin(), items.end(), [&](const T& x) { return x.id == id; });
    return it == items.end() ? nullptr : &*it;
}

}  // namespace

std::string ValidationReport::summary() const
{
    std::string text;
    for (const Issue& issue : errors) {
        if (!text.empty())
            text += "; ";
        text += issue.item.empty() ? issue.message : issue.item + ": " + issue.message;
    }
    return text;
}

ValidationReport validateDesign(const Structure& s)
{
    ValidationReport r;
    auto error = [&](const std::string& item, const std::string& message) { r.errors.push_back({item, message}); };

    std::set<std::string> ids;
    auto identity = [&](const std::string& id, const std::string& what) {
        if (id.empty())
            error("", what + " without an id");
        else if (id == kGround)
            error(id, "\"ground\" is the world frame, not an id");
        else if (s.retiredIds.count(id))
            error(id, "the id was retired (the ids of removed items are never reused)");
        else if (!ids.insert(id).second)
            error(id, "duplicate id");
    };
    if (s.id.empty())
        error("", "the structure has no id");
    for (const Component& c : s.components)
        identity(c.id, "a component");
    for (const Joint& j : s.joints)
        identity(j.id, "a joint");
    for (const Connection& c : s.connections)
        identity(c.id, "a connection");
    for (const Mechanism& m : s.mechanisms)
        identity(m.id, "a mechanism");
    for (const Sensor& x : s.sensors)
        identity(x.id, "a sensor");
    for (const Configuration& c : s.configurations)
        identity(c.id, "a configuration");
    for (const GeometricConstraint& c : s.constraints)
        identity(c.id, "a constraint");

    auto isEnd = [&](const std::string& id) { return id == kGround || s.component(id) != nullptr; };
    auto mechanismExists = [&](const std::string& item, const std::string& id) {
        if (!id.empty() && !s.mechanism(id))
            error(item, "refers to an unknown mechanism " + id);
    };

    for (const Component& c : s.components) {
        if (!rigid(c.frame))
            error(c.id, "a component frame is rigid: finite position and rotation, scale 1");
        if (!std::isfinite(c.mass.mass) || c.mass.mass < 0)
            error(c.id, "the mass must be finite and not negative");
        if (!finite(c.mass.centre) || !c.mass.inertia.allFinite()
            || (c.mass.inertia - c.mass.inertia.transpose()).norm() > 1e-12 * std::max(1.0, c.mass.inertia.norm()))
            error(c.id, "the centre of mass and the inertia tensor must be finite, the tensor symmetric");
        const Shape& sh = c.shape;
        switch (sh.kind) {
        case ShapeKind::None: break;
        case ShapeKind::Box:
            if (!(sh.halfExtents.minCoeff() > 0) || !finite(sh.halfExtents))
                error(c.id, "a box needs three positive half extents");
            break;
        case ShapeKind::Sphere:
            if (!(sh.radius > 0) || !std::isfinite(sh.radius))
                error(c.id, "a sphere needs a positive radius");
            break;
        case ShapeKind::Capsule:
        case ShapeKind::Cylinder:
            if (!(sh.radius > 0) || !std::isfinite(sh.radius) || !(sh.length > 0) || !std::isfinite(sh.length))
                error(c.id, "a capsule or cylinder needs a positive radius and length");
            break;
        }
        for (const auto& [key, p] : c.parameters) {
            if (!std::isfinite(p.value))
                error(c.id, "parameter " + key + " is not finite");
            if (p.unit.empty())
                error(c.id, "parameter " + key + " states no unit (\"1\" when dimensionless)");
            else if (!parseUnit(p.unit).ok())
                error(c.id, "parameter " + key + " has the unit \"" + p.unit + "\", which does not parse");
            if (!p.joint.empty()) {
                const Joint* j = s.joint(p.joint);
                if (!j || j->kind == JointKind::Fixed)
                    error(c.id, "parameter " + key + " is driven by " + p.joint + ", which is not a movable joint");
                if (!std::isfinite(p.gain))
                    error(c.id, "parameter " + key + " has a gain that is not finite");
            } else if (p.gain != 0.0) {
                error(c.id, "parameter " + key + " has a gain but no joint that drives it");
            }
        }
        const std::string& src = c.material.source;
        if (!(src.empty() || src == "library" || src == "architecture" || src == "metastructure"))
            error(c.id, "the material source \"" + src + "\" is not library, architecture or metastructure");
        if (!src.empty() && c.material.reference.empty())
            error(c.id, "a material assignment names what it refers to");
        std::set<std::string> names;
        for (const MaterialState& m : c.materialStates) {
            if (m.name.empty() || !names.insert(m.name).second)
                error(c.id, "material states need distinct, non-empty names");
            if (m.mechanism.empty())
                error(c.id, "material state " + m.name + " names no mechanism that puts the material in it");
            mechanismExists(c.id, m.mechanism);
        }
        mechanismExists(c.id, c.stowMechanism);
    }

    std::map<std::string, int> parents;
    for (const Joint& j : s.joints) {
        if (!s.component(j.child))
            error(j.id, "moves an unknown component " + j.child);
        if (!isEnd(j.parent))
            error(j.id, "is attached to an unknown parent " + j.parent);
        if (j.parent == j.child)
            error(j.id, "joins a component to itself");
        if (++parents[j.child] == 2)
            error(j.child, "is moved by more than one joint (a closed loop is a constraint, not a second parent)");
        if (!rigid(j.anchor))
            error(j.id, "the anchor frame is rigid: finite position and rotation, scale 1");
        if (j.kind == JointKind::Fixed) {
            if (!j.mechanism.empty())
                error(j.id, "a fixed joint has nothing a mechanism could drive");
        } else {
            if (!finite(j.axis) || !(j.axis.norm() > 1e-12))
                error(j.id, "a moving joint needs a non-zero axis");
            if (!std::isfinite(j.lower) || !std::isfinite(j.upper) || !(j.lower <= j.upper))
                error(j.id, "the limits must be finite with lower <= upper");
            if (!std::isfinite(j.friction) || j.friction < 0 || !std::isfinite(j.damping) || j.damping < 0)
                error(j.id, "friction and damping are finite and not negative");
        }
        mechanismExists(j.id, j.mechanism);
        if (const Mechanism* m = j.mechanism.empty() ? nullptr : s.mechanism(j.mechanism); m && m->kind == MechanismKind::Material)
            error(j.id, "a material mechanism changes material states; it does not move a joint");
    }
    // The joint tree: following parents from any component reaches the ground.
    for (const Component& c : s.components) {
        std::string at = c.id;
        std::size_t steps = 0;
        while (at != kGround && steps <= s.joints.size()) {
            const Joint* j = s.parentJoint(at);
            if (!j)
                break;
            at = j->parent;
            ++steps;
        }
        if (steps > s.joints.size()) {
            error(c.id, "its chain of joints is a cycle and never reaches the ground");
            break;
        }
    }

    for (const Connection& c : s.connections) {
        if (!isEnd(c.a) || !isEnd(c.b))
            error(c.id, "joins an unknown component");
        if (c.a == c.b)
            error(c.id, "joins a component to itself");
        if (!finite(c.pointA) || !finite(c.pointB))
            error(c.id, "the attachment points must be finite");
        if (!std::isfinite(c.restLength) || c.restLength < 0)
            error(c.id, "the rest length is finite and not negative");
        if (c.states.empty())
            error(c.id, "a connection has at least one state");
        if (c.states.size() > 1 && c.mechanism.empty())
            error(c.id, "a switchable connection names the mechanism that switches it");
        mechanismExists(c.id, c.mechanism);
        const Mechanism* m = c.mechanism.empty() ? nullptr : s.mechanism(c.mechanism);
        std::set<std::string> names;
        for (const ConnectionState& st : c.states) {
            if (st.name.empty() || !names.insert(st.name).second)
                error(c.id, "connection states need distinct, non-empty names");
            if (!(st.stiffness >= 0) || !(st.damping >= 0) || !(st.rotationalStiffness >= 0) || !std::isfinite(st.stiffness)
                || !std::isfinite(st.damping) || !std::isfinite(st.rotationalStiffness))
                error(c.id, "state " + st.name + ": stiffness and damping are finite and not negative");
            switch (st.engagement) {
            case Engagement::Disconnected:
            case Engagement::Rigid:
                if (st.stiffness != 0 || st.damping != 0 || st.rotationalStiffness != 0)
                    error(c.id, "state " + st.name + ": a " + toString(st.engagement)
                                    + " state has no stiffness or damping (the engagement is its meaning)");
                break;
            case Engagement::Compliant:  // a spring, a dashpot or both
                if (!(st.stiffness > 0 || st.rotationalStiffness > 0 || st.damping > 0))
                    error(c.id, "state " + st.name + ": a compliant state needs a stiffness or a damping");
                break;
            case Engagement::Contact: break;  // stiffness 0: a rigid unilateral contact
            case Engagement::Controlled:
                if (!m || m->kind != MechanismKind::Actuator)
                    error(c.id, "state " + st.name + ": a controlled state needs an actuator mechanism");
                break;
            }
        }
    }

    for (const GeometricConstraint& c : s.constraints) {
        if (!isEnd(c.a) || !isEnd(c.b))
            error(c.id, "constrains an unknown component");
        if (c.a == c.b)
            error(c.id, "constrains a component to itself");
        if (!finite(c.pointA) || !finite(c.pointB) || !finite(c.axisA) || !finite(c.axisB) || !std::isfinite(c.value))
            error(c.id, "points, axes and value must be finite");
        if ((c.kind == ConstraintKind::Angle && !(c.axisA.norm() > 1e-12)) ||
            ((c.kind == ConstraintKind::Angle || c.kind == ConstraintKind::PointOnLine || c.kind == ConstraintKind::Contact)
             && !(c.axisB.norm() > 1e-12)))
            error(c.id, "the constraint needs non-zero axes");
        if (c.kind == ConstraintKind::Distance && !(c.value > 0))
            error(c.id, "a distance constraint needs a positive distance (two points together are a coincidence)");
        if (c.kind == ConstraintKind::Angle && !(c.value >= 0 && c.value <= std::numbers::pi))
            error(c.id, "an angle constraint's angle is between 0 and pi");
    }
    for (const ContactAllowance& a : s.allowances) {
        if (!s.component(a.a) || !s.component(a.b) || a.a == a.b)
            error(a.a + "|" + a.b, "a contact allowance joins two different components of the design");
    }
    if (s.envelope && (!finite(s.envelope->lower) || !finite(s.envelope->upper)
                       || !(s.envelope->lower.array() < s.envelope->upper.array()).all()))
        error("envelope", "the envelope needs finite bounds with lower < upper on every axis");

    for (const Mechanism& m : s.mechanisms) {
        if (m.kind == MechanismKind::Actuator && m.actuatorModel.empty())
            error(m.id, "an actuator mechanism names its actuator model");
        if (m.kind != MechanismKind::Actuator && !m.actuatorModel.empty())
            error(m.id, "only an actuator mechanism names an actuator model");
        if (!m.parameters.is_object())
            error(m.id, "the parameters are an object");
    }

    for (const Sensor& x : s.sensors) {
        if (x.quantity.empty())
            error(x.id, "a sensor states the quantity it measures");
        if (!s.component(x.target) && !s.joint(x.target) && !s.connection(x.target))
            error(x.id, "observes an unknown item " + x.target);
        if (!x.unit.empty() && !parseUnit(x.unit).ok())
            error(x.id, "the unit \"" + x.unit + "\" does not parse");
        if (!(x.noise >= 0) || !std::isfinite(x.noise))
            error(x.id, "the noise is finite and not negative");
    }

    if (r.valid()) {
        for (const Issue& issue : validateState(s, s.current).errors)
            error("current", (issue.item.empty() ? "" : issue.item + ": ") + issue.message);
        if (!s.currentConfiguration.empty() && !s.configuration(s.currentConfiguration))
            error("current", "refers to an unknown configuration " + s.currentConfiguration);
    }
    return r;
}

ValidationReport validateState(const Structure& s, const ConfigurationState& state)
{
    ValidationReport r;
    auto error = [&](const std::string& item, const std::string& message) { r.errors.push_back({item, message}); };
    for (const Joint& j : s.joints) {
        if (j.kind == JointKind::Fixed)
            continue;
        auto it = state.joints.find(j.id);
        if (it == state.joints.end())
            error(j.id, "has no coordinate");
        else if (!std::isfinite(it->second))
            error(j.id, "the coordinate is not finite");
        else if (!withinLimits(it->second, j.lower, j.upper))
            error(j.id, "q = " + number(it->second) + " " + jointUnit(j) + " is outside its limits [" + number(j.lower) + ", "
                            + number(j.upper) + "]");
    }
    for (const auto& [id, q] : state.joints) {
        const Joint* j = s.joint(id);
        if (!j || j->kind == JointKind::Fixed)
            error(id, "is not a movable joint of the design");
    }
    for (const Connection& c : s.connections) {
        auto it = state.connections.find(c.id);
        if (it == state.connections.end()) {
            if (c.states.size() > 1)
                error(c.id, "has no state");
            continue;
        }
        if (std::none_of(c.states.begin(), c.states.end(), [&](const ConnectionState& st) { return st.name == it->second; }))
            error(c.id, "has no state \"" + it->second + "\"");
    }
    for (const auto& [id, name] : state.connections)
        if (!s.connection(id))
            error(id, "is not a connection of the design");
    for (const Component& c : s.components) {
        if (c.materialStates.empty())
            continue;
        auto it = state.materialStates.find(c.id);
        if (it == state.materialStates.end())
            error(c.id, "has no material state");
        else if (std::none_of(c.materialStates.begin(), c.materialStates.end(), [&](const MaterialState& m) { return m.name == it->second; }))
            error(c.id, "has no material state \"" + it->second + "\"");
    }
    for (const auto& [id, name] : state.materialStates) {
        const Component* c = s.component(id);
        if (!c || c->materialStates.empty())
            error(id, "is not a component with material states");
    }
    for (const std::string& id : state.stowed) {
        const Component* c = s.component(id);
        if (!c)
            error(id, "is not a component of the design");
        else if (c->stowMechanism.empty())
            error(id, "has no mechanism that could take it out of service");
    }
    return r;
}

std::vector<Issue> staleConfigurations(const Structure& s)
{
    std::vector<Issue> stale;
    for (const Configuration& c : s.configurations) {
        const ValidationReport report = validateState(s, c.state);
        if (!report.valid())
            stale.push_back({c.id, "saved for revision " + std::to_string(c.structureRevision) + ", does not fit revision "
                                       + std::to_string(s.revision) + ": " + report.summary()});
    }
    return stale;
}

ConfigurationState defaultState(const Structure& s)
{
    ConfigurationState state;
    for (const Joint& j : s.joints)
        if (j.kind != JointKind::Fixed)
            state.joints[j.id] = defaultCoordinate(j);
    for (const Connection& c : s.connections)
        if (c.states.size() > 1)
            state.connections[c.id] = c.states.front().name;
    for (const Component& c : s.components)
        if (!c.materialStates.empty())
            state.materialStates[c.id] = c.materialStates.front().name;
    return state;
}

Structure makeStructure(std::string id, std::string name)
{
    Structure s;
    s.id = std::move(id);
    s.name = std::move(name);
    return s;
}

Result<std::string> addComponent(Structure& structure, Component component)
{
    if (component.id.empty())
        component.id = generatedId(structure, "component");
    if (hasId(structure, component.id) || structure.retiredIds.count(component.id))
        return Result<std::string>::failure("add component refused: " + component.id + ": the id is in use or retired");
    component.createdIn = structure.revision + 1;
    Structure candidate = structure;
    const std::string id = component.id;
    candidate.components.push_back(std::move(component));
    if (Status st = commitFitted(structure, std::move(candidate), "add component", id); !st)
        return Result<std::string>::failure(st.message());
    return id;
}

Status replaceComponent(Structure& structure, const Component& component)
{
    Structure candidate = structure;
    Component* existing = findMutable(candidate.components, component.id);
    if (!existing)
        return Status::failure("replace component refused: " + component.id + " is not a component of the design");
    const int createdIn = existing->createdIn;
    *existing = component;
    existing->createdIn = createdIn;
    return commitFitted(structure, std::move(candidate), "replace component", component.id);
}

Result<std::string> addJoint(Structure& structure, Joint joint)
{
    if (joint.id.empty())
        joint.id = generatedId(structure, "joint");
    if (hasId(structure, joint.id) || structure.retiredIds.count(joint.id))
        return Result<std::string>::failure("add joint refused: " + joint.id + ": the id is in use or retired");
    Structure candidate = structure;
    const std::string id = joint.id;
    candidate.joints.push_back(std::move(joint));
    if (Status st = commitFitted(structure, std::move(candidate), "add joint", id); !st)
        return Result<std::string>::failure(st.message());
    return id;
}

Status replaceJoint(Structure& structure, const Joint& joint)
{
    Structure candidate = structure;
    Joint* existing = findMutable(candidate.joints, joint.id);
    if (!existing)
        return Status::failure("replace joint refused: " + joint.id + " is not a joint of the design");
    *existing = joint;
    return commitFitted(structure, std::move(candidate), "replace joint", joint.id);
}

Result<std::string> addConnection(Structure& structure, Connection connection)
{
    if (connection.id.empty())
        connection.id = generatedId(structure, "connection");
    if (hasId(structure, connection.id) || structure.retiredIds.count(connection.id))
        return Result<std::string>::failure("add connection refused: " + connection.id + ": the id is in use or retired");
    Structure candidate = structure;
    const std::string id = connection.id;
    candidate.connections.push_back(std::move(connection));
    if (Status st = commitFitted(structure, std::move(candidate), "add connection", id); !st)
        return Result<std::string>::failure(st.message());
    return id;
}

Status replaceConnection(Structure& structure, const Connection& connection)
{
    Structure candidate = structure;
    Connection* existing = findMutable(candidate.connections, connection.id);
    if (!existing)
        return Status::failure("replace connection refused: " + connection.id + " is not a connection of the design");
    *existing = connection;
    return commitFitted(structure, std::move(candidate), "replace connection", connection.id);
}

Result<std::string> addMechanism(Structure& structure, Mechanism mechanism)
{
    if (mechanism.id.empty())
        mechanism.id = generatedId(structure, "mechanism");
    if (hasId(structure, mechanism.id) || structure.retiredIds.count(mechanism.id))
        return Result<std::string>::failure("add mechanism refused: " + mechanism.id + ": the id is in use or retired");
    Structure candidate = structure;
    const std::string id = mechanism.id;
    candidate.mechanisms.push_back(std::move(mechanism));
    if (Status st = commit(structure, std::move(candidate), "add mechanism", {id}); !st)
        return Result<std::string>::failure(st.message());
    return id;
}

Result<std::string> addSensor(Structure& structure, Sensor sensor)
{
    if (sensor.id.empty())
        sensor.id = generatedId(structure, "sensor");
    if (hasId(structure, sensor.id) || structure.retiredIds.count(sensor.id))
        return Result<std::string>::failure("add sensor refused: " + sensor.id + ": the id is in use or retired");
    Structure candidate = structure;
    const std::string id = sensor.id;
    candidate.sensors.push_back(std::move(sensor));
    if (Status st = commit(structure, std::move(candidate), "add sensor", {id}); !st)
        return Result<std::string>::failure(st.message());
    return id;
}

Result<std::string> addConstraint(Structure& structure, GeometricConstraint constraint)
{
    if (constraint.id.empty())
        constraint.id = generatedId(structure, "constraint");
    if (hasId(structure, constraint.id) || structure.retiredIds.count(constraint.id))
        return Result<std::string>::failure("add constraint refused: " + constraint.id + ": the id is in use or retired");
    Structure candidate = structure;
    const std::string id = constraint.id;
    candidate.constraints.push_back(std::move(constraint));
    if (Status st = commit(structure, std::move(candidate), "add constraint", {id}); !st)
        return Result<std::string>::failure(st.message());
    return id;
}

Status addAllowance(Structure& structure, const ContactAllowance& allowance)
{
    Structure candidate = structure;
    candidate.allowances.push_back(allowance);
    return commit(structure, std::move(candidate), "allow contact", {allowance.a + "|" + allowance.b});
}

Status setEnvelope(Structure& structure, const std::optional<Envelope>& envelope)
{
    Structure candidate = structure;
    candidate.envelope = envelope;
    return commit(structure, std::move(candidate), envelope ? "set envelope" : "remove envelope", {"envelope"});
}

Status removeItem(Structure& structure, const std::string& id)
{
    std::vector<std::string> users;
    for (const Joint& j : structure.joints)
        if (j.child == id || j.parent == id || j.mechanism == id)
            users.push_back(j.id);
    for (const Connection& c : structure.connections)
        if (c.a == id || c.b == id || c.mechanism == id)
            users.push_back(c.id);
    for (const Component& c : structure.components) {
        if (c.stowMechanism == id)
            users.push_back(c.id);
        for (const MaterialState& m : c.materialStates)
            if (m.mechanism == id)
                users.push_back(c.id + "/" + m.name);
    }
    for (const Sensor& x : structure.sensors)
        if (x.target == id)
            users.push_back(x.id);
    for (const Component& c : structure.components)
        for (const auto& [key, p] : c.parameters)
            if (p.joint == id)
                users.push_back(c.id + "/" + key);
    for (const GeometricConstraint& c : structure.constraints)
        if (c.a == id || c.b == id)
            users.push_back(c.id);
    for (const ContactAllowance& a : structure.allowances)
        if (a.a == id || a.b == id)
            users.push_back("allowance " + a.a + "|" + a.b);
    if (!users.empty()) {
        std::string list;
        for (const std::string& u : users)
            list += (list.empty() ? "" : ", ") + u;
        return Status::failure("remove refused: " + id + " is used by " + list);
    }
    Structure candidate = structure;
    auto drop = [&](auto& items) {
        const auto before = items.size();
        items.erase(std::remove_if(items.begin(), items.end(), [&](const auto& x) { return x.id == id; }), items.end());
        return items.size() != before;
    };
    const bool removed = drop(candidate.components) || drop(candidate.joints) || drop(candidate.connections)
                         || drop(candidate.mechanisms) || drop(candidate.sensors) || drop(candidate.constraints);
    if (!removed)
        return Status::failure("remove refused: " + id + " is not an item of the design (configurations are removed with removeConfiguration)");
    candidate.retiredIds.insert(id);
    return commitFitted(structure, std::move(candidate), "remove", id);
}

}  // namespace resonant::programmable
