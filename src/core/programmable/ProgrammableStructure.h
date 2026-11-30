// Programmable structures (Prompt 35, REQ-CHAT-20261128-133, RES-PGM-001..008, ADR-000258):
// the description of a physical structure whose configuration can be deliberately changed.
//
// A structure is a DESIGN DEFINITION - components with a stable identity, the joints that
// let them move, the connections that join them (each with the states it can be switched
// to and the physical meaning of every state), the mechanisms that drive joints and switch
// connections, and the sensors - together with named CONFIGURATIONS (reproducible physical
// states: joint coordinates, connection states, material states, stowed components) and the
// CURRENT configuration, the state the structure is in now. Design and state are kept
// apart: editing the design bumps the structure revision; changing the state never does.
//
// This module holds no physics. It includes no physics domain and no coupling (the layering
// rule of ADR-000258): the mechanical, acoustic and control analyses read the description
// and apply their own equations in src/core/coupling. Forward kinematics of the joint tree
// is geometry, not physics, and lives here.
#pragma once

#include "foundation/Transform.h"
#include "foundation/Types.h"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace resonant::programmable {

// The fixed world frame. Joints and connections may attach to it; it is not a component.
inline constexpr const char* kGround = "ground";
inline constexpr const char* kFormat = "resonant.programmable-structure";
inline constexpr int kSchemaVersion = 4;  // 2: constraints, allowances, envelope, rest lengths; 3: joint friction; 4: driven parameters

// What a component physically is: the kind tells the analyses which physical model maps it.
enum class ComponentKind {
    RigidBody,   // a body whose deformation is not modelled (a gate plate, a link, a cover)
    Beam,        // an elastic member: section, length and material (structural analyses)
    PointMass,   // a concentrated mass
    Resonator,   // a lumped resonator: an inclusion or a side branch with its own resonance
    UnitCell,    // a cell of a periodic structure (references a metastructure unit cell)
    Boundary,    // a wall, a support or a termination
    Aperture,    // an opening whose size the configuration sets (a variable aperture)
    Channel      // a wave path segment (a duct, a waveguide)
};

// The component's occupied volume in its own frame (centred on the frame origin): what the
// interference checks and the views use. Capsules and cylinders lie along the local x axis.
enum class ShapeKind { None, Box, Sphere, Capsule, Cylinder };

struct Shape {
    ShapeKind kind = ShapeKind::None;
    Vec3 halfExtents = Vec3::Zero();  // box (m)
    double radius = 0.0;              // sphere, capsule, cylinder (m)
    double length = 0.0;              // capsule, cylinder: the axis length (m)
};

struct MassProperties {
    double mass = 0.0;                // kg
    Vec3 centre = Vec3::Zero();       // centre of mass in the component frame (m)
    Mat3 inertia = Mat3::Zero();      // about the centre, in the component axes (kg m^2)
};

// Where a component's material comes from. The material itself is never copied: a
// reference names a library material, a matter architecture or a metastructure unit cell,
// with the revision it was assigned at ("" when the source is not versioned).
struct MaterialAssignment {
    std::string source;     // "library", "architecture", "metastructure", "" (none)
    std::string reference;  // the referenced id
    std::string revision;
    std::string note;
};

// One of the material states a component can be put in (a reversible stiffness change, a
// phase, a locked damper). Each names the mechanism that changes it.
struct MaterialState {
    std::string name;
    MaterialAssignment material;
    std::string mechanism;    // mechanism id
    std::string meaning;      // what physically differs in this state
};

// A physical parameter of a component with its unit (parsed into SI dimensions). A parameter
// may be driven by a joint - a telescoping neck, a sliding gate's open area, an adjustable
// spacing: its value in a state is value + gain * q(joint) (a linear law, stated with the
// parameter; gain in the parameter's unit per the joint's unit).
struct Parameter {
    Parameter() = default;
    Parameter(double v, std::string u, std::string j = {}, double g = 0.0) : value(v), unit(std::move(u)), joint(std::move(j)), gain(g) {}
    double value = 0.0;
    std::string unit;
    std::string joint;   // "" = not driven
    double gain = 0.0;
};

struct Component {
    std::string id;           // stable identity: never changes, never reused
    std::string name;
    ComponentKind kind = ComponentKind::RigidBody;
    // The component frame: in its parent joint's frame when a joint moves it, in the world
    // frame otherwise. A component without a joint is placed, not attached: a joint or a
    // connection to the ground attaches it.
    Transform frame;
    Shape shape;
    MassProperties mass;
    MaterialAssignment material;
    std::vector<MaterialState> materialStates;  // empty: its material does not change
    std::map<std::string, Parameter> parameters;
    // The mechanism that takes the component out of service (retracts, stows, releases it);
    // "" when it is always in service. A stowed component is still there (mass, collisions).
    std::string stowMechanism;
    std::string sceneObject;  // the scene object it is drawn from, if any
    int createdIn = 0;        // the structure revision that created it (provenance)
};

enum class JointKind { Fixed, Revolute, Prismatic };

// A joint moves its child relative to its parent: child frame in world =
// parent frame * anchor * motion(q) * component frame, where motion(q) is a rotation by q
// (rad) about `axis` (revolute) or a translation by q (m) along it (prismatic).
struct Joint {
    std::string id;
    std::string name;
    JointKind kind = JointKind::Fixed;
    std::string parent;       // component id or kGround
    std::string child;        // component id
    Transform anchor;         // the joint frame in the parent's frame
    Vec3 axis = Vec3::UnitZ();  // in the joint frame
    double lower = 0.0, upper = 0.0;  // limits of q (rad or m)
    double friction = 0.0;    // Coulomb friction of the joint's bearing or guide (N m or N)
    double damping = 0.0;     // viscous friction (N m s/rad or N s/m)
    std::string mechanism;    // the mechanism that drives it; "" = passive
};

// How a connection joins its two sides in one of its states. The engagement is the
// physical meaning the analyses apply: nothing (disconnected), unilateral contact, a
// spring-damper (compliant), a rigid bond, or a force an actuator controls.
enum class Engagement { Disconnected, Contact, Compliant, Rigid, Controlled };

struct ConnectionState {
    std::string name;
    Engagement engagement = Engagement::Disconnected;
    double stiffness = 0.0;            // N/m (compliant, contact)
    double damping = 0.0;              // N s/m
    double rotationalStiffness = 0.0;  // N m/rad (compliant)
    std::string meaning;               // the mechanism's physical state (pin in, latch open)
};

struct Connection {
    std::string id;
    std::string name;
    std::string a, b;                  // components or kGround
    Vec3 pointA = Vec3::Zero();        // attachment point in a's frame
    Vec3 pointB = Vec3::Zero();        // attachment point in b's frame
    double restLength = 0.0;           // m: the points' distance at which a compliant state stores nothing
    std::vector<ConnectionState> states;
    std::string mechanism;             // what switches it; "" = it has one state
};

// A geometric constraint between two components (or a component and the ground): the
// closure of a kinematic loop, or a contact (programmable/LoopClosure states the equations).
enum class ConstraintKind { Coincident, Distance, PointOnLine, Angle, Contact };

struct GeometricConstraint {
    std::string id;
    std::string name;
    ConstraintKind kind = ConstraintKind::Coincident;
    std::string a, b;                  // components or kGround
    Vec3 pointA = Vec3::Zero();        // in a's frame
    Vec3 pointB = Vec3::Zero();        // in b's frame
    Vec3 axisA = Vec3::UnitX();        // angle: a's axis
    Vec3 axisB = Vec3::UnitX();        // angle: b's axis; point-on-line: the line; contact: the normal
    double value = 0.0;                // distance (m), angle (rad), contact gap (m)
    std::string meaning;
};

// Two components whose shapes are designed to touch or nest (a gate in its guide): their
// pair is not checked for interference.
struct ContactAllowance {
    std::string a, b;
    std::string reason;
};

// The space the structure must stay inside (world axes), when it has one.
struct Envelope {
    Vec3 lower = Vec3::Zero();
    Vec3 upper = Vec3::Zero();
};

// What physically drives a change. An actuator mechanism names the actuator model of the
// control module that the transition analyses apply (REQ-CHAT-20261128-135); a manual
// mechanism is an operator's hand (no model: its transitions are idealized); a material
// mechanism is a stimulus that changes a material state (thermal, field), stated, not yet
// modelled.
enum class MechanismKind { Actuator, Manual, Material };

struct Mechanism {
    std::string id;
    std::string name;
    MechanismKind kind = MechanismKind::Manual;
    std::string actuatorModel;          // the control module's actuator kind (Actuator only)
    nlohmann::json parameters = nlohmann::json::object();
    std::string description;
};

// A sensor of the structure: what it measures, where, and its stated noise.
struct Sensor {
    std::string id;
    std::string name;
    std::string quantity;               // "joint-coordinate", "connection-state", "acceleration", "pressure", ...
    std::string target;                 // the joint, connection or component it observes
    std::string unit;
    double noise = 0.0;                 // one standard deviation, in `unit`
};

// A physical state of the structure. Every joint that can move has a coordinate, every
// connection with more than one state has its state, every component with material states
// has its material state, and every stowable component is in or out of service.
struct ConfigurationState {
    std::map<std::string, double> joints;
    std::map<std::string, std::string> connections;
    std::map<std::string, std::string> materialStates;
    std::set<std::string> stowed;

    friend bool operator==(const ConfigurationState&, const ConfigurationState&) = default;
};

// A named, saved configuration: a reproducible physical state with the engineering intent
// it was defined for (an objective, never a result - results come from the analyses).
struct Configuration {
    std::string id;
    std::string name;
    std::string intent;
    ConfigurationState state;
    int structureRevision = 0;          // the design revision it was saved for
};

// How faithfully a transition between two configurations is modelled (section 23 of the
// prompt). A transition without a modelled path is Idealized: its end states are real
// configurations, the way between them is not simulated.
enum class TransitionFidelity { Idealized, Kinematic, QuasiStatic, Dynamic };

// A recorded change of the current configuration: what the structure went through. The
// transition analyses (REQ-CHAT-20261128-135) fill in the path, timing and energy; here it
// is the record that survives in the project.
struct TransitionRecord {
    std::string from, to;               // configuration ids ("" = not a saved configuration)
    TransitionFidelity fidelity = TransitionFidelity::Idealized;
    std::string cause;                  // "designer", "transition", "controller", ...
    int structureRevision = 0;
    nlohmann::json details = nlohmann::json::object();
};

// One entry of the design history: which edit made which revision, and what it touched.
struct RevisionRecord {
    int revision = 0;
    std::string operation;
    std::vector<std::string> items;
};

struct Structure {
    std::string id;
    std::string name;
    std::string description;
    int revision = 0;                   // the design revision; bumped by every design edit
    std::vector<Component> components;
    std::vector<Joint> joints;
    std::vector<Connection> connections;
    std::vector<Mechanism> mechanisms;
    std::vector<Sensor> sensors;
    std::vector<GeometricConstraint> constraints;
    std::vector<ContactAllowance> allowances;
    std::optional<Envelope> envelope;
    std::vector<Configuration> configurations;
    ConfigurationState current;         // the state the structure is in now
    std::string currentConfiguration;   // the saved configuration it was last set to ("" = none)
    std::vector<TransitionRecord> transitions;  // the history of state changes
    std::vector<RevisionRecord> history;        // the history of design edits
    std::set<std::string> retiredIds;   // ids of removed items: never reused

    const Component* component(const std::string& id) const;
    const Joint* joint(const std::string& id) const;
    const Connection* connection(const std::string& id) const;
    const Mechanism* mechanism(const std::string& id) const;
    const Configuration* configuration(const std::string& id) const;
    const GeometricConstraint* constraint(const std::string& id) const;
    // The joint that moves a component, or nullptr when it is fixed to the ground.
    const Joint* parentJoint(const std::string& componentId) const;
    // Whether any item or configuration has this id.
    bool usesId(const std::string& id) const;
};

// The value of a component's parameter in a state (its joint's coordinate applied when it is
// driven), or `fallback` when the component does not state it.
double parameterValue(const Component& component, const std::string& key, const ConfigurationState& state, double fallback = 0.0);

std::string toString(ComponentKind kind);
std::string toString(ShapeKind kind);
std::string toString(JointKind kind);
std::string toString(Engagement engagement);
std::string toString(MechanismKind kind);
std::string toString(TransitionFidelity fidelity);
std::string toString(ConstraintKind kind);
std::optional<ComponentKind> componentKindFromString(const std::string& text);
std::optional<ShapeKind> shapeKindFromString(const std::string& text);
std::optional<JointKind> jointKindFromString(const std::string& text);
std::optional<Engagement> engagementFromString(const std::string& text);
std::optional<MechanismKind> mechanismKindFromString(const std::string& text);
std::optional<TransitionFidelity> transitionFidelityFromString(const std::string& text);
std::optional<ConstraintKind> constraintKindFromString(const std::string& text);

}  // namespace resonant::programmable
