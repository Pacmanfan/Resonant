#include "coupling/ProgrammableEnergy.h"

#include "coupling/ProgrammableNetworks.h"
#include "oscillators/LumpedNetwork.h"
#include "programmable/Actuation.h"
#include "programmable/Configurations.h"

#include <cmath>
#include <limits>
#include <sstream>

namespace resonant::coupling {

using namespace programmable;
using namespace accounting;
using nlohmann::json;

namespace {

std::string number(double value)
{
    std::ostringstream out;
    out.precision(4);
    out << value;
    return out.str();
}

Entity entity(std::string id, std::string name, EntityKind kind, std::string domain)
{
    Entity e;
    e.id = std::move(id);
    e.name = std::move(name);
    e.kind = kind;
    e.domain = std::move(domain);
    return e;
}

Exchange energy(std::string id, std::string from, std::string to, std::string category, std::string mechanism, double amount, std::string method)
{
    Exchange x;
    x.id = std::move(id);
    x.from = std::move(from);
    x.to = std::move(to);
    x.family = Family::Energy;
    x.category = std::move(category);
    x.mechanism = std::move(mechanism);
    x.amount = amount;
    x.method = std::move(method);
    return x;
}

Holding holding(std::string id, std::string entityId, std::string form, double initial, double final, std::string method)
{
    Holding h;
    h.id = std::move(id);
    h.entity = std::move(entityId);
    h.family = Family::Energy;
    h.form = std::move(form);
    h.initial = initial;
    h.final = final;
    h.method = std::move(method);
    return h;
}

}  // namespace

Ledger transitionLedger(const Structure& s, const TransitionResult& r)
{
    Ledger l;
    l.id = "transition:" + s.id + ":" + r.plan.from + "->" + r.plan.to;
    l.title = "Transition " + (r.plan.from.empty() ? std::string("(state)") : r.plan.from) + " -> " + (r.plan.to.empty() ? std::string("(state)") : r.plan.to);
    l.sourceKind = "programmable-transition";
    l.solver = r.fidelity;
    l.basis = Basis::Interval;
    l.t0 = r.time.empty() ? 0.0 : r.time.front();
    l.t1 = r.time.empty() ? 0.0 : r.time.back();
    l.entities.push_back(entity("supply", "Electrical supply", EntityKind::Source, "electrical"));
    l.entities.push_back(entity("structure", s.name.empty() ? s.id : s.name, EntityKind::Body, "mechanical"));
    l.entities.push_back(entity("heat", "Heat (dissipation)", EntityKind::Sink, "thermal"));
    for (const ActuatorHistory& a : r.actuators) {
        const std::string drive = "drive:" + a.mechanism;
        if (!l.entity(drive))
            l.entities.push_back(entity(drive, a.mechanism, EntityKind::Element, "electromechanical"));
        l.exchanges.push_back(energy("electrical:" + a.mechanism, "supply", drive, "work", "electrical", a.electricalEnergy,
                                     "motoring power / efficiency + holding power over the transition"));
        if (a.recovered > 0)
            l.exchanges.push_back(energy("regenerated:" + a.mechanism, drive, "supply", "work", "electrical", a.recovered,
                                         "braking power x the stated regeneration fraction"));
        l.exchanges.push_back(energy("work:" + a.mechanism, drive, "structure", "work", "mechanical", a.positiveWork,
                                     "integral of the positive force x velocity"));
        if (a.negativeWork < 0)
            l.exchanges.push_back(energy("braking:" + a.mechanism, "structure", drive, "work", "mechanical", -a.negativeWork,
                                         "integral of the negative force x velocity"));
        l.exchanges.push_back(energy("drive loss:" + a.mechanism, drive, "heat", "dissipation", "drive", a.driveLoss,
                                     "motoring x (1 / efficiency - 1) + braking x (1 - regeneration) + holding"));
    }
    const TransitionEnergy& e = r.energy;
    if (e.frictionLoss != 0)
        l.exchanges.push_back(energy("friction", "structure", "heat", "dissipation", "joint friction", e.frictionLoss, "integral of the joints' friction power"));
    if (e.dampingLoss != 0)
        l.exchanges.push_back(energy("damping", "structure", "heat", "dissipation", "connection damping", e.dampingLoss, "integral of c (d gap / dt)^2"));
    if (e.impactLoss != 0)
        l.exchanges.push_back(energy("impact", "structure", "heat", "dissipation", "impact", e.impactLoss,
                                     "relative kinetic energy lost at engagements (mu v^2 / 2)"));
    if (e.switchingEnergy > 0) {
        l.entities.push_back(entity("switches", "Switching mechanisms", EntityKind::Element, "electromechanical"));
        l.exchanges.push_back(energy("switching", "supply", "switches", "work", "electrical", e.switchingEnergy, "the stated switching energies"));
        l.exchanges.push_back(energy("switching loss", "switches", "heat", "dissipation", "switching", e.switchingEnergy,
                                     "a switch's stated energy ends as heat"));
    }
    l.holdings.push_back(holding("kinetic", "structure", "kinetic", 0.0, e.kineticChange, "q' M(q) q' / 2 (zero at rest)"));
    l.holdings.push_back(holding("gravitational", "structure", "potential", 0.0, e.gravityChange, "- sum m g . p_c, from the start"));
    l.holdings.push_back(holding("elastic", "structure", "elastic", 0.0, e.elasticChange, "sum k (gap - rest)^2 / 2, from the start"));
    if (std::abs(e.residual) > 0) {
        NumericalEstimate n;
        n.source = "differencing of the sampled motion";
        n.method = "the residual of the rigid-body work balance";
        n.amount = std::abs(e.residual);
        l.numerical.push_back(n);
    }
    l.notes.push_back(std::string("boundary: ") + kProgrammableBoundary);
    for (const std::string& x : r.limitations)
        l.notes.push_back(x);
    return l;
}

HoldingCost holdingCost(const Structure& s, const ConfigurationState& state)
{
    HoldingCost out;
    const ConfigurationState home = [&] {
        ConfigurationState h = state;
        for (const Joint& j : s.joints)
            if (j.kind != JointKind::Fixed)
                h.joints[j.id] = std::clamp(0.0, j.lower, j.upper);
        return h;
    }();
    auto engagedRigid = [&](const std::string& component) {
        for (const Connection& c : s.connections) {
            if (c.a != component && c.b != component)
                continue;
            auto it = state.connections.find(c.id);
            const std::string name = it != state.connections.end() ? it->second : c.states.front().name;
            for (const ConnectionState& st : c.states)
                if (st.name == name && st.engagement == Engagement::Rigid)
                    return true;
        }
        return false;
    };
    for (const Mechanism& m : s.mechanisms) {
        auto a = actuatorCharacteristic(m);
        if (!a)
            continue;
        double power = 0.0;
        if (a.value().kind == ActuatorKind::Switch) {
            for (const Connection& c : s.connections) {
                if (c.mechanism != m.id || c.states.size() < 2)
                    continue;
                auto it = state.connections.find(c.id);
                for (const ConnectionState& st : c.states)
                    if (it != state.connections.end() && st.name == it->second && st.engagement != Engagement::Disconnected
                        && st.name != c.states.front().name)
                        power += a.value().holdingPower;
            }
        } else {
            for (const Joint& j : s.joints)
                if (j.mechanism == m.id && std::abs(state.joints.at(j.id) - home.joints.at(j.id)) > 1e-12 && !engagedRigid(j.child))
                    power += a.value().holdingPower;
        }
        out.holding += power;
        out.standby += a.value().standbyPower;
        if (power + a.value().standbyPower > 0)
            out.terms.push_back({m.id, power + a.value().standbyPower});
    }
    return out;
}

Result<Ledger> waveOperatingLedger(const Structure& s, const std::string& configuration, const WaveSettings& settings, double frequency,
                                   double duration)
{
    using R = Result<Ledger>;
    const Configuration* c = s.configuration(configuration);
    if (!c)
        return R::failure(configuration + " is not a configuration");
    if (!(duration > 0))
        return R::failure("the operating interval must be positive");
    auto model = waveModel(s, c->state, settings);
    if (!model)
        return R::failure(model.message());
    auto point = acoustics::solveNetwork(model.value().network, frequency);
    if (!point)
        return R::failure(point.message());
    const acoustics::NetworkPoint& p = point.value();
    Ledger l;
    l.id = "operation:" + s.id + ":" + configuration;
    l.title = "Operating " + configuration + " at " + number(frequency) + " Hz for " + number(duration) + " s";
    l.sourceKind = "programmable-operation";
    l.solver = "plane-wave network of one configuration (steady state)";
    l.basis = Basis::Interval;
    l.t1 = duration;
    l.entities.push_back(entity("acoustic source", "Acoustic source (incident wave)", EntityKind::Source, "acoustic"));
    l.entities.push_back(entity("waveguide", "The configuration's waveguide", EntityKind::Body, "acoustic"));
    l.entities.push_back(entity("reflected", "Reflected towards the source", EntityKind::Sink, "acoustic"));
    l.entities.push_back(entity("heat", "Heat (dissipation)", EntityKind::Sink, "thermal"));
    l.exchanges.push_back(energy("incident", "acoustic source", "waveguide", "radiation", "incident wave", p.incident * duration, "|p_i|^2 S / (2 rho c) x duration"));
    l.exchanges.push_back(energy("reflection", "waveguide", "reflected", "radiation", "reflected wave", p.reflected * duration, "|p_r|^2 S / (2 rho c) x duration"));
    for (const auto& [port, w] : p.transmitted) {
        l.entities.push_back(entity("port:" + port, "Output " + port, EntityKind::Sink, "acoustic"));
        l.exchanges.push_back(energy("transmitted:" + port, "waveguide", "port:" + port, "radiation", "transmitted wave", w * duration,
                                     "power into the termination x duration"));
    }
    for (const auto& [id, w] : p.absorbed)
        l.exchanges.push_back(energy("absorbed:" + id, "waveguide", "heat", "dissipation", "viscous (" + id + ")", w * duration, "Re(Z) |U|^2 / 2 x duration"));
    for (const auto& [id, w] : p.ductLoss)
        l.exchanges.push_back(energy("wall:" + id, "waveguide", "heat", "dissipation", "wall losses (" + id + ")", w * duration,
                                     "net power through the duct's ends x duration"));
    const HoldingCost cost = holdingCost(s, c->state);
    if (cost.total() > 0) {
        l.entities.push_back(entity("supply", "Electrical supply", EntityKind::Source, "electrical"));
        l.entities.push_back(entity("keeping", "Drives and switches keeping the configuration", EntityKind::Element, "electromechanical"));
        l.exchanges.push_back(energy("holding", "supply", "keeping", "work", "electrical", cost.total() * duration, "holding and standby power x duration"));
        l.exchanges.push_back(energy("holding loss", "keeping", "heat", "dissipation", "holding", cost.total() * duration, "the holding power ends as heat"));
    }
    if (std::abs(p.residual) > 0) {
        NumericalEstimate n;
        n.source = "the network's linear solve";
        n.method = "delivered - outgoing power";
        n.amount = std::abs(p.residual) * duration;
        l.numerical.push_back(n);
    }
    l.notes.push_back(std::string("boundary: ") + kProgrammableBoundary);
    for (const std::string& w : p.warnings)
        l.notes.push_back(w);
    return l;
}

Result<HarvestPoint> harvestedPower(const Structure& s, const ConfigurationState& state, const HarvestSpec& spec, double frequency)
{
    using R = Result<HarvestPoint>;
    auto net = lumpedNetwork(s, state, spec.direction);
    if (!net)
        return R::failure(net.message());
    int driven = -1;
    for (std::size_t i = 0; i < net.value().coordinates.size(); ++i)
        for (const std::string& id : net.value().coordinates[i])
            if (id == spec.driven)
                driven = static_cast<int>(i);
    if (driven < 0)
        return R::failure(spec.driven + " is not a coordinate of the network");
    std::vector<std::complex<double>> force(static_cast<std::size_t>(net.value().network.size()), 0.0);
    force[static_cast<std::size_t>(driven)] = spec.force;
    auto response = oscillators::drivenResponse(net.value().network, force, {frequency});
    if (!response)
        return R::failure(response.message());
    const oscillators::DrivenPoint& d = response.value().front();
    HarvestPoint out;
    out.frequencyHz = frequency;
    out.supplied = d.suppliedPower;
    for (const auto& [mechanism, w] : d.dissipated) {
        if (mechanism == spec.load)
            out.absorbed += w;
        else
            out.mechanicalLoss += w;
    }
    out.useful = out.absorbed * spec.conversionEfficiency;
    return out;
}

json Economics::toJson() const
{
    auto finite = [](double x) { return std::isfinite(x) ? json(x) : json(); };
    return {{"staticNetPerCycle", staticNetPerCycle},
            {"reconfiguringNetPerCycle", reconfiguringNetPerCycle},
            {"advantagePerCycle", advantagePerCycle},
            {"advantageOverCycles", advantageOverCycles},
            {"energyPerTransition", energyPerTransition},
            {"timePerTransition", timePerTransition},
            {"breakEvenDwell", finite(breakEvenDwell)},
            {"cyclesToRecoverTransitions", finite(cyclesToRecoverTransitions)},
            {"pays", pays},
            {"boundary", boundary},
            {"verdict", verdict}};
}

Economics reconfigurationEconomics(const EconomicsInput& in)
{
    Economics out;
    const double T = in.dwell;
    out.staticNetPerCycle = (in.usefulA1 + in.usefulA2) * T - in.holdingA * 2 * T;
    // Reconfiguring: A over condition 1, the transition to B (no output), B for the rest of
    // condition 2, the transition back (no output, at the end of condition 2).
    const double inB = std::max(0.0, T - in.timeAB - in.timeBA);
    out.reconfiguringNetPerCycle = in.usefulA1 * T - in.holdingA * T + in.usefulB2 * inB - in.holdingB * T - in.energyAB - in.energyBA;
    out.advantagePerCycle = out.reconfiguringNetPerCycle - out.staticNetPerCycle;
    out.advantageOverCycles = out.advantagePerCycle * std::max(1, in.cycles);
    out.energyPerTransition = 0.5 * (in.energyAB + in.energyBA);
    out.timePerTransition = 0.5 * (in.timeAB + in.timeBA);
    // The dwell at which reconfiguring breaks even: (P_B2 - P_A2 - (h_B - h_A)) T = E + P_B2 (t_AB + t_BA).
    const double gain = in.usefulB2 - in.usefulA2 - (in.holdingB - in.holdingA);
    const double cost = in.energyAB + in.energyBA + in.usefulB2 * (in.timeAB + in.timeBA);
    out.breakEvenDwell = gain > 0 ? cost / gain : std::numeric_limits<double>::infinity();
    out.cyclesToRecoverTransitions = gain > 0 && T > 0 ? (in.energyAB + in.energyBA) / (gain * T) : std::numeric_limits<double>::infinity();
    out.pays = out.advantagePerCycle > 0;
    if (gain <= 0)
        out.verdict = "reconfiguring never pays: in condition 2 configuration B gains nothing over A net of its holding power";
    else if (out.pays)
        out.verdict = "reconfiguring pays: " + number(out.advantagePerCycle) + " J more useful energy per cycle; it breaks even above a dwell of "
                      + number(out.breakEvenDwell) + " s";
    else
        out.verdict = "reconfiguring does not pay at this dwell: it breaks even above " + number(out.breakEvenDwell) + " s per condition";
    return out;
}

}  // namespace resonant::coupling
