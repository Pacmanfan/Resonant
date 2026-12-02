#include "coupling/DistributedOptimization.h"

#include "optimization/Engine.h"
#include "optimization/Problem.h"
#include "optimization/Random.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>

namespace resonant::coupling {

using distributed::Domain;
using distributed::System;
using nlohmann::json;
using Bindings = std::map<std::string, double, std::less<>>;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex kJ(0.0, 1.0);

std::string fmt(double v, int precision = 4)
{
    std::ostringstream o;
    o.precision(precision);
    o << v;
    return o.str();
}

int rowOf(const NetworkSolution& s, const std::string& output)
{
    for (size_t r = 0; r < s.outputs.size(); ++r)
        if (s.outputs[r].id == output)
            return static_cast<int>(r);
    return -1;
}

double seconds(std::chrono::steady_clock::time_point since)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
}

}  // namespace

// --- the adapter ------------------------------------------------------------------------------------

DistributedEvaluator::DistributedEvaluator(System system, double frequencyHz, std::string target, std::string protectedOutput, double fraction,
                                           NetworkOptions options)
    : system_(std::move(system)), frequency_(frequencyHz), fraction_(fraction), target_(std::move(target)), protected_(std::move(protectedOutput)),
      options_(std::move(options))
{
    const std::string targetNode = target_.substr(0, target_.find('/'));
    for (const auto& n : system_.nodes) {
        if (n.identity.id == targetNode)
            continue;
        for (const auto& a : n.control.actuators) {
            const auto* i = n.interface(a.interface);
            if (!i || i->domain != Domain::Acoustic || a.quantity != "volume-velocity" || !a.maximum)
                continue;
            const std::string input = n.identity.id + "/" + a.id;
            inputs_.push_back(input);
            amplitude_[input] = fraction_ * std::abs(*a.maximum);
            optimization::DesignVariable v;
            v.id = v.binding = "phase:" + input;
            v.label = "phase of " + input;
            v.unit = "rad";
            v.lower = -kPi;
            v.upper = kPi;
            v.initial = 0.0;
            capabilities_.variables.push_back(v);
        }
    }
    capabilities_.adapterId = kDistributedAdapterId;
    capabilities_.domain = "acoustic";
    capabilities_.version = kDistributedNetworkModelVersion;
    capabilities_.quantities = {{"target-pressure", "Target pressure", "Pa", "|p| at " + target_, "", {}, false},
                                {"target-intensity", "Target intensity", "W/m^2", "|p|^2 / (2 rho c) at " + target_, "", {}, false},
                                {"control-power", "Control power", "W", "acoustic power the actuators inject", "", {}, false}};
    if (!protected_.empty())
        capabilities_.quantities.push_back({"unwanted-exposure", "Unwanted exposure", "Pa", "|p| at " + protected_, "", {}, false});
    capabilities_.models = {{"network", "Distributed network operator", kDistributedNetworkModelVersion, optimization::Fidelity::Reduced,
                             {"compact apertures, free field, lumped devices (coupling::solveNetwork)"}, true, {}, 0.001}};
    capabilities_.limitations = {"the model of the system as described: no clock offsets, no measurement noise"};
    key_ = "distributed:" + system_.identity.id + ":" + std::to_string(system_.toJson().dump().size()) + ":" + fmt(frequency_) + ":" + target_;
}

std::map<std::string, Complex> DistributedEvaluator::drive(const Bindings& b) const
{
    std::map<std::string, Complex> out;
    for (const auto& input : inputs_) {
        const auto it = b.find("phase:" + input);
        out[input] = std::polar(amplitude_.at(input), it == b.end() ? 0.0 : it->second);
    }
    return out;
}

optimization::Evaluation DistributedEvaluator::evaluate(const Bindings& b, const std::string& modelId, JobContext*) const
{
    optimization::Evaluation e;
    e.model.modelId = modelId;
    e.model.modelName = "Distributed network operator";
    e.model.fidelity = optimization::Fidelity::Reduced;
    e.model.adapterId = kDistributedAdapterId;
    auto s = solveNetwork(system_, frequency_, drive(b), options_);
    if (!s) {
        e.status = optimization::Evaluation::Status::Failed;
        e.message = s.message();
        return e;
    }
    const int t = rowOf(s.value(), target_);
    if (t < 0) {
        e.status = optimization::Evaluation::Status::Refused;
        e.message = "the target is not an output";
        return e;
    }
    const double p = std::abs(s.value().y(t));
    e.quantities["target-pressure"] = p;
    e.quantities["target-intensity"] = p * p / (2.0 * s.value().medium.impedance());
    e.quantities["control-power"] = s.value().energy.injected;
    if (!protected_.empty()) {
        const int u = rowOf(s.value(), protected_);
        e.quantities["unwanted-exposure"] = u >= 0 ? std::abs(s.value().y(u)) : 0.0;
    }
    return e;
}

Status DistributedEvaluator::apply(const Bindings&, Project&) const
{
    return Status::failure("a distributed network's phases are commands, not project content: send them as configuration updates");
}

// --- the comparison ---------------------------------------------------------------------------------

Result<OptimizationComparison> compareOptimization(const System& system, double f, const OptimizationStudyOptions& o, const NetworkOptions& network)
{
    using R = Result<OptimizationComparison>;
    auto evaluator = std::make_shared<DistributedEvaluator>(system, f, o.target, o.protectedOutput, o.fraction, network);
    if (evaluator->inputs().empty())
        return R::failure("no driven node with a declared actuator maximum");
    auto base = solveNetwork(system, f, {}, network);
    if (!base)
        return R::failure(base.message());
    const int T = rowOf(base.value(), o.target);
    if (T < 0)
        return R::failure("'" + o.target + "' is not an output");
    OptimizationComparison cmp;
    std::map<std::string, int> column;
    for (size_t k = 0; k < base.value().inputs.size(); ++k)
        column[base.value().inputs[k].id] = static_cast<int>(k);
    for (const auto& input : evaluator->inputs())
        cmp.optimum += evaluator->amplitudes().at(input) * std::abs(base.value().H(T, column.at(input)));
    const auto fraction = [&](const Bindings& b) {
        const auto e = evaluator->evaluate(b, "network");
        return e.ok() ? std::pow(e.quantities.at("target-pressure") / cmp.optimum, 2) : 0.0;
    };
    // Robustness to clock offsets: each node's phase off by w delta (one-way), delta ~ N(0, sigma).
    const auto underClocks = [&](const Bindings& b) {
        if (!(o.clockSigma > 0.0))
            return fraction(b);
        optimization::Random rng(o.seed * 97 + 3);
        double sum = 0.0;
        for (int k = 0; k < 64; ++k) {
            Bindings perturbed = b;
            for (const auto& input : evaluator->inputs())
                perturbed["phase:" + input] += 2.0 * kPi * f * o.clockSigma * rng.normal();
            sum += fraction(perturbed);
        }
        return sum / 64.0;
    };
    const auto finish = [&](OptimizationOutcome& out, const Bindings& b) {
        const auto e = evaluator->evaluate(b, "network");
        out.objective = e.ok() ? e.quantities.at("target-pressure") : 0.0;
        out.fractionOfOptimum = std::pow(out.objective / cmp.optimum, 2);
        out.controlPower = e.ok() ? e.quantities.at("control-power") : 0.0;
        out.underUncertainty = underClocks(b);
        if (!out.history.empty()) {
            const double last = out.history.back();
            for (size_t i = 0; i < out.history.size(); ++i)
                if (out.history[i] >= 0.95 * last) {
                    out.convergedAt = static_cast<long>(i);
                    break;
                }
        }
    };
    const std::vector<std::string>& inputs = evaluator->inputs();

    // Independent: each node keeps its own phase.
    {
        OptimizationOutcome out;
        out.method = "independent";
        const auto started = std::chrono::steady_clock::now();
        Bindings b;
        for (const auto& input : inputs)
            b["phase:" + input] = 0.0;
        out.evaluations = 1;
        out.history = {fraction(b)};
        out.startResults = {out.history.front()};
        out.seconds = seconds(started);
        finish(out, b);
        out.note = "no coordination: every node keeps the phase it has (it has no information to choose another)";
        cmp.outcomes.push_back(out);
    }

    // Centralized: the optimization engine on every phase at once.
    {
        OptimizationOutcome out;
        out.method = "centralized (" + o.algorithm + ", optimization::runOptimization)";
        const auto started = std::chrono::steady_clock::now();
        optimization::Random rng(o.seed);
        Bindings best;
        double bestValue = -1.0;
        for (int start = 0; start < std::max(o.starts, 1); ++start) {
            optimization::OptimizationProblem p;
            p.id = "distributed-focus";
            p.name = "focus on " + o.target;
            p.adapterId = kDistributedAdapterId;
            p.modelId = "network";
            for (auto v : evaluator->capabilities().variables) {
                v.initial = start == 0 ? 0.0 : rng.uniform(-kPi, kPi);
                p.space.variables.push_back(v);
            }
            optimization::Objective obj;
            obj.id = obj.quantity = "target-pressure";
            obj.sense = optimization::Sense::Maximize;
            obj.scale = std::max(cmp.optimum, 1e-12);
            p.objectives = {obj};
            p.algorithm.algorithm = o.algorithm;
            p.algorithm.maxEvaluations = o.budget;
            p.algorithm.seed = o.seed + static_cast<std::uint64_t>(start);
            p.algorithm.parallel = 1;
            auto run = optimization::runOptimization(p, evaluator);
            if (!run)
                return R::failure(run.message());
            out.evaluations += run.value().physicsEvaluations;
            ++out.iterations;
            if (!run.value().best)
                continue;
            const auto& c = run.value().candidates[*run.value().best];
            Bindings b;
            for (const auto& [id, v] : c.point.values)
                b[id] = v;
            const double value = fraction(b);
            out.startResults.push_back(value);
            if (start == 0)
                for (const auto& cand : run.value().candidates)
                    out.history.push_back(cand.evaluation.ok() ? std::pow(cand.evaluation.quantities.at("target-pressure") / cmp.optimum, 2) : 0.0);
            if (value > bestValue) {
                bestValue = value;
                best = b;
            }
        }
        out.seconds = seconds(started);
        out.messages = static_cast<long>(inputs.size());  // one command per node; the model is at the centre
        if (!out.history.empty())
            for (size_t i = 1; i < out.history.size(); ++i)
                out.history[i] = std::max(out.history[i], out.history[i - 1]);  // the best so far
        finish(out, best);
        if (!out.startResults.empty())
            out.startSpread = *std::max_element(out.startResults.begin(), out.startResults.end()) -
                              *std::min_element(out.startResults.begin(), out.startResults.end());
        out.note = "model knowledge at the centre (the system as described): clock offsets and model errors are not seen";
        cmp.outcomes.push_back(out);
    }

    // Decentralized: simultaneous perturbation with the target's broadcasts.
    {
        OptimizationOutcome out;
        out.method = "decentralized (simultaneous perturbation, broadcast measurements)";
        const auto started = std::chrono::steady_clock::now();
        for (int start = 0; start < std::max(o.starts, 1); ++start) {
            optimization::Random rng(o.seed * 1315423911ULL + static_cast<std::uint64_t>(start));
            Bindings phase;
            for (const auto& input : inputs)
                phase["phase:" + input] = start == 0 ? 0.0 : rng.uniform(-kPi, kPi);
            std::string failed;
            std::vector<double> history;
            const auto measure = [&](const Bindings& b) {
                Bindings x = b;
                if (!failed.empty())
                    x.erase("phase:" + failed);
                auto e = evaluator->evaluate(x, "network");
                double v = e.ok() ? std::pow(e.quantities.at("target-pressure"), 2) : 0.0;
                if (o.measurementNoise > 0.0)
                    v *= 1.0 + o.measurementNoise * rng.normal();
                ++out.evaluations;
                return v;
            };
            for (int k = 0; k < o.iterations; ++k) {
                if (!o.failNode.empty() && k == o.iterations / 2)
                    for (const auto& input : inputs)
                        if (input.rfind(o.failNode + "/", 0) == 0)
                            failed = input;
                const double a = o.gain / std::pow(k + 1.0, 0.602), c = o.perturbation / std::pow(k + 1.0, 0.101);
                std::map<std::string, double> sign;
                Bindings plus = phase, minus = phase;
                for (const auto& input : inputs) {
                    sign[input] = rng.uniform() < 0.5 ? -1.0 : 1.0;
                    plus["phase:" + input] += c * sign[input];
                    minus["phase:" + input] -= c * sign[input];
                }
                const double jp = measure(plus), jm = measure(minus);
                out.messages += 2 * static_cast<long>(inputs.size());  // two broadcasts, one copy per node
                const double scale = std::max(jp + jm, 1e-300);
                for (const auto& input : inputs)
                    phase["phase:" + input] += a * (jp - jm) / scale / (2.0 * c * sign[input]);
                Bindings now = phase;
                if (!failed.empty())
                    now.erase("phase:" + failed);
                if (start == 0) {
                    auto e = evaluator->evaluate(now, "network");
                    history.push_back(e.ok() ? std::pow(e.quantities.at("target-pressure") / cmp.optimum, 2) : 0.0);
                }
            }
            Bindings result = phase;
            if (!failed.empty())
                result.erase("phase:" + failed);
            out.startResults.push_back(fraction(result));
            if (start == 0) {
                out.history = history;
                out.iterations = o.iterations;
                finish(out, result);
                if (!failed.empty()) {
                    // What the remaining nodes could reach without the failed one.
                    auto reduced = solveNetwork(system, f, {}, network);
                    double possible = 0.0;
                    for (const auto& input : inputs)
                        if (input != failed)
                            possible += evaluator->amplitudes().at(input) * std::abs(reduced.value().H(T, column.at(input)));
                    out.note = failed + " failed half-way; the others continued. Reachable without it: " +
                               fmt(std::pow(possible / cmp.optimum, 2) * 100.0, 3) + " % of the full optimum";
                }
            }
        }
        out.seconds = seconds(started);
        out.startSpread = *std::max_element(out.startResults.begin(), out.startResults.end()) -
                          *std::min_element(out.startResults.begin(), out.startResults.end());
        if (out.note.empty())
            out.note = "no model, no phase of another node: only the target's two broadcasts per iteration";
        if (out.fractionOfOptimum < 0.9)
            out.note += "; it did not reach 90 % of the optimum in " + std::to_string(o.iterations) + " iterations";
        cmp.outcomes.push_back(out);
    }

    // Multiobjective: target pressure against unwanted exposure, by weighted sums (centralized).
    if (!o.protectedOutput.empty())
        for (double w : o.weights) {
            optimization::OptimizationProblem p;
            p.id = "distributed-tradeoff";
            p.adapterId = kDistributedAdapterId;
            p.modelId = "network";
            for (auto v : evaluator->capabilities().variables)
                p.space.variables.push_back(v);
            optimization::Objective a;
            a.id = a.quantity = "target-pressure";
            a.sense = optimization::Sense::Maximize;
            a.scale = std::max(cmp.optimum, 1e-12);
            a.weight = 1.0;
            optimization::Objective b;
            b.id = b.quantity = "unwanted-exposure";
            b.sense = optimization::Sense::Minimize;
            b.scale = std::max(cmp.optimum, 1e-12);
            b.weight = w;
            p.objectives = {a, b};
            p.algorithm.algorithm = o.algorithm;
            p.algorithm.maxEvaluations = o.budget;
            p.algorithm.parallel = 1;
            auto run = optimization::runOptimization(p, evaluator);
            if (!run)
                return R::failure(run.message());
            // The candidate with the best weighted score.
            const optimization::Candidate* best = nullptr;
            for (const auto& c : run.value().candidates)
                if (c.feasible && (!best || c.weightedScore < best->weightedScore))
                    best = &c;
            if (best)
                cmp.pareto.push_back({w, best->evaluation.quantities.at("target-pressure"), best->evaluation.quantities.at("unwanted-exposure")});
        }
    cmp.notes = {"the optimum sum A_i |H_i| is the closed form of phase-aligned focusing on the network operator",
                 "independent nodes have no information to choose a phase; the centralized optimizer has the model of the system as described; "
                 "the decentralized one has only the target's broadcast measurements",
                 "messages: centralized one command per node (the model is at the centre); decentralized two broadcasts per iteration"};
    return cmp;
}

json OptimizationComparison::toJson() const
{
    json out = json::array();
    for (const auto& o : outcomes)
        out.push_back({{"method", o.method}, {"objective", o.objective}, {"fractionOfOptimum", o.fractionOfOptimum}, {"evaluations", o.evaluations},
                       {"iterations", o.iterations}, {"messages", o.messages}, {"seconds", o.seconds}, {"controlPower", o.controlPower},
                       {"convergedAt", o.convergedAt}, {"startResults", o.startResults}, {"startSpread", o.startSpread},
                       {"underUncertainty", o.underUncertainty}, {"note", o.note}});
    json pts = json::array();
    for (const auto& p : pareto)
        pts.push_back({{"weight", p.weight}, {"target", p.target}, {"unwanted", p.unwanted}});
    return {{"format", "resonant.distributed-optimization"}, {"optimum", optimum}, {"outcomes", out}, {"pareto", pts}, {"notes", notes}};
}

// --- emergence --------------------------------------------------------------------------------------

EmergenceAssessment assessEmergence(const EmergenceClaim& c, double threshold)
{
    EmergenceAssessment a;
    a.threshold = threshold;
    a.ratio = c.isolated != 0.0 ? c.collective / c.isolated : 0.0;
    const bool complete = !c.localRules.empty() && !c.physicalCoupling.empty() && !c.communication.empty() && !c.initialConditions.empty() &&
                          !c.test.empty();
    a.emergent = complete && c.isolated > 0.0 && std::abs(a.ratio - 1.0) > threshold;
    if (!complete)
        a.statement = "not assessed: a claim needs its local rules, physical coupling, communication, initial conditions and a reproducible test";
    else
        a.statement = c.effect + ": the collective " + c.quantity + " is " + fmt(a.ratio, 3) + " times what the isolated nodes give" +
                      (a.emergent ? " - not explained by the nodes alone (threshold " + fmt(threshold, 2) + ")"
                                  : " - explained by the nodes alone within the threshold: not emergent");
    return a;
}

json EmergenceAssessment::toJson() const
{
    return {{"emergent", emergent}, {"ratio", ratio}, {"threshold", threshold}, {"statement", statement}};
}

Result<double> isolatedFocusPrediction(const System& system, double f, const std::map<std::string, Complex>& drive, const std::string& target,
                                       const NetworkOptions& options)
{
    double sum = 0.0;
    for (const auto& [input, value] : drive) {
        auto s = solveNetwork(system, f, {{input, value}}, options);
        if (!s)
            return Result<double>::failure(s.message());
        const int t = rowOf(s.value(), target);
        if (t < 0)
            return Result<double>::failure("'" + target + "' is not an output");
        sum += std::norm(s.value().y(t));
    }
    return std::sqrt(sum);
}

}  // namespace resonant::coupling
