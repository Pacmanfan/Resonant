#include "coupling/LaboratoryModels.h"

#include "coupling/ElectricBellLaboratory.h"
#include "coupling/HarvesterLaboratory.h"

#include "coupling/MatterAnalyses.h"
#include "coupling/MatterMicrostructure.h"
#include "coupling/ProgrammableLaboratory.h"
#include "matter/MatterArchitecture.h"

#include "conversion/Photovoltaic.h"
#include "coupling/ComputingExperiment.h"
#include "coupling/FpcmLaboratory.h"
#include "coupling/DistributedLaboratory.h"
#include "coupling/MaterialStateModels.h"
#include "coupling/StateEvolution.h"
#include "electromagnetics/LayeredMedia.h"
#include "manipulators/Helmholtz.h"
#include "mechanics/Magnetostrictive.h"
#include "thermal/Thermoelectric.h"
#include "functional/FunctionalStructure.h"
#include "functional/FunctionalStudy.h"
#include "mechanics/Plasticity.h"
#include "multiphysics/PhysicalSystem.h"
#include "optimization/Persistence.h"
#include "oscillators/LumpedNetwork.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;
namespace ex = experiments;

namespace {

constexpr double kPi = 3.14159265358979323846;

double interpolate(const std::vector<double>& x, const std::vector<double>& y, double at)
{
    const auto it = std::lower_bound(x.begin(), x.end(), at);
    if (it == x.begin())
        return y.front();
    if (it == x.end())
        return y.back();
    const size_t k = static_cast<size_t>(it - x.begin());
    const double t = (at - x[k - 1]) / (x[k] - x[k - 1]);
    return y[k - 1] + t * (y[k] - y[k - 1]);
}

double param(const std::map<std::string, double>& p, const std::string& id, double fallback)
{
    const auto it = p.find(id);
    return it == p.end() ? fallback : it->second;
}

LabModelParameter mp(std::string id, std::string label, std::string unit, double value, double lower, double upper, std::string meaning)
{
    return {std::move(id), std::move(label), std::move(unit), std::move(meaning), value, lower, upper};
}

// --- resonator ------------------------------------------------------------------------------------

Result<oscillators::Network> networkFor(const json& cfg, const std::map<std::string, double>& p)
{
    using R = Result<oscillators::Network>;
    oscillators::Network n;
    if (cfg.contains("network")) {
        const json& j = cfg["network"];
        n.names = j.value("names", std::vector<std::string>{});
        n.masses = j.value("masses", std::vector<double>{});
        for (const json& s : j.value("springs", json::array()))
            n.springs.push_back({s.value("name", std::string()), s.value("i", 0), s.value("j", -1), s.value("k", 0.0)});
        for (const json& d : j.value("dampers", json::array()))
            n.dampers.push_back({d.value("mechanism", std::string("viscous")), d.value("i", 0), d.value("j", -1), d.value("c", 0.0)});
        for (size_t i = 0; i < n.masses.size(); ++i)
            n.masses[i] = param(p, "masses." + std::to_string(i), n.masses[i]);
        for (size_t i = 0; i < n.springs.size(); ++i)
            n.springs[i].k = param(p, "springs." + std::to_string(i), n.springs[i].k);
        for (size_t i = 0; i < n.dampers.size(); ++i)
            n.dampers[i].c = param(p, "dampers." + std::to_string(i), n.dampers[i].c);
    } else {
        n.names = {"resonator"};
        n.masses = {param(p, "mass", cfg.value("mass", 1.0))};
        n.springs = {{"stiffness", 0, -1, param(p, "stiffness", cfg.value("stiffness", 1.0e4))}};
        n.dampers = {{"damping", 0, -1, param(p, "damping", cfg.value("damping", 1.0))}};
    }
    if (Status v = n.validate(); !v)
        return R::failure(v.message());
    return n;
}

std::vector<LabModelParameter> resonatorParameters(const json& cfg)
{
    std::vector<LabModelParameter> out;
    if (cfg.contains("network")) {
        const json& j = cfg["network"];
        const auto masses = j.value("masses", std::vector<double>{});
        for (size_t i = 0; i < masses.size(); ++i)
            out.push_back(mp("masses." + std::to_string(i), "Mass " + std::to_string(i), "kg", masses[i], 0.0, 1e300, "a lumped mass"));
        size_t i = 0;
        for (const json& s : j.value("springs", json::array()))
            out.push_back(mp("springs." + std::to_string(i++), "Stiffness " + s.value("name", std::string()), "N/m", s.value("k", 0.0), 0.0, 1e300,
                             "a spring's stiffness"));
        i = 0;
        for (const json& d : j.value("dampers", json::array()))
            out.push_back(mp("dampers." + std::to_string(i++), "Damping " + d.value("mechanism", std::string()), "N s/m", d.value("c", 0.0), 0.0, 1e300,
                             "a damper's coefficient"));
        return out;
    }
    return {mp("mass", "Mass", "kg", cfg.value("mass", 1.0), 0.0, 1e300, "the moving mass"),
            mp("stiffness", "Stiffness", "N/m", cfg.value("stiffness", 1.0e4), 0.0, 1e300, "the restoring stiffness"),
            mp("damping", "Damping", "N s/m", cfg.value("damping", 1.0), 0.0, 1e300, "the viscous damping coefficient")};
}

Result<Prediction> predictResonator(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& f)
{
    using R = Result<Prediction>;
    auto net = networkFor(cfg, p);
    if (!net)
        return R::failure(net.message());
    const int drive = cfg.value("drive", 0), at = cfg.value("coordinate", 0);
    if (drive < 0 || drive >= net.value().size() || at < 0 || at >= net.value().size())
        return R::failure("the drive or response coordinate is not in the network");
    std::vector<std::complex<double>> force(static_cast<size_t>(net.value().size()), 0.0);
    force[static_cast<size_t>(drive)] = 1.0;
    std::vector<double> positive;
    for (double x : f)
        if (!(x > 0.0))
            return R::failure("a driven response needs positive frequencies");
    auto pts = oscillators::drivenResponse(net.value(), force, f);
    if (!pts)
        return R::failure(pts.message());
    const std::string response = cfg.value("response", std::string("receptance"));
    Prediction out;
    out.complex = true;
    out.axis = f;
    out.model = "resonator.lumped";
    out.solver = "oscillators.lumped-network (harmonic response)";
    out.quantity.per = ex::Quantity::Force;
    for (size_t k = 0; k < f.size(); ++k) {
        const std::complex<double> x = pts.value()[k].displacement[static_cast<size_t>(at)];
        const std::complex<double> jw(0.0, 2.0 * kPi * f[k]);
        out.values.push_back(response == "mobility" ? jw * x : response == "accelerance" ? jw * jw * x : x);
    }
    out.quantity.quantity = response == "mobility" ? ex::Quantity::Velocity : response == "accelerance" ? ex::Quantity::Acceleration : ex::Quantity::Displacement;
    if (response != "receptance" && response != "mobility" && response != "accelerance")
        return R::failure("the response is receptance, mobility or accelerance");
    out.unit = out.quantity.unit();
    return out;
}

// --- layered electromagnetics -------------------------------------------------------------------

std::vector<LabModelParameter> layeredParameters(const json& cfg)
{
    std::vector<LabModelParameter> out;
    for (const json& l : cfg.value("layers", json::array())) {
        const std::string n = l.value("name", std::string("layer"));
        out.push_back(mp(n + ".permittivity", n + ": relative permittivity", "1", l.value("permittivity", 1.0), 1.0, 1e4, "the real relative permittivity"));
        out.push_back(mp(n + ".lossTangent", n + ": loss tangent", "1", l.value("lossTangent", 0.0), 0.0, 10.0, "the dielectric loss tangent"));
        out.push_back(mp(n + ".thickness", n + ": thickness", "m", l.value("thickness", 0.0), 0.0, 10.0, "the layer's thickness"));
    }
    return out;
}

Result<Prediction> predictLayered(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& f)
{
    using R = Result<Prediction>;
    Prediction out;
    out.complex = true;
    out.axis = f;
    out.model = "em.layered-reflection";
    out.solver = em::kLayeredSolverId;
    out.quantity.quantity = ex::Quantity::ScatteringParameter;
    out.unit = "1";
    for (double freq : f) {
        em::LayeredProblem prob;
        prob.frequencyHz = freq;
        prob.incidentIntensity = 1.0;
        for (const json& l : cfg.value("layers", json::array())) {
            em::MediumLayer m;
            m.name = l.value("name", std::string("layer"));
            m.permittivityReal = param(p, m.name + ".permittivity", l.value("permittivity", 1.0));
            m.lossTangent = param(p, m.name + ".lossTangent", l.value("lossTangent", 0.0));
            m.thickness = param(p, m.name + ".thickness", l.value("thickness", 0.0));
            m.conductivity = l.value("conductivity", 0.0);
            m.permeability = l.value("permeability", 1.0);
            prob.layers.push_back(m);
        }
        if (cfg.value("backing", std::string("air")) == "metal") {
            em::MediumLayer metal;
            metal.name = "metal backing";
            metal.thickness = 1e-4;
            metal.conductivity = 5.8e7;
            prob.layers.push_back(metal);
        }
        auto s = em::LayeredSolution::solve(prob);
        if (!s)
            return R::failure(s.message());
        out.values.push_back(s.value().reflection());
    }
    return out;
}

// --- thermal evolution ----------------------------------------------------------------------------

Result<multiphysics::PhysicalSystem> systemOf(const Project& p, const std::string& id)
{
    for (const json& j : p.extensions.value("multiphysics", json::object()).value("systems", json::array()))
        if (j.value("id", std::string()) == id)
            return multiphysics::PhysicalSystem::fromJson(j);
    return Result<multiphysics::PhysicalSystem>::failure("there is no physical system '" + id + "'");
}

std::vector<LabModelParameter> thermalParameters(const json& cfg, const Project& p)
{
    std::vector<LabModelParameter> out;
    auto sys = systemOf(p, cfg.value("system", std::string()));
    if (!sys)
        return out;
    for (const auto& r : sys.value().regions) {
        const Material* m = p.materials.find(Id(r.materialId));
        if (!m)
            continue;
        for (const char* key : {"thermalConductivity", "density", "specificHeat"}) {
            const PropertyValue* v = m->property(PhysicsDomain::Thermal, key);
            if (v)
                out.push_back(mp(r.materialId + ".thermal." + key, r.name + ": " + key, std::string(key) == "density" ? "kg/m^3"
                                                                                       : std::string(key) == "specificHeat" ? "J/(kg K)"
                                                                                                                              : "W/(m K)",
                                 v->value, 0.0, 1e300, "a thermal property of the region's material"));
        }
    }
    return out;
}

Result<Prediction> predictThermal(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& t, const Project& project,
                                  JobContext* ctx)
{
    using R = Result<Prediction>;
    auto sys = systemOf(project, cfg.value("system", std::string()));
    if (!sys)
        return R::failure(sys.message());
    MaterialLibrary lib = project.materials;
    for (const auto& [id, value] : p) {
        const auto a = id.find('.'), b = id.find('.', a + 1);
        if (a == std::string::npos || b == std::string::npos)
            return R::failure("a thermal parameter is <material>.thermal.<key>: '" + id + "'");
        Material* m = lib.findMutable(Id(id.substr(0, a)));
        if (!m)
            return R::failure("there is no material '" + id.substr(0, a) + "'");
        const PropertyValue* old = m->property(PhysicsDomain::Thermal, id.substr(b + 1));
        PropertyValue v = old ? *old : PropertyValue{};
        v.value = value;
        if (Status s = m->setProperty(PhysicsDomain::Thermal, id.substr(b + 1), v); !s)
            return R::failure(s.message());
    }
    EvolutionSettings s;
    s.duration = cfg.value("duration", t.empty() ? 60.0 : t.back());
    s.steps = cfg.value("steps", 20);
    s.substeps = cfg.value("substeps", 4);
    auto doc = evolveSystem(sys.value(), lib, s, ctx);
    if (!doc)
        return R::failure(doc.message());
    const auto z = doc.value().value("positions", std::vector<double>{});
    const double at = cfg.value("position", z.empty() ? 0.0 : z.back());
    std::vector<double> times{0.0}, temps;
    const double ambient = sys.value().ambientTemperature;
    temps.push_back(cfg.value("initialTemperature", ambient));
    for (const json& step : doc.value()["history"]) {
        const auto T = step.value("temperature", std::vector<double>{});
        if (T.size() != z.size() || T.empty())
            return R::failure("the evolution has no temperature field");
        times.push_back(step.value("time", 0.0));
        temps.push_back(interpolate(z, T, at));
    }
    Prediction out;
    out.axis = t;
    out.model = "thermal.evolution-probe";
    out.solver = "coupling.state-evolution (coupled engine per step)";
    out.quantity.quantity = ex::Quantity::Temperature;
    out.unit = "K";
    for (double x : t)
        out.values.push_back(interpolate(times, temps, x));
    out.details = {{"position", at}, {"steps", s.steps}, {"duration", s.duration}};
    return out;
}

// --- J2 material point ----------------------------------------------------------------------------

Result<Prediction> predictJ2(const std::map<std::string, double>& p, const json& cfg, const std::vector<double>& strain)
{
    using R = Result<Prediction>;
    mechanics::J2Parameters m;
    m.youngsModulus = param(p, "youngsModulus", cfg.value("youngsModulus", 200e9));
    m.poissonsRatio = param(p, "poissonsRatio", cfg.value("poissonsRatio", 0.3));
    m.yieldStress = param(p, "yieldStress", cfg.value("yieldStress", 250e6));
    m.isotropicHardening = param(p, "isotropicHardening", cfg.value("isotropicHardening", 2e9));
    m.kinematicHardening = param(p, "kinematicHardening", cfg.value("kinematicHardening", 0.0));
    if (Status v = m.validate(); !v)
        return R::failure(v.message());
    Prediction out;
    out.axis = strain;
    out.model = "material-state.j2-uniaxial";
    out.solver = "mechanics.j2 (radial return, uniaxial stress)";
    out.quantity.quantity = ex::Quantity::Stress;
    out.unit = "Pa";
    mechanics::J2State c;
    mechanics::Vec6 guess = mechanics::Vec6::Zero();
    for (double e : strain) {
        auto u = mechanics::j2Uniaxial(m, c, e, guess);
        if (!u)
            return R::failure(u.message());
        c = u.value().response.state;
        guess = u.value().strain;
        out.values.push_back(u.value().stress);
    }
    return out;
}

// --- functional structures, materials, design revisions --------------------------------------------

Result<json> structureDocument(const Project& p, const std::string& id)
{
    for (const json& s : p.extensions.value(functional::kExtension, json::object()).value("structures", json::array()))
        if (s.value("id", std::string()) == id)
            return s;
    return Result<json>::failure("there is no functional structure '" + id + "'");
}

Result<Prediction> predictMetric(const json& cfg, const std::map<std::string, double>& p, const Project& project, JobContext* ctx)
{
    using R = Result<Prediction>;
    auto doc = structureDocument(project, cfg.value("structure", std::string()));
    if (!doc)
        return R::failure(doc.message());
    const json s = doc.value();
    auto structure = functional::FunctionalStructure::fromJson(s);
    if (!structure)
        return R::failure(structure.message());
    // Parameter values applied as a sweep would: to a copy of the project (and the structure), never the project.
    functional::Values values(p.begin(), p.end());
    std::unique_ptr<Project> changed;
    functional::FunctionalStructure applied = structure.value();
    if (!values.empty()) {
        auto w = functional::withParameters(structure.value(), project, values);
        if (!w)
            return R::failure(w.message());
        changed = std::move(w.value().first);
        applied = w.value().second;
    }
    auto r = functional::analyzeDocument(applied, changed ? *changed : project, functional::AnalysisRegistry::instance(), cfg.value("analysisModel", std::string()),
                                         ctx);
    if (!r)
        return R::failure(r.message());
    const std::string key = cfg.value("metric", std::string());
    for (const json& m : r.value().value("metrics", json::array()))
        if (m.value("key", std::string()) == key) {
            Prediction out;
            out.scalar = true;
            out.model = "functional.metric";
            out.solver = r.value().value("model", json::object()).value("id", std::string("functional analysis"));
            out.values = {m.value("value", 0.0)};
            out.unit = m.value("unit", std::string("1"));
            out.details = {{"structure", s.value("id", std::string())}, {"metric", key}, {"label", m.value("label", key)}};
            return out;
        }
    return R::failure("the analysis has no metric '" + key + "'");
}

// --- matter.stack-metric (REQ-CHAT-20261127-001, RES-FAM-018) ----------------------------------
// Parameters: the stack's layer thicknesses ("layer.<i>.thickness"), its interface model
// parameters ("interface.<id>.<model>.<key>") and the values stated on its regions
// ("region.<id>.<domain.key>"): what a measurement can calibrate.

Result<matter::Architecture> architectureOf(const json& cfg, const Project& project)
{
    auto w = matter::workspaceOf(project);
    if (!w)
        return Result<matter::Architecture>::failure(w.message());
    const matter::Architecture* a = w.value().find(cfg.value("architecture", std::string()));
    if (!a)
        return Result<matter::Architecture>::failure("there is no architecture '" + cfg.value("architecture", std::string()) + "'");
    if (!a->stack(cfg.value("stack", std::string())))
        return Result<matter::Architecture>::failure("the architecture has no stack '" + cfg.value("stack", std::string()) + "'");
    return *a;
}

Result<std::vector<LabModelParameter>> matterParameters(const json& cfg, const Project& project)
{
    using R = Result<std::vector<LabModelParameter>>;
    auto a = architectureOf(cfg, project);
    if (!a)
        return R::failure(a.message());
    std::vector<LabModelParameter> out;
    const matter::Stack& s = *a.value().stack(cfg.value("stack", std::string()));
    for (size_t i = 0; i < s.layers.size(); ++i)
        out.push_back(mp("layer." + std::to_string(i) + ".thickness", "Thickness of " + s.layers[i].id, "m", s.layers[i].thickness, 1e-9, 1.0,
                         "the layer's thickness"));
    for (const auto& in : a.value().interfaces)
        for (const auto& m : in.models)
            for (const auto& [key, v] : m.parameters)
                out.push_back(mp("interface." + in.id + "." + m.kind + "." + key, key + " of " + in.id, v.unit, v.value, 0.0, 1e300,
                                 "an interface model parameter (" + m.kind + ")"));
    for (const auto& r : a.value().regions)
        for (const auto& [key, v] : r.properties)
            out.push_back(mp("region." + r.id + "." + key, key + " of " + r.id, v.unit, v.value, 0.0, 1e300, "a value stated on the region"));
    return out;
}

Result<Prediction> predictMatter(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& axis, const Project& project)
{
    using R = Result<Prediction>;
    auto base = architectureOf(cfg, project);
    if (!base)
        return R::failure(base.message());
    matter::Architecture a = base.value();
    matter::Stack& s = *a.stack(cfg.value("stack", std::string()));
    for (const auto& [key, value] : p) {
        bool applied = false;
        if (key.rfind("layer.", 0) == 0) {
            const size_t dot = key.find('.', 6);
            const size_t i = static_cast<size_t>(std::stoul(key.substr(6, dot - 6)));
            if (i < s.layers.size() && key.substr(dot + 1) == "thickness") {
                s.layers[i].thickness = value;
                applied = true;
            }
        } else if (key.rfind("interface.", 0) == 0) {
            for (auto& in : a.interfaces)
                for (auto& m : in.models)
                    for (auto& [pk, pv] : m.parameters)
                        if (key == "interface." + in.id + "." + m.kind + "." + pk) {
                            pv.value = value;
                            applied = true;
                        }
        } else if (key.rfind("region.", 0) == 0) {
            for (auto& r : a.regions)
                for (auto& [pk, pv] : r.properties)
                    if (key == "region." + r.id + "." + pk) {
                        pv.value = value;
                        applied = true;
                    }
        }
        if (!applied)
            return R::failure("'" + key + "' is not a parameter of the architecture");
    }
    const std::string analysis = cfg.value("analysis", std::string()), metric = cfg.value("metric", std::string());
    const std::string axisOption = cfg.value("axisOption", std::string());
    json options = cfg.value("options", json::object());
    Prediction out;
    out.model = "matter.stack-metric";
    out.solver = analysis;
    out.details = {{"architecture", a.id}, {"stack", s.id}, {"analysis", analysis}, {"metric", metric}};
    auto evaluate = [&](const json& o) -> Result<double> {
        auto r = analyzeStack(a, s.id, analysis, o, project.materials);
        if (!r)
            return Result<double>::failure(r.message());
        const json& m = r.value()["metrics"];
        if (!m.contains(metric) || !m[metric].is_number())
            return Result<double>::failure("the " + analysis + " analysis reports no metric '" + metric + "'");
        return m[metric].get<double>();
    };
    if (axisOption.empty() || axis.empty()) {
        auto v = evaluate(options);
        if (!v)
            return R::failure(v.message());
        out.scalar = true;
        out.values = {v.value()};
        return out;
    }
    out.axis = axis;
    for (double x : axis) {
        json o = options;
        o[axisOption] = x;
        auto v = evaluate(o);
        if (!v)
            return R::failure(v.message());
        out.values.emplace_back(v.value(), 0.0);
    }
    return out;
}

// --- matter.cell-property (REQ-CHAT-20261128-108, RES-FAM-052) -----------------------------------
// One effective property of a feature's cell, by homogenizing its voxel model: what a
// measured modulus or conductivity of an architected specimen is compared with. Parameters:
// the feature's dimensions ("feature.<id>.<key>"). The constituents' own properties are the
// library materials' and are not parameters here.

Result<matter::Architecture> architectureWithFeature(const json& cfg, const Project& project)
{
    using R = Result<matter::Architecture>;
    auto w = matter::workspaceOf(project);
    if (!w)
        return R::failure(w.message());
    const matter::Architecture* a = w.value().find(cfg.value("architecture", std::string()));
    if (!a)
        return R::failure("there is no architecture '" + cfg.value("architecture", std::string()) + "'");
    if (!a->feature(cfg.value("feature", std::string())))
        return R::failure("the architecture has no feature '" + cfg.value("feature", std::string()) + "'");
    return *a;
}

Result<std::vector<LabModelParameter>> cellParameters(const json& cfg, const Project& project)
{
    using R = Result<std::vector<LabModelParameter>>;
    auto a = architectureWithFeature(cfg, project);
    if (!a)
        return R::failure(a.message());
    const matter::Feature& f = *a.value().feature(cfg.value("feature", std::string()));
    std::vector<LabModelParameter> out;
    for (const auto& [key, v] : f.dimensions)
        out.push_back(mp("feature." + f.id + "." + key, key + " of " + f.id, v.unit, v.value, 0.0, 1e300, "a dimension of the feature"));
    return out;
}

Result<Prediction> predictCell(const json& cfg, const std::map<std::string, double>& p, const Project& project)
{
    using R = Result<Prediction>;
    auto base = architectureWithFeature(cfg, project);
    if (!base)
        return R::failure(base.message());
    matter::Architecture a = base.value();
    const std::string featureId = cfg.value("feature", std::string());
    for (auto& f : a.features) {
        if (f.id != featureId)
            continue;
        for (const auto& [key, value] : p) {
            const std::string prefix = "feature." + f.id + ".";
            auto it = key.rfind(prefix, 0) == 0 ? f.dimensions.find(key.substr(prefix.size())) : f.dimensions.end();
            if (it == f.dimensions.end())
                return R::failure("'" + key + "' is not a dimension of the feature '" + f.id + "'");
            it->second.value = value;
        }
    }
    const std::string quantity = cfg.value("quantity", std::string("E1"));
    static const std::map<std::string, std::pair<std::string, std::string>> known{
        {"E1", {"elastic", "Pa"}}, {"E2", {"elastic", "Pa"}}, {"E3", {"elastic", "Pa"}}, {"G12", {"elastic", "Pa"}}, {"density", {"elastic", "kg/m^3"}},
        {"k11", {"thermal", "W/(m K)"}}, {"k22", {"thermal", "W/(m K)"}}, {"k33", {"thermal", "W/(m K)"}}};
    const auto k = known.find(quantity);
    if (k == known.end())
        return R::failure("the cell's quantity is E1, E2, E3, G12, density, k11, k22 or k33, not '" + quantity + "'");
    json options{{"feature", featureId}, {"property", k->second.first}, {"voxels", cfg.value("voxels", 12)}, {"partialVolumes", true}};
    if (cfg.contains("voidConductivity"))
        options["voidConductivity"] = cfg["voidConductivity"];
    auto h = homogenizeMicrostructure(a, project, options);
    if (!h)
        return R::failure(h.message());
    Prediction out;
    out.model = "matter.cell-property";
    out.solver = k->second.first == "elastic" ? "rve.elastic-stiffness" : "potential homogenization";
    out.scalar = true;
    out.unit = k->second.second;
    double value = 0.0;
    bool reliable = true;
    if (k->second.first == "elastic") {
        const json& d = h.value()["derivation"];
        reliable = d.value("reliable", false);
        if (quantity == "density") {
            for (const json& prop : d["properties"])
                if (prop["key"] == "density")
                    value = prop["value"].get<double>();
        } else {
            value = d["engineeringConstants"][quantity].get<double>();
        }
    } else {
        const int i = quantity[1] - '1';
        value = h.value()["tensor"][i][i].get<double>();
        reliable = h.value().value("reliable", false);
    }
    out.values = {value};
    out.details = {{"architecture", a.id}, {"feature", featureId}, {"quantity", quantity}, {"voxels", options["voxels"]}, {"reliable", reliable},
                   {"note", reliable ? "homogenized on a voxel model that resolves the feature"
                                     : "the voxel model does not resolve the feature at this resolution: the value is not converged"}};
    return out;
}

// --- the other measurement domains (RES-LAB-019) ---------------------------------------------------

double num(const json& cfg, const char* key, double fallback)
{
    const auto it = cfg.find(key);
    return it != cfg.end() && it->is_number() ? it->get<double>() : fallback;
}

// Acoustic: a Helmholtz resonator's pressure gain.
std::vector<LabModelParameter> helmholtzParameters(const json& cfg)
{
    return {mp("cavityRadius", "Cavity radius", "m", num(cfg, "cavityRadius", 0.05), 1e-4, 10.0, "the cylindrical cavity's radius"),
            mp("cavityLength", "Cavity length", "m", num(cfg, "cavityLength", 0.1), 1e-4, 10.0, "the cylindrical cavity's length"),
            mp("neckRadius", "Neck radius", "m", num(cfg, "neckRadius", 0.01), 1e-5, 1.0, "the neck's radius"),
            mp("neckLength", "Neck length", "m", num(cfg, "neckLength", 0.03), 1e-5, 1.0, "the neck's physical length (end corrections added by the model)"),
            mp("soundSpeed", "Speed of sound", "m/s", num(cfg, "soundSpeed", 343.0), 100.0, 2000.0, "of the gas"),
            mp("viscosity", "Dynamic viscosity", "Pa s", num(cfg, "viscosity", 1.81e-5), 1e-7, 1e-2, "of the gas: the neck's viscous loss")};
}

Result<Prediction> predictHelmholtz(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& f)
{
    using R = Result<Prediction>;
    manipulators::HelmholtzSpec s;
    s.cavityRadius = param(p, "cavityRadius", num(cfg, "cavityRadius", 0.05));
    s.cavityLength = param(p, "cavityLength", num(cfg, "cavityLength", 0.1));
    s.neckRadius = param(p, "neckRadius", num(cfg, "neckRadius", 0.01));
    s.neckLength = param(p, "neckLength", num(cfg, "neckLength", 0.03));
    s.soundSpeed = param(p, "soundSpeed", num(cfg, "soundSpeed", 343.0));
    s.viscosity = param(p, "viscosity", num(cfg, "viscosity", 1.81e-5));
    s.density = num(cfg, "density", 1.204);
    s.flanged = cfg.value("flanged", true);
    s.radiationLoss = cfg.value("radiationLoss", true);
    s.viscousLoss = cfg.value("viscousLoss", true);
    if (Status st = s.validate(); !st)
        return R::failure(st.message());
    auto a = manipulators::analyzeHelmholtz(s);
    if (!a)
        return R::failure(a.message());
    Prediction out;
    out.axis = f;
    out.model = "acoustic.helmholtz-gain";
    out.axisQuantity = "frequency";
    out.axisUnit = "Hz";
    out.statesQuantity = true;
    out.solver = "manipulators.helmholtz (lumped)";
    out.quantity.quantity = ex::Quantity::Pressure;
    out.quantity.per = ex::Quantity::Pressure;
    out.unit = "1";
    for (double x : f)
        out.values.push_back(manipulators::helmholtzPressureGain(s, x));
    out.details = {{"resonanceHz", a.value().frequencyHz}, {"quality", a.value().quality}, {"neckKa", a.value().neckKa}, {"warnings", a.value().warnings},
                   {"assumptions", json::array({"lumped: the cavity and neck small against the wavelength", "the mouth's pressure is twice the incident (flanged)"})}};
    return out;
}

// Magnetic and electrical: a magnetostrictive harvester.
Result<mechanics::MagnetostrictiveRod> rodOf(const json& cfg, const std::map<std::string, double>& p)
{
    using R = Result<mechanics::MagnetostrictiveRod>;
    mechanics::MagnetostrictiveRod rod;
    rod.material = mechanics::PiezomagneticConstants::terfenolD();
    const json m = cfg.value("material", json::object());
    rod.material.complianceH = num(m, "complianceH", rod.material.complianceH);
    rod.material.d33 = num(m, "d33", rod.material.d33);
    rod.material.permeabilityT = num(m, "permeabilityT", rod.material.permeabilityT);
    rod.material.density = num(m, "density", rod.material.density);
    rod.material.linearFieldLimit = num(m, "linearFieldLimit", rod.material.linearFieldLimit);
    if (m.contains("name"))
        rod.material.name = m.value("name", std::string());
    rod.material.complianceH = param(p, "complianceH", rod.material.complianceH);
    rod.material.d33 = param(p, "d33", rod.material.d33);
    rod.material.permeabilityT = param(p, "permeabilityT", rod.material.permeabilityT);
    rod.length = num(cfg, "length", 0.05);
    rod.area = num(cfg, "area", 1e-4);
    rod.turns = cfg.value("turns", 500);
    rod.coilResistance = param(p, "coilResistance", num(cfg, "coilResistance", 2.0));
    rod.tipMass = param(p, "tipMass", num(cfg, "tipMass", 0.2));
    rod.dampingRatio = param(p, "dampingRatio", num(cfg, "dampingRatio", 0.02));
    if (Status st = rod.validate(); !st)
        return R::failure(st.message());
    return rod;
}

std::vector<LabModelParameter> magnetostrictiveParameters(const json& cfg)
{
    auto rod = rodOf(cfg, {});
    const mechanics::MagnetostrictiveRod r = rod ? rod.value() : mechanics::MagnetostrictiveRod{};
    return {mp("d33", "Piezomagnetic constant d33", "m/A", r.material.d33, 1e-10, 1e-6, "strain per field about the bias"),
            mp("complianceH", "Compliance s^H_33", "1/Pa", r.material.complianceH, 1e-13, 1e-9, "at constant field"),
            mp("permeabilityT", "Permeability mu^T_33", "H/m", r.material.permeabilityT, 1e-7, 1e-3, "at constant stress"),
            mp("dampingRatio", "Damping ratio", "1", r.dampingRatio, 1e-5, 0.5, "viscous, of the open-coil mode"),
            mp("tipMass", "Tip mass", "kg", r.tipMass, 1e-6, 100.0, "the mass the rod carries"),
            mp("coilResistance", "Coil resistance", "ohm", r.coilResistance, 0.0, 1e6, "the winding's resistance")};
}

Result<Prediction> predictMagnetostrictive(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& f)
{
    using R = Result<Prediction>;
    auto rod = rodOf(cfg, p);
    if (!rod)
        return R::failure(rod.message());
    auto m = mechanics::magnetostrictiveModel(rod.value());
    if (!m)
        return R::failure(m.message());
    const std::string output = cfg.value("output", std::string("voltage"));
    const double load = num(cfg, "load", 100.0), acceleration = num(cfg, "acceleration", 1.0);
    if (!(load > 0.0) || !(acceleration > 0.0))
        return R::failure("the harvester needs a positive load (ohm) and base acceleration amplitude (m/s^2)");
    Prediction out;
    out.axis = f;
    out.model = "magnetic.magnetostrictive-harvester";
    out.axisQuantity = "frequency";
    out.axisUnit = "Hz";
    out.statesQuantity = true;
    out.solver = "mechanics.magnetostrictive (linear about the bias)";
    if (output == "voltage")
        out.quantity.quantity = ex::Quantity::Voltage, out.unit = "V";
    else if (output == "current")
        out.quantity.quantity = ex::Quantity::Current, out.unit = "A";
    else if (output == "power")
        out.quantity.quantity = ex::Quantity::Power, out.unit = "W";
    else if (output == "field")
        out.quantity.quantity = ex::Quantity::MagneticField, out.unit = "A/m";
    else
        return R::failure("unknown output '" + output + "' (voltage, current, power or field)");
    int outside = 0;
    for (double x : f) {
        const auto h = mechanics::magnetostrictiveHarvester(rod.value(), m.value(), x, load, acceleration);
        if (!h.withinLinearRange)
            ++outside;
        const double v = output == "voltage" ? std::abs(h.current) * load
                         : output == "current" ? std::abs(h.current)
                         : output == "power"   ? h.loadPower
                                               : h.dynamicField;
        out.values.push_back(v);
    }
    out.details = {{"openCoilHz", m.value().openCoilHz}, {"couplingSquared", m.value().couplingSquared}, {"load", load}, {"acceleration", acceleration},
                   {"amplitudes", "peak amplitudes; the power is the time average"},
                   {"pointsOutsideLinearRange", outside}, {"assumptions", m.value().assumptions}};
    if (outside > 0)
        out.details["warning"] = std::to_string(outside) + " point(s) drive the coil's field beyond the linear range: the model is not claimed there";
    return out;
}

// Electrical: a thermoelectric generator.
std::vector<LabModelParameter> thermoelectricParameters(const json& cfg)
{
    const json pl = cfg.value("p", json::object()), nl = cfg.value("n", json::object());
    return {mp("seebeckP", "Seebeck coefficient, p leg", "V/K", num(pl, "seebeck", 2e-4), 1e-6, 1e-2, "constant over the temperature range"),
            mp("seebeckN", "Seebeck coefficient, n leg", "V/K", num(nl, "seebeck", -2e-4), -1e-2, -1e-6, "constant (negative)"),
            mp("resistivityP", "Resistivity, p leg", "ohm m", num(pl, "resistivity", 1e-5), 1e-9, 1.0, "constant"),
            mp("resistivityN", "Resistivity, n leg", "ohm m", num(nl, "resistivity", 1e-5), 1e-9, 1.0, "constant"),
            mp("conductivityP", "Thermal conductivity, p leg", "W/(m K)", num(pl, "conductivity", 1.5), 1e-3, 1e3, "constant"),
            mp("conductivityN", "Thermal conductivity, n leg", "W/(m K)", num(nl, "conductivity", 1.5), 1e-3, 1e3, "constant"),
            mp("contactResistance", "Contact resistance", "ohm", num(cfg, "contactResistance", 0.0), 0.0, 1e3, "electrical, per couple")};
}

Result<Prediction> predictThermoelectric(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& axis)
{
    using R = Result<Prediction>;
    const auto leg = [&](const char* key, const char* suffix, double seebeck) {
        const json l = cfg.value(key, json::object());
        thermal::ThermoelectricLeg out;
        out.name = key;
        out.length = num(l, "length", 2e-3);
        out.area = num(l, "area", 4e-6);
        out.seebeck = thermal::TemperatureFunction::constant(param(p, std::string("seebeck") + suffix, num(l, "seebeck", seebeck)));
        out.resistivity = thermal::TemperatureFunction::constant(param(p, std::string("resistivity") + suffix, num(l, "resistivity", 1e-5)));
        out.conductivity = thermal::TemperatureFunction::constant(param(p, std::string("conductivity") + suffix, num(l, "conductivity", 1.5)));
        return out;
    };
    thermal::ThermoelectricCouple c;
    c.p = leg("p", "P", 2e-4);
    c.n = leg("n", "N", -2e-4);
    c.contactResistance = param(p, "contactResistance", num(cfg, "contactResistance", 0.0));
    c.couples = cfg.value("couples", 1);
    if (Status st = c.validate(); !st)
        return R::failure(st.message());
    const std::string sweep = cfg.value("axis", std::string("load"));
    const std::string output = cfg.value("output", std::string("voltage"));
    Prediction out;
    out.axis = axis;
    out.model = "electrical.thermoelectric-generator";
    out.statesQuantity = true;
    out.solver = "thermal.thermoelectric (one-dimensional legs, constant properties)";
    if (sweep == "load")
        out.axisQuantity = "impedance", out.axisUnit = "ohm";
    else if (sweep == "hotTemperature" || sweep == "temperatureDifference")
        out.axisQuantity = "temperature", out.axisUnit = "K";
    else
        return R::failure("unknown axis '" + sweep + "' (load, hotTemperature or temperatureDifference)");
    if (output == "voltage")
        out.quantity.quantity = ex::Quantity::Voltage, out.unit = "V";
    else if (output == "current")
        out.quantity.quantity = ex::Quantity::Current, out.unit = "A";
    else if (output == "power" || output == "heatHot")
        out.quantity.quantity = ex::Quantity::Power, out.unit = "W";
    else if (output == "efficiency")
        out.quantity.quantity = ex::Quantity::Dimensionless, out.unit = "1";
    else
        return R::failure("unknown output '" + output + "' (voltage, current, power, heatHot or efficiency)");
    double worstResidual = 0.0;
    for (double x : axis) {
        thermal::ThermoelectricOperation op;
        op.hotTemperature = num(cfg, "hotTemperature", 400.0);
        op.coldTemperature = num(cfg, "coldTemperature", 300.0);
        op.loadResistance = num(cfg, "load", 0.01);
        op.nodes = cfg.value("nodes", 101);
        if (sweep == "load")
            op.loadResistance = x;
        else if (sweep == "hotTemperature")
            op.hotTemperature = x;
        else
            op.hotTemperature = op.coldTemperature + x;
        auto r = thermal::solveThermoelectric(c, thermal::ThermoelectricMode::Generator, op);
        if (!r)
            return R::failure(r.message());
        const auto& v = r.value();
        worstResidual = std::max(worstResidual, std::abs(v.energyResidual));
        out.values.push_back(output == "voltage"   ? v.voltage
                             : output == "current" ? v.current
                             : output == "power"   ? v.electricalPower
                             : output == "heatHot" ? v.heatHot
                                                   : v.efficiency);
    }
    out.details = {{"axis", sweep}, {"output", output}, {"couples", c.couples}, {"worstEnergyResidualW", worstResidual},
                   {"assumptions", json::array({"constant properties over the temperature range", "the junction temperatures imposed (no heat-exchanger resistance)"})}};
    return out;
}

// Optical and electrical: a photovoltaic cell's I-V curve.
std::vector<LabModelParameter> photovoltaicParameters(const json& cfg)
{
    const json c = cfg.value("cell", json::object());
    return {mp("saturationCurrent", "Saturation current I_0", "A", num(c, "saturationCurrent", 1e-10), 1e-18, 1e-3, "at the reference temperature"),
            mp("idealityFactor", "Ideality factor n", "1", num(c, "idealityFactor", 1.0), 0.5, 3.0, "of the diode"),
            mp("seriesResistance", "Series resistance", "ohm", num(c, "seriesResistance", 0.005), 0.0, 100.0, "of the cell"),
            mp("shuntResistance", "Shunt resistance", "ohm", num(c, "shuntResistance", 50.0), 1e-3, 1e9, "of the cell"),
            mp("collection", "Collection fraction", "1", num(c, "collection", 0.95), 1e-3, 1.0, "of the generated carriers: scales the photocurrent")};
}

Result<Prediction> predictPhotovoltaic(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& voltage)
{
    using R = Result<Prediction>;
    const json c = cfg.value("cell", json::object());
    conversion::PhotovoltaicCell cell;
    cell.name = c.value("name", std::string("cell"));
    cell.area = num(c, "area", 0.01);
    cell.bandGap = num(c, "bandGap", 1.12);
    cell.thickness = num(c, "thickness", 180e-6);
    cell.absorptionAboveGap = num(c, "absorptionAboveGap", 1e5);
    cell.reflectance = num(c, "reflectance", 0.05);
    cell.collection = param(p, "collection", num(c, "collection", 0.95));
    cell.saturationCurrent = param(p, "saturationCurrent", num(c, "saturationCurrent", 1e-10));
    cell.idealityFactor = param(p, "idealityFactor", num(c, "idealityFactor", 1.0));
    cell.seriesResistance = param(p, "seriesResistance", num(c, "seriesResistance", 0.005));
    cell.shuntResistance = param(p, "shuntResistance", num(c, "shuntResistance", 50.0));
    if (Status st = cell.validate(); !st)
        return R::failure(st.message());
    const double irradiance = num(cfg, "irradiance", 1000.0), source = num(cfg, "sourceTemperature", 5778.0), temperature = num(cfg, "temperature", 298.15);
    if (!(irradiance > 0.0) || !(source > 0.0) || !(temperature > 0.0))
        return R::failure("the cell needs a positive irradiance (W/m^2), source temperature and cell temperature (K)");
    const conversion::Spectrum spectrum = conversion::blackBodySpectrum(source, irradiance);
    const conversion::PhotovoltaicState state = conversion::cellState(cell, spectrum, temperature);
    const std::string output = cfg.value("output", std::string("current"));
    Prediction out;
    out.axis = voltage;
    out.model = "optical.photovoltaic-iv";
    out.statesQuantity = true;
    out.solver = "conversion.photovoltaic (single diode, Newton)";
    out.axisQuantity = "voltage";
    out.axisUnit = "V";
    if (output == "current")
        out.quantity.quantity = ex::Quantity::Current, out.unit = "A";
    else if (output == "power")
        out.quantity.quantity = ex::Quantity::Power, out.unit = "W";
    else
        return R::failure("unknown output '" + output + "' (current or power)");
    for (double v : voltage) {
        const double i = conversion::cellCurrent(cell, state, v);
        out.values.push_back(output == "current" ? i : i * v);
    }
    out.details = {{"photocurrent", state.photocurrent}, {"irradiance", irradiance}, {"temperature", temperature},
                   {"assumptions", json::array({"a black-body spectrum at the source temperature scaled to the irradiance (a measured spectrum's "
                                                "difference enters through the collection fraction)",
                                                "the single-diode equivalent circuit: no semiconductor transport"})}};
    return out;
}

// Thermal: steady conduction through layers.
std::vector<LabModelParameter> conductionParameters(const json& cfg)
{
    std::vector<LabModelParameter> out;
    const json layers = cfg.value("layers", json::array());
    for (size_t i = 0; i < layers.size(); ++i) {
        const std::string id = layers[i].value("id", "layer" + std::to_string(i + 1));
        out.push_back(mp("conductivity/" + id, "Thermal conductivity of " + id, "W/(m K)", num(layers[i], "conductivity", 1.0), 1e-4, 1e4,
                         "through the layer's thickness"));
        if (i + 1 < layers.size())
            out.push_back(mp("contact/" + id, "Contact resistance below " + id, "m^2 K/W", num(layers[i], "contactResistance", 0.0), 0.0, 1.0,
                             "between " + id + " and the next layer"));
    }
    return out;
}

Result<Prediction> predictConduction(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& x)
{
    using R = Result<Prediction>;
    const json layers = cfg.value("layers", json::array());
    if (layers.empty())
        return R::failure("the conduction model needs layers [{id, thickness, conductivity, contactResistance}] from the hot face");
    std::vector<double> start, thickness, k, contact;
    std::vector<std::string> ids;
    double total = 0.0, resistance = 0.0;
    for (size_t i = 0; i < layers.size(); ++i) {
        const std::string id = layers[i].value("id", "layer" + std::to_string(i + 1));
        const double t = num(layers[i], "thickness", 0.0), ki = param(p, "conductivity/" + id, num(layers[i], "conductivity", 0.0));
        const double rc = i + 1 < layers.size() ? param(p, "contact/" + id, num(layers[i], "contactResistance", 0.0)) : 0.0;
        if (!(t > 0.0) || !(ki > 0.0) || rc < 0.0)
            return R::failure("the layer '" + id + "' needs a positive thickness and conductivity and a non-negative contact resistance");
        ids.push_back(id);
        start.push_back(total);
        thickness.push_back(t);
        k.push_back(ki);
        contact.push_back(rc);
        total += t;
        resistance += t / ki + rc;
    }
    const double hot = num(cfg, "hotTemperature", 0.0);
    if (!(hot > 0.0))
        return R::failure("the conduction model needs the hot face's temperature (K)");
    double q = 0.0;
    std::string boundary;
    if (cfg.contains("heatFlux")) {
        q = num(cfg, "heatFlux", 0.0);
        boundary = "the heat flux imposed";
    } else if (cfg.contains("coldTemperature")) {
        q = (hot - num(cfg, "coldTemperature", 0.0)) / resistance;
        boundary = "both face temperatures imposed";
    } else {
        return R::failure("state the heat flux (W/m^2) or the cold face's temperature (K)");
    }
    const std::string output = cfg.value("output", std::string("temperature"));
    if (output != "temperature" && output != "gradient")
        return R::failure("unknown output '" + output + "' (temperature or gradient)");
    Prediction out;
    out.axis = x;
    out.model = "thermal.layered-conduction";
    out.statesQuantity = true;
    out.solver = "Fourier's law, steady, one-dimensional";
    out.axisQuantity = "displacement";
    out.axisUnit = "m";
    if (output == "temperature")
        out.quantity.quantity = ex::Quantity::Temperature, out.unit = "K";
    else
        out.quantity.quantity = ex::Quantity::TemperatureGradient, out.unit = "K/m";
    const double eps = 1e-12 * total;
    for (double at : x) {
        if (at < -eps || at > total + eps)
            return R::failure("the position " + std::to_string(at) + " m lies outside the layers (0 to " + std::to_string(total) + " m from the hot face)");
        size_t i = 0;
        while (i + 1 < start.size() && at >= start[i + 1])
            ++i;
        // The temperature at the start of layer i: the drops through the layers and contacts above it.
        double t0 = hot;
        for (size_t j = 0; j < i; ++j)
            t0 -= q * (thickness[j] / k[j] + contact[j]);
        out.values.push_back(output == "temperature" ? t0 - q * (at - start[i]) / k[i] : -q / k[i]);
    }
    out.details = {{"heatFlux", q}, {"totalThickness", total}, {"resistance", resistance}, {"boundary", boundary}, {"layers", ids},
                   {"positions", "from the hot face; a position on an interface belongs to the layer below it"},
                   {"assumptions", json::array({"steady state", "one-dimensional: laterally uniform layers, no edge losses", "constant conductivities"})}};
    return out;
}

}  // namespace

json LabModel::toJson() const
{
    json j{{"id", id}, {"title", title}, {"domain", domain}, {"observable", observable}, {"axis", axis}, {"assumptions", assumptions},
           {"complex", complex}, {"scalar", scalar}, {"configuration", configuration}};
    j["parameters"] = json::array();
    for (const auto& p : parameters)
        j["parameters"].push_back({{"id", p.id}, {"label", p.label}, {"unit", p.unit}, {"meaning", p.meaning}, {"value", p.value}, {"lower", p.lower},
                                   {"upper", p.upper}});
    return j;
}

const std::vector<LabModel>& laboratoryModels()
{
    static const std::vector<LabModel> m = [] {
        std::vector<LabModel> v = {
        {"resonator.lumped", "Lumped resonator: driven response", "mechanical", "receptance, mobility or accelerance (per unit force)", "frequency (Hz)",
         "linear, viscous damping, a single input; a mass-spring-damper unless a network is configured", true, false,
         resonatorParameters(json::object()), {"response", "drive", "coordinate", "network", "mass", "stiffness", "damping"}},
        {"em.layered-reflection", "Layered stack: reflection S11", "electromagnetic", "S11 at normal incidence", "frequency (Hz)",
         "plane wave, laterally infinite layers, lossless half-spaces; optional metal backing", true, false, {}, {"layers", "backing"}},
        {"thermal.evolution-probe", "Physical system: temperature at a probe over time", "thermal", "temperature (K)", "time (s)",
         "the system's time-stepped coupled evolution; one-dimensional slab", false, false, {}, {"system", "position", "duration", "steps", "substeps"}},
        {"material-state.j2-uniaxial", "J2 material point: stress along a strain path", "mechanical", "stress (Pa)", "strain (in the path's order)",
         "small strain, rate independent, linear hardening, uniaxial stress", false, false,
         {mp("youngsModulus", "Young's modulus", "Pa", 200e9, 1e6, 1e13, "elastic stiffness"),
          mp("yieldStress", "Initial yield stress", "Pa", 250e6, 1e3, 1e10, "the onset of plastic flow"),
          mp("isotropicHardening", "Isotropic hardening", "Pa", 2e9, 1e6, 1e12, "growth of the yield surface (above zero: the uniaxial solver needs hardening)"),
          mp("kinematicHardening", "Kinematic hardening", "Pa", 0.0, 0.0, 1e12, "translation of the yield surface")},
         {"youngsModulus", "poissonsRatio", "yieldStress", "isotropicHardening", "kinematicHardening"}},
        {"functional.metric", "Functional structure: an analysis metric", "general", "one metric value", "-",
         "the structure's own analysis model", false, true, {}, {"structure", "metric", "analysisModel"}},
        {"material.property", "Library material: a property value", "general", "one property value with its provenance", "-",
         "the value as stored (measured, homogenized, computed ...)", false, true, {}, {"material", "domain", "key"}},
        {"design-revision.metric", "Design revision: the candidate's evaluated quantity", "general", "one evaluated quantity", "-",
         "the optimization's evaluation of the promoted candidate", false, true, {}, {"revision", "quantity"}},
        {"matter.stack-metric", "Architecture: a stack analysis metric", "general", "one metric of a stack analysis (per axis value, or one value)",
         "the option the axis sets (heat flux, frequency ...)", "the stack analysis's own assumptions (lamination theory, series conduction, the lumped cantilever ...)",
         false, false, {}, {"architecture", "stack", "analysis", "metric", "options", "axisOption"}},
        {"matter.cell-property", "Architecture: an effective property of a feature's cell", "general",
         "one effective property of the homogenized cell (E1, E2, E3, G12, density, k11, k22, k33)", "-",
         "periodic homogenization of the voxelized cell with partly filled voxels; linear; the constituents' properties are the library's", false, true, {},
         {"architecture", "feature", "quantity", "voxels", "voidConductivity"}},
        {"acoustic.helmholtz-gain", "Helmholtz resonator: cavity pressure gain", "acoustic", "|p_cavity / p_incident|", "frequency (Hz)",
         "lumped (cavity and neck small against the wavelength), radiation and viscous losses, a flanged mouth", false, false,
         helmholtzParameters(json::object()),
         {"cavityRadius", "cavityLength", "neckRadius", "neckLength", "soundSpeed", "viscosity", "density", "flanged", "radiationLoss", "viscousLoss"}},
        {"magnetic.magnetostrictive-harvester", "Magnetostrictive harvester: output over frequency", "magnetic",
         "the load's voltage, current or power, or the coil's dynamic field (peak amplitudes)", "frequency (Hz)",
         "linear about the bias field; a single mode; viscous damping; the base acceleration amplitude stated", false, false,
         magnetostrictiveParameters(json::object()),
         {"material", "length", "area", "turns", "coilResistance", "tipMass", "dampingRatio", "load", "acceleration", "output"}},
        {"electrical.thermoelectric-generator", "Thermoelectric generator: output over load or temperature", "electrical",
         "voltage, current, power, heat drawn or efficiency", "load (ohm), hot temperature or temperature difference (K)",
         "one-dimensional legs with constant properties; junction temperatures imposed", false, false, thermoelectricParameters(json::object()),
         {"p", "n", "contactResistance", "couples", "hotTemperature", "coldTemperature", "load", "axis", "output", "nodes"}},
        {"optical.photovoltaic-iv", "Photovoltaic cell: current or power over voltage", "optical", "the terminal current or power", "terminal voltage (V)",
         "single-diode equivalent circuit; a black-body spectrum scaled to the irradiance", false, false, photovoltaicParameters(json::object()),
         {"cell", "irradiance", "sourceTemperature", "temperature", "output"}},
        {"thermal.layered-conduction", "Layered conduction: temperature or gradient through the layers", "thermal", "temperature (K) or dT/dx (K/m)",
         "position from the hot face (m)", "steady, one-dimensional, constant conductivities, contact resistances between layers", false, false, {},
         {"layers", "hotTemperature", "heatFlux", "coldTemperature", "output"}},
        // The Electric Bell (REQ-CHAT-20261128-072): its chain's harmonic output over frequency.
        bellLaboratoryModel(),
        // The energy harvester (REQ-CHAT-20261128-120): its coupled output over frequency.
        harvesterLaboratoryModel(),
        // Physical computing (REQ-CHAT-20261128-151): a stored design's transfer between two channels.
        computingLaboratoryModel(),
        };
        // Programmable structures (REQ-CHAT-20261128-141): per configuration and through a transition.
        for (LabModel& x : programmableLabModels())
            v.push_back(std::move(x));
        // Field-responsive materials (REQ-CHAT-20261128-162): induced strain, a shunted layer, switching.
        for (LabModel& x : fpcmLabModels())
            v.push_back(std::move(x));
        // Distributed systems (REQ-CHAT-20261128-179): a node's transfer through the network.
        v.push_back(distributedLaboratoryModel());
        return v;
    }();
    return m;
}

const LabModel* findLaboratoryModel(std::string_view id)
{
    for (const auto& m : laboratoryModels())
        if (m.id == id)
            return &m;
    return nullptr;
}

Result<std::vector<LabModelParameter>> laboratoryModelParameters(const std::string& id, const json& cfg, const Project& project)
{
    using R = Result<std::vector<LabModelParameter>>;
    if (!findLaboratoryModel(id))
        return R::failure("unknown laboratory model '" + id + "'");
    if (id == "resonator.lumped")
        return resonatorParameters(cfg);
    if (id == "em.layered-reflection")
        return layeredParameters(cfg);
    if (id == "thermal.evolution-probe")
        return thermalParameters(cfg, project);
    if (id == "material-state.j2-uniaxial")
        return findLaboratoryModel(id)->parameters;
    if (id == "functional.metric") {
        auto doc = structureDocument(project, cfg.value("structure", std::string()));
        if (!doc)
            return R::failure(doc.message());
        std::vector<LabModelParameter> out;
        for (const json& p : doc.value().value("parameters", json::array()))
            if (p.value("kind", std::string("free")) != "derived")  // free and bound (geometry) parameters; derived ones follow from them
                out.push_back(mp(p.value("id", std::string()), p.value("name", std::string()), p.value("unit", std::string()), p.value("value", 0.0),
                                 p.value("min", -1e300), p.value("max", 1e300),
                                 p.value("kind", std::string("free")) == "bound" ? "a structure parameter bound to " + p.value("binding", std::string())
                                                                                  : "a structure parameter"));
        return out;
    }
    if (id == "matter.stack-metric")
        return matterParameters(cfg, project);
    if (id == "matter.cell-property")
        return cellParameters(cfg, project);
    if (id == "acoustic.helmholtz-gain")
        return helmholtzParameters(cfg);
    if (id == "magnetic.magnetostrictive-harvester")
        return magnetostrictiveParameters(cfg);
    if (id == "electrical.thermoelectric-generator")
        return thermoelectricParameters(cfg);
    if (id == "optical.photovoltaic-iv")
        return photovoltaicParameters(cfg);
    if (id == "thermal.layered-conduction")
        return conductionParameters(cfg);
    if (id == kBellLabModel)
        return bellLaboratoryParameters(cfg, project);
    if (id == kHarvesterLabModel)
        return harvesterLaboratoryParameters(cfg, project);
    if (id == kComputingLabModel)
        return computingNetworkParameters(cfg, project);
    if (isFpcmLabModel(id))
        return fpcmLabParameters(id, cfg, project);
    if (id == kDistributedLabModel)
        return distributedLabParameters(cfg, project);
    return std::vector<LabModelParameter>{};
}

Result<Prediction> predictLaboratoryModel(const std::string& id, const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& axis,
                                          const Project& project, JobContext* ctx)
{
    using R = Result<Prediction>;
    if (id.rfind("programmable.", 0) == 0)
        return predictProgrammable(id, cfg, axis, project);
    if (id == "resonator.lumped")
        return predictResonator(cfg, p, axis);
    if (id == "em.layered-reflection")
        return predictLayered(cfg, p, axis);
    if (id == "thermal.evolution-probe")
        return predictThermal(cfg, p, axis, project, ctx);
    if (id == "material-state.j2-uniaxial")
        return predictJ2(p, cfg, axis);
    if (id == "functional.metric")
        return predictMetric(cfg, p, project, ctx);
    if (id == "material.property") {
        const Material* m = project.materials.find(Id(cfg.value("material", std::string())));
        if (!m)
            return R::failure("there is no material '" + cfg.value("material", std::string()) + "'");
        const auto d = physicsDomainFromString(cfg.value("domain", std::string()));
        if (!d)
            return R::failure("unknown domain '" + cfg.value("domain", std::string()) + "'");
        const PropertyValue* v = m->property(*d, cfg.value("key", std::string()));
        if (!v)
            return R::failure("the material has no property " + cfg.value("domain", std::string()) + "." + cfg.value("key", std::string()));
        Prediction out;
        out.scalar = true;
        out.model = "material.property";
        out.solver = "the material library";
        out.values = {v->value};
        out.standard = v->uncertainty.value_or(0.0);
        out.details = {{"material", cfg.value("material", std::string())}, {"provenance", std::string(toString(v->provenance))}, {"source", v->source},
                       {"derivation", v->derivation}};
        return out;
    }
    if (id == "matter.stack-metric")
        return predictMatter(cfg, p, axis, project);
    if (id == "matter.cell-property")
        return predictCell(cfg, p, project);
    if (id == "acoustic.helmholtz-gain")
        return predictHelmholtz(cfg, p, axis);
    if (id == "magnetic.magnetostrictive-harvester")
        return predictMagnetostrictive(cfg, p, axis);
    if (id == "electrical.thermoelectric-generator")
        return predictThermoelectric(cfg, p, axis);
    if (id == "optical.photovoltaic-iv")
        return predictPhotovoltaic(cfg, p, axis);
    if (id == "thermal.layered-conduction")
        return predictConduction(cfg, p, axis);
    if (id == kBellLabModel)
        return predictBellLaboratory(cfg, p, axis, project);
    if (id == kHarvesterLabModel)
        return predictHarvesterLaboratory(cfg, p, axis, project);
    if (id == kComputingLabModel)
        return predictComputingNetwork(cfg, p, axis, project, ctx);
    if (isFpcmLabModel(id))
        return predictFpcmLab(id, cfg, p, axis, project);
    if (id == kDistributedLabModel)
        return predictDistributedLab(cfg, p, axis, project);
    if (id == "design-revision.metric") {
        const auto w = optimization::workspaceOf(project);
        const std::string rid = cfg.value("revision", std::string());
        for (const auto& rev : w.revisions)
            if (rev.id == rid) {
                const auto* run = w.findRun(rev.runId);
                if (!run)
                    return R::failure("the revision's run '" + rev.runId + "' is not in the project");
                for (const auto& c : run->candidates)
                    if (c.id == rev.candidateId) {
                        const std::string q = cfg.value("quantity", std::string());
                        const auto it = c.evaluation.quantities.find(q);
                        if (it == c.evaluation.quantities.end())
                            return R::failure("the candidate's evaluation has no quantity '" + q + "'");
                        Prediction out;
                        out.scalar = true;
                        out.model = "design-revision.metric";
                        out.solver = c.evaluation.model.modelId;
                        out.values = {it->second};
                        out.details = {{"revision", rid}, {"candidate", c.id}, {"run", rev.runId}, {"quantity", q}, {"fidelity", rev.fidelity}};
                        return out;
                    }
                return R::failure("the run has no candidate '" + rev.candidateId + "'");
            }
        return R::failure("there is no design revision '" + rid + "'");
    }
    return R::failure("unknown laboratory model '" + id + "'");
}

}  // namespace resonant::coupling
