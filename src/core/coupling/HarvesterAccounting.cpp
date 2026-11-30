#include "coupling/HarvesterAccounting.h"

#include "conversion/ConversionStage.h"
#include "foundation/Dimensions.h"

#include <cmath>
#include <cstdio>
#include <functional>

namespace resonant::coupling {

using nlohmann::json;

namespace {

std::string sci(double v)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.3g", v);
    return b;
}

void unitsOf(const json& j, std::vector<std::string>& bad)
{
    if (j.is_object()) {
        if (j.contains("unit") && j.contains("value") && j.at("unit").is_string()) {
            const std::string u = j.at("unit").get<std::string>();
            if (!u.empty() && u != "dB re 20 uPa" && !parseUnit(u).ok())
                bad.push_back(u);
        }
        for (const auto& [key, value] : j.items())
            unitsOf(value, bad);
    } else if (j.is_array()) {
        for (const auto& v : j)
            unitsOf(v, bad);
    }
}

HarvesterDiagnostic check(const char* id, const char* name, bool pass, double value, const char* unit, double tolerance, std::string basis,
                          std::string detail, const char* failing = "fail")
{
    HarvesterDiagnostic d;
    d.id = id;
    d.name = name;
    d.status = pass ? "pass" : failing;
    d.value = value;
    d.unit = unit;
    d.tolerance = tolerance;
    d.basis = std::move(basis);
    d.detail = std::move(detail);
    return d;
}

// The checks every result shares: the chain's balance, its missing contributions, its external inputs, its losses.
void chainChecks(const conversion::ConversionChain& chain, const conversion::ChainReport& report, const char* unit, double tolerance,
                 const std::string& toleranceBasis, HarvesterDiagnostics& out)
{
    if (chain.stages.empty())
        return;
    out.input = chain.stages.front().input;
    double outputs = 0.0, dissipated = 0.0, stored = 0.0, mostNegative = 0.0;
    std::vector<std::string> missing;
    int externalInputs = 1;  // the first stage's input
    for (size_t i = 0; i < chain.stages.size(); ++i) {
        const auto& s = chain.stages[i];
        dissipated += s.dissipated;
        stored += s.storedChange;
        outputs += s.otherOutput();
        externalInputs += int(s.otherInputs.size());
        mostNegative = std::min(mostNegative, s.dissipated);
        for (const auto& o : s.otherOutputs)
            mostNegative = std::min(mostNegative, o.amount);
        for (const auto& m : s.missing)
            missing.push_back(s.id + ": " + m);
    }
    const double useful = chain.stages.back().output;
    out.absoluteResidual = out.input - outputs - dissipated - stored - useful;
    out.relativeResidual = out.input > 0.0 ? std::abs(out.absoluteResidual) / out.input : 0.0;
    out.checks.push_back(check("energy-imbalance", "Energy imbalance of the whole", out.relativeResidual <= tolerance, out.relativeResidual, "", tolerance,
                               toleranceBasis,
                               "input " + sci(out.input) + " " + unit + ", residual " + sci(out.absoluteResidual) + " " + unit));
    bool joined = true;
    for (const auto& l : report.links)
        joined = joined && l.joined;
    out.checks.push_back(check("stage-joins", "Every join of the chain", joined && report.status == accounting::CheckStatus::Verified, double(report.links.size()),
                               "", 0.0, "each join compares two independently computed numbers within the chain's tolerances",
                               std::string("chain status ") + std::string(accounting::toString(report.status))));
    out.checks.push_back(check("missing-pathways", "Pathways the model does not compute", missing.empty(), double(missing.size()), "", 0.0,
                               "a stage that declares a missing contribution cannot be verified",
                               missing.empty() ? "none" : missing.front() + (missing.size() > 1 ? " and others" : ""), "warning"));
    out.checks.push_back(check("double-counting", "One external input; internal transfers counted once", externalInputs == 1, double(externalInputs), "", 1.0,
                               "the chain's joins pass each stage's output to the next as its input: no internal transfer is an input of the whole",
                               std::to_string(externalInputs) + " external input(s)"));
    out.checks.push_back(check("negative-dissipation", "No negative loss", mostNegative >= -tolerance * std::max(out.input, 1e-300), mostNegative, unit,
                               tolerance * out.input, "a loss below zero beyond the solver's rounding would create energy",
                               "the most negative loss is " + sci(mostNegative) + " " + unit));
}

void finish(HarvesterDiagnostics& out)
{
    out.presentable = true;
    for (const auto& c : out.checks)
        out.presentable = out.presentable && c.status == "pass";
    out.statement = out.presentable ? "every conservation check passes: the result may be presented as a design result of its stated fidelity"
                                    : "a conservation check does not pass: the result must not be presented as a validated design result";
}

}  // namespace

accounting::Ledger harvesterLedger(const HarvesterHarmonicResult& result)
{
    accounting::Ledger l = conversion::chainLedger(result.chain);
    l.sourceKind = "conversion.energy-harvester";
    l.solver = "coupling/EnergyHarvesterResponse (" + std::string(toString(result.fidelity)) + ", harmonic)";
    l.basis = accounting::Basis::Rate;
    l.notes.push_back("the control volume's input is the incident sound's work at its inflow surface; the source's power and the wave that passes by are "
                      "outside it (references, not inputs)");
    l.notes.push_back("available power " + std::to_string(result.availablePower) + " W; incident power on the aperture " +
                      std::to_string(result.incidentPowerOnAperture) + " W");
    return l;
}

accounting::Ledger harvesterLedger(const HarvesterTransientResult& result)
{
    accounting::Ledger l = conversion::chainLedger(result.chain);
    l.sourceKind = "conversion.energy-harvester";
    l.solver = "coupling/EnergyHarvesterResponse (transient)";
    l.basis = accounting::Basis::Interval;
    l.t0 = 0.0;
    l.t1 = result.time.empty() ? 0.0 : result.time.back();
    l.notes.push_back("energies over the run from rest; the stored energy at the end is a term of the balance");
    return l;
}

json HarvesterDiagnostics::toJson() const
{
    json c = json::array();
    for (const auto& x : checks)
        c.push_back({{"id", x.id},
                     {"name", x.name},
                     {"status", x.status},
                     {"value", x.value},
                     {"unit", x.unit},
                     {"tolerance", x.tolerance},
                     {"basis", x.basis},
                     {"detail", x.detail}});
    return {{"basis", basis},
            {"input", input},
            {"absoluteResidual", absoluteResidual},
            {"relativeResidual", relativeResidual},
            {"checks", c},
            {"presentable", presentable},
            {"statement", statement}};
}

HarvesterDiagnostics harvesterDiagnostics(const HarvesterDevice& device, const HarvesterHarmonicResult& result)
{
    HarvesterDiagnostics out;
    out.basis = "rate";
    // A steady state from one linear solve: its balance closes to rounding.
    constexpr double tolerance = 1e-6;
    chainChecks(result.chain, result.report, "W", tolerance, "harmonic: the rounding of one scaled linear solve (met to about 1e-12)", out);
    out.checks.push_back(check("interval", "A consistent interval", device.boundary.interval == 0.0, device.boundary.interval, "s", 0.0,
                               "a steady state is balanced over one period",
                               device.boundary.interval == 0.0 ? "one period of the steady state"
                                                               : "the boundary names an interval: a steady state's rates are over a period, not over it",
                               "warning"));
    std::vector<std::string> bad;
    unitsOf(result.toJson(), bad);
    out.checks.push_back(check("units", "Every unit parses into SI dimensions", bad.empty(), double(bad.size()), "", 0.0, "foundation/Dimensions parseUnit",
                               bad.empty() ? "all parse" : "does not parse: " + bad.front()));
    out.checks.push_back(check("stability", "The steady solution is accurate", result.verified, result.verified ? 0.0 : 1.0, "", 0.0,
                               "the linear solve is accepted only below a normwise backward error of 1e-10; the chain's balances close",
                               result.verified ? "verified" : "not verified"));
    finish(out);
    return out;
}

HarvesterDiagnostics harvesterDiagnostics(const HarvesterDevice& device, const HarvesterTransientResult& result, double duration)
{
    HarvesterDiagnostics out;
    out.basis = "interval";
    // Fourth-order Runge-Kutta with the energies carried along: the run's own balance (1e-6 linear; 1e-2 with a rectifier's
    // switching resolved to one step).
    const double tolerance = device.system.circuit.linear() ? 1e-6 : 1e-2;
    chainChecks(result.chain, result.report, "J", tolerance,
                device.system.circuit.linear() ? "linear transient: the fourth-order step error" : "rectifier: switching resolved to one time step", out);
    const double interval = device.boundary.interval;
    const bool consistent = interval == 0.0 || std::abs(interval - duration) <= 1e-9 * duration;
    out.checks.push_back(check("interval", "A consistent interval", consistent, duration, "s", interval, "the run covers the boundary's interval",
                               consistent ? "the run's duration" : "the boundary's interval differs from the run's duration"));
    std::vector<std::string> bad;
    unitsOf(result.toJson(false), bad);
    out.checks.push_back(check("units", "Every unit parses into SI dimensions", bad.empty(), double(bad.size()), "", 0.0, "foundation/Dimensions parseUnit",
                               bad.empty() ? "all parse" : "does not parse: " + bad.front()));
    const double relative = result.apertureWork > 0.0 ? std::abs(result.residual) / result.apertureWork : 0.0;
    out.checks.push_back(check("stability", "The run stays balanced", result.verified && relative <= tolerance, relative, "", tolerance,
                               "the energies carried along the integration close at the end", result.verified ? "verified" : "not verified"));
    finish(out);
    return out;
}

}  // namespace resonant::coupling
