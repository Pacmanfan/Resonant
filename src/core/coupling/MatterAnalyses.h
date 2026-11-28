#pragma once

// Analyses of architectures by the existing solvers and closed forms
// (REQ-CHAT-20261127-001, RES-FAM-010, -011, ADR-000228). Each analysis declares
// its capability; a stack is checked against it before it runs, and what the
// declaration does not cover is refused with the reason.
//
//   laminate         classical lamination theory (mechanics/Laminate): ABD, moduli,
//                    neutral surface, reduced bending stiffness, thermal curvature and
//                    the mismatch stresses next to every interface
//   modes            cantilevered beam or simply supported plate modes of the coated
//                    and of the bare structure
//   harvester        the piezoelectric cantilever with a resistive load
//                    (mechanics/PiezoelectricBeam), with its energy balance checked
//                    by the accounting framework
//   thermal          through-thickness conduction: series resistances with contact
//                    resistances, the temperature profile with its jumps
//   electrical       through-thickness resistance with contact resistances, and the
//                    series capacitance
//   electromagnetic  the layered plane-wave solver (em::LayeredSolution)
//   interfaces       derived quantities of each interface: acoustic transmission,
//                    the thermal-mismatch stress, the temperature jump under a flux
//   layered-solid    the stack as a three-dimensional body of 20-node hexahedra
//                    (mechanics/LayeredSolid) on a flat, cylindrical, spherical or
//                    revolved reference surface: modes, or a static response with
//                    the interfaces' tractions, states and initiation indices
//                    (REQ-CHAT-20261128-004, ADR-000232)
//   layered-solid-thermal  steady three-dimensional conduction of the same body,
//                    with the interfaces' contact resistances

#include "foundation/Result.h"
#include "matter/MatterArchitecture.h"
#include "matter/SolverCapability.h"
#include "mechanics/LayeredSolid.h"
#include "mechanics/PiezoelectricSolid.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant {
class Project;
class MaterialLibrary;
}  // namespace resonant

namespace resonant::coupling {

const std::vector<matter::SolverCapability>& matterCapabilities();
const matter::SolverCapability* findMatterCapability(const std::string& id);

// The compatibility of a stack with an analysis (the "interfaces" analysis has no
// capability of its own: it reads what each interface states).
Result<matter::Compatibility> checkMatterStack(const matter::Architecture& architecture, const std::string& stackId, const std::string& analysis,
                                               const MaterialLibrary& library);

// Runs an analysis. The result:
//   {"analysis", "architecture", "revision", "stack", "representation", "compatibility",
//    "metrics" {name: value}, "result" {...}, "assumptions" [..], "warnings" [..]}
// Fails with the refusals when the stack is not compatible.
// The three-dimensional body of a stack, as the layered-solid analyses build it
// (options: surface, mesh, sublayers): mechanical, or thermal. `origins` receives
// the stack layer and region of each body layer; `notes` the stated assumptions.
// `display`: for drawing, an interface model the solid does not represent is noted,
// not refused (the body is then not for a mechanical solve).
Result<mechanics::LayeredBody> layeredBodyOfStack(const matter::Architecture& architecture, const std::string& stackId, const nlohmann::json& options,
                                                  const MaterialLibrary& library, bool thermal, std::vector<std::string>* notes = nullptr,
                                                  std::vector<std::pair<int, std::string>>* origins = nullptr, bool display = false);
// The supports and loads of the layered-solid options, as the analyses read them.
Result<mechanics::LayeredSupports> layeredSupportsOf(const nlohmann::json& options);
Result<mechanics::LayeredLoads> layeredLoadsOf(const nlohmann::json& options);
// The piezoelectric body of a stack, as the piezoelectric-solid analysis builds it: each
// piezoelectric layer's constants from its region's tensor fields, electrodes on both
// faces (inner on ground, outer on the terminal "load"). Terminals are the caller's.
Result<mechanics::PiezoelectricBody> piezoelectricBodyOfStack(const matter::Architecture& architecture, const std::string& stackId,
                                                              const nlohmann::json& options, const MaterialLibrary& library,
                                                              std::vector<std::string>* notes = nullptr);
Result<nlohmann::json> analyzeStack(const matter::Architecture& architecture, const std::string& stackId, const std::string& analysis,
                                    const nlohmann::json& options, const MaterialLibrary& library);

// The metric keys each analysis reports (for the optimizer's quantities).
struct MatterMetric {
    std::string key, label, unit, definition;
};
const std::vector<MatterMetric>& matterMetrics(const std::string& analysis);

// The resolved properties of a region (every library property, plus its anisotropic
// sets), at the middle of its extent: what the analyses use.
nlohmann::json effectiveRegionProperties(const matter::Architecture& architecture, const std::string& regionId, const MaterialLibrary& library);

// The mismatch stresses built in when the layer made by a process at its temperature
// cools to the reference temperature (for the manufacturing check).
std::vector<nlohmann::json> processResidualStresses(const matter::Architecture& architecture, const MaterialLibrary& library, double reference = 293.15);

}  // namespace resonant::coupling
