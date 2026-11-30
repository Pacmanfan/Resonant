#include "coupling/MatterManufacturing.h"

#include "coupling/MatterAnalyses.h"
#include "matter/Manufacturing.h"

#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

json processInducedState(const matter::Architecture& a, const MaterialLibrary& library, double reference)
{
    json effects = json::array();
    int simulated = 0, measured = 0, metadata = 0, unknown = 0;
    auto add = [&](const std::string& effect, const std::string& element, const std::string& basis, json extra) {
        json row{{"effect", effect}, {"element", element}, {"basis", basis}};
        for (auto& [key, value] : extra.items())
            row[key] = value;
        effects.push_back(row);
        ++(basis == "simulated" ? simulated : basis == "measured" ? measured : basis == "metadata" ? metadata : unknown);
    };
    // Residual stress: the thermal mismatch built in at the process temperature (lamination theory).
    std::vector<std::string> stressed;
    for (const json& rs : processResidualStresses(a, library, reference)) {
        if (!rs.contains("stress")) {
            add("residual-stress", rs.value("layer", std::string()), "not known", {{"note", rs.value("note", std::string("not computed"))}});
            continue;
        }
        stressed.push_back(rs.value("layer", std::string()));
        add("residual-stress", rs.value("interface", std::string()), "simulated",
            {{"value", rs["stress"]},
             {"unit", "Pa"},
             {"layer", rs.value("layer", std::string())},
             {"processTemperature", rs.value("temperature", 0.0)},
             {"model", "thermal mismatch of the layers made so far, stress-free at the process temperature and cooled to " + std::to_string(reference) +
                           " K (lamination theory: uniform temperature, perfect bonding, no relaxation)"},
             {"note", "the largest in-plane mismatch stress next to the interface; stresses from solidification, cure shrinkage or phase change are not in it"}});
    }
    // Thermal distortion: the curvature the same mismatch gives each free stack, cooled from its hottest process.
    for (const auto& s : a.stacks) {
        double hottest = 0.0;
        for (const auto& l : s.layers)
            if (const matter::FunctionalRegion* r = a.region(l.region); r && !r->process.empty())
                if (const matter::Process* p = a.process(r->process); p && p->constraints.contains("temperature") && p->constraints["temperature"].is_number())
                    hottest = std::max(hottest, p->constraints["temperature"].get<double>());
        if (!(hottest > 0.0)) {
            add("thermal-distortion", s.id, "not known", {{"note", "no process of the stack states its temperature: the distortion on cooling is not computed"}});
            continue;
        }
        auto laminate = analyzeStack(a, s.id, "laminate", {{"deltaT", reference - hottest}}, library);
        if (!laminate || !laminate.value()["metrics"].contains("curvature")) {
            add("thermal-distortion", s.id, "not known", {{"note", "not computed: " + (laminate ? std::string("the laminate analysis gave no curvature") : laminate.message())}});
            continue;
        }
        add("thermal-distortion", s.id, "simulated",
            {{"value", laminate.value()["metrics"]["curvature"]},
             {"unit", "1/m"},
             {"processTemperature", hottest},
             {"model", "the curvature of the free laminate cooled uniformly from its hottest process temperature (lamination theory)"},
             {"note", "an upper estimate of the mismatch curvature: the layers are taken stress-free together at that temperature"}});
    }
    // Porosity, anisotropy, microstructural variation: stated or measured, never simulated here.
    for (const auto& r : a.regions) {
        if (r.microstructure && r.microstructure->porosity) {
            const matter::SourcedValue& v = *r.microstructure->porosity;
            add("porosity", r.id, v.provenance == "measured" ? "measured" : "metadata",
                {{"value", v.value}, {"unit", "1"}, {"provenance", v.provenance}, {"source", v.source},
                 {"note", "the stated porosity of the region; no process model predicts it"}});
        } else if (!r.process.empty()) {
            add("porosity", r.id, "not known", {{"note", "the process '" + r.process + "' leaves a porosity that is neither stated nor measured here"}});
        }
        if (r.microstructure && (!r.microstructure->texture.empty() || !r.microstructure->grainSizeDistribution.empty() || r.microstructure->grainSize))
            add("microstructural-variation", r.id, r.microstructure->provenance == "measured" ? "measured" : "metadata",
                {{"texture", r.microstructure->texture},
                 {"grainSizeDistribution", r.microstructure->grainSizeDistribution},
                 {"provenance", r.microstructure->provenance},
                 {"note", "recorded on the region's microstructure; its effect on a property enters only through a derivation or a measured value"}});
        if (!r.anisotropic.empty() && !r.process.empty())
            add("anisotropy", r.id, "metadata",
                {{"sets", [&] {
                      json kinds = json::array();
                      for (const auto& [kind, set] : r.anisotropic)
                          kinds.push_back(kind);
                      return kinds;
                  }()},
                 {"note", "the anisotropic property sets stated for the region as made; no process model produces them"}});
    }
    // Property variation: the process's stated repeatability, as a tolerance of what it makes.
    for (const auto& s : a.stacks)
        for (const auto& t : matter::processTolerances(a, s.id))
            add("property-variation", t.layerId, "metadata",
                {{"value", t.relative}, {"unit", "1"}, {"source", t.source},
                 {"note", "the relative standard deviation of the layer's thickness from the process's stated repeatability"}});
    // Interfacial stress stated on an interface, and what the manufacturing records measured.
    for (const auto& i : a.interfaces)
        if (i.residualStress)
            add("interfacial-stress", i.id, i.residualStress->provenance == "measured" ? "measured" : "metadata",
                {{"value", i.residualStress->value}, {"unit", "Pa"}, {"provenance", i.residualStress->provenance}, {"source", i.residualStress->source}});
    for (const auto& record : a.records) {
        if (record.measuredProperties.is_object() && !record.measuredProperties.empty())
            add("measured-properties", record.id, "measured", {{"values", record.measuredProperties}, {"batch", record.batch}, {"datasets", record.measuredDatasets}});
        if (record.inspections.is_array() && !record.inspections.empty())
            add("inspections", record.id, "measured", {{"values", record.inspections}, {"batch", record.batch}});
    }
    json processes = json::array();
    for (const auto& p : a.processes)
        processes.push_back(matter::describeProcess(p).toJson());
    return {{"architecture", a.id},
            {"reference", reference},
            {"effects", effects},
            {"counts", {{"simulated", simulated}, {"measured", measured}, {"metadata", metadata}, {"notKnown", unknown}}},
            {"processes", processes},
            {"note", "Simulated effects come from the model named with each; metadata is what a description states. There is no process simulation: "
                     "a porosity, an anisotropy or a microstructure is never predicted from a process here."}};
}

}  // namespace resonant::coupling
