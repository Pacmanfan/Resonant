#include "coupling/DistributedMaterials.h"

#include "fpcm/FieldProgrammableMaterial.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <sstream>

namespace resonant::coupling {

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

std::string describe(const FpcmShunt& s)
{
    if (s.kind == "resistance")
        return "resistance " + fmt(s.resistance) + " ohm";
    if (s.kind == "capacitance")
        return "capacitance " + fmt(s.capacitance) + " F";
    if (s.kind == "resistance-capacitance")
        return "resistance " + fmt(s.resistance) + " ohm with " + fmt(s.capacitance) + " F";
    return s.kind;
}

json shuntJson(const FpcmShunt& s) { return {{"kind", s.kind}, {"resistance", s.resistance}, {"capacitance", s.capacitance}}; }

// A shunt as a conductance and a capacitance (a short: an infinite conductance).
struct Admittance {
    double g = 0.0, c = 0.0;
    bool shorted = false;
};
Admittance admittanceOf(const FpcmShunt& s)
{
    Admittance a;
    if (s.kind == "short")
        a.shorted = true;
    if ((s.kind == "resistance" || s.kind == "resistance-capacitance") && s.resistance > 0.0)
        a.g = 1.0 / s.resistance;
    if (s.kind == "capacitance" || s.kind == "resistance-capacitance")
        a.c = s.capacitance;
    return a;
}
FpcmShunt shuntOf(const Admittance& a)
{
    FpcmShunt s;
    if (a.shorted) {
        s.kind = "short";
    } else if (a.g > 0.0 && a.c > 0.0) {
        s.kind = "resistance-capacitance";
        s.resistance = 1.0 / a.g;
        s.capacitance = a.c;
    } else if (a.g > 0.0) {
        s.kind = "resistance";
        s.resistance = 1.0 / a.g;
    } else if (a.c > 0.0) {
        s.kind = "capacitance";
        s.capacitance = a.c;
    } else {
        s.kind = "open";
    }
    return s;
}

const distributed::Interface* portInterface(const System& system, const std::string& port, const distributed::Node** node = nullptr)
{
    const auto dot = port.find('.');
    if (dot == std::string::npos)
        return nullptr;
    const distributed::Node* n = system.node(port.substr(0, dot));
    if (node)
        *node = n;
    return n ? n->interface(port.substr(dot + 1)) : nullptr;
}

const PortState* portState(const NetworkSolution& s, const std::string& port)
{
    for (const auto& p : s.ports)
        if (p.id == port)
            return &p;
    return nullptr;
}

double siOf(const distributed::Quantity& q)
{
    auto v = q.si();
    return v ? v.value() : q.value;
}

bool better(double a, double b, const std::string& sense) { return sense == "minimize" ? a < b : a > b; }

}  // namespace

Result<std::map<std::string, fpcm::FieldResponsiveMaterial>> networkMaterials(const System& system, const Project& project)
{
    using R = Result<std::map<std::string, fpcm::FieldResponsiveMaterial>>;
    std::map<std::string, fpcm::FieldResponsiveMaterial> out;
    auto ws = fpcm::workspaceOf(project);
    for (const auto& n : system.nodes)
        for (const auto& i : n.interfaces) {
            if (!i.port || i.port->material.empty())
                continue;
            const fpcm::FieldResponsiveMaterial* m = ws ? ws.value().material(i.port->material) : nullptr;
            if (!m)
                return R::failure("node '" + n.identity.id + "' interface '" + i.id + "': the material '" + i.port->material
                                  + "' is not in the project's field-programmable materials");
            out[m->id] = *m;
        }
    return out;
}

std::string MaterialObjective::unit() const
{
    if (kind == "shunt-power" || kind == "absorbed")
        return "W";
    return "";
}

double objectiveValue(const NetworkSolution& s, const MaterialObjective& o)
{
    if (o.kind == "shunt-power") {
        double sum = 0.0;
        for (const auto& p : s.ports)
            sum += p.shuntPower;
        return sum;
    }
    if (o.kind == "absorbed") {
        double sum = 0.0;
        for (const auto& p : s.ports)
            sum += p.absorbed;
        return sum;
    }
    for (size_t i = 0; i < s.outputs.size(); ++i)
        if (s.outputs[i].id == o.output)
            return std::abs(s.y(static_cast<int>(i)));
    return std::numeric_limits<double>::quiet_NaN();
}

Result<FpcmShunt> actualShunt(const fpcm::FieldResponsiveMaterial& m, const FpcmShunt& from, const FpcmShunt& to, double elapsed)
{
    using R = Result<FpcmShunt>;
    const std::string& law = m.transition.kind;
    if (law == "instantaneous")
        return to;
    if (law != "first-order")
        return R::failure("the material '" + m.id + "' follows a " + law + " law: no switching mechanism with that law has a model "
                          "(coupling/FpcmSwitching refuses it too)");
    const auto tau = m.transition.parameters.find("tau");
    if (tau == m.transition.parameters.end() || !(tau->second.value > 0.0))
        return R::failure("the material '" + m.id + "' states a first-order law without its tau");
    const double f = 1.0 - std::exp(-std::max(elapsed, 0.0) / tau->second.value);
    const Admittance a = admittanceOf(from), b = admittanceOf(to);
    Admittance x;
    if (a.shorted || b.shorted) {
        x = f < 0.5 ? a : b;  // a short is a switch: it closes or opens half-way through the transition
    } else {
        x.g = a.g + (b.g - a.g) * f;
        x.c = a.c + (b.c - a.c) * f;
    }
    return shuntOf(x);
}

Result<MaterialChain> materialChain(const System& system, const std::string& port, const FpcmShunt& commanded, double f,
                                    const std::map<std::string, Complex>& drive, const NetworkOptions& options, const MaterialObjective& objective)
{
    using R = Result<MaterialChain>;
    const distributed::Interface* iface = portInterface(system, port);
    if (!iface || !iface->port || iface->port->material.empty())
        return R::failure("'" + port + "' is not a material-controlled port");
    const auto mit = options.materials.find(iface->port->material);
    if (mit == options.materials.end())
        return R::failure("the material '" + iface->port->material + "' is not given");
    const fpcm::FieldResponsiveMaterial& material = mit->second;
    MaterialChain c;
    c.port = port;
    c.material = material.id;
    c.mechanism = material.mechanism;
    c.transition = material.transition.kind;
    c.commanded = commanded;
    c.reversible = material.transition.reversible;
    const auto previous = options.shunts.find(port);
    const FpcmShunt from = previous == options.shunts.end() ? FpcmShunt{} : previous->second;
    auto settled = actualShunt(material, from, commanded, std::numeric_limits<double>::infinity());
    if (!settled)
        return R::failure(settled.message());
    c.actual = settled.value();
    if (c.transition == "first-order")
        c.switchingTime = material.transition.parameters.at("tau").value * std::log(100.0);
    // Before the change: the voltage the switch sees.
    auto before = solveNetwork(system, f, drive, options);
    if (!before)
        return R::failure(before.message());
    const PortState* b = portState(before.value(), port);
    auto k = fpcmPiezoConstants(material);
    if (!k)
        return R::failure(k.message());
    const double L = siOf(iface->port->parameters.at("layer-length")), w = siOf(iface->port->parameters.at("layer-width"));
    const double t = siOf(iface->port->parameters.at("layer-thickness"));
    const double clamped = k.value().eps33T * (1.0 - k.value().k31Squared) * w * L / t;
    const bool changes = describe(from) != describe(c.actual);
    c.switchingLossBound = changes && b ? 0.5 * clamped * b->layerVoltage * b->layerVoltage : 0.0;
    // After it.
    NetworkOptions after = options;
    after.shunts[port] = c.actual;
    auto solved = solveNetwork(system, f, drive, after);
    if (!solved)
        return R::failure(solved.message());
    const PortState* p = portState(solved.value(), port);
    if (!p)
        return R::failure("'" + port + "' is not a port of the solved network");
    c.layerVoltage = p->layerVoltage;
    const fpcm::Envelope envelope = material.envelope.classify("electric-potential", c.layerVoltage);
    c.voltageEnvelope = std::string(fpcm::toString(envelope));
    c.objective = objectiveValue(solved.value(), objective);
    const double commandValue = commanded.kind == "resistance" || commanded.kind == "resistance-capacitance" ? commanded.resistance
                                : commanded.kind == "capacitance"                                       ? commanded.capacitance
                                                                                                         : 0.0;
    c.links = {
        {"control input", "shunt command", commanded.kind == "capacitance" ? "F" : commanded.kind == "open" || commanded.kind == "short" ? "" : "ohm",
         commandValue, describe(commanded)},
        {"material state", "actual shunt (" + c.transition + " law)", "", 0.0, describe(c.actual)},
        {"constitutive response", "Y_eff of the layer", "Pa", p->modulus.real(),
         fmt(p->modulus.real()) + " Pa, loss factor " + fmt(p->lossFactor) + "; the port's layer stiffness " + fmt(p->layerStiffness) + " N/m"},
        {"network response", objective.kind == "output" ? "|" + objective.output + "|" : objective.kind, objective.unit(), c.objective,
         fmt(c.objective) + " " + objective.unit()},
    };
    c.assumptions = {"the shunt is the material's internal state; the command reaches it through the transition law, never directly",
                     "the switch changes at zero voltage, as the mechanism assumes; the switching loss is bounded by 1/2 C^S V^2",
                     "the shunt's power is delivered to its circuit (harvested or dissipated there); its heat is outside the material",
                     "hysteresis and threshold laws have no model and are refused",
                     "thermal effects, fatigue and degradation of the layer are not modelled"};
    if (c.transition == "instantaneous")
        c.warnings.push_back("the material's transition is instantaneous: the switching time is not known (quasi-static)");
    if (envelope != fpcm::Envelope::Validated)
        c.warnings.push_back("the layer's voltage " + fmt(c.layerVoltage) + " V is " + c.voltageEnvelope + " in the material's envelope");
    if (!c.reversible)
        c.warnings.push_back("the material's transition is not reversible");
    return c;
}

Result<std::vector<SwitchingSample>> switchingHistory(const System& system, const std::string& port, const FpcmShunt& from, const FpcmShunt& to,
                                                      double duration, int samples, double f, const std::map<std::string, Complex>& drive,
                                                      const NetworkOptions& options, const MaterialObjective& objective)
{
    using R = Result<std::vector<SwitchingSample>>;
    const distributed::Interface* iface = portInterface(system, port);
    if (!iface || !iface->port || iface->port->material.empty())
        return R::failure("'" + port + "' is not a material-controlled port");
    const auto mit = options.materials.find(iface->port->material);
    if (mit == options.materials.end())
        return R::failure("the material '" + iface->port->material + "' is not given");
    std::vector<SwitchingSample> out;
    const int n = std::max(samples, 2);
    for (int k = 0; k < n; ++k) {
        const double t = duration * k / (n - 1);
        auto actual = actualShunt(mit->second, from, to, t);
        if (!actual)
            return R::failure(actual.message());
        NetworkOptions o = options;
        o.shunts[port] = actual.value();
        auto solved = solveNetwork(system, f, drive, o);
        if (!solved)
            return R::failure(solved.message());
        SwitchingSample s;
        s.time = t;
        s.actual = actual.value();
        if (const PortState* p = portState(solved.value(), port))
            s.modulus = p->modulus;
        s.objective = objectiveValue(solved.value(), objective);
        out.push_back(s);
    }
    return out;
}

Result<MaterialComparison> compareMaterialCoordination(const System& system, double f, const std::map<std::string, Complex>& drive,
                                                       const NetworkOptions& options, const std::vector<MaterialChoice>& choices,
                                                       const MaterialObjective& objective)
{
    using R = Result<MaterialComparison>;
    if (choices.empty())
        return R::failure("no controllable port to choose for");
    MaterialComparison c;
    c.unit = objective.unit();
    c.sense = objective.sense;
    for (const auto& ch : choices) {
        if (ch.candidates.empty())
            return R::failure("the port " + ch.port + " has no candidate state");
        c.ports.push_back(ch.port);
        const auto it = options.shunts.find(ch.port);
        c.initial.push_back(it == options.shunts.end() ? FpcmShunt{} : it->second);
    }
    const auto evaluate = [&](const std::vector<FpcmShunt>& states) -> Result<NetworkSolution> {
        NetworkOptions o = options;
        for (size_t i = 0; i < states.size(); ++i)
            o.shunts[c.ports[i]] = states[i];
        return solveNetwork(system, f, drive, o);
    };
    auto initial = evaluate(c.initial);
    if (!initial)
        return R::failure(initial.message());
    c.initialObjective = objectiveValue(initial.value(), objective);

    // Independent: each node maximizes the power its own shunt takes, the others as they were.
    c.independent = c.initial;
    for (size_t i = 0; i < choices.size(); ++i) {
        double best = -std::numeric_limits<double>::infinity();
        for (const auto& candidate : choices[i].candidates) {
            std::vector<FpcmShunt> states = c.initial;
            states[i] = candidate;
            auto s = evaluate(states);
            if (!s)
                return R::failure(s.message());
            const PortState* p = portState(s.value(), c.ports[i]);
            const double own = p ? p->shuntPower : 0.0;
            if (own > best) {
                best = own;
                c.independent[i] = candidate;
            }
        }
    }
    auto independent = evaluate(c.independent);
    if (!independent)
        return R::failure(independent.message());
    c.independentObjective = objectiveValue(independent.value(), objective);

    // Cooperative: the joint state best for the network.
    double combinations = 1.0;
    for (const auto& ch : choices)
        combinations *= static_cast<double>(ch.candidates.size());
    std::vector<FpcmShunt> best = c.initial;
    double bestValue = c.initialObjective;
    if (combinations <= 4096.0) {
        c.method = "exhaustive over " + fmt(combinations, 6) + " combinations";
        std::vector<size_t> index(choices.size(), 0);
        while (true) {
            std::vector<FpcmShunt> states;
            for (size_t i = 0; i < choices.size(); ++i)
                states.push_back(choices[i].candidates[index[i]]);
            auto s = evaluate(states);
            if (!s)
                return R::failure(s.message());
            ++c.evaluations;
            const double v = objectiveValue(s.value(), objective);
            if (better(v, bestValue, objective.sense)) {
                bestValue = v;
                best = states;
            }
            size_t k = 0;
            while (k < index.size() && ++index[k] == choices[k].candidates.size())
                index[k++] = 0;
            if (k == index.size())
                break;
        }
    } else {
        c.method = "coordinate ascent, 3 passes (not guaranteed to find the joint optimum)";
        best = c.independent;
        bestValue = c.independentObjective;
        for (int pass = 0; pass < 3; ++pass)
            for (size_t i = 0; i < choices.size(); ++i)
                for (const auto& candidate : choices[i].candidates) {
                    std::vector<FpcmShunt> states = best;
                    states[i] = candidate;
                    auto s = evaluate(states);
                    if (!s)
                        return R::failure(s.message());
                    ++c.evaluations;
                    const double v = objectiveValue(s.value(), objective);
                    if (better(v, bestValue, objective.sense)) {
                        bestValue = v;
                        best = states;
                    }
                }
    }
    c.cooperative = best;
    c.cooperativeObjective = bestValue;
    c.improvement = objective.sense == "minimize" ? c.independentObjective - c.cooperativeObjective : c.cooperativeObjective - c.independentObjective;
    NetworkOptions finalOptions = options;
    for (size_t i = 0; i < c.ports.size(); ++i)
        finalOptions.shunts[c.ports[i]] = c.cooperative[i];
    for (size_t i = 0; i < c.ports.size(); ++i) {
        NetworkOptions before = finalOptions;
        before.shunts[c.ports[i]] = c.initial[i];
        auto chain = materialChain(system, c.ports[i], c.cooperative[i], f, drive, before, objective);
        if (!chain)
            return R::failure(chain.message());
        c.chains.push_back(chain.value());
    }
    c.notes = {"independent: each node chose the state that maximizes the power its own shunt takes, with the others as they were, "
               "without knowing their choices; all applied together",
               "cooperative: the joint state best for the network objective (" + c.method + ")",
               "both are evaluated on the same network operator; the difference is the value of coordination for this objective"};
    return c;
}

Result<ObjectiveSpread> objectiveSpread(const System& system, double f, const std::map<std::string, Complex>& drive, const NetworkOptions& options,
                                        const MaterialObjective& objective, int samples, unsigned seed)
{
    using R = Result<ObjectiveSpread>;
    if (samples < 20)
        return R::failure("at least 20 samples");
    ObjectiveSpread out;
    auto nominal = solveNetwork(system, f, drive, options);
    if (!nominal)
        return R::failure(nominal.message());
    out.nominal = objectiveValue(nominal.value(), objective);
    std::vector<std::pair<std::string, std::string>> keys;  // material, parameter
    for (const auto& [id, m] : options.materials)
        for (const auto& [k, v] : m.parameters)
            if (v.uncertainty && *v.uncertainty > 0.0) {
                keys.emplace_back(id, k);
                out.varied.push_back(id + "." + k + " +- " + fmt(*v.uncertainty) + " " + v.unit + " (standard)");
            }
    if (keys.empty())
        return R::failure("no material parameter states an uncertainty: there is nothing to propagate");
    std::mt19937 rng(seed);
    std::normal_distribution<double> normal(0.0, 1.0);
    std::vector<double> values;
    for (int i = 0; i < samples; ++i) {
        NetworkOptions o = options;
        for (const auto& [id, k] : keys) {
            const auto& v = options.materials.at(id).parameters.at(k);
            o.materials[id].parameters[k].value = v.value + *v.uncertainty * normal(rng);
        }
        auto s = solveNetwork(system, f, drive, o);
        if (!s)
            continue;  // a sample outside the material model's validity
        values.push_back(objectiveValue(s.value(), objective));
    }
    if (values.size() < static_cast<size_t>(samples) / 2)
        return R::failure("most samples fall outside the material model's validity");
    std::sort(values.begin(), values.end());
    double sum = 0.0, sq = 0.0;
    for (double v : values) {
        sum += v;
        sq += v * v;
    }
    out.samples = static_cast<int>(values.size());
    out.mean = sum / out.samples;
    out.standardDeviation = std::sqrt(std::max(0.0, sq / out.samples - out.mean * out.mean));
    out.lower = values[static_cast<size_t>(0.025 * (values.size() - 1))];
    out.upper = values[static_cast<size_t>(0.975 * (values.size() - 1))];
    return out;
}

json MaterialChain::toJson() const
{
    json links_ = json::array();
    for (const auto& l : links)
        links_.push_back({{"link", l.link}, {"quantity", l.quantity}, {"unit", l.unit}, {"value", l.value}, {"text", l.text}});
    return {{"port", port}, {"material", material}, {"mechanism", mechanism}, {"transition", transition}, {"commanded", shuntJson(commanded)},
            {"actual", shuntJson(actual)}, {"switchingTime", switchingTime}, {"switchingLossBound", switchingLossBound},
            {"layerVoltage", layerVoltage}, {"voltageEnvelope", voltageEnvelope}, {"reversible", reversible}, {"links", links_},
            {"objective", objective}, {"assumptions", assumptions}, {"warnings", warnings}};
}

json MaterialComparison::toJson() const
{
    json ini = json::array(), ind = json::array(), coop = json::array(), ch = json::array();
    for (size_t i = 0; i < ports.size(); ++i) {
        ini.push_back(shuntJson(initial[i]));
        ind.push_back(shuntJson(independent[i]));
        coop.push_back(shuntJson(cooperative[i]));
    }
    for (const auto& c : chains)
        ch.push_back(c.toJson());
    return {{"format", "resonant.distributed-material-comparison"}, {"ports", ports}, {"initial", ini}, {"independent", ind},
            {"cooperative", coop}, {"initialObjective", initialObjective}, {"independentObjective", independentObjective},
            {"cooperativeObjective", cooperativeObjective}, {"unit", unit}, {"sense", sense}, {"method", method},
            {"evaluations", evaluations}, {"improvement", improvement}, {"chains", ch}, {"notes", notes}};
}

}  // namespace resonant::coupling
