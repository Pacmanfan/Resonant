#pragma once

// The Architected Matter workspace (REQ-CHAT-20261128-111, RES-FAM-055): one view of the work on
// an architecture across the application's existing parts - the Matter panel and editor, the
// Laboratory, the Optimization Studio, the Material Scales panel and the visualization workspace -
// with where each part is done and how far it has got, read from the project itself. It holds no
// data of its own: every status is derived from the architecture, the laboratory, the
// optimization workspace and the evaluations that already exist, and says what it rests on.
//
// The guided workflow is the fourteen steps of the request, in order, each with its status:
//   done            the project holds what the step makes (with the evidence)
//   attention       it holds it, with a finding to look at (a violated manufacturability question,
//                   a stale transfer, a validation that failed, a missing material)
//   open            not yet done
//   not-applicable  the architecture has nothing the step applies to (with the reason)
// and the next open step. Nothing here runs an analysis that changes the project.

#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant {
class Project;
}

namespace resonant::coupling {

// {"architecture", "revision", "items": [15 x {"id", "title", "status", "evidence", "where"}],
//  "steps": [14 x {"step", "id", "title", "status", "evidence", "where"}], "next": the first step not done}
// "where": {"panel", "tab"} or {"dock"}, and the service call that does it.
nlohmann::json architectureWorkspace(const matter::Workspace& workspace, const Project& project, const std::string& architecture);

// The comparison aspects the analyses do not give (section 13.2), per architecture, as metric rows
// "<aspect>.<key>" -> value:
//   geometry      regions, features by kind, families, stacks, layers, stack thickness, stated solid fractions
//   constituents  each region's constituents' density, Young's modulus and thermal conductivity (library values)
//   effective     each region's effective density, Young's modulus and thermal conductivity (as the analyses read them;
//                 a graded region's mean through its thickness)
//   mass          density x thickness summed over the first stack's layers (kg/m^2; a graded layer's density integrated
//                 through its thickness)
//   uncertainty   values with and without a stated uncertainty, the largest relative one
//   experiment    laboratory studies, kept calibrations and validations of the architecture, and how the validations ended
// A value that cannot be formed is left out and named in "missing".
nlohmann::json comparisonAspects(const matter::Architecture& architecture, const Project& project);

}  // namespace resonant::coupling
