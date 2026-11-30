#include "coupling/ElectricBellLaboratory.h"

#include "coupling/ElectricBellResponse.h"
#include "coupling/ElectricBellStudies.h"
#include "coupling/ElectricBellWorkspace.h"

#include <cmath>

namespace resonant::coupling {

using nlohmann::json;
namespace ex = experiments;

namespace {

// The parameters a measurement of the bell can inform, by parameter path.
struct Parameter {
    const char* id;
    const char* label;
    const char* unit;
    double lower, upper;
    const char* meaning;
};

const Parameter kParameters[] = {
    {"resonator.dampingRatio", "Modal damping ratio", "1", 1e-5, 0.5, "of the bending modes (viscous)"},
    {"transducers.0.d31", "Piezoelectric constant d31", "C/N", -1e-9, 1e-9, "of the transducer layer"},
    {"transducers.0.eps33T", "Relative permittivity eps33^T", "1", 1.0, 1e5, "of the transducer layer at constant stress"},
    {"resonator.layers.0.youngsModulus", "Substrate modulus", "Pa", 1e8, 1e12, "Young's modulus of the first layer along the beam"},
    {"resonator.layers.1.youngsModulus", "Transducer layer modulus", "Pa", 1e8, 1e12, "1 / s11^E of the transducer layer"},
    {"resonator.tipMass", "Tip mass", "kg", 0.0, 1.0, "the mass at the free end"},
};

bool known(const std::string& path)
{
    for (const auto& p : kParameters)
        if (path == p.id)
            return true;
    return false;
}

std::vector<LabModelParameter> parametersOf(const ElectricBellSystem& s)
{
    std::vector<LabModelParameter> out;
    const auto all = bellParameters(s);
    for (const auto& p : kParameters)
        for (const auto& q : all)
            if (q.path == p.id) {  // only the layers and transducers the system has
                out.push_back({p.id, p.label, p.unit, p.meaning, q.value, p.lower, p.upper});
                break;
            }
    return out;
}

}  // namespace

Result<ElectricBellSystem> bellLaboratorySystem(const json& cfg, const Project& project)
{
    using R = Result<ElectricBellSystem>;
    ElectricBellSystem s;
    if (cfg.contains("inline")) {
        auto parsed = ElectricBellSystem::fromJson(cfg["inline"]);
        if (!parsed)
            return R::failure(parsed.message());
        s = parsed.take();
    } else if (const std::string id = cfg.value("system", std::string()); id.empty()) {
        s = ElectricBellSystem::reference();
    } else {
        auto w = bellWorkspaceOf(project);
        if (!w)
            return R::failure(w.message());
        const ElectricBellSystem* found = w.value().find(id);
        if (!found)
            return R::failure("the project has no electric-bell system '" + id + "'");
        s = *found;
    }
    // The measured setup: changes by parameter path (a load, a source amplitude ...).
    if (cfg.contains("changes")) {
        if (!cfg["changes"].is_object())
            return R::failure("the changes are an object of parameter paths and values");
        for (const auto& [path, value] : cfg["changes"].items()) {
            if (!value.is_number())
                return R::failure("the change of '" + path + "' is not a number");
            auto changed = withBellParameter(s, path, value.get<double>());
            if (!changed)
                return R::failure(changed.message());
            s = changed.take();
        }
    }
    return s;
}

Result<ElectricBellSystem> withBellLaboratoryParameters(const ElectricBellSystem& system, const std::map<std::string, double>& parameters)
{
    using R = Result<ElectricBellSystem>;
    ElectricBellSystem s = system;
    for (const auto& [path, value] : parameters) {
        if (!known(path))
            return R::failure("'" + path + "' is not a parameter of the electric-bell laboratory model");
        auto changed = withBellParameter(s, path, value);
        if (!changed)
            return R::failure(changed.message());
        s = changed.take();
    }
    return s;
}

LabModel bellLaboratoryModel()
{
    LabModel m;
    m.id = kBellLabModel;
    m.title = "Electric bell: harmonic output over frequency";
    m.domain = "electrical";
    m.observable = "the terminal voltage, the load current or power, or the tip displacement or velocity (peak amplitudes; the power is the time average)";
    m.axis = "frequency (Hz)";
    m.assumptions = "the bell's coupled chain at reduced-order or modal fidelity; the source prescribed at its stated amplitude; linear; the load stated";
    m.complex = false;
    m.scalar = false;
    m.parameters = parametersOf(ElectricBellSystem::reference());
    m.configuration = {"system", "inline", "changes", "output", "fidelity", "modes", "radiation"};
    return m;
}

Result<std::vector<LabModelParameter>> bellLaboratoryParameters(const json& cfg, const Project& project)
{
    using R = Result<std::vector<LabModelParameter>>;
    auto s = bellLaboratorySystem(cfg, project);
    if (!s)
        return R::failure(s.message());
    return parametersOf(s.value());
}

Result<Prediction> predictBellLaboratory(const json& cfg, const std::map<std::string, double>& parameters, const std::vector<double>& axis, const Project& project)
{
    using R = Result<Prediction>;
    auto base = bellLaboratorySystem(cfg, project);
    if (!base)
        return R::failure(base.message());
    auto set = withBellLaboratoryParameters(base.value(), parameters);
    if (!set)
        return R::failure(set.message());
    const ElectricBellSystem& s = set.value();
    const std::string output = cfg.value("output", std::string("voltage"));
    Prediction out;
    out.axis = axis;
    out.model = kBellLabModel;
    out.axisQuantity = "frequency";
    out.axisUnit = "Hz";
    out.statesQuantity = true;
    if (output == "voltage")
        out.quantity.quantity = ex::Quantity::Voltage, out.unit = "V";
    else if (output == "current")
        out.quantity.quantity = ex::Quantity::Current, out.unit = "A";
    else if (output == "power")
        out.quantity.quantity = ex::Quantity::Power, out.unit = "W";
    else if (output == "displacement")
        out.quantity.quantity = ex::Quantity::Displacement, out.unit = "m";
    else if (output == "velocity")
        out.quantity.quantity = ex::Quantity::Velocity, out.unit = "m/s";
    else
        return R::failure("unknown output '" + output + "' (voltage, current, power, displacement or velocity)");
    BellSolveOptions o;
    const std::string fidelity = cfg.value("fidelity", std::string("reduced-order"));
    if (fidelity != "reduced-order" && fidelity != "modal")
        return R::failure("the bell's laboratory model is reduced-order or modal, not '" + fidelity + "'");
    o.fidelity = fidelity == "modal" ? BellFidelity::Modal : BellFidelity::ReducedOrder;
    o.modes = cfg.value("modes", 3);
    o.radiation = cfg.value("radiation", true);
    out.solver = "coupling/ElectricBellResponse (" + fidelity + ", harmonic)";
    for (double f : axis) {
        if (!(f > 0.0))
            return R::failure("the bell's laboratory model needs positive frequencies");
        auto h = solveBellHarmonic(s, f, o);
        if (!h)
            return R::failure(h.message());
        const auto& r = h.value();
        const double v = output == "voltage"        ? std::abs(r.voltage)
                         : output == "current"      ? std::abs(r.current)
                         : output == "power"        ? r.loadPower
                         : output == "displacement" ? std::abs(r.tipDisplacement)
                                                    : std::abs(r.tipVelocity);
        out.values.push_back(v);
    }
    out.details = {{"system", s.id},
                   {"fidelity", std::string(fidelityStatement(o.fidelity))},
                   {"amplitudes", "peak amplitudes; the power is the time average"},
                   {"load", s.circuit.kind},
                   {"sourceAmplitude", s.source.amplitude}};
    return out;
}

}  // namespace resonant::coupling
