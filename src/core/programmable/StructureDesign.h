// Editing and validating the design of a programmable structure (RES-PGM-002, -003, -004).
//
// Every edit validates the design it would produce and refuses (changing nothing) when the
// result is invalid. An accepted edit bumps the structure revision and records what it
// touched in the history. Identity is permanent: an id is never changed, a removed id is
// retired and never given to a new item, and an item is removed only when nothing refers
// to it in the design (a joint that moves a component, a connection that attaches to it).
// Saved configurations are not rewritten by a design edit: a configuration that no longer
// fits the design is reported stale (staleConfigurations) and cannot be restored.
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <string>
#include <vector>

namespace resonant::programmable {

struct Issue {
    std::string item;     // the id of the item at fault ("" = the structure)
    std::string message;
};

struct ValidationReport {
    std::vector<Issue> errors;
    bool valid() const { return errors.empty(); }
    // "item: message; item: message" (empty when valid).
    std::string summary() const;
};

// The design rules: identity (non-empty, unique across every kind of item, never "ground",
// never retired), references (joints, connections, mechanisms, sensors and material states
// name items that exist), the joint tree (one parent joint per component, no cycles, a unit
// axis, ordered limits, rigid frames without scale), connection states with the physical
// parameters their engagement needs (a switchable connection names what switches it; a
// controlled state needs an actuator; a rest length is finite and not negative), constraints
// between items that exist with non-zero axes and values in range, allowances between
// components, an envelope with lower < upper, units that parse, and a current state valid
// for the present design.
ValidationReport validateDesign(const Structure& structure);

// The state rules: every movable joint has a finite coordinate within its limits and no
// other joint appears; every connection with more than one state, and every component with
// material states, has a state it declares; only stowable components are stowed.
ValidationReport validateState(const Structure& structure, const ConfigurationState& state);

// The saved configurations whose state does not fit the present design (a joint added or
// removed since, a connection state renamed), each with the reason.
std::vector<Issue> staleConfigurations(const Structure& structure);

// The state a new structure starts in: movable joints at the value in their range nearest
// zero, each connection and material in its first state, nothing stowed.
ConfigurationState defaultState(const Structure& structure);

// A new structure with an id and a name, at revision 0, in its default (empty) state.
Structure makeStructure(std::string id, std::string name);

// Design edits. An empty id is replaced by a generated one ("<prefix>-<n>", never a retired
// or existing id). Replacing keeps the item's identity and provenance (createdIn). An edit
// that adds a movable joint, a switchable connection or material states puts the current
// state at the new item's default value (recorded in the history).
Result<std::string> addComponent(Structure& structure, Component component);
Status replaceComponent(Structure& structure, const Component& component);
Result<std::string> addJoint(Structure& structure, Joint joint);
Status replaceJoint(Structure& structure, const Joint& joint);
Result<std::string> addConnection(Structure& structure, Connection connection);
Status replaceConnection(Structure& structure, const Connection& connection);
Result<std::string> addMechanism(Structure& structure, Mechanism mechanism);
Result<std::string> addSensor(Structure& structure, Sensor sensor);
Result<std::string> addConstraint(Structure& structure, GeometricConstraint constraint);
Status addAllowance(Structure& structure, const ContactAllowance& allowance);
// Sets (or, with nullopt, removes) the envelope the structure must stay inside.
Status setEnvelope(Structure& structure, const std::optional<Envelope>& envelope);
// Removes a component, joint, connection, mechanism, sensor or constraint; refused while
// anything refers to it. The id is retired.
Status removeItem(Structure& structure, const std::string& id);

}  // namespace resonant::programmable
