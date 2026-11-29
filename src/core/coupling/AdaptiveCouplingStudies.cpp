// The coupled-resonator study kind (REQ-CHAT-20261128-125, RES-ADS-010, RES-ADS-011).
//
//   {"kind": "coupled-resonators", "model": {"type": "network", ...}, "from", "to",
//    "initial": {...}, "excitation": {...}, "duration", "samples", "solver": {...}}
//
// The transient of a network of two or more connected resonators with the energy of each
// resonator, of the coupling, the dissipation and the external work over time, the transfer
// from one resonator to another, and the modes of the network linearized about rest.
#include "coupling/AdaptiveStudySupport.h"

#include "oscillators/EnergyTransfer.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling::adaptive {

using nlohmann::json;
using RJ = Result<json>;

namespace {

struct CoupledStudy {
    TransientSetup setup;
    int from = 0, to = 1;
};

Result<CoupledStudy> parseCoupled(const json& study)
{
    using R = Result<CoupledStudy>;
    auto setup = parseTransientSetup(study, "coupled-resonators", "Coupled resonators", {"from", "to"});
    if (!setup)
        return R::failure(setup.message());
    CoupledStudy c;
    c.setup = setup.take();
    const auto& net = c.setup.network;
    if (net.linear.size() < 2)
        return R::failure("a coupled-resonators study needs at least two coordinates");
    try {
        c.from = study.contains("from") ? coordinateIndex(net, study.at("from"), "'from'") : 0;
        c.to = study.contains("to") ? coordinateIndex(net, study.at("to"), "'to'") : (c.from == 0 ? 1 : 0);
    } catch (const std::exception& e) {
        return R::failure(e.what());
    }
    if (c.from < 0 || c.to < 0 || c.from == c.to)
        return R::failure("'from' and 'to' are two different coordinates of the network");
    if (!oscillators::connected(net, c.from, c.to))
        return R::failure("the resonators '" + net.linear.names[static_cast<size_t>(c.from)] + "' and '" + net.linear.names[static_cast<size_t>(c.to)] +
                          "' are not connected by any spring, damper or element: they are independent systems, not a coupled one");
    if (c.setup.convergence)
        return R::failure("the step-convergence study belongs to the nonlinear-transient kind");
    c.setup.normalized["from"] = coordinateName(net, c.from);
    c.setup.normalized["to"] = coordinateName(net, c.to);
    return c;
}

RJ runCoupled(const json& study, JobContext* context)
{
    auto parsed = parseCoupled(study);
    if (!parsed)
        return RJ::failure(parsed.message());
    CoupledStudy c = parsed.take();
    TransientSetup& t = c.setup;
    const int n = t.network.linear.size();
    const dynamics::Excitation& ex = t.excitation;
    const int coordinate = t.coordinate;
    if (!ex.empty())
        t.options.force = [&ex, coordinate, n](double time) {
            std::vector<double> f(static_cast<size_t>(n), 0.0);
            f[static_cast<size_t>(coordinate)] = ex.value(time);
            return f;
        };
    auto run = oscillators::integrate(t.network, t.options, context);
    if (!run)
        return RJ::failure(run.message());
    const oscillators::NonlinearRecord& r = run.value();
    const auto& names = t.network.linear.names;

    std::vector<double> stored;
    for (size_t i = 0; i < r.time.size(); ++i)
        stored.push_back(r.kinetic[i] + r.potential[i]);
    json series = {{"time", r.time}, {"couplingEnergy", r.couplingEnergy}, {"storedEnergy", stored}, {"externalWork", r.supplied},
                   {"dissipated", r.dissipated}, {"resonatorEnergy", json::object()}, {"displacement", json::object()}};
    for (int i = 0; i < n; ++i) {
        series["resonatorEnergy"][names[static_cast<size_t>(i)]] = r.energy[static_cast<size_t>(i)];
        series["displacement"][names[static_cast<size_t>(i)]] = r.displacement[static_cast<size_t>(i)];
    }
    json warnings = r.diagnostics.warnings;
    json out = {{"format", kAdaptiveResultFormat},
                {"version", kAdaptiveResultVersion},
                {"kind", "coupled-resonators"},
                {"study", t.normalized},
                {"provenance", "computed (simulation of a lumped model; no measurement)"},
                {"units", {{"time", "s"}, {"energy", "J"}, {"displacement", t.network.coordinateUnit}, {"frequencyHz", "Hz"}}},
                {"series", series},
                {"dissipatedByMechanism", r.dissipatedByMechanism},
                {"diagnostics", toJson(r.diagnostics)}};
    out["study"]["solver"]["step"] = r.step > 0.0 ? r.step : t.options.solver.step;
    json metrics = {{"energyResidual", r.residual}, {"elementEnergyResidual", r.elementResidual}, {"externalWork", r.supplied.back()},
                    {"dissipatedEnergy", r.dissipated.back()}, {"initialStoredEnergy", stored.front()}, {"storedEnergy", stored.back()}};

    auto transfer = oscillators::energyTransfer(r, c.from, c.to);
    if (transfer) {
        const auto& x = transfer.value();
        out["transfer"] = {{"from", names[static_cast<size_t>(c.from)]},
                           {"to", names[static_cast<size_t>(c.to)]},
                           {"referenceEnergy", x.initialEnergy},
                           {"maximumTransferFraction", x.maximumTransferFraction},
                           {"transferTime", x.transferTime},
                           {"remainingFraction", x.remainingFraction},
                           {"exchangePeriod", x.exchangePeriod},
                           {"maximumCouplingFraction", x.maximumCouplingFraction},
                           {"localized", x.localized}};
        metrics["maximumTransferFraction"] = x.maximumTransferFraction;
    } else {
        warnings.push_back("no energy-transfer analysis: " + transfer.message());
    }

    // The modes of the network linearized about rest: frequencies, splitting, shapes.
    auto linear = oscillators::linearized(t.network);
    if (linear) {
        int rigid = 0;
        auto modes = oscillators::naturalModes(linear.value(), &rigid);
        if (modes) {
            json list = json::array();
            for (const auto& m : modes.value())
                list.push_back({{"frequencyHz", m.frequencyHz}, {"undampedHz", m.undampedHz}, {"decayRate", m.decayRate}, {"quality", number(m.quality)},
                                {"shape", m.shape}, {"participation", m.participation}, {"symmetry", m.symmetry}});
            out["modes"] = {{"about", "rest"},
                            {"list", list},
                            {"rigidModes", rigid},
                            {"note", "the modes of the network linearized about rest: at finite amplitude the nonlinear elements move the frequencies"}};
            if (modes.value().size() >= 2)
                metrics["splittingHz"] = modes.value()[1].frequencyHz - modes.value()[0].frequencyHz;
        } else {
            warnings.push_back("no linearized modes: " + modes.message());
        }
    }
    out["metrics"] = metrics;
    out["warnings"] = warnings;
    out["notes"] = json::array({"a resonator's energy is its kinetic energy and its own (grounded) stored energy; springs and elements between two coordinates "
                                "belong to the coupling and are counted once",
                                "external work = change of stored energy + dissipation, to the residual stated"});
    return out;
}

}  // namespace

void registerCouplingStudyKinds(std::vector<AdaptiveStudyKind>& kinds)
{
    kinds.push_back({"coupled-resonators", "Coupled resonators: energy exchange",
                     "The transient of two or more connected resonators (linear or nonlinear coupling): the energy of each resonator, of the coupling, "
                     "the dissipation and the external work over time, the transfer between two of them, and the modes of the network linearized about rest. "
                     "Resonators that are not connected are refused: independent systems are not a coupled array.",
                     {{"model", "a network with at least two connected coordinates"},
                      {"from", "the resonator the transfer starts from (default: the first coordinate)"},
                      {"to", "the resonator the transfer goes to (default: the second)"},
                      {"initial", "displacement and velocity per coordinate"},
                      {"excitation", "a force on one coordinate (optional)"},
                      {"duration", "s"},
                      {"samples", "stored samples (default 400)"},
                      {"solver", "rk4 or dopri45"}},
                     "the beat period and complete transfer of two identical linear resonators; the self-trapping threshold A^2 = 16 k_c / (3 beta) of two "
                     "coupled Duffing oscillators (the discrete self-trapping dimer)",
                     [](const json& study) -> RJ {
                         auto c = parseCoupled(study);
                         return c ? RJ(c.value().setup.normalized) : RJ::failure(c.message());
                     },
                     runCoupled});
}

}  // namespace resonant::coupling::adaptive
