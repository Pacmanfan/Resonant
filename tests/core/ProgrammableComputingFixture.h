// Field-programmable materials and a programmable computing design, for the programmable
// physical computing tests (Prompt 37, REQ-CHAT-20261128-163..172). Illustrative values: the
// limits and parameters are stated as such, not taken from a datasheet.
#pragma once

#include "computing/ComputingDesign.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>

namespace programmable_computing_test {

using namespace resonant;
using nlohmann::json;
using computing::exampleDesignJson;

// Three field-responsive materials (illustrative limits and parameters): a shunted PZT-5A layer
// (an implemented mechanism that changes the stiffness), a driven one (implemented, but it
// changes strain and prestress, not the stiffness) and a dielectric elastomer (an interface).
inline fpcm::FieldResponsiveMaterial shuntedLayer()
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt-shunted";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = "piezoelectric.shunt-stiffness";
    m.state = {{"electricField", "Electric field", "V/m", materialstate::VariableClass::Reversible, ""}};
    m.controls = {{"shunt", "shunt-impedance", "-", "the circuit across the electrodes"}};
    m.parameters["d31"] = {-1.71e-10, "C/N", "illustrative", "the PZT-5A handbook value with an illustrative spread", 0.05e-10, {}};
    return m;
}

inline fpcm::FieldResponsiveMaterial drivenLayer()
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt-driven";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = "piezoelectric.induced-strain";
    m.state = {{"electricField", "Electric field", "V/m", materialstate::VariableClass::Reversible, ""}};
    m.controls = {{"voltage", "electric-potential", "V", "top electrode against the bottom one"}};
    m.transition.kind = "first-order";
    m.transition.parameters["tau"] = {1e-6, "s", "assumed", "the drive circuit's R C (illustrative)", std::nullopt, {}};
    fpcm::Limit v;
    v.quantity = "electric-potential";
    v.unit = "V";
    v.validatedMin = -50.0;
    v.validatedMax = 100.0;
    v.documentedMin = -100.0;
    v.documentedMax = 200.0;
    v.hardMin = -150.0;
    v.hardMax = 400.0;
    v.source = "illustrative limits for a 0.5 mm layer";
    m.envelope.limits = {v};
    return m;
}

inline fpcm::FieldResponsiveMaterial elastomer()
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "elastomer";
    m.material = {"library", "mat-silicone", ""};
    m.mechanism = "electroactive.dielectric-elastomer";
    m.controls = {{"voltage", "electric-potential", "V", "across the film"}};
    return m;
}

inline fpcm::Workspace programmableMaterials()
{
    fpcm::Workspace w;
    w.materials = {shuntedLayer(), drivenLayer(), elastomer()};
    fpcm::ControlChannel drive;
    drive.id = "v-drive";
    drive.input = "voltage";
    drive.minimum = -100.0;
    drive.maximum = 300.0;
    w.channels = {drive};
    fpcm::ProgrammableRegion strips;
    strips.id = "strips";
    strips.material = "pzt-shunted";
    strips.length = 0.03;
    strips.width = 0.01;
    strips.thickness = 0.5e-3;
    strips.cellsX = 2;
    fpcm::ProgrammableRegion actuator;
    actuator.id = "actuator";
    actuator.material = "pzt-driven";
    actuator.length = 0.02;
    actuator.width = 0.01;
    actuator.thickness = 0.5e-3;
    actuator.electrodes = {{"e-top", "actuator", "top", 0.0, 0.0, 0.02, 0.01, "v-drive"}, {"e-ground", "actuator", "bottom", 0.0, 0.0, 0.02, 0.01, "ground"}};
    fpcm::ProgrammableRegion film;
    film.id = "film";
    film.material = "elastomer";
    film.length = 0.02;
    film.width = 0.02;
    film.thickness = 1e-4;
    w.regions = {strips, actuator, film};
    return w;
}

inline std::string revisionOf(const fpcm::Workspace& w, const std::string& material) { return w.material(material)->revision(); }

// The example design with a programmable device: two mass-spring resonators whose coupling spring
// is two shunted piezoelectric strips, and two configurations (open and short-circuited shunts).
inline json programmableDesign(const fpcm::Workspace& w)
{
    json d = exampleDesignJson();
    const std::string rev = revisionOf(w, "pzt-shunted");
    d["devices"].push_back(
        {{"id", "mech-programmable"},
         {"name", "Coupled resonators with a programmable coupling"},
         {"backend", "mechanical.lumped-network"},
         {"network",
          {{"nodes",
            {{{"id", "m1"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", 0.1}, {"stiffness", 4.0e4}}}},
             {{"id", "m2"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", 0.1}, {"stiffness", 5.7e4}}}}}},
           {"couplings", {{{"id", "k12"}, {"kind", "spring"}, {"from", "m1"}, {"to", "m2"}}}},
           {"inputs", {{{"id", "f1"}, {"node", "m1"}, {"quantity", "force"}}}},
           {"outputs", {{{"id", "x2"}, {"node", "m2"}, {"quantity", "displacement"}}}}}},
         {"encodings", {{{"kind", "amplitude"}, {"channels", {"f1"}}}}},
         {"programmableElements",
          {{{"id", "k12-strips"},
            {"target", "k12"},
            {"parameter", "stiffness"},
            {"region", "strips"},
            {"geometry", "axial-strip"},
            {"geometryParameters", {{"axis", "x"}}},
            {"materialRevision", rev}}}}});
    for (const char* kind : {"open", "short"})
        d["configurations"].push_back({{"id", std::string("prog-") + kind},
                                       {"device", "mech-programmable"},
                                       {"materialStates", {{{"region", "strips"}, {"shunt", {{"kind", kind}}}, {"materialRevision", rev}}}}});
    return d;
}

// The tunable resonator's mass (kg) and own damper (N s/m): a half-power bandwidth near 20 Hz
// (illustrative values).
inline constexpr double kTunableMass = 1.0, kTunableDamping = 125.0;

// One mass on the two shunted strips, its shunt declared as a material-state support (0 to 50 nF
// in 0.1 nF steps), with configurations open, short and two neighbouring capacitances.
inline json tunableDesign(const fpcm::Workspace& w)
{
    json d = exampleDesignJson();
    const std::string rev = revisionOf(w, "pzt-shunted");
    d["task"]["representations"].push_back({{"id", "unit-value"}, {"kind", "real-scalar"}, {"minimum", 0.0}, {"maximum", 1.0}});
    d["devices"].push_back({{"id", "tunable"},
                            {"backend", "mechanical.lumped-network"},
                            {"network",
                             {{"nodes", {{{"id", "r"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", kTunableMass}, {"damping", kTunableDamping}}}}}},
                              {"inputs", {{{"id", "f"}, {"node", "r"}, {"quantity", "force"}}}},
                              {"outputs", {{{"id", "x"}, {"node", "r"}, {"quantity", "displacement"}}}}}},
                            {"encodings",
                             {{{"kind", "amplitude"}, {"channels", {"f"}}},
                              {{"kind", "material-state"},
                               {"channels", {"r-strips"}},
                               {"limits", {{"control", "shunt-capacitance"}, {"minimum", 0.0}, {"maximum", 5e-8}, {"resolution", 1e-10}}}}}},
                            {"programmableElements",
                             {{{"id", "r-strips"}, {"target", "r"}, {"parameter", "stiffness"}, {"region", "strips"}, {"geometry", "axial-strip"},
                               {"materialRevision", rev}}}}});
    auto config = [&](const char* id, json shunt) {
        d["configurations"].push_back({{"id", id}, {"device", "tunable"}, {"materialStates", {{{"region", "strips"}, {"shunt", shunt}, {"materialRevision", rev}}}}});
    };
    config("t-open", {{"kind", "open"}});
    config("t-short", {{"kind", "short"}});
    config("t-c1", {{"kind", "capacitance"}, {"capacitance", 4.0e-9}});
    config("t-c2", {{"kind", "capacitance"}, {"capacitance", 4.1e-9}});
    d["encodings"].push_back({{"id", "r-tuning"},
                              {"kind", "material-state"},
                              {"representation", "unit-value"},
                              {"device", "tunable"},
                              {"channels", {"r-strips"}},
                              {"parameters", {{"base", "t-open"}}}});
    return d;
}

}  // namespace programmable_computing_test
