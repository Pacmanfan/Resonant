#pragma once

// Workflow and Demo Studio actions of physical computing (REQ-CHAT-20261128-152, RES-PHC-051):
//
//   computing.network-visibility   {design, device (optional), visible}: shows or hides the scene
//                                  objects a design's network refers to (its nodes' and couplings'
//                                  physicalRef), so that a field plane through them can be seen; a
//                                  reference to no scene object is refused.
//
// They change the scene only, never a design: the content keys of results stay valid.

#include "automation/WorkflowEngine.h"

namespace resonant::coupling {

void registerComputingActions(automation::ActionRegistry& registry);

}  // namespace resonant::coupling
