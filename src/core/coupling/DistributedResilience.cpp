#include "coupling/DistributedResilience.h"

#include "accounting/ControlVolume.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <sstream>

namespace resonant::coupling {

using accounting::Entity;
using accounting::EntityKind;
using accounting::Exchange;
using distributed::Domain;
using distributed::MessageKind;
using distributed::System;
using nlohmann::json;

namespace {

std::string fmt(double v, int precision = 4)
{
    std::ostringstream o;
    o.precision(precision);
    o << v;
    return o.str();
}

// The driven acoustic inputs with a declared authority, and the column of each in a solution.
struct Driven {
    std::string node, input;
    double maximum = 0.0;
};

std::vector<Driven> drivenNodes(const System& system, const std::string& targetNode)
{
    std::vector<Driven> out;
    for (const auto& n : system.nodes) {
        if (n.identity.id == targetNode)
            continue;
        for (const auto& a : n.control.actuators) {
            const auto* i = n.interface(a.interface);
            if (i && i->domain == Domain::Acoustic && a.quantity == "volume-velocity" && a.maximum && *a.maximum != 0.0)
                out.push_back({n.identity.id, n.identity.id + "/" + a.id, std::abs(*a.maximum)});
        }
    }
    return out;
}

int column(const NetworkSolution& s, const std::string& input)
{
    for (size_t k = 0; k < s.inputs.size(); ++k)
        if (s.inputs[k].id == input)
            return static_cast<int>(k);
    return -1;
}

int row(const NetworkSolution& s, const std::string& output)
{
    for (size_t r = 0; r < s.outputs.size(); ++r)
        if (s.outputs[r].id == output)
            return static_cast<int>(r);
    return -1;
}

// The system without one node's ability to act: its actuators removed, its aperture rigid (a failed
// resonator's device is gone too), its messages silent.
System withoutNode(const System& system, const std::string& node)
{
    System s = system;
    for (auto& n : s.nodes) {
        if (n.identity.id != node)
            continue;
        n.control.actuators.clear();
        n.control.policy.reset();
        for (auto& i : n.interfaces)
            if (i.domain == Domain::Acoustic && i.port)
                i.port.reset();  // a rigid aperture
    }
    // It neither sends nor receives: its own channels go, and it leaves the others' destinations.
    for (auto& c : s.channels)
        c.to.erase(std::remove(c.to.begin(), c.to.end(), node), c.to.end());
    s.channels.erase(std::remove_if(s.channels.begin(), s.channels.end(),
                                    [&](const distributed::InformationChannel& c) { return c.from == node || c.to.empty(); }),
                     s.channels.end());
    return s;
}

// The focusing drive of a set of inputs at amplitudes a_k on a solved operator: phases -arg H.
std::map<std::string, Complex> focusing(const NetworkSolution& s, int targetRow, const std::vector<Driven>& driven, double fraction)
{
    std::map<std::string, Complex> drive;
    for (const auto& d : driven) {
        const int k = column(s, d.input);
        if (k < 0)
            continue;
        drive[d.input] = std::polar(fraction * d.maximum, -std::arg(s.H(targetRow, k)));
    }
    return drive;
}

double reach(const NetworkSolution& s, int targetRow, const std::vector<Driven>& driven, double fraction)
{
    double sum = 0.0;
    for (const auto& d : driven) {
        const int k = column(s, d.input);
        if (k >= 0)
            sum += fraction * d.maximum * std::abs(s.H(targetRow, k));
    }
    return sum;
}

bool connected(const Eigen::MatrixXd& L)
{
    if (L.rows() <= 1)
        return true;
    Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> es(L);
    return es.eigenvalues()(1) > 1e-9;  // the algebraic connectivity
}

}  // namespace

Result<ResilienceReport> analyzeResilience(const System& system, double f, const std::string& targetOutput, double fraction,
                                           const NetworkOptions& options)
{
    using R = Result<ResilienceReport>;
    if (!(fraction > 0.0) || fraction > 1.0)
        return R::failure("the operating fraction of the actuators' authority is in (0, 1]");
    const std::string targetNode = targetOutput.substr(0, targetOutput.find('/'));
    auto base = solveNetwork(system, f, {}, options);
    if (!base)
        return R::failure(base.message());
    const int T = row(base.value(), targetOutput);
    if (T < 0)
        return R::failure("'" + targetOutput + "' is not an output of the network");
    const std::vector<Driven> driven = drivenNodes(system, targetNode);
    if (driven.empty())
        return R::failure("no driven node with a declared actuator maximum: nothing to fail");
    ResilienceReport rep;
    rep.target = targetOutput;
    rep.operatingFraction = fraction;
    rep.optimum = reach(base.value(), T, driven, fraction);
    auto nominal = solveNetwork(system, f, focusing(base.value(), T, driven, fraction), options);
    if (!nominal)
        return R::failure(nominal.message());
    std::vector<std::string> order;
    for (const auto& d : driven) {
        if (std::any_of(rep.nodes.begin(), rep.nodes.end(), [&](const NodeCriticality& c) { return c.node == d.node; }))
            continue;
        NodeCriticality c;
        c.node = d.node;
        c.optimumWith = rep.optimum;
        c.powerWith = nominal.value().energy.injected;
        const System reduced = withoutNode(system, d.node);
        auto without = solveNetwork(reduced, f, {}, options);
        if (!without)
            return R::failure(without.message());
        const int Tr = row(without.value(), targetOutput);
        std::vector<Driven> remaining;
        for (const auto& x : driven)
            if (x.node != d.node)
                remaining.push_back(x);
        c.optimumWithout = Tr >= 0 ? reach(without.value(), Tr, remaining, fraction) : 0.0;
        c.contribution = c.optimumWith - c.optimumWithout;
        c.lossFraction = c.optimumWith > 0.0 ? 1.0 - std::pow(c.optimumWithout / c.optimumWith, 2) : 0.0;
        c.compensationFactor = c.optimumWithout > 0.0 ? c.optimumWith / c.optimumWithout : std::numeric_limits<double>::infinity();
        c.compensable = c.compensationFactor * fraction <= 1.0 + 1e-12;
        c.critical = !c.compensable;
        if (std::isfinite(c.compensationFactor) && Tr >= 0) {
            auto compensated = solveNetwork(reduced, f, focusing(without.value(), Tr, remaining, std::min(1.0, fraction * c.compensationFactor)), options);
            if (!compensated)
                return R::failure(compensated.message());
            c.powerCompensated = compensated.value().energy.injected;
            c.additionalControlPower = c.powerCompensated - c.powerWith;
        }
        System graph = reduced;  // the information graph of the nodes that remain
        graph.nodes.erase(std::remove_if(graph.nodes.begin(), graph.nodes.end(), [&](const distributed::Node& n) { return n.identity.id == d.node; }),
                          graph.nodes.end());
        c.synchronizationConnected = connected(informationLaplacian(graph, MessageKind::Synchronization));
        c.note = c.compensable ? "the others restore the objective at " + fmt(c.compensationFactor * fraction * 100.0, 3) + " % of their authority"
                               : "the others at full authority reach " + fmt(std::pow(c.optimumWithout / (c.optimumWith * fraction) * fraction, 2) * 100.0, 3)
                                     + " % of the intensity";
        if (!c.synchronizationConnected)
            c.note += "; without it the synchronization graph falls apart: no agreement of the clocks";
        if (c.critical)
            rep.critical.push_back(c.node);
        rep.nodes.push_back(c);
    }
    rep.assumptions = {"a failed node is recalculated, not removed: its actuator gives nothing and its aperture stays in the field as a rigid body "
                       "(a failed resonator's device is gone)",
                       "the network runs at " + fmt(fraction * 100.0, 3) + " % of each actuator's declared maximum; the rest is the reserve",
                       "the optimum is phase-aligned focusing on the target output (every remaining node at the same fraction)",
                       "this is simulated fault tolerance under the stated models, not verified physical reliability"};
    return rep;
}

json ResilienceReport::toJson() const
{
    json nodesJson = json::array();
    for (const auto& c : nodes)
        nodesJson.push_back({{"node", c.node}, {"contribution", c.contribution}, {"optimumWith", c.optimumWith}, {"optimumWithout", c.optimumWithout},
                             {"lossFraction", c.lossFraction}, {"compensationFactor", c.compensationFactor}, {"compensable", c.compensable},
                             {"powerWith", c.powerWith}, {"powerCompensated", c.powerCompensated},
                             {"additionalControlPower", c.additionalControlPower}, {"critical", c.critical},
                             {"synchronizationConnected", c.synchronizationConnected}, {"note", c.note}});
    return {{"format", "resonant.distributed-resilience"}, {"target", target}, {"operatingFraction", operatingFraction}, {"optimum", optimum},
            {"nodes", nodesJson}, {"critical", critical}, {"assumptions", assumptions}};
}

// --- the ledger ------------------------------------------------------------------------------------

accounting::Ledger networkLedger(const NetworkSolution& s, const NetworkLedgerOptions& o)
{
    accounting::Ledger L;
    L.id = "network:" + s.system;
    L.title = "Distributed network " + s.system + " at " + fmt(s.frequency) + " Hz";
    L.sourceKind = "distributed-network";
    L.solver = "coupling::solveNetwork";
    L.solverVersion = kDistributedNetworkModelVersion;
    L.basis = accounting::Basis::Rate;
    std::set<std::string> nodeEntities;
    const auto nodeEntity = [&](const std::string& node) {
        const std::string id = "node:" + node;
        if (nodeEntities.insert(id).second)
            L.entities.push_back(Entity{id, node, EntityKind::Body, "", node, "", "", "", ""});
        return id;
    };
    const auto exchange = [&](const std::string& id, const std::string& from, const std::string& to, const std::string& category, double amount,
                              const std::string& note) {
        if (amount == 0.0)
            return;
        Exchange e;
        e.id = id;
        e.from = from;
        e.to = to;
        e.family = accounting::Family::Energy;
        e.category = category;
        e.amount = amount;
        e.method = "coupling::solveNetwork";
        e.note = note;
        L.exchanges.push_back(e);
    };
    bool medium = false;
    for (const auto& p : s.ports)
        medium = medium || p.radiating;
    if (medium) {
        L.entities.push_back(Entity{"medium", "the medium", EntityKind::Field, "acoustic", "", "", "", "",
                                    s.attenuation && s.medium.attenuation > 0.0 ? "its own absorption is booked with the far field" : ""});
        L.entities.push_back(Entity{"far-field", "beyond the modelled boundary", EntityKind::Environment, "acoustic", "", "", "", "", ""});
    }
    // Supplies.
    for (size_t k = 0; k < s.inputs.size(); ++k) {
        if (k >= s.inputPower.size() || s.inputPower[k] == 0.0)
            continue;
        const std::string src = "supply:" + s.inputs[k].id;
        L.entities.push_back(Entity{src, "actuator " + s.inputs[k].id, EntityKind::Source, "", "", "", "", "", ""});
        exchange("in:" + s.inputs[k].id, src, nodeEntity(s.inputs[k].node), "work", s.inputPower[k], "the actuator's work on the network");
    }
    // Ports.
    double net = 0.0;
    for (const auto& p : s.ports) {
        const std::string node = nodeEntity(p.node);
        if (p.radiating) {
            if (p.radiated >= 0.0)
                exchange("rad:" + p.id, node, "medium", "radiation", p.radiated, "radiated into the medium");
            else
                exchange("rad:" + p.id, "medium", node, "radiation", -p.radiated, "taken from the medium");
            net += p.radiated;
        }
        const double heat = p.absorbed - p.shuntPower;
        if (heat > 0.0) {
            const std::string sink = "heat:" + p.id;
            L.entities.push_back(Entity{sink, "dissipated at " + p.id, EntityKind::Sink, "", "", "", "", "", ""});
            exchange("loss:" + p.id, node, sink, "dissipation", heat, o.useful.count(p.id) ? "useful: absorbed by a target" : "lost in the device or damper");
        }
        if (p.shuntPower > 0.0) {
            const std::string sink = "circuit:" + p.id;
            L.entities.push_back(Entity{sink, "the shunt circuit of " + p.id, EntityKind::Sink, "electrical", "", "", "", "", ""});
            exchange("shunt:" + p.id, node, sink, "transfer", p.shuntPower, "delivered to the shunt's circuit");
        }
    }
    if (medium)
        exchange("out", "medium", "far-field", "radiation", net, "beyond the modelled boundary");
    // Couplings between nodes: each transfer once, the loss inside it to its own sink.
    for (const auto& c : s.couplings) {
        if (!c.computed || c.model == "acoustic.freefield.point")
            continue;  // free-field exchanges pass through the medium
        const std::string from = nodeEntity(c.from.substr(0, c.from.find('.'))), to = nodeEntity(c.to.substr(0, c.to.find('.')));
        if (c.power >= 0.0)
            exchange("transfer:" + c.id, from, to, "transfer", c.power, "through " + c.model);
        else
            exchange("transfer:" + c.id, to, from, "transfer", c.powerReverse, "through " + c.model);
        if (c.dissipated > 0.0) {
            const std::string sink = "loss:" + c.id;
            L.entities.push_back(Entity{sink, "lost in " + c.id, EntityKind::Sink, "", "", "", "", "", ""});
            exchange("lossof:" + c.id, c.power >= 0.0 ? from : to, sink, "dissipation", c.dissipated, "lost inside the coupling");
        }
    }
    if (o.communicationPower > 0.0) {
        L.entities.push_back(Entity{"coordination-supply", "coordination supply", EntityKind::Source, "electrical", "", "", "", "", ""});
        L.entities.push_back(Entity{"coordination-use", "sensing, messaging and computing", EntityKind::Sink, "electrical", "", "", "", "", ""});
        exchange("coordination", "coordination-supply", "coordination-use", "work", o.communicationPower,
                 o.communicationNote.empty() ? "control and coordination overhead, outside the physical network" : o.communicationNote);
    }
    L.notes = {"rate basis (W, peak-amplitude time averages); a steady state stores nothing on average",
               "an exchange between two nodes is booked once; free-field interactions pass through the medium entity",
               "control and coordination energy is booked outside the physical network"};
    return L;
}

EnergyStatement energyStatement(const NetworkSolution& s, const NetworkLedgerOptions& o)
{
    EnergyStatement st;
    st.basis = "rate (W)";
    const accounting::Ledger L = networkLedger(s, o);
    for (const auto& e : L.exchanges) {
        if (e.from.rfind("supply:", 0) == 0)
            st.entering += e.amount;
        else if (e.to == "far-field")
            st.radiatedOut += e.amount;
        else if (e.to.rfind("heat:", 0) == 0 || e.to.rfind("circuit:", 0) == 0) {
            const std::string port = e.to.substr(e.to.find(':') + 1);
            (o.useful.count(port) ? st.usefulGross : st.losses) += e.amount;
        } else if (e.to.rfind("loss:", 0) == 0)
            st.losses += e.amount;
        else if (e.category == "transfer" && e.from.rfind("node:", 0) == 0 && e.to.rfind("node:", 0) == 0)
            st.transferredBetweenNodes += e.amount;
    }
    st.controlOverhead = o.communicationPower;
    st.netUseful = st.usefulGross - st.controlOverhead;
    st.residual = st.entering - st.usefulGross - st.losses - st.radiatedOut - st.storedChange;
    st.efficiency = st.entering + st.controlOverhead > 0.0 ? st.usefulGross / (st.entering + st.controlOverhead) : 0.0;
    accounting::AccountingSystem network;
    network.id = "network";
    network.name = "the network (its nodes and the medium)";
    network.kind = accounting::SystemKind::ControlVolume;
    for (const auto& e : L.entities)
        if (e.kind == EntityKind::Body || e.kind == EntityKind::Field)
            network.members.push_back(e.id);
    st.boundary = "the network: its nodes and the medium; the actuators' supplies, the sinks, the shunt circuits and the far field are outside; "
                  "coordination energy is overhead outside the physical balance";
    const accounting::Report report = accounting::evaluate(L, network, accounting::Tolerances{});
    st.balance = accounting::worst(report.checks);
    return st;
}

EnergyStatement runEnergyStatement(const CoordinationRecord& r, const std::set<std::string>& useful)
{
    EnergyStatement st;
    st.basis = "interval (J)";
    st.entering = r.controlEnergy;
    for (const auto& [port, energy] : r.absorbedEnergy)
        (useful.count(port) ? st.usefulGross : st.losses) += energy;
    st.losses += r.ductLossEnergy;  // the ducts' walls (RES-DPS-042: left out before, so a run with ducts never balanced)
    st.radiatedOut = r.radiatedEnergy;
    st.controlOverhead = r.communicationEnergy;
    st.netUseful = st.usefulGross - st.controlOverhead;
    st.residual = st.entering - st.usefulGross - st.losses - st.radiatedOut - st.storedChange;
    st.efficiency = st.entering + st.controlOverhead > 0.0 ? st.usefulGross / (st.entering + st.controlOverhead) : 0.0;
    st.boundary = "the network over the run, epoch by epoch (quasi-static: no energy stored between epochs); communication energy as overhead";
    st.balance = std::abs(st.residual) <= 1e-9 * std::max(st.entering, 1e-30) ? accounting::CheckStatus::Verified : accounting::CheckStatus::Exceeded;
    return st;
}

json EnergyStatement::toJson() const
{
    return {{"basis", basis}, {"entering", entering}, {"usefulGross", usefulGross}, {"controlOverhead", controlOverhead}, {"netUseful", netUseful},
            {"losses", losses}, {"radiatedOut", radiatedOut}, {"transferredBetweenNodes", transferredBetweenNodes}, {"storedChange", storedChange},
            {"residual", residual}, {"efficiency", efficiency}, {"boundary", boundary}, {"balance", accounting::toString(balance)}};
}

}  // namespace resonant::coupling
