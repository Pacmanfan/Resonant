#pragma once

// Engineered wave structures in the workflow engine (RES-META-031): actions that define a functional
// structure and run its analysis, and the guided design workflow built from them. The actions are
// registered with the other workflow actions (coupling/WorkflowActions.cpp), the workflow with the
// built-in ones (coupling/WorkflowTemplates.cpp).
#include "automation/Workflow.h"
#include "automation/WorkflowEngine.h"

namespace resonant::coupling {

inline constexpr const char* kMetamaterialDesignWorkflow = "acoustic.metamaterial-design";

void registerEngineeredStructureActions(automation::ActionRegistry& registry);
void registerEngineeredStructureWorkflows(automation::WorkflowLibrary& library);

}  // namespace resonant::coupling
