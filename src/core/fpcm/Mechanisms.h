#pragma once

// The field-responsive mechanisms catalogue (REQ-CHAT-20261128-153, RES-FPCM-004): every material
// family the architecture knows, the physical mechanism by which a field changes it, the state
// variables and control inputs it uses, what each change does to which property (intrinsic,
// effective, geometric), the solvers it needs, and whether it is implemented.
//
// The catalogue is the honest record of what exists: a mechanism is "implemented" only when its
// constitutive equations and an adapter to the solvers exist and are tested; otherwise it is an
// "interface" (the representation exists, the physics does not) and says what is missing. No
// property is claimed to change with a field unless a mechanism with an explicit physical relation
// says so.

#include <string>
#include <string_view>
#include <vector>

namespace resonant::fpcm {

struct PropertyChange {
    std::string property;  // e.g. "mechanical.stiffness", "mechanical.prestress", "mechanical.strain", "mechanical.damping"
    std::string kind;      // intrinsic, effective, geometric, configuration
    std::string relation;  // the physical relation, in words and symbols
};

struct Mechanism {
    std::string id, family, title;
    std::string status = "interface";  // implemented, interface
    std::vector<std::string> controls;       // control input kinds it responds to
    std::vector<std::string> stateVariables; // its internal state
    std::vector<PropertyChange> changes;
    std::vector<std::string> solvers;        // what it needs from the solvers
    std::vector<std::string> existing;       // the infrastructure it builds on
    std::vector<std::string> missing;        // what is not there yet (empty when implemented)
    std::string validity;
    std::string request;                     // the request that implements (or will implement) it
};

const std::vector<Mechanism>& mechanisms();
const Mechanism* findMechanism(std::string_view id);
// The families of Prompt 36, sections 4.1-4.5.
const std::vector<std::string>& families();

}  // namespace resonant::fpcm
