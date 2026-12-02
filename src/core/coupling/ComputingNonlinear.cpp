// Nonlinear physical computing (REQ-CHAT-20261128-148, RES-PHC-031..035, ADR-000259).
#include "coupling/ComputingNonlinear.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "computing/References.h"
#include "dynamics/Integrators.h"
#include "dynamics/Stability.h"
#include "metastructure/Fidelity.h"
#include "optimization/Random.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;
using computing::ComputationClass;
using computing::DataLabel;

namespace {

constexpr double kPi = std::numbers::pi;

double num(const json& p, const char* name, double fallback)
{
    if (!p.contains(name))
        return fallback;
    const json& v = p[name];
    if (v.is_number())
        return v.get<double>();
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    return fallback;
}

std::string unitOf(std::string_view quantity)
{
    if (const auto* q = computing::findKind(computing::CatalogSection::ChannelQuantity, quantity))
        return q->extra.value("unit", std::string("1"));
    return "1";
}

// The states the network can rest in, the barrier between them, and their time scales.
struct States {
    std::vector<dynamics::Equilibrium> stable, unstable;
    int coordinate = 0;          // the coordinate that tells the states apart (the output's)
    double slowestPeriod = 0.0;  // s, of the linearized wells
    double slowestDecay = 0.0;   // s, 1 / |Re lambda| of the slowest well mode
    double scale = 1e-3;         // m, the displacement scale of the wells
};

Result<States> statesOf(const oscillators::NonlinearNetwork& net, int coordinate)
{
    using R = Result<States>;
    auto field = oscillators::drivenField(net, {0, 0.0, 1.0});
    if (!field)
        return R::failure(field.message());
    const dynamics::Rhs rhs = field.take();
    const dynamics::Field f = [rhs](const dynamics::Vector& x, dynamics::Vector& dx) { rhs(0.0, x, dx); };
    States s;
    s.coordinate = coordinate;
    for (const auto& e : net.elements)
        if (e.kind == "polynomial-stiffness") {
            const double k1 = e.parameters.count("linear") ? e.parameters.at("linear") : 0.0, k3 = e.parameters.count("cubic") ? e.parameters.at("cubic") : 0.0;
            if (k1 != 0.0 && k3 != 0.0)
                s.scale = std::max(s.scale, std::sqrt(std::abs(k1 / k3)));
        }
    const int n = net.linear.size();
    for (double g : {-3.0, -1.5, -1.0, -0.5, 0.0, 0.5, 1.0, 1.5, 3.0}) {
        dynamics::Vector guess(static_cast<size_t>(2 * n), 0.0);
        guess[static_cast<size_t>(coordinate)] = g * s.scale;
        auto e = dynamics::findEquilibrium(f, guess);
        if (!e)
            continue;
        auto& list = e.value().stable ? s.stable : s.unstable;
        const double x = e.value().state[static_cast<size_t>(coordinate)];
        if (std::none_of(list.begin(), list.end(), [&](const dynamics::Equilibrium& q) {
                return std::abs(q.state[static_cast<size_t>(coordinate)] - x) < 1e-6 * s.scale;
            }))
            list.push_back(e.value());
    }
    auto byX = [&](const dynamics::Equilibrium& a, const dynamics::Equilibrium& b) {
        return a.state[static_cast<size_t>(coordinate)] < b.state[static_cast<size_t>(coordinate)];
    };
    std::sort(s.stable.begin(), s.stable.end(), byX);
    std::sort(s.unstable.begin(), s.unstable.end(), byX);
    for (const auto& e : s.stable)
        for (const auto& l : e.eigenvalues) {
            if (std::abs(l.imag()) > 0.0)
                s.slowestPeriod = std::max(s.slowestPeriod, 2.0 * kPi / std::abs(l.imag()));
            if (l.real() < 0.0)
                s.slowestDecay = std::max(s.slowestDecay, 1.0 / std::abs(l.real()));
        }
    if (s.slowestPeriod == 0.0)
        s.slowestPeriod = s.slowestDecay;
    return s;
}

int nearestState(const States& s, double x)
{
    int best = 0;
    double d = 1e300;
    for (size_t k = 0; k < s.stable.size(); ++k) {
        const double e = std::abs(s.stable[k].state[static_cast<size_t>(s.coordinate)] - x);
        if (e < d) {
            d = e;
            best = static_cast<int>(k);
        }
    }
    return best;
}

struct Pulse {
    double amplitude = 0.0, duration = 0.0, settle = 0.0, noiseRms = 0.0;
    std::uint64_t seed = 1;
};

struct PulseResult {
    int state = 0;
    std::vector<double> x, v;  // the final state
    double supplied = 0.0, dissipated = 0.0, residual = 0.0;
};

// One Hann force pulse on a coordinate from a state; the state it settles in.
Result<PulseResult> applyPulse(const oscillators::NonlinearNetwork& net, const States& s, int input, const std::vector<double>& x0,
                               const std::vector<double>& v0, const Pulse& p, JobContext* job)
{
    using R = Result<PulseResult>;
    oscillators::NonlinearOptions o;
    o.duration = p.duration + p.settle;
    o.x0 = x0;
    o.v0 = v0;
    o.samples = 200;
    o.solver.method = dynamics::Method::RungeKutta4;
    o.solver.step = s.slowestPeriod / 200.0;
    const int n = net.linear.size();
    // Force noise held over steps of a fiftieth of the pulse (seeded): a band-limited disturbance.
    std::vector<double> noise;
    if (p.noiseRms > 0.0) {
        optimization::Random r(p.seed);
        noise.resize(51);
        for (double& v : noise)
            v = p.noiseRms * r.normal();
    }
    o.force = [&](double t) {
        std::vector<double> f(static_cast<size_t>(n), 0.0);
        if (t < p.duration) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * t / p.duration);
            double v = p.amplitude * w;
            if (!noise.empty())
                v += noise[static_cast<size_t>(std::min(50.0, std::floor(50.0 * t / p.duration)))];
            f[static_cast<size_t>(input)] = v;
        }
        return f;
    };
    auto rec = oscillators::integrate(net, o, job);
    if (!rec)
        return R::failure(rec.message());
    PulseResult out;
    for (int i = 0; i < n; ++i) {
        out.x.push_back(rec.value().displacement[static_cast<size_t>(i)].back());
        out.v.push_back(rec.value().velocity[static_cast<size_t>(i)].back());
    }
    out.state = nearestState(s, out.x[static_cast<size_t>(s.coordinate)]);
    out.supplied = rec.value().supplied.back();
    out.dissipated = rec.value().dissipated.back();
    out.residual = rec.value().residual;
    return out;
}

std::vector<double> stateVector(const dynamics::Equilibrium& e, int n, bool velocity)
{
    std::vector<double> v;
    for (int i = 0; i < n; ++i)
        v.push_back(e.state[static_cast<size_t>(velocity ? n + i : i)]);
    return v;
}

// The smallest pulse amplitude that moves the network from state 0 to another (bisection).
Result<double> realizedThreshold(const oscillators::NonlinearNetwork& net, const States& s, int input, const Pulse& base, double upper, JobContext* job)
{
    const int n = net.linear.size();
    const auto x0 = stateVector(s.stable.front(), n, false), v0 = stateVector(s.stable.front(), n, true);
    auto switches = [&](double a) -> Result<bool> {
        Pulse p = base;
        p.amplitude = a;
        p.noiseRms = 0.0;
        auto r = applyPulse(net, s, input, x0, v0, p, job);
        if (!r)
            return Result<bool>::failure(r.message());
        return r.value().state != 0;
    };
    auto hi = switches(upper);
    if (!hi)
        return Result<double>::failure(hi.message());
    if (!hi.value())
        return Result<double>::failure("a pulse of " + std::to_string(upper) + " does not switch the network: the threshold lies above it");
    double lo = 0.0, up = upper;
    for (int it = 0; it < 40 && (up - lo) > 1e-6 * up; ++it) {
        const double mid = 0.5 * (lo + up);
        auto m = switches(mid);
        if (!m)
            return Result<double>::failure(m.message());
        (m.value() ? up : lo) = mid;
    }
    return 0.5 * (lo + up);
}

// A rough upper bound of the force that holds the network between its states: the largest
// restoring force on the way from state 0 to the barrier, sampled (for the bisection's bracket).
double barrierForce(const oscillators::NonlinearNetwork& net, const States& s)
{
    if (s.unstable.empty())
        return 1.0;
    const int n = net.linear.size();
    auto field = oscillators::drivenField(net, {0, 0.0, 1.0});
    const double x0 = s.stable.front().state[static_cast<size_t>(s.coordinate)], x1 = s.unstable.front().state[static_cast<size_t>(s.coordinate)];
    double worst = 0.0;
    const Eigen::MatrixXd M = net.linear.M();
    for (int k = 0; k <= 200; ++k) {
        dynamics::Vector x(static_cast<size_t>(2 * n), 0.0), dx(static_cast<size_t>(2 * n), 0.0);
        x[static_cast<size_t>(s.coordinate)] = x0 + (x1 - x0) * k / 200.0;
        field.value()(0.0, x, dx);
        worst = std::max(worst, std::abs(dx[static_cast<size_t>(n + s.coordinate)] * M(s.coordinate, s.coordinate)));
    }
    return worst;
}

}  // namespace

Result<NonlinearModel> buildNonlinearModel(const computing::PhysicalComputingDesign& source, std::string_view configuration)
{
    using R = Result<NonlinearModel>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& design = normalized.value();
    const computing::Configuration* c = design.configuration(configuration);
    if (!c)
        return R::failure("the design has no configuration '" + std::string(configuration) + "'");
    const computing::PhysicalComputingDevice* d = design.device(c->device);
    if (d->backend != "mechanical.nonlinear-network")
        return R::failure("the device " + d->identity.id + " is modelled by " + d->backend + ", not by the nonlinear network");
    if (!d->programmableElements.empty())
        return R::failure("the device " + d->identity.id + " has programmable elements: their parameters are computed from each configuration's "
                          "material state through the programmed network (coupling/ComputingProgrammable, REQ-CHAT-20261128-165)");
    std::map<std::string, int> index;
    std::vector<const computing::PhysicalCoupling*> others;
    auto net = mechanicalNetwork(*d, *c, &index, &others);
    if (!net)
        return R::failure(net.message());
    NonlinearModel m;
    m.network.linear = net.take();
    for (const auto* k : others) {
        if (k->kind != "polynomial-spring")
            return R::failure("the nonlinear network does not model a " + k->kind + " coupling");
        const json p = computing::effectiveCouplingParameters(*d, *c, k->id);
        oscillators::NonlinearElement e;
        e.kind = "polynomial-stiffness";
        e.name = k->id;
        e.i = index.at(k->from);
        e.j = k->to.empty() ? -1 : index.at(k->to);
        e.parameters = {{"linear", num(p, "linear", 0.0)}, {"quadratic", num(p, "quadratic", 0.0)}, {"cubic", num(p, "cubic", 0.0)}, {"quintic", num(p, "quintic", 0.0)}};
        m.network.elements.push_back(e);
    }
    for (const auto& in : d->network.inputs)
        if (c->activeInputs.empty() || std::find(c->activeInputs.begin(), c->activeInputs.end(), in.id) != c->activeInputs.end()) {
            m.inputs.push_back(in.id);
            m.inputUnits.push_back(unitOf(in.quantity));
            m.inputCoordinate.push_back(index.at(in.node));
        }
    for (const auto& out : d->network.outputs)
        if (c->activeOutputs.empty() || std::find(c->activeOutputs.begin(), c->activeOutputs.end(), out.id) != c->activeOutputs.end()) {
            m.outputs.push_back(out.id);
            m.outputUnits.push_back(unitOf(out.quantity));
            m.outputCoordinate.push_back(index.at(out.node));
            m.outputVelocity.push_back(out.quantity == "velocity");
        }
    m.configurationKey = computing::configurationKey(design, *c);
    m.record.computation = ComputationClass::ReducedOrder;
    m.record.label = DataLabel::Simulated;
    m.record.producedBy = "mechanical.nonlinear-network (oscillators::NonlinearNetwork, Runge-Kutta 4)";
    m.record.producedByVersion = kComputingBackendsVersion;
    m.record.modelFidelity = std::string(metastructure::toString(metastructure::Fidelity::ReducedOrder));
    m.record.configurationKey = m.configurationKey;
    m.record.designKey = computing::contentKey(design);
    m.record.assumptions = {"lumped masses; polynomial restoring forces (a truncated expansion)", "the state read as the nearest stable equilibrium"};
    m.record.omittedEffects = {"the restoring force beyond the displacements the polynomial was derived for", "distributed modes", "contact and impact",
                               "temperature dependence of the snap-through"};
    if (Status v = oscillators::stateModel(m.network) ? Status::success() : Status::failure("the nonlinear network is not valid"); !v)
        return R::failure(v.message());
    return m;
}

Result<json> runNonlinearOperation(const computing::PhysicalComputingDesign& source, const OperationRequest& request, JobContext* job)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& design = normalized.value();
    const computing::ComputationalOperation* op = design.operation(request.operation);
    if (!op)
        return R::failure("the task has no operation '" + request.operation + "'");
    if (op->kind != "threshold" && op->kind != "hysteretic-memory")
        return R::failure("the nonlinear network executes threshold and hysteretic-memory; " + op->kind + " is not executed by it");
    auto model = buildNonlinearModel(design, request.configuration);
    if (!model)
        return R::failure(model.message());
    const NonlinearModel& m = model.value();
    if (m.inputs.empty() || m.outputs.empty())
        return R::failure("the operation needs an input and an output in use");
    const int input = m.inputCoordinate[0], output = m.outputCoordinate[0];
    auto states = statesOf(m.network, output);
    if (!states)
        return R::failure(states.message());
    const States& s = states.value();
    if (s.stable.size() < 2)
        return R::failure("the network has " + std::to_string(s.stable.size()) + " stable state(s): it cannot hold a decision or a bit");
    const auto it = request.inputs.find(op->inputs.empty() ? std::string() : op->inputs[0]);
    if (it == request.inputs.end() || it->second.empty())
        return R::failure("the request gives no pulse amplitudes for the input '" + (op->inputs.empty() ? std::string() : op->inputs[0]) + "'");
    const double level = num(op->parameters, "level", 0.0);
    Pulse pulse;
    pulse.duration = 10.0 * s.slowestPeriod;
    pulse.settle = 12.0 * s.slowestDecay;
    const int n = m.network.linear.size();
    std::vector<double> x = stateVector(s.stable.front(), n, false), v = stateVector(s.stable.front(), n, true);
    json trials = json::array();
    std::vector<int> physical, reference;
    int state = 0, register_ = 0;
    double supplied = 0.0, dissipated = 0.0, residual = 0.0;
    for (double a : it->second) {
        if (op->kind == "threshold") {
            x = stateVector(s.stable.front(), n, false);
            v = stateVector(s.stable.front(), n, true);
        }
        pulse.amplitude = a;
        auto r = applyPulse(m.network, s, input, x, v, pulse, job);
        if (!r)
            return R::failure(r.message());
        x = r.value().x;
        v = r.value().v;
        state = r.value().state;
        supplied += r.value().supplied;
        dissipated += r.value().dissipated;
        residual = std::max(residual, r.value().residual);
        int ref = 0;
        if (op->kind == "threshold") {
            ref = a > level ? 1 : 0;
        } else {
            if (a > level)
                register_ = 1;
            else if (a < -level)
                register_ = 0;
            ref = register_;
        }
        physical.push_back(state == 0 ? 0 : 1);
        reference.push_back(ref);
        trials.push_back({{"pulse", a}, {"unit", m.inputUnits[0]}, {"state", state}, {"displacement", x[static_cast<size_t>(output)]}, {"reference", ref}});
    }
    int agree = 0;
    for (size_t k = 0; k < physical.size(); ++k)
        agree += physical[k] == reference[k];
    json equilibria = json::array();
    for (const auto& e : s.stable)
        equilibria.push_back({{"displacement", e.state[static_cast<size_t>(output)]}, {"classification", e.classification}, {"stable", true}});
    for (const auto& e : s.unstable)
        equilibria.push_back({{"displacement", e.state[static_cast<size_t>(output)]}, {"classification", e.classification}, {"stable", false}});
    json result = {{"format", kComputingRunFormat},
                   {"operation", {{"id", op->id}, {"kind", op->kind}, {"parameters", op->parameters}}},
                   {"configuration", {{"id", request.configuration}, {"backend", "mechanical.nonlinear-network"}, {"key", m.configurationKey}}},
                   {"physical", {{"trials", trials}, {"states", physical}, {"record", computing::toJson(m.record)}}},
                   {"equilibria", equilibria},
                   {"pulse", {{"duration", pulse.duration}, {"settle", pulse.settle}, {"shape", "Hann"}}},
                   {"energy", {{"supplied", supplied}, {"dissipated", dissipated}, {"ledgerResidual", residual}}}};
    computing::ComputationRecord ref;
    ref.computation = ComputationClass::Digital;
    ref.label = DataLabel::Reference;
    ref.producedBy = op->kind == "threshold" ? "a digital threshold at the stated level" : "a digital set-reset register with thresholds at +-level";
    ref.producedByVersion = computing::kReferencesVersion;
    result["reference"] = {{"states", reference}, {"level", level}, {"record", computing::toJson(ref)}};
    result["comparison"] = {{"agreement", static_cast<double>(agree) / static_cast<double>(physical.size())}, {"trials", physical.size()}};
    // The threshold the network realizes for these pulses.
    auto t = realizedThreshold(m.network, s, input, pulse, 4.0 * std::max(barrierForce(m.network, s), 1e-12), job);
    if (t) {
        result["realizedThreshold"] = t.value();
        result["comparison"]["thresholdError"] = t.value() - level;
        result["headline"] = t.value();
    } else {
        result["realizedThreshold"] = json();
        result["thresholdNote"] = t.message();
        result["headline"] = 0.0;
    }
    result["note"] = "the network's state after each pulse is its output; the pulse's dynamics make the realized threshold differ from the static switching force";
    return result;
}

Result<double> largestLyapunovExponent(const oscillators::NonlinearNetwork& net, int coordinate, double amplitude, double omega, double periods,
                                       double transient, const std::vector<double>& x0)
{
    using R = Result<double>;
    auto field = oscillators::drivenField(net, {coordinate, amplitude, omega});
    auto field2 = oscillators::drivenField(net, {coordinate, amplitude, omega});
    if (!field || !field2)
        return R::failure(field ? field2.message() : field.message());
    const double T = 2.0 * kPi / omega;
    dynamics::IntegrationOptions io;
    io.method = dynamics::Method::RungeKutta4;
    io.step = T / 400.0;
    dynamics::Integrator ia(io), ib(io);
    const int n = net.linear.size();
    dynamics::Vector a(static_cast<size_t>(2 * n), 0.0);
    for (size_t i = 0; i < x0.size() && i < a.size(); ++i)
        a[i] = x0[i];
    double t = 0.0;
    for (int k = 0; k < static_cast<int>(transient); ++k) {
        double tEnd = t + T;
        if (Status st = ia.advance(field.value(), t, a, tEnd); !st)
            return R::failure(st.message());
    }
    // Velocities scaled by 1/omega so that both halves of the state have a length's unit.
    auto distance = [&](const dynamics::Vector& p, const dynamics::Vector& q) {
        double s = 0.0;
        for (int i = 0; i < 2 * n; ++i) {
            const double d = (p[static_cast<size_t>(i)] - q[static_cast<size_t>(i)]) / (i < n ? 1.0 : omega);
            s += d * d;
        }
        return std::sqrt(s);
    };
    double scale = 0.0;
    for (int i = 0; i < n; ++i)
        scale = std::max(scale, std::abs(a[static_cast<size_t>(i)]));
    const double d0 = 1e-8 * std::max(scale, 1e-12);
    dynamics::Vector b = a;
    b[0] += d0;
    double tb = t, sum = 0.0;
    for (int k = 0; k < static_cast<int>(periods); ++k) {
        double tEnd = t + T, tbEnd = tb + T;
        if (Status st = ia.advance(field.value(), t, a, tEnd); !st)
            return R::failure(st.message());
        if (Status st = ib.advance(field2.value(), tb, b, tbEnd); !st)
            return R::failure(st.message());
        const double d = distance(a, b);
        if (!(d > 0.0))
            return R::failure("the trajectories merged");
        sum += std::log(d / d0);
        for (size_t i = 0; i < b.size(); ++i)
            b[i] = a[i] + (b[i] - a[i]) * d0 / d;
    }
    return sum / (periods * T);
}

Result<json> characterizeNonlinear(const computing::PhysicalComputingDesign& design, std::string_view configuration, const NonlinearCharacterizationOptions& o,
                                   JobContext* job)
{
    using R = Result<json>;
    auto model = buildNonlinearModel(design, configuration);
    if (!model)
        return R::failure(model.message());
    const NonlinearModel& m = model.value();
    if (m.inputs.empty() || m.outputs.empty())
        return R::failure("the characterization needs an input and an output in use");
    const int input = m.inputCoordinate[0], output = m.outputCoordinate[0], n = m.network.linear.size();
    auto states = statesOf(m.network, output);
    if (!states)
        return R::failure(states.message());
    const States& s = states.value();
    json result = {{"configuration", std::string(configuration)}, {"key", m.configurationKey}, {"record", computing::toJson(m.record)}};
    json eq = json::array();
    for (const auto* list : {&s.stable, &s.unstable})
        for (const auto& e : *list) {
            json ev = json::array();
            for (const auto& l : e.eigenvalues)
                ev.push_back({l.real(), l.imag()});
            eq.push_back({{"displacement", e.state[static_cast<size_t>(output)]}, {"stable", e.stable}, {"classification", e.classification}, {"eigenvalues", ev},
                          {"scope", e.scope}});
        }
    result["equilibria"] = eq;
    result["stableStates"] = s.stable.size();
    if (s.stable.size() < 2) {
        result["note"] = "one stable state: no memory and no threshold between states";
        return result;
    }
    Pulse base;
    base.duration = o.pulseDuration > 0.0 ? o.pulseDuration : 10.0 * s.slowestPeriod;
    base.settle = o.settle > 0.0 ? o.settle : 12.0 * s.slowestDecay;
    // The quasi-static loop: a force ramp up, down and back, two hundred well periods per leg.
    const double fBarrier = barrierForce(m.network, s);
    {
        const double fmax = 1.6 * fBarrier, leg = 200.0 * s.slowestPeriod;
        oscillators::NonlinearOptions lo;
        lo.duration = 4.0 * leg;
        lo.x0 = stateVector(s.stable.front(), n, false);
        lo.v0 = stateVector(s.stable.front(), n, true);
        lo.samples = 8000;
        lo.solver.method = dynamics::Method::RungeKutta4;
        lo.solver.step = s.slowestPeriod / 200.0;
        auto F = [&](double t) {
            // 0 -> +fmax -> 0 -> -fmax -> 0
            const double u = t / leg;
            if (u < 1.0)
                return fmax * u;
            if (u < 2.0)
                return fmax * (2.0 - u);
            if (u < 3.0)
                return -fmax * (u - 2.0);
            return -fmax * (4.0 - u);
        };
        lo.force = [&](double t) {
            std::vector<double> f(static_cast<size_t>(n), 0.0);
            f[static_cast<size_t>(input)] = F(t);
            return f;
        };
        auto rec = oscillators::integrate(m.network, lo, job);
        if (!rec)
            return R::failure(rec.message());
        json switches = json::array();
        int st = 0;
        json loopF = json::array(), loopX = json::array();
        for (size_t k = 0; k < rec.value().time.size(); ++k) {
            const double xk = rec.value().displacement[static_cast<size_t>(output)][k];
            const int now = nearestState(s, xk);
            if (now != st)
                switches.push_back({{"time", rec.value().time[k]}, {"force", F(rec.value().time[k])}, {"from", st}, {"to", now}});
            st = now;
            if (k % 20 == 0) {
                loopF.push_back(F(rec.value().time[k]));
                loopX.push_back(xk);
            }
        }
        double up = 0.0, down = 0.0;
        for (const auto& sw : switches) {
            if (sw["to"].get<int>() > sw["from"].get<int>() && up == 0.0)
                up = sw["force"].get<double>();
            if (sw["to"].get<int>() < sw["from"].get<int>() && down == 0.0)
                down = sw["force"].get<double>();
        }
        result["loop"] = {{"switches", switches},
                          {"switchUp", up},
                          {"switchDown", down},
                          {"width", up - down},
                          {"rampPerLeg", leg},
                          {"force", loopF},
                          {"displacement", loopX},
                          {"note", "a slow force ramp; the switching forces approach the static ones as the ramp slows"}};
    }
    // The threshold the pulse realizes, its sensitivity to each parameter (+1 %).
    auto threshold = realizedThreshold(m.network, s, input, base, 4.0 * fBarrier, job);
    result["pulseThreshold"] = threshold ? json(threshold.value()) : json();
    result["pulse"] = {{"duration", base.duration}, {"settle", base.settle}};
    if (threshold) {
        json sens = json::array();
        auto perturbed = [&](oscillators::NonlinearNetwork net, const std::string& name) {
            auto st2 = statesOf(net, output);
            if (!st2 || st2.value().stable.size() < 2)
                return;
            auto t2 = realizedThreshold(net, st2.value(), input, base, 4.0 * barrierForce(net, st2.value()), job);
            if (t2)
                sens.push_back({{"parameter", name}, {"normalized", (t2.value() - threshold.value()) / threshold.value() / 0.01}});
        };
        for (size_t k = 0; k < m.network.linear.masses.size(); ++k) {
            auto net = m.network;
            net.linear.masses[k] *= 1.01;
            perturbed(net, net.linear.names[k] + ".mass");
        }
        for (size_t e = 0; e < m.network.elements.size(); ++e)
            for (const auto& [name, value] : m.network.elements[e].parameters)
                if (value != 0.0) {
                    auto net = m.network;
                    net.elements[e].parameters[name] *= 1.01;
                    perturbed(net, net.elements[e].name + "." + name);
                }
        result["sensitivity"] = sens;
    }
    // Repeatability: the switching probability against the pulse level with force noise.
    if (threshold && o.noiseRms > 0.0) {
        std::vector<double> levels = o.levels;
        if (levels.empty())
            for (double f : {0.8, 0.9, 0.95, 1.0, 1.05, 1.1, 1.2})
                levels.push_back(f * threshold.value());
        json curve = json::array();
        for (double a : levels) {
            int switched = 0;
            for (int k = 0; k < o.noiseTrials; ++k) {
                Pulse p = base;
                p.amplitude = a;
                p.noiseRms = o.noiseRms;
                p.seed = o.seed * 7919ull + static_cast<std::uint64_t>(k) * 104729ull + static_cast<std::uint64_t>(std::llround(a * 1e6));
                auto r = applyPulse(m.network, s, input, stateVector(s.stable.front(), n, false), stateVector(s.stable.front(), n, true), p, job);
                if (!r)
                    return R::failure(r.message());
                switched += r.value().state != 0;
            }
            curve.push_back({{"level", a}, {"switchingProbability", static_cast<double>(switched) / o.noiseTrials}});
        }
        result["noiseTolerance"] = {{"noiseRms", o.noiseRms}, {"unit", m.inputUnits[0]}, {"trials", o.noiseTrials}, {"curve", curve},
                                    {"note", "deterministic away from the threshold; near it the noise decides"}};
    }
    // Initial-state dependence: the state reached from a grid of initial displacements and velocities.
    {
        const int g = std::max(3, o.basinGrid);
        const double xs = 2.5 * s.scale, vs = 2.5 * s.scale * 2.0 * kPi / s.slowestPeriod;
        std::vector<int> counts(s.stable.size(), 0);
        json grid = json::array();
        for (int i = 0; i < g; ++i)
            for (int k = 0; k < g; ++k) {
                std::vector<double> x0(static_cast<size_t>(n), 0.0), v0(static_cast<size_t>(n), 0.0);
                x0[static_cast<size_t>(output)] = -xs + 2.0 * xs * i / (g - 1);
                v0[static_cast<size_t>(output)] = -vs + 2.0 * vs * k / (g - 1);
                Pulse p = base;
                p.amplitude = 0.0;
                auto r = applyPulse(m.network, s, input, x0, v0, p, job);
                if (!r)
                    return R::failure(r.message());
                counts[static_cast<size_t>(r.value().state)] += 1;
                grid.push_back({x0[static_cast<size_t>(output)], v0[static_cast<size_t>(output)], r.value().state});
            }
        json fractions = json::array();
        for (int c : counts)
            fractions.push_back(static_cast<double>(c) / (g * g));
        result["initialStates"] = {{"grid", grid}, {"fractions", fractions}, {"note", "[x0, v0, final state]: the final state depends on where the motion starts"}};
    }
    // Chaos under a periodic drive.
    if (o.driveAmplitude > 0.0 && o.driveFrequencyHz > 0.0) {
        auto lambda = largestLyapunovExponent(m.network, input, o.driveAmplitude, 2.0 * kPi * o.driveFrequencyHz, o.lyapunovPeriods, 100.0,
                                              stateVector(s.stable.front(), n, false));
        if (!lambda)
            return R::failure(lambda.message());
        const double l = lambda.value();
        const bool chaotic = l > 0.01 * o.driveFrequencyHz;
        json c = {{"drive", {{"amplitude", o.driveAmplitude}, {"frequencyHz", o.driveFrequencyHz}}},
                  {"largestLyapunovExponent", l},
                  {"unit", "1/s"},
                  {"regime", chaotic ? "chaotic" : "deterministic (non-chaotic)"}};
        if (chaotic)
            c["predictionHorizon"] = {{"seconds", std::log(1e-2 / 1e-8) / l},
                                      {"meaning", "a state known to 1e-8 of its scale is predicted to 1e-2 for about this long; beyond it the response is not reproducible from the initial state"}};
        result["chaos"] = c;
    }
    result["statement"] = "nonlinearity is characterized, not assumed useful: a threshold and a memory are claimed only where the states, the loop and the noise test show them";
    return result;
}

}  // namespace resonant::coupling
