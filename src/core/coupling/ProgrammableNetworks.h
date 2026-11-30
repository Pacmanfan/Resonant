// Reconfigurable resonator networks (REQ-CHAT-20261128-134, RES-PGM-014): the lumped
// translational network of a programmable structure in one configuration, along one
// direction, so that switching a connection changes the network the oscillator solvers see.
//
// The mapping follows each connection state's mechanical element (programmable/Connectivity):
//
//   rigid connection, fixed joint, revolute joint     the two sides move together (one coordinate)
//   prismatic joint along the direction                a free relative motion (no force of its own)
//   prismatic joint across the direction               the two sides move together
//   compliant connection                               a spring k and a damper c between the coordinates
//   disconnected connection                            nothing
//   contact, controlled connection                     refused: unilateral or actuated forces are not
//                                                      linear elements (the nonlinear networks and the
//                                                      control loop handle them)
//
// A coordinate joined to the ground is fixed. Rotations are not coordinates of this model, and
// a joint at another angle to the direction is refused: the model is one-dimensional.
#pragma once

#include "foundation/Result.h"
#include "oscillators/LumpedNetwork.h"
#include "programmable/ProgrammableStructure.h"

#include <string>
#include <vector>

namespace resonant::coupling {

struct ProgrammableNetwork {
    oscillators::Network network;
    std::vector<std::vector<std::string>> coordinates;  // the components that move as each coordinate
    std::vector<std::string> grounded;                  // components fixed to the ground
    std::vector<std::string> springs;                   // the connection of each spring, in order
    std::vector<std::string> notes;
};

Result<ProgrammableNetwork> lumpedNetwork(const programmable::Structure& structure,
                                          const programmable::ConfigurationState& state, const Vec3& direction);

}  // namespace resonant::coupling
