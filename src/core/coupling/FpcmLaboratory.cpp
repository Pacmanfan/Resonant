#include "coupling/FpcmLaboratory.h"

#include "coupling/FpcmMechanisms.h"
#include "project/Project.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <random>
#include <set>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;
namespace ex = experiments;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string num(double v, int digits = 6)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.*g", digits, v);
    return b;
}

const fpcm::ControlInput* controlOfKind(const fpcm::FieldResponsiveMaterial& m, const std::string& kind)
{
    for (const auto& c : m.controls)
        if (c.kind == kind)
            return &c;
    return nullptr;
}

// The material parameters a model exposes, by output.
std::vector<std::string> parameterNames(const std::string& model, const json& cfg)
{
    if (model == kFpcmStrainModel) {
        const std::string out = cfg.value("output", std::string("strain"));
        return {out == "thickness-strain" ? "d33" : "d31"};
    }
    if (model == kFpcmShuntModel)
        return {"youngsModulus", "d31", "eps33T"};
    if (model == kFpcmSwitchingModel)
        return {"tau"};
    return {};
}

struct ParameterInfo {
    const char *unit, *meaning;
};
ParameterInfo infoOf(const std::string& name)
{
    if (name == "d31")
        return {"C/N", "the transverse piezoelectric coefficient"};
    if (name == "d33")
        return {"C/N", "the longitudinal piezoelectric coefficient"};
    if (name == "youngsModulus")
        return {"Pa", "the short-circuit Young's modulus Y^E (1 / s11^E)"};
    if (name == "eps33T")
        return {"1", "the free relative permittivity eps33^T / eps0"};
    if (name == "tau")
        return {"s", "the first-order switching law's time constant"};
    return {"1", ""};
}

// The material's current value of a parameter (its own, else the referenced catalog's).
Result<double> currentValue(const fpcm::FieldResponsiveMaterial& m, const std::string& name)
{
    using R = Result<double>;
    if (name == "tau") {
        if (m.transition.kind != "first-order")
            return R::failure("'" + m.id + "' has a " + m.transition.kind + " switching law: only a first-order law has a time constant to measure");
        auto it = m.transition.parameters.find("tau");
        if (it == m.transition.parameters.end())
            return R::failure("'" + m.id + "' states no time constant tau for its first-order law");
        return it->second.value;
    }
    auto k = fpcmPiezoConstants(m);
    if (!k)
        return R::failure(k.message());
    if (name == "d31")
        return k.value().d31;
    if (name == "d33")
        return k.value().d33;
    if (name == "youngsModulus")
        return k.value().youngsModulus;
    if (name == "eps33T")
        return k.value().eps33T / 8.8541878128e-12;
    return R::failure("'" + name + "' is not a parameter of the field-responsive material models");
}

// The material with the laboratory's parameter values set (as the material's own parameters).
Result<fpcm::FieldResponsiveMaterial> withParameters(const fpcm::FieldResponsiveMaterial& m, const std::map<std::string, double>& parameters)
{
    using R = Result<fpcm::FieldResponsiveMaterial>;
    fpcm::FieldResponsiveMaterial out = m;
    const std::string prefix = "material:" + m.id + ".";
    for (const auto& [id, value] : parameters) {
        if (id.rfind("material:", 0) != 0)
            return R::failure("'" + id + "' is not a parameter of the field-responsive material models (material:<id>.<name>)");
        if (id.rfind(prefix, 0) != 0)
            return R::failure("'" + id + "' names another material than the configuration's '" + m.id + "'");
        const std::string name = id.substr(prefix.size());
        if (!infoOf(name).meaning[0])
            return R::failure("'" + name + "' is not a parameter of the field-responsive material models: a shunt's stiffness is a state, not a parameter");
        matter::SourcedValue v{value, infoOf(name).unit, "assumed", "a laboratory parameter value", std::nullopt, {}};
        if (name == "tau")
            out.transition.parameters["tau"] = v;
        else
            out.parameters[name] = v;
    }
    return out;
}

Result<const fpcm::FieldResponsiveMaterial*> materialOf(const fpcm::Workspace& w, const json& cfg)
{
    const std::string id = cfg.value("material", std::string());
    const fpcm::FieldResponsiveMaterial* m = w.material(id);
    if (!m)
        return Result<const fpcm::FieldResponsiveMaterial*>::failure("the project has no field-responsive material '" + id + "'");
    return m;
}

Result<FpcmShunt> shuntOf(const json& j)
{
    if (j.is_string())
        return FpcmShunt{j.get<std::string>(), 0.0, 0.0};
    if (!j.is_object())
        return Result<FpcmShunt>::failure("the shunt is a kind or {\"kind\", \"capacitance\", \"resistance\"}");
    return FpcmShunt{j.value("kind", std::string("open")), j.value("capacitance", 0.0), j.value("resistance", 0.0)};
}

double leastSquaresSlope(const std::vector<double>& x, const std::vector<double>& y, double* intercept = nullptr, double* rms = nullptr)
{
    const double n = double(x.size());
    const double mx = std::accumulate(x.begin(), x.end(), 0.0) / n, my = std::accumulate(y.begin(), y.end(), 0.0) / n;
    double sxy = 0.0, sxx = 0.0;
    for (size_t i = 0; i < x.size(); ++i) {
        sxy += (x[i] - mx) * (y[i] - my);
        sxx += (x[i] - mx) * (x[i] - mx);
    }
    const double a = sxx > 0.0 ? sxy / sxx : 0.0, b = my - a * mx;
    if (intercept)
        *intercept = b;
    if (rms) {
        double s = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
            s += std::pow(y[i] - (a * x[i] + b), 2);
        *rms = std::sqrt(s / n);
    }
    return a;
}

std::vector<double> numbers(const json& j, const char* key)
{
    std::vector<double> v;
    for (const auto& x : j.value(key, json::array()))
        v.push_back(x.get<double>());
    return v;
}

}  // namespace

// --- the models ------------------------------------------------------------------------------------------

std::vector<LabModel> fpcmLabModels()
{
    return {
        {kFpcmStrainModel, "Field-responsive material: induced strain or prestress over voltage", "mechanical",
         "a cell's free in-plane strain S1, thickness strain S3 (strain) or restrained biaxial prestress (stress)", "voltage across the layer (V)",
         "linear piezoelectricity about the poled state; the reduced-order field V / t between full face electrodes; no hysteresis", false, false, {},
         {"material", "thickness", "output"}},
        {kFpcmShuntModel, "Field-responsive material: shunted layer over frequency", "mechanical",
         "the stress amplitude at a stated strain amplitude (stress) or the loss factor (dimensionless) of a shunted layer", "frequency (Hz)",
         "the 31 mode of a thin layer in uniaxial stress; a linear passive shunt", false, false, {},
         {"material", "thickness", "area", "shunt", "strainAmplitude", "output"}},
        {kFpcmSwitchingModel, "Field-responsive material: a channel's voltage after a commanded step", "electrical",
         "the actual voltage across the layer (voltage)", "time (s)", "a first-order law: V(t) = V2 + (V1 - V2) exp(-(t - t0) / tau)", false, false, {},
         {"material", "from", "to", "stepTime"}},
    };
}

bool isFpcmLabModel(std::string_view id) { return id == kFpcmStrainModel || id == kFpcmShuntModel || id == kFpcmSwitchingModel; }

Result<std::vector<LabModelParameter>> fpcmLabParameters(const std::string& model, const json& cfg, const Project& project)
{
    using R = Result<std::vector<LabModelParameter>>;
    if (!isFpcmLabModel(model))
        return R::failure("'" + model + "' is not a field-responsive material model");
    auto w = fpcm::workspaceOf(project);
    if (!w)
        return R::failure(w.message());
    std::vector<LabModelParameter> out;
    if (!cfg.contains("material"))
        return out;  // the catalogue's default configuration: nothing to read
    auto m = materialOf(w.value(), cfg);
    if (!m)
        return R::failure(m.message());
    for (const std::string& name : parameterNames(model, cfg)) {
        auto v = currentValue(*m.value(), name);
        if (!v)
            return R::failure(v.message());
        const double x = v.value();
        out.push_back({"material:" + m.value()->id + "." + name, name, infoOf(name).unit, infoOf(name).meaning, x, std::min(0.5 * x, 1.5 * x),
                       std::max(0.5 * x, 1.5 * x)});
    }
    return out;
}

Result<Prediction> predictFpcmLab(const std::string& model, const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& axis,
                                  const Project& project)
{
    auto w = fpcm::workspaceOf(project);
    if (!w)
        return Result<Prediction>::failure(w.message());
    return predictFpcmLab(model, cfg, p, axis, w.value());
}

Result<Prediction> predictFpcmLab(const std::string& model, const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& axis,
                                  const fpcm::Workspace& w)
{
    using R = Result<Prediction>;
    auto original = materialOf(w, cfg);
    if (!original)
        return R::failure(original.message());
    auto mp = withParameters(*original.value(), p);
    if (!mp)
        return R::failure(mp.message());
    const fpcm::FieldResponsiveMaterial& m = mp.value();
    Prediction out;
    out.axis = axis;
    out.model = model;
    out.statesQuantity = true;
    out.details = {{"material", m.id}, {"materialRevision", original.value()->revision()}, {"parameters", p}};
    if (model == kFpcmStrainModel) {
        if (m.mechanism != "piezoelectric.induced-strain")
            return R::failure("fpcm.induced-strain needs a material with the induced-strain mechanism; '" + m.id + "' has " + m.mechanism);
        const fpcm::ControlInput* v = controlOfKind(m, "electric-potential");
        if (!v)
            return R::failure("'" + m.id + "' has no electric-potential control");
        const double t = cfg.value("thickness", 0.0);
        if (!(t > 0.0))
            return R::failure("fpcm.induced-strain needs the layer's thickness (m)");
        const std::string output = cfg.value("output", std::string("strain"));
        if (output != "strain" && output != "thickness-strain" && output != "prestress")
            return R::failure("unknown output '" + output + "' (strain, thickness-strain or prestress)");
        out.solver = "coupling/FpcmMechanisms: the converse piezoelectric strain and prestress at a material point (RES-FPCM-008)";
        out.axisQuantity = "voltage";
        out.axisUnit = "V";
        if (output == "prestress")
            out.quantity.quantity = ex::Quantity::Stress, out.unit = "Pa";
        else
            out.quantity.quantity = ex::Quantity::Strain, out.unit = "m/m";
        for (double volts : axis) {
            FpcmCellInput in;
            in.controls[v->id] = volts;
            in.thickness = t;
            auto r = evaluateMechanism(m, in);
            if (!r)
                return R::failure(r.message());
            const FpcmPropertyValue* prop = r.value().property(output == "prestress" ? "mechanical.prestress" : "mechanical.strain");
            if (!prop)
                return R::failure("the mechanism gave no " + output);
            out.values.push_back(prop->values[output == "thickness-strain" ? 2 : 0]);
        }
        return out;
    }
    if (model == kFpcmShuntModel) {
        if (m.mechanism != "piezoelectric.shunt-stiffness")
            return R::failure("fpcm.shunt-response needs a material with the shunt-stiffness mechanism; '" + m.id + "' has " + m.mechanism);
        auto shunt = shuntOf(cfg.value("shunt", json("open")));
        if (!shunt)
            return R::failure(shunt.message());
        const double t = cfg.value("thickness", 0.0), area = cfg.value("area", 0.0), strain = cfg.value("strainAmplitude", 1e-4);
        const std::string output = cfg.value("output", std::string("stress"));
        if (output != "stress" && output != "loss-factor")
            return R::failure("unknown output '" + output + "' (stress or loss-factor)");
        if (!(strain > 0.0))
            return R::failure("the strain amplitude must be positive");
        out.solver = "coupling/FpcmMechanisms: the shunted layer's effective modulus Y^E / (1 - k31^2 C^T / (C^T + C_s)) (RES-FPCM-009)";
        out.axisQuantity = "frequency";
        out.axisUnit = "Hz";
        if (output == "stress")
            out.quantity.quantity = ex::Quantity::Stress, out.unit = "Pa";
        else
            out.quantity.quantity = ex::Quantity::Dimensionless, out.unit = "1";
        for (double f : axis) {
            FpcmCellInput in;
            in.thickness = t;
            in.area = area;
            in.frequency = f;
            in.shunt = shunt.value();
            auto r = evaluateMechanism(m, in);
            if (!r)
                return R::failure(r.message());
            const FpcmPropertyValue* prop = r.value().property("mechanical.stiffness");
            if (!prop)
                return R::failure("the mechanism gave no stiffness");
            const std::complex<double> Y = prop->complexValue;
            out.values.push_back(output == "stress" ? std::abs(Y) * strain : Y.imag() / Y.real());
        }
        out.details["strainAmplitude"] = strain;
        return out;
    }
    if (model == kFpcmSwitchingModel) {
        auto tau = currentValue(m, "tau");
        if (!tau)
            return R::failure(tau.message());
        if (!(tau.value() > 0.0))
            return R::failure("the time constant must be positive");
        const double v1 = cfg.value("from", 0.0), v2 = cfg.value("to", 0.0), t0 = cfg.value("stepTime", 0.0);
        out.solver = "coupling/FpcmSwitching's first-order law through the drive (RES-FPCM-014)";
        out.axisQuantity = "time";
        out.axisUnit = "s";
        out.quantity.quantity = ex::Quantity::Voltage;
        out.unit = "V";
        for (double t : axis)
            out.values.push_back(t < t0 ? v1 : v2 + (v1 - v2) * std::exp(-(t - t0) / tau.value()));
        return out;
    }
    return R::failure("'" + model + "' is not a field-responsive material model");
}

// --- synthetic measurements ---------------------------------------------------------------------------------

Result<json> fpcmSyntheticMeasurement(const fpcm::Workspace& w, const json& spec)
{
    using R = Result<json>;
    if (!spec.is_object())
        return R::failure("a synthetic measurement is an object");
    const std::string model = spec.value("model", std::string()), kind = spec.value("kind", std::string(model.empty() ? "" : "model"));
    const json cfg = spec.value("configuration", json::object());
    auto material = materialOf(w, cfg.contains("material") ? cfg : spec);
    if (!material)
        return R::failure(material.message());
    const unsigned seed = spec.value("seed", 1u);
    const double noise = spec.value("noise", 0.01);
    if (!(noise >= 0.0))
        return R::failure("the noise is a non-negative fraction of the largest value");
    std::map<std::string, double> truth;
    const json truthJson = spec.value("truth", json::object());  // named: items() of a temporary would dangle
    for (const auto& [k, v] : truthJson.items())
        truth[k] = v.get<double>();
    std::mt19937_64 rng(seed);
    std::normal_distribution<double> normal(0.0, 1.0);
    const fpcm::FieldResponsiveMaterial& m = *material.value();
    std::ostringstream csv;
    csv.precision(10);
    std::string statement, columns;
    std::string generator;
    for (const auto& [k, v] : truth)
        generator += (generator.empty() ? "" : ", ") + k + " " + num(v);
    auto header = [&](const std::string& what) {
        csv << "# provenance: synthetic\n"
            << "# note: generated by coupling/FpcmLaboratory from " << what << " - not a physical measurement\n"
            << "# generator: " << (generator.empty() ? std::string("the material as stated") : generator) << "; noise " << num(noise)
            << " of the largest value (seed " << seed << ")\n"
            << "# instrument: synthetic (no material sample or test equipment)\n"
            << "# material: " << m.id << " revision " << m.revision() << "\n";
    };
    // Quantity names as the laboratory's import reads them (its metadata lines).
    auto title = [](std::string q) {
        if (!q.empty())
            q[0] = char(std::toupper(static_cast<unsigned char>(q[0])));
        return q;
    };
    if (kind == "model") {
        if (!isFpcmLabModel(model))
            return R::failure("'" + model + "' is not a field-responsive material model");
        const std::vector<double> axis = numbers(spec, "axis");
        if (axis.size() < 2)
            return R::failure("give the axis (at least two values, increasing)");
        for (size_t i = 1; i < axis.size(); ++i)
            if (!(axis[i] > axis[i - 1]))
                return R::failure("the axis must increase");
        json c = cfg;
        c["material"] = m.id;
        auto pr = predictFpcmLab(model, c, truth, axis, w);
        if (!pr)
            return R::failure(pr.message());
        double scale = 0.0;
        for (const auto& v : pr.value().values)
            scale = std::max(scale, std::abs(v.real()));
        const double sigma = noise * scale;
        const std::string q = std::string(ex::toString(pr.value().quantity.quantity));
        const std::string unit = pr.value().unit == "m/m" ? "1" : pr.value().unit;
        header("the model " + model + " with the stated truth");
        if (model == kFpcmSwitchingModel) {
            // A time series: the channel's voltage with its standard uncertainty.
            columns = "time [s], " + q + " [" + unit + "], " + q + " uncertainty [" + unit + "]";
            csv << columns << "\n";
            for (size_t i = 0; i < axis.size(); ++i)
                csv << axis[i] << ", " << pr.value().values[i].real() + sigma * normal(rng) << ", " << sigma << "\n";
        } else {
            // A sweep over the model's axis (voltage or frequency), the uncertainty stated once.
            csv << "# quantity: " << title(q) << "\n# axis quantity: " << title(pr.value().axisQuantity) << "\n# uncertainty: " << num(sigma) << "\n";
            columns = pr.value().axisQuantity + " [" + pr.value().axisUnit + "], " + q + " [" + unit + "]";
            csv << columns << "\n";
            for (size_t i = 0; i < axis.size(); ++i)
                csv << axis[i] << ", " << pr.value().values[i].real() + sigma * normal(rng) << "\n";
        }
        statement = "synthetic: " + model + " of '" + m.id + "' with the stated truth and noise; it verifies the method, it is not physical evidence";
    } else if (kind == "hysteresis") {
        // A linear response with a stated phase lag: an elliptical loop, to exercise the characterization.
        const double vmax = spec.value("amplitude", 100.0), lag = spec.value("phaseLag", 0.0), t = spec.value("thickness", 0.0);
        const double rate = spec.value("frequency", 1.0);
        const int points = spec.value("points", 64), cycles = spec.value("cycles", 1);
        auto k = fpcmPiezoConstants(m);
        if (!k)
            return R::failure(k.message());
        if (!(t > 0.0) || points < 8 || !(rate > 0.0))
            return R::failure("a synthetic loop needs the layer's thickness (m), a positive frequency and at least 8 points per cycle");
        const std::string d31Key = "material:" + m.id + ".d31";
        const double slope = (truth.count(d31Key) ? truth[d31Key] : k.value().d31) / t;
        header("a linear strain response with a stated phase lag of " + num(lag) + " rad (an elliptical loop)");
        columns = "time [s], voltage [V], strain [1]";
        csv << columns << "\n";
        const double sigma = noise * std::abs(slope) * vmax;
        for (int i = 0; i < points * cycles; ++i) {
            const double th = 2.0 * kPi * i / points;
            csv << i / (points * rate) << ", " << vmax * std::sin(th) << ", " << slope * vmax * std::sin(th - lag) + sigma * normal(rng) << "\n";
        }
        statement = "synthetic: a linear response with a stated phase lag, which draws a loop; not a measured material loop";
    } else if (kind == "cycling") {
        const int count = spec.value("cycles", 10);
        const double a0 = spec.value("amplitude", 1.0), drift = spec.value("driftPerCycle", 0.0);
        const std::string quantity = spec.value("quantity", std::string("strain")), unit = spec.value("unit", std::string("1"));
        if (count < 2)
            return R::failure("a synthetic cycling record needs at least two cycles");
        header("a response amplitude drifting by " + num(drift) + " of itself per cycle");
        const double sigma = noise * std::abs(a0);
        csv << "# quantity: " << title(quantity) << "\n# axis quantity: Dimensionless\n# uncertainty: " << num(sigma) << "\n";
        columns = "cycle [1], " + quantity + " [" + unit + "]";
        csv << columns << "\n";
        for (int n = 0; n < count; ++n)
            csv << double(n + 1) << ", " << a0 * (1.0 + drift * n) + sigma * normal(rng) << "\n";
        statement = "synthetic: a stated drift per cycle; the material model has no ageing";
    } else if (kind == "temperature") {
        const std::vector<double> temps = numbers(spec, "temperatures");
        const double v0 = spec.value("value", 1.0), alpha = spec.value("coefficient", 0.0), t0 = spec.value("reference", 293.15);
        const std::string quantity = spec.value("quantity", std::string("strain")), unit = spec.value("unit", std::string("1"));
        if (temps.size() < 2)
            return R::failure("give the temperatures (K)");
        for (size_t i = 1; i < temps.size(); ++i)
            if (!(temps[i] > temps[i - 1]))
                return R::failure("the temperatures must increase");
        header("a response with a stated relative temperature coefficient of " + num(alpha) + " 1/K about " + num(t0) + " K");
        const double sigma = noise * std::abs(v0);
        csv << "# quantity: " << title(quantity) << "\n# axis quantity: Temperature\n# uncertainty: " << num(sigma) << "\n";
        columns = "temperature [K], " + quantity + " [" + unit + "]";
        csv << columns << "\n";
        for (size_t i = 0; i < temps.size(); ++i)
            csv << temps[i] << ", " << v0 * (1.0 + alpha * (temps[i] - t0)) + sigma * normal(rng) << "\n";
        statement = "synthetic: a stated temperature coefficient; the material model is temperature-independent";
    } else {
        return R::failure("a synthetic measurement names a model (" + std::string(kFpcmStrainModel) + ", " + kFpcmShuntModel + ", " + kFpcmSwitchingModel +
                          ") or a kind (hysteresis, cycling, temperature)");
    }
    return json{{"content", csv.str()},
                {"fileName", spec.value("fileName", std::string("fpcm-synthetic-") + (model.empty() ? kind : model) + ".csv")},
                {"label", "synthetic"},
                {"statement", statement},
                {"columns", columns},
                {"material", {{"id", m.id}, {"revision", m.revision()}}}};
}

// --- characterization ---------------------------------------------------------------------------------------

Result<json> characterizeFpcm(const fpcm::Workspace& w, const json& r)
{
    using R = Result<json>;
    const std::string kind = r.value("kind", std::string());
    auto material = materialOf(w, r);
    if (!material)
        return R::failure(material.message());
    const fpcm::FieldResponsiveMaterial& m = *material.value();
    json out{{"kind", kind}, {"material", m.id}, {"materialRevision", m.revision()}, {"calibrationStatus", m.calibration.status}};
    auto envelopeOf = [&](const std::string& quantity, double value) { return std::string(fpcm::toString(m.envelope.classify(quantity, value))); };
    if (kind == "hysteresis") {
        const std::vector<double> V = numbers(r, "voltage"), S = numbers(r, "strain");
        const double t = r.value("thickness", 0.0);
        if (V.size() != S.size() || V.size() < 8)
            return R::failure("a loop needs at least 8 matching voltage and strain samples");
        if (!(t > 0.0))
            return R::failure("give the layer's thickness (m)");
        double b = 0.0, rms = 0.0;
        const double slope = leastSquaresSlope(V, S, &b, &rms);
        auto k = fpcmPiezoConstants(m);
        if (!k)
            return R::failure(k.message());
        const double predicted = k.value().d31 / t;
        // The loop's enclosed area (shoelace over the closed polygon) against its span.
        double area = 0.0;
        for (size_t i = 0; i < V.size(); ++i) {
            const size_t j = (i + 1) % V.size();
            area += V[i] * S[j] - V[j] * S[i];
        }
        area = std::abs(area) / 2.0;
        const auto [vmin, vmax] = std::minmax_element(V.begin(), V.end());
        const auto [smin, smax] = std::minmax_element(S.begin(), S.end());
        const double span = (*vmax - *vmin) * (*smax - *smin);
        // The widest separation of the rising and falling branches at the middle voltage.
        const double mid = 0.5 * (*vmax + *vmin);
        std::vector<double> up, down;
        for (size_t i = 0; i + 1 < V.size(); ++i)
            if ((V[i] - mid) * (V[i + 1] - mid) <= 0.0 && V[i] != V[i + 1]) {
                const double s = S[i] + (S[i + 1] - S[i]) * (mid - V[i]) / (V[i + 1] - V[i]);
                (V[i + 1] > V[i] ? up : down).push_back(s);
            }
        double width = 0.0;
        for (double a : up)
            for (double d : down)
                width = std::max(width, std::abs(a - d));
        const double relative = span > 0.0 ? area / span : 0.0;
        out["result"] = {{"slope", slope},
                         {"predictedSlope", predicted},
                         {"slopeRatio", predicted != 0.0 ? slope / predicted : 0.0},
                         {"d31Estimate", slope * t},
                         {"linearResidualRms", rms},
                         {"loopArea", area},
                         {"relativeLoopArea", relative},
                         {"branchSeparation", width},
                         {"units", {{"slope", "1/V"}, {"loopArea", "V"}, {"branchSeparation", "1"}}},
                         {"voltageEnvelope", {{"minimum", envelopeOf("electric-potential", *vmin)}, {"maximum", envelopeOf("electric-potential", *vmax)}}}};
        out["model"] = "linear about the poled state: the mechanism draws no loop (threshold and hysteresis laws are refused: no switching model)";
        out["finding"] = relative < 0.01 ? "no loop beyond 1 % of the response's span: consistent with the linear mechanism"
                                         : "a loop of " + num(100.0 * relative, 3) + " % of the response's span that the linear mechanism does not model";
        return out;
    }
    if (kind == "cycling") {
        const std::vector<double> n = numbers(r, "cycle"), a = numbers(r, "amplitude");
        if (n.size() != a.size() || n.size() < 2)
            return R::failure("cycling needs at least two matching cycle numbers and amplitudes");
        double b = 0.0, rms = 0.0;
        const double slope = leastSquaresSlope(n, a, &b, &rms);
        const double first = b + slope * n.front();
        out["result"] = {{"driftPerCycle", slope},
                         {"relativeDriftPerCycle", first != 0.0 ? slope / first : 0.0},
                         {"relativeChange", a.front() != 0.0 ? a.back() / a.front() - 1.0 : 0.0},
                         {"residualRms", rms},
                         {"cycles", n.back()},
                         {"cyclesEnvelope", envelopeOf("cycles", n.back())}};
        out["model"] = "the mechanism has no ageing or fatigue: it predicts the same response every cycle; the cycle count is checked against the envelope";
        return out;
    }
    if (kind == "temperature") {
        const std::vector<double> T = numbers(r, "temperature"), v = numbers(r, "value");
        if (T.size() != v.size() || T.size() < 2)
            return R::failure("temperature dependence needs at least two matching temperatures and values");
        const double t0 = r.value("reference", 293.15);
        double b = 0.0, rms = 0.0;
        const double slope = leastSquaresSlope(T, v, &b, &rms);
        const double atReference = b + slope * t0;
        json points = json::array();
        for (size_t i = 0; i < T.size(); ++i)
            points.push_back({{"temperature", T[i]},
                              {"value", v[i]},
                              {"modelError", atReference != 0.0 ? atReference / v[i] - 1.0 : 0.0},
                              {"envelope", envelopeOf("temperature", T[i])}});
        out["result"] = {{"coefficient", atReference != 0.0 ? slope / atReference : 0.0},
                         {"reference", t0},
                         {"valueAtReference", atReference},
                         {"residualRms", rms},
                         {"points", points},
                         {"units", {{"coefficient", "1/K"}, {"reference", "K"}}}};
        out["model"] = "the mechanism's constants are temperature-independent: the model's error at each temperature is the measured value against the "
                       "value at the reference temperature";
        return out;
    }
    if (kind == "switching") {
        const std::vector<double> t = numbers(r, "time"), v = numbers(r, "voltage");
        if (t.size() != v.size() || t.size() < 4)
            return R::failure("a switching record needs at least four matching times and voltages");
        const double v1 = r.value("from", v.front()), v2 = r.value("to", v.back());
        if (v1 == v2)
            return R::failure("a step needs different start and end voltages");
        auto crossing = [&](double fraction) {
            const double level = v1 + fraction * (v2 - v1);
            for (size_t i = 0; i + 1 < t.size(); ++i)
                if ((v[i] - level) * (v[i + 1] - level) <= 0.0 && v[i] != v[i + 1])
                    return t[i] + (t[i + 1] - t[i]) * (level - v[i]) / (v[i + 1] - v[i]);
            return std::nan("");
        };
        const double t10 = crossing(0.1), t90 = crossing(0.9), t99 = crossing(0.99);
        // tau from ln|V - V2| against time between 10 % and 90 % of the step.
        std::vector<double> x, y;
        for (size_t i = 0; i < t.size(); ++i) {
            const double fraction = (v[i] - v1) / (v2 - v1);
            if (fraction > 0.1 && fraction < 0.9) {
                x.push_back(t[i]);
                y.push_back(std::log(std::abs(v[i] - v2)));
            }
        }
        const double tau = x.size() >= 2 ? -1.0 / leastSquaresSlope(x, y) : std::nan("");
        json law = {{"kind", m.transition.kind}};
        double lawTau = 0.0;
        if (auto it = m.transition.parameters.find("tau"); m.transition.kind == "first-order" && it != m.transition.parameters.end())
            lawTau = it->second.value, law["tau"] = lawTau, law["settlingTime"] = lawTau * std::log(100.0);
        out["result"] = {{"riseTime", t90 - t10},
                         {"settlingTime", t99 - t.front()},
                         {"tau", tau},
                         {"law", law},
                         {"tauRatio", lawTau > 0.0 ? tau / lawTau : 0.0},
                         {"units", {{"time", "s"}}}};
        out["model"] = "the first-order law: rise time tau ln 9, settling to 1 % in tau ln 100 (RES-FPCM-014)";
        return out;
    }
    return R::failure("a characterization is a hysteresis loop, cycling, temperature dependence or a switching record");
}

// --- calibration -----------------------------------------------------------------------------------------------

Result<json> calibratedFpcmRevision(const Project& project, const json& cal, const std::vector<json>& validations,
                                    const std::function<bool(const std::string&)>& synthetic, const std::string& suffix, const std::string& date)
{
    using R = Result<json>;
    const std::string model = cal.value("model", std::string()), calId = cal.value("id", std::string());
    if (!isFpcmLabModel(model))
        return R::failure("'" + model + "' is not a field-responsive material model");
    auto ws = fpcm::workspaceOf(project);
    if (!ws)
        return R::failure(ws.message());
    fpcm::Workspace w = ws.value();
    // Estimates by material.
    std::map<std::string, std::vector<std::tuple<std::string, double, double>>> byMaterial;
    for (const json& p : cal.value("result", json::object()).value("parameters", json::array())) {
        const std::string id = p.value("id", std::string());
        const auto dot = id.rfind('.');
        if (id.rfind("material:", 0) != 0 || dot == std::string::npos)
            return R::failure("'" + id + "' is not a material parameter");
        byMaterial[id.substr(9, dot - 9)].push_back({id.substr(dot + 1), p.value("estimate", 0.0), p.value("standardError", 0.0)});
    }
    if (byMaterial.empty())
        return R::failure("the calibration estimated no material parameter");
    const std::vector<std::string> calDatasets = cal.value("datasets", std::vector<std::string>{});
    bool calSynthetic = false;
    for (const std::string& d : calDatasets)
        calSynthetic = calSynthetic || synthetic(d);
    // A validation of this calibration that passed on other data.
    bool passed = false, passedSynthetic = false;
    std::string validationId;
    for (const json& v : validations) {
        if (v.value("calibration", std::string()) != calId || v.value("status", std::string()) != "validated within uncertainty")
            continue;
        bool independent = true, syn = false;
        for (const auto& d : v.value("datasets", std::vector<std::string>{})) {
            independent = independent && std::find(calDatasets.begin(), calDatasets.end(), d) == calDatasets.end();
            syn = syn || synthetic(d);
        }
        if (!independent)
            continue;
        if (!syn && !calSynthetic) {
            passed = true;
            validationId = v.value("id", std::string());
        } else {
            passedSynthetic = true;
            validationId = v.value("id", std::string());
        }
    }
    json copies = json::object(), from = json::object();
    // The copies are appended to w.materials only after the loop: `original` points into them, and an
    // append that grows them frees that storage. Reading the original after such an append read freed
    // memory and crashed the core suite intermittently (REQ-CRASH-20261204-001).
    std::vector<fpcm::FieldResponsiveMaterial> made;
    for (const auto& [materialId, estimates] : byMaterial) {
        const fpcm::FieldResponsiveMaterial* original = w.material(materialId);
        if (!original)
            return R::failure("the project has no field-responsive material '" + materialId + "'");
        const std::string originalRevision = original->revision();
        fpcm::FieldResponsiveMaterial copy = *original;
        copy.id = materialId + "-" + suffix;
        if (w.material(copy.id))
            return R::failure("the material '" + copy.id + "' exists already");
        copy.name = original->name + " (calibrated " + date + ")";
        for (const auto& [name, estimate, se] : estimates) {
            matter::SourcedValue v{estimate, infoOf(name).unit, "fitted", "the laboratory calibration " + calId, se > 0.0 ? std::optional<double>(se) : std::nullopt, {}};
            if (name == "tau") {
                if (copy.transition.kind != "first-order")
                    return R::failure("'" + materialId + "' has no first-order law to hold a fitted time constant");
                copy.transition.parameters["tau"] = v;
            } else {
                copy.parameters[name] = v;
            }
        }
        copy.provenance = "fitted by the laboratory calibration " + calId + " of " + materialId + " (revision " + originalRevision + ")";
        copy.note = passed ? "validated by " + validationId + " on independent measured data"
                    : passedSynthetic
                        ? "the validation " + validationId + " passed on synthetic data only: the method is verified, the material is not experimentally validated"
                    : calSynthetic ? "calibrated against synthetic data: the method is verified; not validated on independent measured data"
                                   : "not validated on independent data";
        // The calibration profile is a record about the material, not part of its revision.
        copy.calibration.calibration = calId;
        copy.calibration.datasets = calDatasets;
        copy.calibration.status = passed ? "validated" : "calibrated";
        copy.calibration.producedRevision = copy.revision();
        copies[materialId] = {{"id", copy.id}, {"revision", copy.revision()}, {"status", copy.calibration.status}, {"note", copy.note}};
        from[materialId] = originalRevision;
        made.push_back(std::move(copy));
    }
    for (fpcm::FieldResponsiveMaterial& m : made)
        w.materials.push_back(std::move(m));
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    return json{{"workspace", w.toJson()}, {"materialCopies", copies}, {"from", from}};
}

}  // namespace resonant::coupling
