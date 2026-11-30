// Configurations of a programmable structure (RES-PGM-004..006): where the components are
// in a state, the content-keyed revisions of a state, saving, restoring and comparing
// states, and the record of every change of the current state.
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::programmable {

// The motion of a joint at coordinate q: a rotation by q about the axis (revolute), a
// translation by q along it (prismatic), the identity (fixed).
Mat4 jointMotion(const Joint& joint, double q);

// The world pose of every component in a state, from the ground through the joint tree:
// world(child) = world(parent) * anchor * motion(q) * frame. Fails for an invalid state or
// a design whose joint tree is not a tree.
Result<std::map<std::string, Mat4>> worldPoses(const Structure& structure, const ConfigurationState& state);
// The same without the state rules (joint limits are not checked): for solvers that probe
// coordinates, never for a stored configuration. Every movable joint needs a coordinate.
Result<std::map<std::string, Mat4>> placeComponents(const Structure& structure, const ConfigurationState& state);

// Content keys (FNV-1a 64 of a canonical document, 16 hex digits). The design key covers
// the design definition; the geometry revision of a state covers the shapes, frames and
// joints with the state's coordinates and stowed components; the material revision covers
// the assignments with the state's material states; the topology revision covers the
// connections with the state's connection states. Two states with equal keys are the same
// physical arrangement of the same design.
std::string designKey(const Structure& structure);
std::string geometryRevision(const Structure& structure, const ConfigurationState& state);
std::string materialRevision(const Structure& structure, const ConfigurationState& state);
std::string topologyRevision(const Structure& structure, const ConfigurationState& state);

// The saved configuration whose state equals `state` (joint coordinates within `tolerance`,
// everything else exactly), if any.
std::optional<std::string> matchingConfiguration(const Structure& structure, const ConfigurationState& state,
                                                 double tolerance = 1e-12);

// Saves the current state under a new configuration id (refused when the id exists or is
// retired, or the state is not a physical configuration: programmable/ConfigurationCheck).
// The configuration records the design revision.
Status saveConfiguration(Structure& structure, const std::string& id, const std::string& name,
                         const std::string& intent);
// Adds a configuration with an explicit state (checked as a physical configuration; the
// current state is unchanged).
Status defineConfiguration(Structure& structure, Configuration configuration);
// Removes a saved configuration (its id is retired). The transition history keeps its id.
Status removeConfiguration(Structure& structure, const std::string& id);

// Sets the current state as the designer (refused when the state is not a physical
// configuration): the structure is placed in the state, it does not move there. The change is recorded as an idealized transition caused by the designer; a
// physically planned transition is recorded by the transition analyses with its fidelity.
Status setCurrentState(Structure& structure, const ConfigurationState& state, const std::string& cause = "designer");
// Sets the current state to a saved configuration (refused when it is stale).
Status restoreConfiguration(Structure& structure, const std::string& id, const std::string& cause = "designer");

// One physical difference between two states.
struct Difference {
    std::string category;   // "joint", "displacement", "rotation", "connection", "boundary", "material", "parameter", "service"
    std::string item;       // the joint, component or connection id
    std::string from, to;   // the two values as text
    double magnitude = 0.0; // joint change, translation (m) or rotation (rad)
    std::string unit;
    // The mechanisms responsible for the change. Empty when nothing in the design can
    // cause it: such a difference is listed in Comparison::unexplained.
    std::vector<std::string> mechanisms;
    std::string meaning;    // the physical meaning of the new state
};

struct Comparison {
    std::string a, b;       // labels (configuration ids or "current")
    std::vector<Difference> differences;
    std::vector<std::string> unexplained;  // items whose change no mechanism of the design causes
    std::string geometryA, geometryB, materialA, materialB, topologyA, topologyB;
    bool sameGeometry() const { return geometryA == geometryB; }
    bool sameMaterial() const { return materialA == materialB; }
    bool sameTopology() const { return topologyA == topologyB; }
};

// The physical differences between two valid states of one design: joint coordinates that
// changed, components that moved (by forward kinematics: the translation of the frame origin
// and the rotation angle), connection states with their engagement (a connection to the
// ground is a boundary condition), material states and components put in or out of service,
// each with the mechanisms that cause it. Displacements below `tolerance` (m, rad) are not
// differences.
Result<Comparison> compareStates(const Structure& structure, const ConfigurationState& a, const ConfigurationState& b,
                                 const std::string& labelA = "a", const std::string& labelB = "b",
                                 double tolerance = 1e-9);
// The same for two saved configurations (refused when either is stale or unknown).
Result<Comparison> compareConfigurations(const Structure& structure, const std::string& a, const std::string& b,
                                         double tolerance = 1e-9);

nlohmann::json toJson(const Comparison& comparison);

}  // namespace resonant::programmable
