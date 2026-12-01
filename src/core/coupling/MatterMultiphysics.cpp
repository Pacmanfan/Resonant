#include "coupling/MatterMultiphysics.h"

#include "coupling/MatterAnalyses.h"

#include <map>

namespace resonant::coupling {

using nlohmann::json;

const std::vector<PhysicalBehaviour>& physicalBehaviours()
{
    static const std::vector<PhysicalBehaviour> list{
        // --- structural
        {"stiffness", "structural", "Stiffness", {"laminate", "layered-solid", "interface-response"}, {"laminate.Ex", "laminate.bendingStiffness", "layered-solid.compliance", "interface-response.normalStiffness"}, "homogenize", "", "", "",
         "in-plane and bending stiffness of a stack; the through-thickness stiffness with its interfaces; the effective stiffness tensor of a cell"},
        {"strength", "structural", "Strength", {"layered-solid", "interface-response"}, {"layered-solid.maxVonMises", "layered-solid.maxFailureIndex", "interface-response.maxFailureIndex"}, "", "", "", "",
         "stresses and interface initiation indices to hold against stated strengths; no yield, fracture or fatigue model decides failure"},
        {"deformation", "structural", "Deformation", {"layered-solid"}, {"layered-solid.maxDisplacement"}, "", "", "", "", "static, small displacements"},
        {"stress", "structural", "Stress", {"layered-solid", "laminate"}, {"layered-solid.maxVonMises", "laminate.maxInterfaceStress"}, "", "", "", "", "three-dimensional at element centres; ply stresses of the laminate"},
        {"strain", "structural", "Strain", {"layered-solid"}, {}, "", "", "", "", "equivalent strain and strain-energy density as fields of the 3D material view"},
        {"buckling", "structural", "Buckling", {"laminate"}, {"laminate.bucklingLoad"}, "", "", "", "", "Euler's load of the stack as a wide, slender column; no local or post-buckling"},
        {"modal", "structural", "Modal behaviour", {"modes", "layered-solid"}, {"modes.f1", "modes.f2", "layered-solid.f1"}, "", "", "", "", "beam and plate modes; three-dimensional modes"},
        {"dynamic-response", "structural", "Dynamic response", {"harvester", "piezoelectric-solid"}, {"harvester.tipDisplacement", "piezoelectric-solid.inputPower"}, "", "", "", "",
         "harmonic base excitation of the piezoelectric cantilever and solid; no general transient of a stack"},
        {"vibration-isolation", "structural", "Vibration isolation", {"modes", "interface-response"}, {"modes.f1", "interface-response.lossFactor"}, "", "", "", "",
         "the natural frequency (isolation begins above sqrt(2) times it) and the loss factor; a transmissibility curve is not computed for a stack"},
        // --- thermal
        {"thermal-conduction", "thermal", "Thermal conduction", {"thermal", "layered-solid-thermal"}, {"thermal.resistance", "thermal.effectiveConductivity", "layered-solid-thermal.heatIn"}, "homogenize", "", "", "", ""},
        {"temperature-distribution", "thermal", "Temperature distribution", {"thermal", "layered-solid-thermal"}, {"thermal.temperatureDrop"}, "", "", "", "", "the profile through the stack with its jumps; the 3D temperature field"},
        {"thermal-expansion", "thermal", "Thermal expansion", {"laminate"}, {"laminate.curvature"}, "", "thermal -> mechanical", "one-way", "",
         "a uniform temperature change strains and bends the laminate; the deformation does not change the temperature"},
        {"thermal-gradients", "thermal", "Thermal gradients", {"thermal", "layered-solid-thermal"}, {"thermal.heatFlux", "layered-solid-thermal.heatFluxIn"}, "microstructure", "", "", "", "through the stack; inside a cell as local fields"},
        {"thermal-stress", "thermal", "Thermal stress", {"laminate", "interfaces"}, {"laminate.maxInterfaceStress", "interfaces.maxMismatchStress"}, "", "thermal -> mechanical", "one-way", "",
         "the mismatch stress of a uniform temperature change; a temperature field from the conduction analysis is not passed to the mechanics here"},
        {"thermal-contact", "thermal", "Thermal contact resistance", {"thermal", "layered-solid-thermal"}, {"thermal.interfaceShare", "layered-solid-thermal.maxInterfaceJump"}, "", "", "", "", ""},
        {"thermal-storage", "thermal", "Thermal energy storage", {"thermal"}, {"thermal.heatCapacityPerArea"}, "", "", "", "", "the sensible heat capacity per area; latent heat is the material-state studies'"},
        // --- acoustic and wave
        {"acoustic-propagation", "acoustic-wave", "Acoustic propagation", {"interfaces"}, {"interfaces.minAcousticTransmission"}, "", "", "", "",
         "normal-incidence transmission across each interface; propagation in a duct or a field is the acoustic solvers'"},
        {"elastic-waves", "acoustic-wave", "Elastic waves", {}, {}, "homogenize", "", "", "", "long-wavelength speeds and impedances of a homogenized cell (quasi-static)"},
        {"resonant-inclusions", "acoustic-wave", "Resonant inclusions", {}, {}, "", "", "not modeled", "the wave-structure analyses (RES-META-015, -016)",
         "a feature refers to a wave-structure unit cell by its id; its band structure and effective mass are computed there, not from an architecture"},
        {"wave-localization", "acoustic-wave", "Wave localization", {}, {}, "", "", "not modeled", "the wave-structure analyses", "defect modes of finite assemblies"},
        {"attenuation", "acoustic-wave", "Attenuation", {"electromagnetic"}, {"electromagnetic.absorptance"}, "", "", "", "", "electromagnetic absorption of a stack; acoustic attenuation of a stack is not analyzed"},
        {"dispersion", "acoustic-wave", "Dispersion", {}, {}, "", "", "not modeled", "the wave-structure analyses", "the scale-separation evaluation says when dispersion makes a homogenized cell invalid"},
        {"energy-focusing", "acoustic-wave", "Energy focusing", {}, {}, "", "", "not modeled", "the wave-structure and focusing analyses", ""},
        // --- electrical
        {"electrical-conductivity", "electrical", "Electrical conductivity", {"electrical"}, {"electrical.seriesResistance"}, "", "", "", "", ""},
        {"dielectric", "electrical", "Dielectric behaviour", {"electrical", "electromagnetic"}, {"electrical.capacitancePerArea", "electromagnetic.reflectance"}, "", "", "", "", ""},
        {"electrical-insulation", "electrical", "Electrical insulation", {"electrical"}, {"electrical.leakageCurrentDensity"}, "", "", "", "", ""},
        {"charge-distribution", "electrical", "Charge distribution", {}, {}, "", "", "not modeled", "", "space charge and surface charge are recorded on interfaces, not solved"},
        {"field-concentration", "electrical", "Electric field concentration", {}, {}, "microstructure", "", "", "", "the largest field over the applied one in a cell of insulating phases (electrostatic local fields)"},
        {"piezoelectric-coupling", "electrical", "Piezoelectric coupling", {"harvester", "piezoelectric-solid"}, {"harvester.couplingSquared", "piezoelectric-solid.couplingSquared"}, "", "electrical <-> mechanical", "coupled", "", ""},
        // --- energy transformation
        {"piezoelectric-harvesting", "energy-transformation", "Piezoelectric energy conversion", {"harvester", "piezoelectric-solid"}, {"harvester.power", "harvester.efficiency", "piezoelectric-solid.power", "piezoelectric-solid.energyResidual"}, "", "mechanical <-> electrical", "coupled", "",
         "layered piezoelectric stacks; a piezoelectric cellular structure is not resolved (a cell's effective piezoelectric tensor is not derived)"},
        {"thermoelectric", "energy-transformation", "Thermoelectric conversion", {}, {}, "", "thermal -> electrical", "not modeled", "the conversion stages (RES-CONV-003)",
         "a thermoelectric couple is a conversion stage with its own model; it is not an analysis of a stack"},
        {"electromechanical-composite", "energy-transformation", "Electromechanical composites", {"piezoelectric-solid"}, {"piezoelectric-solid.power"}, "", "mechanical <-> electrical", "coupled", "", "as layers with tensor fields"},
        {"acoustic-harvester", "energy-transformation", "Acoustic energy harvesting", {}, {}, "", "acoustic -> mechanical -> electrical", "not modeled", "the conversion chains (RES-CONV-006) and the electric bell (RES-BELL)",
         "an acoustic-to-electrical chain exists as conversion stages; an architecture's stack is not driven by a sound field here"},
        // --- coupled
        {"thermomechanical", "coupled", "Thermomechanical response", {"laminate"}, {"laminate.curvature", "laminate.maxInterfaceStress"}, "", "thermal -> mechanical", "one-way", "",
         "a uniform temperature change; the conduction and the mechanics are otherwise analyzed independently"},
        {"acoustic-structural", "coupled", "Acoustic-structural interaction", {}, {}, "", "acoustic <-> mechanical", "not modeled", "the coupled engine (planned coupling, refused by its validation)", ""},
        {"piezoelectric-response", "coupled", "Piezoelectric electromechanical response", {"harvester", "piezoelectric-solid"}, {"harvester.voltage", "piezoelectric-solid.voltage"}, "", "electrical <-> mechanical", "coupled", "", ""},
        {"expansion-with-interfaces", "coupled", "Thermal expansion with interface effects", {"laminate", "interfaces"}, {"interfaces.maxMismatchStress"}, "", "thermal -> mechanical", "one-way", "",
         "the mismatch stress at each interface against its strength, perfectly bonded: a compliant or sliding interface does not relax it here"},
        {"electromagnetic-heating", "coupled", "Electromagnetic absorption to heat", {"coupled-engine"}, {}, "", "electromagnetic <-> thermal", "coupled", "", "through the coupled engine, with temperature-dependent laws"},
    };
    return list;
}

json multiphysicsCoverage(const matter::Architecture& a, const std::string& stackId, const MaterialLibrary& library)
{
    const matter::Stack* stack = stackId.empty() ? nullptr : a.stack(stackId);
    // Each analysis once: does it accept this stack, and if not why.
    std::map<std::string, json> accepts;
    auto acceptance = [&](const std::string& analysis) -> const json& {
        auto it = accepts.find(analysis);
        if (it != accepts.end())
            return it->second;
        json entry{{"analysis", analysis}};
        if (!stack) {
            entry["status"] = "no stack";
            entry["reasons"] = json::array({"the architecture has no stack '" + stackId + "' to analyze"});
        } else if (auto check = checkMatterStack(a, stackId, analysis, library); !check) {
            entry["status"] = "refused";
            entry["reasons"] = json::array({check.message()});
        } else if (!check.value().compatible) {
            entry["status"] = "refused";
            json reasons = json::array();
            for (const auto& issue : check.value().issues)
                if (issue.severity == "refused")
                    reasons.push_back(issue.message);
            entry["reasons"] = reasons;
        } else {
            entry["status"] = "available";
            entry["reasons"] = json::array();
        }
        return accepts.emplace(analysis, entry).first->second;
    };
    json rows = json::array();
    std::map<std::string, std::map<std::string, int>> byGroup;
    for (const auto& b : physicalBehaviours()) {
        json analyses = json::array();
        bool available = false, refused = false;
        for (const auto& id : b.analyses) {
            const json& entry = acceptance(id);
            analyses.push_back(entry);
            available = available || entry["status"] == "available";
            refused = refused || entry["status"] == "refused";
        }
        std::string status;
        if (b.analyses.empty() && b.evaluation.empty())
            status = b.provider.empty() ? "not modeled" : "elsewhere";
        else if (b.analyses.empty())
            status = "evaluation";
        else if (available)
            status = "available";
        else if (refused)
            status = "refused";
        else
            status = "no stack";
        ++byGroup[b.group][status];
        rows.push_back({{"id", b.id},
                        {"group", b.group},
                        {"title", b.title},
                        {"status", status},
                        {"analyses", analyses},
                        {"metrics", b.metrics},
                        {"evaluation", b.evaluation},
                        {"domains", b.domains},
                        {"coupling", b.coupling},
                        {"provider", b.provider},
                        {"note", b.note}});
    }
    json groups = json::object();
    for (const auto& [group, counts] : byGroup) {
        json g = json::object();
        for (const auto& [status, n] : counts)
            g[status] = n;
        groups[group] = g;
    }
    return {{"architecture", a.id},
            {"stack", stackId},
            {"behaviours", rows},
            {"groups", groups},
            {"note", "available: an analysis accepts this stack; refused: its analyses refuse it, with the reasons; evaluation: given by an evaluation of the "
                     "architecture; elsewhere: provided by another subsystem and not run from here; not modeled: nothing here gives it. A coupling says "
                     "how two domains are connected: coupled, one-way, or analyzed independently."}};
}

}  // namespace resonant::coupling
