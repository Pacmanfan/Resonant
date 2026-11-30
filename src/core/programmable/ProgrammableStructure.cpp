#include "programmable/ProgrammableStructure.h"

#include <algorithm>
#include <array>
#include <utility>

namespace resonant::programmable {

namespace {

template <typename T>
const T* findById(const std::vector<T>& items, const std::string& id)
{
    auto it = std::find_if(items.begin(), items.end(), [&](const T& item) { return item.id == id; });
    return it == items.end() ? nullptr : &*it;
}

template <typename E, std::size_t N>
std::optional<E> fromTable(const std::array<std::pair<E, const char*>, N>& table, const std::string& text)
{
    for (const auto& [value, name] : table)
        if (text == name)
            return value;
    return std::nullopt;
}

template <typename E, std::size_t N>
std::string toTable(const std::array<std::pair<E, const char*>, N>& table, E value)
{
    for (const auto& [v, name] : table)
        if (v == value)
            return name;
    return "unknown";
}

const std::array<std::pair<ComponentKind, const char*>, 8> kComponentKinds{{
    {ComponentKind::RigidBody, "rigid-body"}, {ComponentKind::Beam, "beam"},
    {ComponentKind::PointMass, "point-mass"}, {ComponentKind::Resonator, "resonator"},
    {ComponentKind::UnitCell, "unit-cell"}, {ComponentKind::Boundary, "boundary"},
    {ComponentKind::Aperture, "aperture"}, {ComponentKind::Channel, "channel"},
}};
const std::array<std::pair<ShapeKind, const char*>, 5> kShapeKinds{{
    {ShapeKind::None, "none"}, {ShapeKind::Box, "box"}, {ShapeKind::Sphere, "sphere"},
    {ShapeKind::Capsule, "capsule"}, {ShapeKind::Cylinder, "cylinder"},
}};
const std::array<std::pair<JointKind, const char*>, 3> kJointKinds{{
    {JointKind::Fixed, "fixed"}, {JointKind::Revolute, "revolute"}, {JointKind::Prismatic, "prismatic"},
}};
const std::array<std::pair<Engagement, const char*>, 5> kEngagements{{
    {Engagement::Disconnected, "disconnected"}, {Engagement::Contact, "contact"},
    {Engagement::Compliant, "compliant"}, {Engagement::Rigid, "rigid"}, {Engagement::Controlled, "controlled"},
}};
const std::array<std::pair<MechanismKind, const char*>, 3> kMechanismKinds{{
    {MechanismKind::Actuator, "actuator"}, {MechanismKind::Manual, "manual"}, {MechanismKind::Material, "material"},
}};
const std::array<std::pair<TransitionFidelity, const char*>, 4> kFidelities{{
    {TransitionFidelity::Idealized, "idealized"}, {TransitionFidelity::Kinematic, "kinematic"},
    {TransitionFidelity::QuasiStatic, "quasi-static"}, {TransitionFidelity::Dynamic, "dynamic"},
}};

const std::array<std::pair<ConstraintKind, const char*>, 5> kConstraintKinds{{
    {ConstraintKind::Coincident, "coincident"}, {ConstraintKind::Distance, "distance"},
    {ConstraintKind::PointOnLine, "point-on-line"}, {ConstraintKind::Angle, "angle"}, {ConstraintKind::Contact, "contact"},
}};

}  // namespace

const Component* Structure::component(const std::string& itemId) const { return findById(components, itemId); }
const Joint* Structure::joint(const std::string& itemId) const { return findById(joints, itemId); }
const Connection* Structure::connection(const std::string& itemId) const { return findById(connections, itemId); }
const Mechanism* Structure::mechanism(const std::string& itemId) const { return findById(mechanisms, itemId); }
const Configuration* Structure::configuration(const std::string& itemId) const { return findById(configurations, itemId); }
const GeometricConstraint* Structure::constraint(const std::string& itemId) const { return findById(constraints, itemId); }

const Joint* Structure::parentJoint(const std::string& componentId) const
{
    auto it = std::find_if(joints.begin(), joints.end(), [&](const Joint& j) { return j.child == componentId; });
    return it == joints.end() ? nullptr : &*it;
}

bool Structure::usesId(const std::string& itemId) const
{
    return component(itemId) || joint(itemId) || connection(itemId) || mechanism(itemId) || configuration(itemId)
           || constraint(itemId) || std::any_of(sensors.begin(), sensors.end(), [&](const Sensor& x) { return x.id == itemId; });
}

double parameterValue(const Component& c, const std::string& key, const ConfigurationState& state, double fallback)
{
    auto it = c.parameters.find(key);
    if (it == c.parameters.end())
        return fallback;
    const Parameter& p = it->second;
    if (p.joint.empty())
        return p.value;
    auto q = state.joints.find(p.joint);
    return p.value + p.gain * (q == state.joints.end() ? 0.0 : q->second);
}

std::string toString(ComponentKind kind) { return toTable(kComponentKinds, kind); }
std::string toString(ShapeKind kind) { return toTable(kShapeKinds, kind); }
std::string toString(JointKind kind) { return toTable(kJointKinds, kind); }
std::string toString(Engagement engagement) { return toTable(kEngagements, engagement); }
std::string toString(MechanismKind kind) { return toTable(kMechanismKinds, kind); }
std::string toString(TransitionFidelity fidelity) { return toTable(kFidelities, fidelity); }
std::string toString(ConstraintKind kind) { return toTable(kConstraintKinds, kind); }
std::optional<ComponentKind> componentKindFromString(const std::string& text) { return fromTable(kComponentKinds, text); }
std::optional<ShapeKind> shapeKindFromString(const std::string& text) { return fromTable(kShapeKinds, text); }
std::optional<JointKind> jointKindFromString(const std::string& text) { return fromTable(kJointKinds, text); }
std::optional<Engagement> engagementFromString(const std::string& text) { return fromTable(kEngagements, text); }
std::optional<MechanismKind> mechanismKindFromString(const std::string& text) { return fromTable(kMechanismKinds, text); }
std::optional<TransitionFidelity> transitionFidelityFromString(const std::string& text) { return fromTable(kFidelities, text); }
std::optional<ConstraintKind> constraintKindFromString(const std::string& text) { return fromTable(kConstraintKinds, text); }

}  // namespace resonant::programmable
