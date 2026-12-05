#pragma once

// Architected matter in the workflow engine (REQ-CHAT-20261128-111, RES-FAM-055): actions that read
// the workspace of an architecture, check its manufacturability, homogenize the cell of a feature or a
// region and save a derived revision, and the built-in guided review that walks an architecture
// through them. The actions are registered with the other workflow actions
// (coupling/WorkflowActions.cpp), the workflow with the built-in ones (coupling/WorkflowTemplates.cpp).
#include "automation/Workflow.h"
#include "automation/WorkflowEngine.h"

namespace resonant::coupling {

inline constexpr const char* kArchitectureReviewWorkflow = "matter.architecture-review";

void registerMatterActions(automation::ActionRegistry& registry);
void registerMatterWorkflows(automation::WorkflowLibrary& library);

}  // namespace resonant::coupling
