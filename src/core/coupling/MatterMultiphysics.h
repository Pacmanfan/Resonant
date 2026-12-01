#pragma once

// What an architected material can be analyzed for, physics by physics
// (REQ-CHAT-20261128-106, RES-FAM-051): every behaviour the milestone names -
// structural, thermal, acoustic and wave, electrical, energy transformation,
// coupled - with the analysis that gives it, the metrics or result it gives,
// and for this architecture's stack whether that analysis accepts it (with the
// reasons it refuses otherwise).
//
// For every behaviour that involves two domains the report says how they are
// connected:
//   coupled       both domains are solved together (each acts on the other)
//   one-way       one domain's result drives the other, which does not act back
//   independent   the domains are analyzed separately and nothing is exchanged
//   not modeled   no analysis here gives it: it is stated, not implied
// A behaviour provided by another subsystem (the wave structures, the coupled
// engine, the conversion stages) names that subsystem and is not run from here.

#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant {
class MaterialLibrary;
}

namespace resonant::coupling {

struct PhysicalBehaviour {
    std::string id, group, title;       // group: structural, thermal, acoustic-wave, electrical, energy-transformation, coupled
    std::vector<std::string> analyses;  // the matter analyses that give it (empty: none)
    std::vector<std::string> metrics;   // "analysis.metric" keys that measure it
    std::string evaluation;             // an architecture evaluation that gives it ("homogenize", "microstructure" ...), if any
    std::string domains;                // for two domains: "thermal -> mechanical", "electrical <-> mechanical"
    std::string coupling;               // coupled, one-way, independent, not modeled, or empty for one domain
    std::string provider;               // another subsystem that provides it, if not an analysis here
    std::string note;
};
const std::vector<PhysicalBehaviour>& physicalBehaviours();

// The coverage of an architecture's stack: each behaviour with whether its analyses accept the
// stack ("available"), refuse it ("refused", with the reasons) or do not exist ("not modeled" /
// "elsewhere"). `stack` may be empty: the analyses of a stack are then "no stack".
nlohmann::json multiphysicsCoverage(const matter::Architecture& architecture, const std::string& stack, const MaterialLibrary& library);

}  // namespace resonant::coupling
