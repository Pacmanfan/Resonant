// A programmable structure in the project's scene (REQ-CHAT-20261128-140, RES-PGM-039): the
// components of a state as scene objects of the existing geometry kinds (box, sphere, cylinder),
// grouped under one object per structure, so the main view shows the configuration with every
// other tool of the application. The scene objects are a display of the state: the structure
// stays the source; a capsule is shown as a cylinder of its length plus its two radii (stated
// in the object's name).
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

namespace resonant {
class Project;
}

namespace resonant::coupling {

// Creates or updates the group "<structure name>" (its scene id recorded in the structure's
// components' sceneObject) with one object per shaped component at its pose in the state.
Status syncScene(Project& project, programmable::Structure& structure, const programmable::ConfigurationState& state);

}  // namespace resonant::coupling
