// Programmable computational topologies (REQ-CHAT-20261128-146, RES-PHC-021..024, ADR-000259).
#include "coupling/ComputingTopology.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "control/Actuators.h"
#include "dynamics/Integrators.h"
#include "oscillators/TunableNetwork.h"
#include "programmable/Configurations.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

json cx(std::complex<double> z) { return {{"magnitude", std::abs(z)}, {"phase", std::arg(z)}}; }

std::string edgeClass(const std::string& kind)
{
    if (kind == "abstract")
        return "abstract connectivity";
    if (kind == "spring" || kind == "damper")
        return "mechanical connection";
    if (kind == "acoustic-neck" || kind == "acoustic-path")
        return "acoustic path";
    return "unknown";
}

// "relative-rms" -> "relativeRms"
std::string camel(const std::string& id)
{
    std::string out;
    bool up = false;
    for (char ch : id) {
        if (ch == '-') {
            up = true;
            continue;
        }
        out.push_back(up ? static_cast<char>(std::toupper(static_cast<unsigned char>(ch))) : ch);
        up = false;
    }
    return out;
}

// The first number under `key` anywhere in a comparison object.
std::optional<double> findMetric(const json& j, const std::string& key)
{
    if (j.is_object()) {
        if (j.contains(key) && j[key].is_number())
            return j[key].get<double>();
        for (const auto& [k, v] : j.items())
            if (auto r = findMetric(v, key))
                return r;
    }
    return std::nullopt;
}

}  // namespace

Result<json> computingTopology(const computing::PhysicalComputingDesign& source, std::string_view configuration, const ModelOptions& options)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& design = normalized.value();
    auto model = buildComputingModel(design, configuration, options);
    if (!model)
        return R::failure(model.message());
    const auto& m = model.value();
    const computing::Configuration* c = design.configuration(configuration);
    const computing::PhysicalComputingDevice* d = design.device(c->device);
    json nodes = json::array(), edges = json::array();
    for (const auto& n : d->network.nodes)
        nodes.push_back({{"id", n.id}, {"kind", n.kind}, {"domain", n.domain}, {"physicalRef", n.physicalRef},
                         {"parameters", computing::effectiveNodeParameters(*d, *c, n.id)}});
    for (const auto& k : d->network.couplings) {
        const bool physical = k.kind != "abstract";
        const bool active = computing::couplingActive(*c, k.id);
        edges.push_back({{"id", k.id},
                         {"from", k.from},
                         {"to", k.to.empty() ? json() : json(k.to)},
                         {"kind", k.kind},
                         {"physicalRef", k.physicalRef},
                         {"class", edgeClass(k.kind)},
                         {"physical", physical},
                         {"active", active},
                         {"builds", physical && active ? "an element of the model" : (physical ? "nothing: switched off in this configuration" : "nothing: connectivity only, no wave path")},
                         {"parameters", computing::effectiveCouplingParameters(*d, *c, k.id)}});
    }
    json result = {{"configuration", m.configuration}, {"device", m.device}, {"backend", m.backend}, {"key", m.configurationKey},
                   {"nodes", nodes}, {"edges", edges}, {"record", computing::toJson(m.record)}};
    // The actual coupling coefficients and the effective transfer, for the lumped backends.
    if (m.backend == "mechanical.lumped-network" || m.backend == "acoustic.helmholtz-network") {
        const Eigen::MatrixXd K = m.network.K(), M = m.network.M();
        json coefficients = json::array();
        for (long a = 0; a < K.rows(); ++a)
            for (long b = a + 1; b < K.cols(); ++b) {
                if (K(a, b) == 0.0 && M(a, b) == 0.0)
                    continue;
                const double wa = std::sqrt(K(a, a) / M(a, a)), wb = std::sqrt(K(b, b) / M(b, b));
                coefficients.push_back({{"between", {m.network.names[static_cast<size_t>(a)], m.network.names[static_cast<size_t>(b)]}},
                                        {"stiffnessCoupling", -K(a, b) / std::sqrt(K(a, a) * K(b, b))},
                                        {"couplingRate", -K(a, b) / (2.0 * std::sqrt(M(a, a) * M(b, b)) * std::sqrt(wa * wb))},
                                        {"unit", "1, rad/s"},
                                        {"from", "the model's stiffness and mass matrices: k_ab = -K_ab / sqrt(K_aa K_bb), kappa = -K_ab / (2 sqrt(M_aa M_bb) sqrt(w_a w_b))"}});
            }
        result["couplingCoefficients"] = coefficients;
        auto modes = computingModes(m);
        if (modes && !modes.value().empty()) {
            std::vector<double> f;
            for (const auto& md : modes.value())
                f.push_back(md.undampedHz);
            auto t = computingTransfer(m, f);
            if (t) {
                json transfer = json::array();
                for (size_t i = 0; i < f.size(); ++i)
                    for (size_t o = 0; o < m.outputs.size(); ++o)
                        for (size_t in = 0; in < m.inputs.size(); ++in)
                            transfer.push_back({{"input", m.inputs[in]}, {"output", m.outputs[o]}, {"frequencyHz", f[i]},
                                                {"H", cx(t.value().H[i](static_cast<long>(o), static_cast<long>(in)))},
                                                {"unit", m.outputUnits[o] + " per " + m.inputUnits[in]}});
                result["effectiveTransfer"] = transfer;
            }
        }
    } else {
        // A free field: the path transfer of every source to every point at the device's first frequency is computed on request.
        result["couplingCoefficients"] = json::array();
        result["note"] = "a free field couples every source to every point by the propagation j w rho e^{-jkr} / (4 pi r); there is no lumped coupling coefficient";
    }
    return result;
}

Result<json> compareConfigurations(const computing::PhysicalComputingDesign& design, const OperationRequest& request,
                                   const std::vector<std::string>& configurations, JobContext* context)
{
    using R = Result<json>;
    if (configurations.size() < 2)
        return R::failure("a comparison needs at least two configurations");
    const computing::ComputationalOperation* op = design.operation(request.operation);
    if (!op)
        return R::failure("the task has no operation '" + request.operation + "'");
    json rows = json::array();
    const std::string metric = camel(op->precision.metric);
    for (const auto& id : configurations) {
        OperationRequest q = request;
        q.configuration = id;
        auto r = runComputingOperation(design, q, context);
        if (!r) {
            rows.push_back({{"configuration", id}, {"ran", false}, {"reason", r.message()}});
            continue;
        }
        const json& run = r.value();
        const auto value = findMetric(run.value("comparison", json::object()), metric);
        json row = {{"configuration", id},
                    {"ran", true},
                    {"key", run["configuration"]["key"]},
                    {"backend", run["configuration"]["backend"]},
                    {"headline", run.value("headline", 0.0)},
                    {"comparison", run.value("comparison", json::object())}};
        if (op->precision.tolerance > 0.0 && value) {
            row["metric"] = {{"id", op->precision.metric}, {"value", *value}, {"tolerance", op->precision.tolerance}};
            row["realizes"] = std::abs(*value) <= op->precision.tolerance;
        } else {
            row["realizes"] = json();
            row["metric"] = {{"id", op->precision.metric}, {"note", op->precision.tolerance > 0.0 ? "the run reports no such metric" : "the operation states no tolerance"}};
        }
        rows.push_back(row);
    }
    return json{{"operation", op->id}, {"kind", op->kind}, {"configurations", rows},
                {"note", "one structure, several configurations: each row is a complete run of the operation on that configuration"}};
}

Result<json> simulateTransition(const computing::PhysicalComputingDesign& source, std::string_view from, std::string_view to, const TransitionOptions& o,
                                JobContext* context)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& design = normalized.value();
    auto a = buildComputingModel(design, from);
    auto b = buildComputingModel(design, to);
    if (!a)
        return R::failure(a.message());
    if (!b)
        return R::failure(b.message());
    const ComputingModel& ma = a.value();
    const ComputingModel& mb = b.value();
    if (ma.device != mb.device)
        return R::failure("a transition changes the configuration of one structure: '" + std::string(from) + "' and '" + std::string(to) + "' are of different devices");
    if (ma.backend != "mechanical.lumped-network")
        return R::failure("transitions are computed for mechanical lumped networks (tunable springs and dampers); " + ma.backend + " is not");
    if (ma.network.masses != mb.network.masses || ma.network.names != mb.network.names)
        return R::failure("a change of mass or of the nodes is not a transition this model computes: there is no tunable mass");
    // The elements that change: springs and dampers by their place (and a damper's mechanism).
    struct Change {
        std::string name, kind;
        int i = 0, j = -1;
        double from = 0.0, to = 0.0;
    };
    std::map<std::string, Change> elements;
    auto key = [](const std::string& kind, int i, int j, const std::string& name) { return kind + "|" + std::to_string(i) + "|" + std::to_string(j) + "|" + name; };
    for (const auto& s : ma.network.springs)
        elements[key("spring", s.i, s.j, s.name)] = {s.name, "spring", s.i, s.j, s.k, 0.0};
    for (const auto& s : mb.network.springs) {
        auto& e = elements[key("spring", s.i, s.j, s.name)];
        e.name = s.name;
        e.kind = "spring";
        e.i = s.i;
        e.j = s.j;
        e.to = s.k;
    }
    for (const auto& c : ma.network.dampers)
        elements[key("damper", c.i, c.j, c.mechanism)] = {c.mechanism, "damper", c.i, c.j, c.c, 0.0};
    for (const auto& c : mb.network.dampers) {
        auto& e = elements[key("damper", c.i, c.j, c.mechanism)];
        e.name = c.mechanism;
        e.kind = "damper";
        e.i = c.i;
        e.j = c.j;
        e.to = c.c;
    }
    oscillators::TunableNetwork tn;
    tn.network.linear = ma.network;
    tn.network.linear.springs.clear();
    tn.network.linear.dampers.clear();
    std::vector<Change> changing;
    for (const auto& [k, e] : elements) {
        if (e.from == e.to) {
            if (e.kind == "spring")
                tn.network.linear.springs.push_back({e.name, e.i, e.j, e.from});
            else
                tn.network.linear.dampers.push_back({e.name, e.i, e.j, e.from});
            continue;
        }
        changing.push_back(e);
        oscillators::TunableElement t;
        t.name = e.name;
        t.kind = e.kind;
        t.i = e.i;
        t.j = e.j;
        t.base = e.from;
        t.minimum = 0.0;
        t.maximum = std::max(e.from, e.to) * (1.0 + 1e-9) + 1e-12;
        tn.tunables.push_back(t);
    }
    if (changing.empty())
        return R::failure("the two configurations have the same stiffnesses and dampings: nothing changes");
    auto tm = oscillators::stateModel(tn);
    if (!tm)
        return R::failure(tm.message());
    const auto& layout = tm.value().layout;
    const int n = layout.coordinates;
    // The drive and the output.
    const size_t in = o.channel.empty() ? 0 : static_cast<size_t>(std::find(ma.inputs.begin(), ma.inputs.end(), o.channel) - ma.inputs.begin());
    if (in >= ma.inputs.size())
        return R::failure("the drive channel '" + o.channel + "' is not an input in use");
    const size_t out = o.output.empty() ? 0 : static_cast<size_t>(std::find(ma.outputs.begin(), ma.outputs.end(), o.output) - ma.outputs.begin());
    if (out >= ma.outputs.size())
        return R::failure("the output '" + o.output + "' is not an output in use");
    auto modesTo = computingModes(mb);
    auto modesFrom = computingModes(ma);
    if (!modesTo || !modesFrom || modesTo.value().empty())
        return R::failure("the configurations have no oscillating mode to drive");
    const double f = o.frequencyHz > 0.0 ? o.frequencyHz : modesTo.value().front().frequencyHz;
    double tauFrom = 0.0, tauTo = 0.0;
    for (const auto& md : modesFrom.value())
        tauFrom = std::max(tauFrom, md.decayRate > 0.0 ? 1.0 / md.decayRate : 0.0);
    for (const auto& md : modesTo.value())
        tauTo = std::max(tauTo, md.decayRate > 0.0 ? 1.0 / md.decayRate : 0.0);
    if (!(tauFrom > 0.0) || !(tauTo > 0.0))
        return R::failure("an undamped configuration never settles: the transition cannot be timed");
    const double before = o.before > 0.0 ? o.before : 12.0 * tauFrom;
    // The actuator's path s(t) from 0 to 1, on a fine grid.
    control::ActuatorModel am;
    am.name = "configuration actuator";
    am.unit = "1";
    am.minimum = 0.0;
    am.maximum = 1.0;
    am.rateLimit = o.rateLimit;
    am.timeConstant = o.timeConstant;
    am.holdingPower = o.holdingPower;
    am.powerPerUnitRate = o.powerPerUnitRate;
    am.idealized = o.idealized;
    auto actuator = control::Actuator::create(am);
    if (!actuator)
        return R::failure(actuator.message());
    const double period = 1.0 / f;
    const double dtA = period / 200.0;
    std::vector<double> sTime = {0.0, before}, sValue = {0.0, 0.0};
    const bool instantaneous = o.rateLimit <= 0.0 && o.timeConstant <= 0.0;
    double tEnd = before;
    if (instantaneous) {
        sTime.push_back(before + 1e-12);
        sValue.push_back(1.0);
        tEnd = before;
    } else {
        double t = before;
        for (int k = 0; k < 10'000'000; ++k) {
            const double s = actuator.value().step(1.0, dtA);
            t += dtA;
            sTime.push_back(t);
            sValue.push_back(s);
            if (std::abs(1.0 - s) < 1e-6 && !actuator.value().rateLimited())
                break;
        }
        tEnd = t;
    }
    const double after = o.after > 0.0 ? o.after : 20.0 * tauTo;
    const double total = tEnd + after;
    auto sAt = [&](double t) {
        if (t <= sTime.front())
            return sValue.front();
        if (t >= sTime.back())
            return sValue.back();
        const size_t i = static_cast<size_t>(std::upper_bound(sTime.begin(), sTime.end(), t) - sTime.begin());
        const double f0 = (t - sTime[i - 1]) / (sTime[i] - sTime[i - 1]);
        return (1.0 - f0) * sValue[i - 1] + f0 * sValue[i];
    };
    const Eigen::VectorXd Bcol = ma.spec.B.col(static_cast<long>(in));
    const dynamics::StateModel& model = tm.value().model;
    const double w = 2.0 * kPi * f;
    auto inputs = [&](double t) {
        dynamics::Vector u(static_cast<size_t>(layout.firstControl + layout.tunables), 0.0);
        for (int i = 0; i < n; ++i)
            u[static_cast<size_t>(i)] = Bcol(i) * o.amplitude * std::cos(w * t);
        const double s = sAt(t);
        for (size_t k = 0; k < changing.size(); ++k)
            u[static_cast<size_t>(layout.firstControl) + k] = (changing[k].to - changing[k].from) * s;
        return u;
    };
    dynamics::Rhs rhs = [&](double t, const dynamics::Vector& x, dynamics::Vector& dx) { model.derivative(t, x, inputs(t), dx); };
    double fmax = f;
    for (const auto& md : modesTo.value())
        fmax = std::max(fmax, md.undampedHz);
    for (const auto& md : modesFrom.value())
        fmax = std::max(fmax, md.undampedHz);
    dynamics::IntegrationOptions io;
    io.method = dynamics::Method::RungeKutta4;
    io.step = std::min(1.0 / (100.0 * fmax), instantaneous ? 1.0 / (100.0 * fmax) : dtA);
    std::vector<double> times;
    const int perPeriod = 40;
    for (double t = 0.0; t < total; t += period / perPeriod)
        times.push_back(t);
    times.push_back(total);
    const double tChange = before;
    // The instants of the change itself, so that the ledger can be split there.
    times.push_back(tChange);
    times.push_back(tEnd);
    std::sort(times.begin(), times.end());
    times.erase(std::unique(times.begin(), times.end(), [](double x, double y) { return std::abs(x - y) < 1e-12; }), times.end());
    auto traj = dynamics::integrate(rhs, dynamics::Vector(static_cast<size_t>(model.order()), 0.0), times, io, context);
    if (!traj)
        return R::failure("the transition did not integrate: " + traj.message());
    const auto& T = traj.value().time;
    const auto& X = traj.value().state;
    auto indexAt = [&](double t) { return static_cast<size_t>(std::min_element(T.begin(), T.end(), [&](double x, double y) { return std::abs(x - t) < std::abs(y - t); }) - T.begin()); };
    const size_t i0 = indexAt(tChange), i1 = indexAt(tEnd);
    // The output: a displacement or velocity of a coordinate (Cy of the mechanical backend is a selection).
    long coordinate = 0;
    for (long c = 0; c < ma.spec.Cy.cols(); ++c)
        if (ma.spec.Cy(static_cast<long>(out), c) != 0.0)
            coordinate = c;
    const bool velocity = ma.spec.derivative[out] == 1;
    auto y = [&](size_t k) { return X[k][static_cast<size_t>(velocity ? n + coordinate : coordinate)]; };
    // Amplitude per drive period (the largest |y| in it).
    std::vector<double> envTime, env;
    for (size_t k = 0; k + perPeriod < T.size(); k += perPeriod) {
        double peak = 0.0;
        for (size_t q = k; q < k + perPeriod; ++q)
            peak = std::max(peak, std::abs(y(q)));
        envTime.push_back(T[k + perPeriod]);
        env.push_back(peak);
    }
    // The phasor predictions of both configurations at the drive (independent of the integration).
    auto ha = computingTransfer(ma, {f});
    auto hb = computingTransfer(mb, {f});
    if (!ha || !hb)
        return R::failure("the phasor prediction failed");
    const double predictedFrom = std::abs(ha.value().H[0](static_cast<long>(out), static_cast<long>(in))) * o.amplitude;
    const double predictedTo = std::abs(hb.value().H[0](static_cast<long>(out), static_cast<long>(in))) * o.amplitude;
    // Settled: the end of the last period after the change whose amplitude lies outside the band
    // around the target (the change's end when none does); not settled when the last one does.
    double settledAt = -1.0;
    bool any = false;
    std::optional<size_t> lastOutside;
    for (size_t k = 0; k < env.size(); ++k) {
        if (envTime[k] <= tEnd)
            continue;
        any = true;
        if (std::abs(env[k] - predictedTo) > o.tolerance * predictedTo)
            lastOutside = k;
    }
    if (any)
        settledAt = !lastOutside ? tEnd : (*lastOutside + 1 < env.size() ? envTime[*lastOutside] : -1.0);
    double fromMeasured = 0.0, toMeasured = 0.0;
    for (size_t k = 0; k < env.size(); ++k) {
        if (envTime[k] <= tChange)
            fromMeasured = env[k];
        toMeasured = env[k];
    }
    // The ledgers: the whole run and the change itself.
    auto controlsAt = [&](double t) {
        const dynamics::Vector u = inputs(t);
        return dynamics::Vector(u.begin() + layout.firstControl, u.end());
    };
    const dynamics::Vector u0 = controlsAt(0.0);
    auto led = oscillators::ledger(tn, layout, X.front(), u0, X.back(), controlsAt(T.back()));
    auto ledChange = oscillators::ledger(tn, layout, X[i0], controlsAt(T[i0]), X[i1], controlsAt(T[i1]));
    json changes = json::array();
    for (size_t k = 0; k < changing.size(); ++k)
        changes.push_back({{"element", changing[k].name},
                           {"kind", changing[k].kind},
                           {"from", changing[k].from},
                           {"to", changing[k].to},
                           {"unit", changing[k].kind == "spring" ? "N/m" : "N s/m"},
                           {"parametricWorkOfTheChange", k < ledChange.parametricWork.size() ? ledChange.parametricWork[k] : 0.0}});
    const double settling = settledAt >= 0.0 ? settledAt - tEnd : std::numeric_limits<double>::quiet_NaN();
    const double measurement = 8.0 * period;
    json result = {
        {"from", {{"configuration", ma.configuration}, {"key", ma.configurationKey}}},
        {"to", {{"configuration", mb.configuration}, {"key", mb.configurationKey}}},
        {"changes", changes},
        {"drive", {{"channel", ma.inputs[in]}, {"amplitude", o.amplitude}, {"unit", ma.inputUnits[in]}, {"frequencyHz", f}}},
        {"actuator",
         {{"model", am.label()},
          {"instantaneous", instantaneous},
          {"energy", instantaneous ? 0.0 : actuator.value().energy()},
          {"travel", instantaneous ? 1.0 : actuator.value().travel()},
          {"note", instantaneous ? "placed in the new state, not moved there: an idealized, instantaneous change (its parametric work is the jump of the stored energy)"
                                 : "the actuator's own consumption from its stated figures; the parametric work is what the structure asks of it"}}},
        {"timeline", {{"changeStarts", tChange}, {"changeEnds", tEnd}, {"settled", settledAt >= 0.0 ? json(settledAt) : json()}, {"end", total}}},
        {"steady",
         {{"before", {{"measured", fromMeasured}, {"predicted", predictedFrom}}},
          {"after", {{"measured", toMeasured}, {"predicted", predictedTo}}},
          {"output", ma.outputs[out]},
          {"unit", ma.outputUnits[out]},
          {"note", "per-period peak amplitudes of the integrated motion against each configuration's phasor solution"}}},
        {"ledger",
         {{"externalWork", led.externalWork},
          {"parametricWork", led.parametricTotal},
          {"storedChange", led.storedFinal - led.storedInitial},
          {"dissipated", led.dissipated},
          {"residual", led.residual},
          {"balance", "external work + parametric work = change of stored energy + dissipation"}}},
        {"cost",
         {{"parametricWork", ledChange.parametricTotal},
          {"actuatorEnergy", instantaneous ? json() : json(actuator.value().energy())},
          {"changeDuration", tEnd - tChange},
          {"settlingTime", std::isnan(settling) ? json() : json(settling)},
          {"measurementOverhead", measurement},
          {"reconfigurationTime", std::isnan(settling) ? json() : json(tEnd - tChange + settling + measurement)},
          {"note", "the measurement after settling reads eight drive periods; the actuator energy is null for an idealized change"}}},
        {"envelope", {{"time", envTime}, {"amplitude", env}}},
        {"record", computing::toJson(ma.record)},
        {"limitations", {"lumped model: the change acts on springs and dampers only (no tunable mass)", "the actuator acts open loop: no controller corrects the path",
                         "the settling band and the measurement window are stated, not optimized"}}};
    return result;
}

Result<computing::Configuration> configurationFromProgrammable(const computing::PhysicalComputingDesign& design, std::string_view deviceId,
                                                               const programmable::Structure& structure, std::string_view configuration,
                                                               const std::string& id)
{
    using R = Result<computing::Configuration>;
    const computing::PhysicalComputingDevice* device = design.device(deviceId);
    if (!device)
        return R::failure("the design has no device '" + std::string(deviceId) + "'");
    const programmable::Configuration* saved = nullptr;
    for (const auto& c : structure.configurations)
        if (c.id == configuration)
            saved = &c;
    if (!saved)
        return R::failure("the structure " + structure.id + " has no saved configuration '" + std::string(configuration) + "'");
    computing::Configuration out;
    out.identity.id = id;
    out.device = device->identity.id;
    out.name = saved->name;
    out.description = "from the configuration '" + saved->id + "' of the programmable structure " + structure.id;
    out.provenance.origin = "derived";
    out.provenance.derivedFrom = {programmable::designKey(structure), "configuration " + saved->id};
    out.provenance.note = saved->intent;
    size_t mapped = 0;
    for (const auto& k : device->network.couplings) {
        if (k.physicalRef.empty())
            continue;
        const programmable::Connection* c = structure.connection(k.physicalRef);
        if (!c)
            return R::failure("the coupling " + k.id + " names the connection '" + k.physicalRef + "', which the structure does not have");
        const auto st = saved->state.connections.find(c->id);
        const std::string stateName = st != saved->state.connections.end() ? st->second : (c->states.empty() ? std::string() : c->states.front().name);
        const auto state = std::find_if(c->states.begin(), c->states.end(), [&](const programmable::ConnectionState& x) { return x.name == stateName; });
        if (state == c->states.end())
            return R::failure("the connection " + c->id + " has no state '" + stateName + "'");
        switch (state->engagement) {
        case programmable::Engagement::Disconnected:
            out.disabledCouplings.push_back(k.id);
            break;
        case programmable::Engagement::Compliant:
            if (k.kind == "spring")
                out.couplingParameters[k.id]["stiffness"] = {{"value", state->stiffness}, {"unit", "N/m"}};
            else if (k.kind == "damper")
                out.couplingParameters[k.id]["damping"] = {{"value", state->damping}, {"unit", "N s/m"}};
            else
                return R::failure("the coupling " + k.id + " is a " + k.kind + ": a compliant connection gives a spring or a damper its value");
            break;
        case programmable::Engagement::Rigid:
            return R::failure("the connection " + c->id + " is rigid in '" + saved->id +
                              "': a rigid bond is not a spring of the lumped network (merge the nodes, or state a compliant state with its stiffness)");
        case programmable::Engagement::Contact:
            return R::failure("the connection " + c->id + " is in contact in '" + saved->id + "': a unilateral contact is nonlinear, not a linear coupling");
        case programmable::Engagement::Controlled:
            return R::failure("the connection " + c->id + " is controlled in '" + saved->id + "': an actuator's force is not a passive element of the network");
        }
        ++mapped;
    }
    for (const auto& n : device->network.nodes) {
        if (n.physicalRef.empty())
            continue;
        const programmable::Component* comp = structure.component(n.physicalRef);
        if (!comp)
            return R::failure("the node " + n.id + " names the component '" + n.physicalRef + "', which the structure does not have");
        if (comp->mass.mass > 0.0 && (n.kind == "mass" || n.kind == "mass-resonator")) {
            out.nodeParameters[n.id]["mass"] = {{"value", comp->mass.mass}, {"unit", "kg"}};
            ++mapped;
        }
    }
    if (mapped == 0)
        return R::failure("no coupling or node of the device " + device->identity.id + " names a connection or component of the structure " + structure.id);
    return out;
}

}  // namespace resonant::coupling
