#include "coupling/DistributedLaboratory.h"

#include "coupling/DistributedMaterials.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <random>
#include <set>

namespace resonant::coupling {

using nlohmann::json;
using distributed::System;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string num(double v, int digits = 4)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.*g", digits, v);
    return b;
}

std::string nodeOf(const std::string& id) { return id.substr(0, id.find('/')); }

double soundSpeedOf(const System& s)
{
    auto it = s.environment.properties.find("sound-speed");
    if (it == s.environment.properties.end())
        return 343.0;
    auto v = it->second.si();
    return v ? v.value() : 343.0;
}

// The acoustic position of a node's sensor (its interface), else the node's.
Vec3 sensorPosition(const System& s, const std::string& node, const std::string& sensor)
{
    const distributed::Node* n = s.node(node);
    if (!n)
        return Vec3::Zero();
    std::string iface;
    for (const auto& x : n->control.sensors)
        if (x.id == sensor || sensor.empty())
            iface = x.interface;
    if (const distributed::Interface* i = n->interface(iface))
        return n->interfacePosition(*i);
    for (const auto& i : n->interfaces)
        if (i.domain == distributed::Domain::Acoustic)
            return n->interfacePosition(i);
    return n->position;
}

double offsetOf(const ClockAlignment* a, const std::string& node)
{
    if (!a)
        return 0.0;
    for (const auto& o : a->offsets)
        if (o.node == node)
            return o.offset;
    return 0.0;
}

Result<std::map<std::string, Complex>> driveFromJson(const json& j)
{
    std::map<std::string, Complex> d;
    if (j.is_null())
        return d;
    if (!j.is_object())
        return Result<std::map<std::string, Complex>>::failure("a drive is {\"node/actuator\": [re, im] or a number}");
    for (const auto& [k, v] : j.items())
        d[k] = v.is_array() ? Complex(v.at(0).get<double>(), v.at(1).get<double>()) : Complex(v.get<double>(), 0.0);
    return d;
}

json complexJson(Complex z) { return json::array({z.real(), z.imag()}); }

}  // namespace

// --- records and association -----------------------------------------------------------------------------

json NodeRecord::toJson() const
{
    return {{"id", id}, {"node", node}, {"interface", interface}, {"sensor", sensor}, {"source", source}, {"label", label},
            {"time", time}, {"values", values}, {"uncertainty", uncertainty}};
}

Result<NodeRecord> NodeRecord::fromJson(const json& j)
{
    using R = Result<NodeRecord>;
    if (!j.is_object())
        return R::failure("a node record is an object");
    NodeRecord r;
    r.id = j.value("id", std::string());
    r.node = j.value("node", std::string());
    r.interface = j.value("interface", std::string());
    r.sensor = j.value("sensor", std::string());
    r.source = j.value("source", std::string());
    r.label = j.value("label", std::string("imported"));
    r.time = j.value("time", std::vector<double>{});
    r.values = j.value("values", std::vector<double>{});
    r.uncertainty = j.value("uncertainty", 0.0);
    if (r.id.empty() || r.node.empty())
        return R::failure("a node record names itself and its node");
    if (r.time.size() != r.values.size())
        return R::failure("the record '" + r.id + "' has " + std::to_string(r.time.size()) + " times and " + std::to_string(r.values.size()) + " values");
    for (size_t i = 1; i < r.time.size(); ++i)
        if (!(r.time[i] > r.time[i - 1]))
            return R::failure("the record '" + r.id + "': its own clock must increase");
    return r;
}

json associateRecords(const System& s, const std::vector<NodeRecord>& records)
{
    json rows = json::array();
    bool all = true;
    for (const auto& r : records) {
        json row{{"record", r.id}, {"node", r.node}, {"interface", r.interface}, {"sensor", r.sensor}, {"source", r.source}, {"label", r.label}};
        std::string problem;
        const distributed::Node* n = s.node(r.node);
        if (!n)
            problem = "the system has no node '" + r.node + "'";
        else if (!r.interface.empty() && !n->interface(r.interface))
            problem = "the node '" + r.node + "' has no interface '" + r.interface + "'";
        else if (!r.sensor.empty() &&
                 std::none_of(n->control.sensors.begin(), n->control.sensors.end(), [&](const distributed::SensorDeclaration& x) { return x.id == r.sensor; }))
            problem = "the node '" + r.node + "' has no sensor '" + r.sensor + "'";
        row["associated"] = problem.empty();
        if (!problem.empty())
            row["problem"] = problem;
        all = all && problem.empty();
        rows.push_back(row);
    }
    return {{"records", rows}, {"allAssociated", all}, {"note", "every record keeps its own source and clock; nothing is merged"}};
}

// --- clock alignment -----------------------------------------------------------------------------------------

json ClockAlignment::toJson() const
{
    json o = json::array();
    for (const auto& x : offsets)
        o.push_back({{"node", x.node}, {"record", x.record}, {"lag", x.lag}, {"propagationDifference", x.propagationDifference}, {"offset", x.offset},
                     {"uncertainty", x.uncertainty}});
    return {{"reference", reference}, {"method", method}, {"offsets", o}, {"eventSource", {sourceX, sourceY, sourceZ}}, {"soundSpeed", soundSpeed},
            {"units", {{"time", "s"}, {"position", "m"}, {"speed", "m/s"}}}};
}

Result<ClockAlignment> alignNodeClocks(const System& s, const std::vector<NodeRecord>& records, const std::string& reference, const Vec3& source,
                                       double positionUncertainty)
{
    using R = Result<ClockAlignment>;
    const NodeRecord* ref = nullptr;
    for (const auto& r : records)
        if (r.node == reference)
            ref = &r;
    if (!ref)
        return R::failure("no record of the reference node '" + reference + "'");
    if (ref->time.size() < 8)
        return R::failure("the reference record is too short to align against");
    const double c = soundSpeedOf(s);
    const double dt = (ref->time.back() - ref->time.front()) / double(ref->time.size() - 1);
    ClockAlignment out;
    out.reference = reference;
    out.soundSpeed = c;
    out.sourceX = source.x();
    out.sourceY = source.y();
    out.sourceZ = source.z();
    out.method = "the shared acoustic event's lag in each record against the reference node's (cross-correlation on the reference's sampling, "
                 "refined by a parabola through the peak), less the difference of the propagation delays from the stated source (distance / c)";
    const double dRef = (sensorPosition(s, ref->node, ref->sensor) - source).norm();
    // The reference resampled to a uniform grid of its own clock.
    auto sampleAt = [](const NodeRecord& r, double t) {
        if (t <= r.time.front())
            return r.values.front();
        if (t >= r.time.back())
            return r.values.back();
        const auto it = std::upper_bound(r.time.begin(), r.time.end(), t);
        const size_t i = size_t(it - r.time.begin());
        const double f = (t - r.time[i - 1]) / (r.time[i] - r.time[i - 1]);
        return r.values[i - 1] + f * (r.values[i] - r.values[i - 1]);
    };
    for (const auto& r : records) {
        if (r.time.size() < 8)
            return R::failure("the record '" + r.id + "' is too short to align");
        // Cross-correlation of r against the reference at lags on the reference's sampling.
        const int maxLag = int(std::round(0.5 * (ref->time.back() - ref->time.front()) / dt));
        std::vector<double> corr;
        for (int k = -maxLag; k <= maxLag; ++k) {
            double sum = 0.0;
            for (size_t i = 0; i < ref->time.size(); ++i)
                sum += ref->values[i] * sampleAt(r, ref->time[i] + k * dt);
            corr.push_back(sum);
        }
        const size_t peak = size_t(std::max_element(corr.begin(), corr.end()) - corr.begin());
        double lag = (double(peak) - maxLag) * dt;
        if (peak > 0 && peak + 1 < corr.size()) {
            const double a = corr[peak - 1], b = corr[peak], cc = corr[peak + 1];
            const double den = a - 2.0 * b + cc;
            if (den != 0.0)
                lag += 0.5 * (a - cc) / den * dt;
        }
        const double d = (sensorPosition(s, r.node, r.sensor) - source).norm();
        ClockAlignment::Offset o;
        o.node = r.node;
        o.record = r.id;
        o.lag = lag;
        o.propagationDifference = (d - dRef) / c;
        o.offset = lag - o.propagationDifference;
        // The sampling (a uniform error over a tenth of a sample after the parabola) and the positions (both).
        o.uncertainty = std::sqrt(std::pow(0.1 * dt / std::sqrt(3.0), 2) + 2.0 * std::pow(positionUncertainty / c, 2));
        out.offsets.push_back(o);
    }
    return out;
}

// --- node states and the field ------------------------------------------------------------------------------

Result<json> compareNodeStates(const System& s, double f, const std::map<std::string, Complex>& drive, const std::vector<MeasuredPhasor>& measured,
                               const NetworkOptions& network, const ClockAlignment* alignment)
{
    using R = Result<json>;
    auto sol = solveNetwork(s, f, drive, network);
    if (!sol)
        return R::failure(sol.message());
    json rows = json::array();
    double coupledSum = 0.0, isolatedSum = 0.0;
    int n = 0;
    for (const auto& m : measured) {
        const OutputState* st = nullptr;
        for (const auto& d : sol.value().detail)
            if (d.output.id == m.output)
                st = &d;
        if (!st)
            return R::failure("the network has no output '" + m.output + "'");
        // A node's clock offset turns its measured phase by 2 pi f offset (e^{j omega t} convention: subtract it).
        const double offset = offsetOf(alignment, nodeOf(m.output));
        const Complex corrected = m.value * std::polar(1.0, 2.0 * kPi * f * offset);
        const Complex coupled = st->value, isolated = st->direct;
        // The alignment's own uncertainty turns into a phase uncertainty 2 pi f u_offset of the corrected value.
        double offsetUncertainty = 0.0;
        if (alignment)
            for (const auto& o : alignment->offsets)
                if (o.node == nodeOf(m.output))
                    offsetUncertainty = o.uncertainty;
        const double uPhase = std::abs(m.value) * 2.0 * kPi * f * offsetUncertainty;
        const double u = std::max(std::sqrt(m.uncertainty * m.uncertainty + uPhase * uPhase), 1e-12);
        const double eCoupled = std::abs(corrected - coupled) / (2.0 * u), eIsolated = std::abs(corrected - isolated) / (2.0 * u);
        coupledSum += eCoupled * eCoupled;
        isolatedSum += eIsolated * eIsolated;
        ++n;
        rows.push_back({{"output", m.output},
                        {"measured", complexJson(m.value)},
                        {"corrected", complexJson(corrected)},
                        {"clockOffset", offset},
                        {"coupled", complexJson(coupled)},
                        {"isolated", complexJson(isolated)},
                        {"normalizedErrorCoupled", eCoupled},
                        {"normalizedErrorIsolated", eIsolated},
                        {"coupledConsistent", eCoupled <= 1.0},
                        {"isolatedConsistent", eIsolated <= 1.0},
                        {"label", m.label}});
    }
    const double rmsCoupled = n ? std::sqrt(coupledSum / n) : 0.0, rmsIsolated = n ? std::sqrt(isolatedSum / n) : 0.0;
    return json{{"frequency", f},
                {"nodes", rows},
                {"rmsNormalizedErrorCoupled", rmsCoupled},
                {"rmsNormalizedErrorIsolated", rmsIsolated},
                {"discrepancy", rmsIsolated > rmsCoupled ? "the coupled model explains the measurements better than the isolated nodes'"
                                                         : "the isolated nodes' model explains the measurements as well as the coupled one"},
                {"criterion", "E_n = |measured - predicted| / (2 u): consistent when at most 1 (u: each part's standard uncertainty, with the "
                              "alignment's offset uncertainty as a phase uncertainty)"},
                {"independentResponseError", sol.value().independentResponseError},
                {"alignment", alignment ? alignment->reference : std::string("none: the measured phases are used as recorded")}};
}

Result<json> compareFieldPoints(const System& s, double f, const std::map<std::string, Complex>& drive, const std::vector<MeasuredPhasor>& measured,
                                const NetworkOptions& network)
{
    using R = Result<json>;
    NetworkOptions o = network;
    for (const auto& m : measured)
        o.fieldPoints.push_back(m.position);
    auto sol = solveNetwork(s, f, drive, o);
    if (!sol)
        return R::failure(sol.message());
    json rows = json::array();
    size_t k = 0, within = 0;
    for (size_t i = 0; i < sol.value().outputs.size(); ++i) {
        if (sol.value().outputs[i].id.rfind("point:", 0) != 0)
            continue;
        if (k >= measured.size())
            break;
        const auto& m = measured[k++];
        const Complex p = sol.value().y[Eigen::Index(i)];
        const double e = std::abs(std::abs(m.value) - std::abs(p)) / (2.0 * (m.uncertainty > 0.0 ? m.uncertainty : 1e-12));
        within += e <= 1.0 ? 1 : 0;
        rows.push_back({{"point", m.output},
                        {"position", {m.position.x(), m.position.y(), m.position.z()}},
                        {"measuredMagnitude", std::abs(m.value)},
                        {"predictedMagnitude", std::abs(p)},
                        {"normalizedError", e},
                        {"label", m.label}});
    }
    return json{{"frequency", f},
                {"points", rows},
                {"fractionWithin", rows.empty() ? 0.0 : double(within) / rows.size()},
                {"criterion", "magnitudes compared (a field point's phase needs a clock the probe does not carry)"}};
}

// --- channels ----------------------------------------------------------------------------------------------

Result<json> evaluateChannels(const System& s, const std::vector<MessageObservation>& log, const ClockAlignment* alignment)
{
    using R = Result<json>;
    std::map<std::string, std::vector<const MessageObservation*>> by;
    for (const auto& m : log) {
        if (!s.channel(m.channel))
            return R::failure("the system has no channel '" + m.channel + "'");
        by[m.channel].push_back(&m);
    }
    json rows = json::array();
    for (const auto& [id, list] : by) {
        const distributed::InformationChannel* ch = s.channel(id);
        double modelLatency = 0.0;
        if (ch->latency)
            if (auto v = ch->latency->si())
                modelLatency = v.value();
        std::vector<double> lat;
        long lost = 0;
        for (const auto* m : list) {
            if (m->lost) {
                ++lost;
                continue;
            }
            lat.push_back((m->received - offsetOf(alignment, m->to)) - (m->sent - offsetOf(alignment, m->from)));
        }
        const double n = double(list.size());
        const double mean = lat.empty() ? 0.0 : std::accumulate(lat.begin(), lat.end(), 0.0) / lat.size();
        double var = 0.0;
        for (double x : lat)
            var += (x - mean) * (x - mean);
        const double sd = lat.size() > 1 ? std::sqrt(var / (lat.size() - 1)) : 0.0;
        const double se = lat.size() > 1 ? sd / std::sqrt(double(lat.size())) : 0.0;
        const double p = ch->lossProbability, observedLoss = n > 0 ? lost / n : 0.0;
        const double lossSpread = n > 0 ? std::sqrt(std::max(p * (1.0 - p), 1.0 / (4.0 * n)) / n) : 0.0;
        const bool latencyOk = std::abs(mean - modelLatency) <= std::max(2.0 * se, 1e-9) + 0.0;
        const bool lossOk = std::abs(observedLoss - p) <= 2.0 * lossSpread;
        rows.push_back({{"channel", id},
                        {"messages", list.size()},
                        {"delivered", lat.size()},
                        {"lost", lost},
                        {"meanLatency", mean},
                        {"latencySpread", sd},
                        {"modelLatency", modelLatency},
                        {"latencyConsistent", latencyOk},
                        {"lossFraction", observedLoss},
                        {"modelLoss", p},
                        {"lossConsistent", lossOk},
                        {"bias", mean - modelLatency}});
    }
    return json{{"channels", rows},
                {"alignment", alignment ? alignment->reference : std::string("none: the senders' and receivers' clocks are used as recorded")},
                {"criterion", "latency: the mean within two standard errors of the model's; loss: the fraction within two binomial spreads"}};
}

// --- the report -------------------------------------------------------------------------------------------

json distributedValidationReport(const System& s, const json& a)
{
    auto section = [](const std::string& name, const json& result, const std::string& status, const std::string& basis) {
        return json{{"section", name}, {"status", status}, {"basis", basis}, {"result", result}};
    };
    json sections = json::array();
    std::set<std::string> labels;
    auto collect = [&](const json& rows, const char* key) {
        for (const auto& r : rows.value(key, json::array()))
            if (r.contains("label"))
                labels.insert(r["label"].get<std::string>());
    };
    if (a.contains("nodes")) {
        const json& n = a["nodes"];
        bool all = true;
        for (const auto& r : n.value("nodes", json::array()))
            all = all && r.value("coupledConsistent", false);
        collect(n, "nodes");
        sections.push_back(section("node behaviour", n, all ? "consistent within uncertainty" : "inconsistent", "each node's sensor against the coupled model"));
        sections.push_back(section("physical coupling", {{"coupled", n.value("rmsNormalizedErrorCoupled", 0.0)}, {"isolated", n.value("rmsNormalizedErrorIsolated", 0.0)}},
                                   n.value("rmsNormalizedErrorCoupled", 0.0) < n.value("rmsNormalizedErrorIsolated", 0.0) ? "the coupling model is needed"
                                                                                                                          : "the coupling is not resolved",
                                   n.value("discrepancy", std::string())));
    } else {
        sections.push_back(section("node behaviour", nullptr, "not assessed", "no node measurement"));
        sections.push_back(section("physical coupling", nullptr, "not assessed", "no node measurement"));
    }
    if (a.contains("field")) {
        collect(a["field"], "points");
        sections.push_back(section("network field", a["field"], a["field"].value("fractionWithin", 0.0) >= 0.95 ? "consistent within uncertainty" : "inconsistent",
                                   "field points against the network's field"));
    }
    if (a.contains("channels")) {
        bool all = true;
        for (const auto& r : a["channels"].value("channels", json::array()))
            all = all && r.value("latencyConsistent", false) && r.value("lossConsistent", false);
        sections.push_back(section("communication", a["channels"], all ? "consistent with the channel models" : "inconsistent", "the message log against each channel"));
    } else {
        sections.push_back(section("communication", nullptr, "not assessed", "no message log"));
    }
    if (a.contains("cooperative")) {
        const json& c = a["cooperative"];
        const double measured = c.value("measured", 0.0), predicted = c.value("predicted", 0.0), u = c.value("uncertainty", 0.0);
        const bool ok = u > 0.0 && std::abs(measured - predicted) <= 2.0 * u;
        labels.insert(c.value("label", std::string("imported")));
        sections.push_back(section("cooperative performance", c, u > 0.0 ? (ok ? "consistent within uncertainty" : "inconsistent") : "not assessed (no uncertainty)",
                                   "the measured target pressure under coordination against the predicted one"));
    } else {
        sections.push_back(section("cooperative performance", nullptr, "not assessed", "no measurement under coordination"));
    }
    const bool synthetic = labels.count("synthetic") > 0;
    return {{"format", kDistributedLabFormat},
            {"system", s.identity.id},
            {"revision", s.identity.revision},
            {"sections", sections},
            {"labels", std::vector<std::string>(labels.begin(), labels.end())},
            {"statement", synthetic ? "synthetic data: the report verifies the method; it is not experimental validation of the network"
                                    : "measured data: each section states what it found"}};
}

// --- a synthetic campaign ----------------------------------------------------------------------------------

Result<distributed::System> withDistributedParameters(const System& s, const std::map<std::string, double>& p)
{
    using R = Result<System>;
    System out = s;
    for (const auto& [id, value] : p) {
        if (id == "sound-speed") {
            out.environment.properties["sound-speed"] = computing::Quantity{value, "m/s"};
            continue;
        }
        const auto a = id.find('.'), b = id.find('.', a == std::string::npos ? a : a + 1);
        if (a == std::string::npos || b == std::string::npos)
            return R::failure("'" + id + "' is not a node parameter (<node>.<interface>.<parameter>) or sound-speed");
        const std::string node = id.substr(0, a), iface = id.substr(a + 1, b - a - 1), name = id.substr(b + 1);
        bool set = false;
        if (iface == "position" && (name == "x" || name == "y" || name == "z")) {
            for (auto& n : out.nodes)
                if (n.identity.id == node) {
                    n.position[name == "x" ? 0 : name == "y" ? 1 : 2] = value;
                    set = true;
                }
            if (!set)
                return R::failure("the system has no node '" + node + "'");
            continue;
        }
        for (auto& n : out.nodes)
            if (n.identity.id == node)
                for (auto& i : n.interfaces)
                    if (i.id == iface && i.port) {
                        auto it = i.port->parameters.find(name);
                        if (it == i.port->parameters.end())
                            return R::failure("the port '" + node + "." + iface + "' has no parameter '" + name + "'");
                        auto si = it->second.si();
                        if (!si || it->second.value == 0.0)
                            return R::failure("the parameter '" + id + "' has no SI value");
                        it->second.value = value * it->second.value / si.value();  // kept in its own unit
                        set = true;
                    }
        if (!set)
            return R::failure("the system has no port '" + node + "." + iface + "'");
    }
    return out;
}

Result<json> distributedSyntheticCampaign(const System& base, const json& spec, const NetworkOptions& network)
{
    using R = Result<json>;
    const json truth = spec.value("truth", json::object());
    std::map<std::string, double> params;
    const json tp = truth.value("parameters", json::object());
    for (const auto& [k, v] : tp.items())
        params[k] = v.get<double>();
    if (truth.contains("soundSpeed"))
        params["sound-speed"] = truth["soundSpeed"].get<double>();
    auto built = withDistributedParameters(base, params);
    if (!built)
        return R::failure(built.message());
    const System& s = built.value();
    std::map<std::string, double> offsets;
    const json to = truth.value("offsets", json::object());
    for (const auto& [k, v] : to.items())
        offsets[k] = v.get<double>();
    auto drive = driveFromJson(spec.value("drive", json()));
    if (!drive)
        return R::failure(drive.message());
    const double f = spec.value("frequencyHz", 1000.0), noise = spec.value("noise", 0.01), rate = spec.value("sampleRate", 48000.0);
    const double jitter = spec.value("latencyJitter", 2e-4);
    std::mt19937_64 rng(spec.value("seed", 1u));
    std::normal_distribution<double> normal(0.0, 1.0);
    const std::vector<double> ev = spec.value("eventSource", std::vector<double>{0.0, 0.0, 0.0});
    const Vec3 source(ev.at(0), ev.at(1), ev.at(2));
    const double c = soundSpeedOf(s);
    // Pulse records: a Gaussian pulse at each sensor, at the event's time plus the propagation delay plus
    // the node's offset, sampled on the node's own clock.
    json records = json::array(), phasors = json::array();
    const double emit = 0.01, width = 2e-4, length = 0.04;
    for (const auto& n : s.nodes)
        for (const auto& sensor : n.control.sensors) {
            if (sensor.quantity != "pressure")
                continue;
            const double d = (sensorPosition(s, n.identity.id, sensor.id) - source).norm();
            const double off = offsets.count(n.identity.id) ? offsets.at(n.identity.id) : 0.0;
            NodeRecord r;
            r.id = n.identity.id + "-" + sensor.id + "-event";
            r.node = n.identity.id;
            r.interface = sensor.interface;
            r.sensor = sensor.id;
            r.source = "synthetic campaign";
            r.label = "synthetic";
            r.uncertainty = noise;
            for (int k = 0; k < int(length * rate); ++k) {
                const double local = k / rate;               // the node's clock
                const double t = local - off;                // the true time of that sample
                const double a = std::exp(-0.5 * std::pow((t - emit - d / c) / width, 2));
                r.time.push_back(local);
                r.values.push_back(a + noise * normal(rng));
            }
            records.push_back(r.toJson());
        }
    // Phasors at every pressure sensor under the drive, seen through each node's clock.
    auto sol = solveNetwork(s, f, drive.value(), network);
    if (!sol)
        return R::failure(sol.message());
    for (size_t k = 0; k < sol.value().outputs.size(); ++k) {
        const auto& out = sol.value().outputs[k];
        if (out.quantity != "pressure" || out.node.empty())
            continue;
        const double off = offsets.count(out.node) ? offsets.at(out.node) : 0.0;
        const Complex z = sol.value().y[Eigen::Index(k)] * std::polar(1.0, -2.0 * kPi * f * off) + Complex(noise * normal(rng), noise * normal(rng));
        phasors.push_back({{"output", out.id}, {"value", complexJson(z)}, {"uncertainty", noise}, {"label", "synthetic"}});
    }
    // A message log: each channel's model latency with a jitter, its loss probability, the clocks' offsets.
    json messages = json::array();
    const int perChannel = spec.value("messages", 200);
    std::uniform_real_distribution<double> uni(0.0, 1.0);
    for (const auto& ch : s.channels) {
        double lat = 0.0;
        if (ch.latency)
            if (auto v = ch.latency->si())
                lat = v.value();
        for (int k = 0; k < perChannel && !ch.to.empty(); ++k) {
            const std::string& to2 = ch.to[size_t(k) % ch.to.size()];
            const double t = 0.05 * k;
            const bool lost = uni(rng) < ch.lossProbability;
            const double arrive = t + lat + std::abs(jitter * normal(rng)) - jitter * std::sqrt(2.0 / kPi);
            const double offFrom = offsets.count(ch.from) ? offsets.at(ch.from) : 0.0, offTo = offsets.count(to2) ? offsets.at(to2) : 0.0;
            messages.push_back({{"channel", ch.identity.id}, {"from", ch.from}, {"to", to2}, {"sent", t + offFrom}, {"received", arrive + offTo}, {"lost", lost}});
        }
    }
    // Transfer measurements for the laboratory: a file per {input, output, frequencies} (frequency, real, imaginary).
    json files = json::array();
    for (const auto& t : spec.value("transfers", json::array())) {
        const std::string in = t.value("input", std::string()), outId = t.value("output", std::string());
        std::string csv = "# provenance: synthetic\n# note: generated from the network models with a stated truth - not a physical measurement\n";
        csv += "# generator: the network operator of " + s.identity.id + " with the truth's parameters; noise " + num(noise) + " Pa per unit flow (seed)\n";
        csv += "# instrument: synthetic (no node was built)\n# node: " + nodeOf(outId) + "\n# quantity: Pressure\n# uncertainty: " + num(noise) + "\n";
        csv += "frequency [Hz], real [Pa], imag [Pa]\n";
        for (double fr : t.value("frequencies", std::vector<double>{})) {
            auto sl = solveNetwork(s, fr, {{in, Complex(1.0, 0.0)}}, network);
            if (!sl)
                return R::failure(sl.message());
            Complex y{0.0, 0.0};
            bool found = false;
            for (size_t k = 0; k < sl.value().outputs.size(); ++k)
                if (sl.value().outputs[k].id == outId) {
                    y = sl.value().y[Eigen::Index(k)];
                    found = true;
                }
            if (!found)
                return R::failure("the network has no output '" + outId + "'");
            char line[160];
            std::snprintf(line, sizeof line, "%.10g, %.10g, %.10g\n", fr, y.real() + noise * normal(rng), y.imag() + noise * normal(rng));
            csv += line;
        }
        files.push_back({{"input", in}, {"output", outId}, {"fileName", t.value("fileName", nodeOf(outId) + "-transfer.csv")}, {"content", csv}});
    }
    return json{{"records", records},
                {"phasors", phasors},
                {"messages", messages},
                {"files", files},
                {"frequencyHz", f},
                {"drive", spec.value("drive", json())},
                {"eventSource", ev},
                {"label", "synthetic"},
                {"statement", "synthetic: generated from the network models with a stated truth (clock offsets, port parameters, noise " + num(noise) +
                                  " Pa, seed); it verifies the method, it is not a measurement"}};
}

// --- the laboratory model ----------------------------------------------------------------------------------

LabModel distributedLaboratoryModel()
{
    return {kDistributedLabModel, "Distributed system: a node's transfer over frequency", "acoustic",
            "the complex transfer from a node's actuator to a sensor (Pa per m^3/s)", "frequency (Hz)",
            "the network operator: free-field point apertures with multiple scattering, the ports' models", true, false, {},
            {"system", "input", "output", "shunts"}};
}

Result<std::vector<LabModelParameter>> distributedLabParameters(const json& cfg, const Project& project)
{
    using R = Result<std::vector<LabModelParameter>>;
    std::vector<LabModelParameter> out;
    if (!cfg.contains("system"))
        return out;
    auto ws = distributed::workspaceOf(project);
    if (!ws)
        return R::failure(ws.message());
    const System* s = ws.value().system(cfg.value("system", std::string()));
    if (!s)
        return R::failure("the project has no distributed system '" + cfg.value("system", std::string()) + "'");
    const double c = soundSpeedOf(*s);
    out.push_back({"sound-speed", "sound speed", "m/s", "the medium's speed of sound", c, 0.9 * c, 1.1 * c});
    for (const auto& n : s->nodes) {
        if (std::any_of(n.interfaces.begin(), n.interfaces.end(), [](const distributed::Interface& i) { return i.domain == distributed::Domain::Acoustic; }))
            for (int k = 0; k < 3; ++k) {
                const char* axis = k == 0 ? "x" : k == 1 ? "y" : "z";
                out.push_back({n.identity.id + ".position." + axis, std::string("position ") + axis, "m", "where the node stands (its acoustic interfaces move with it)",
                               n.position[k], n.position[k] - 0.5, n.position[k] + 0.5});
            }
        for (const auto& i : n.interfaces)
            if (i.port)
                for (const auto& [name, q] : i.port->parameters)
                    if (auto v = q.si(); v && v.value() > 0.0)
                        out.push_back({n.identity.id + "." + i.id + "." + name, name, q.unit, "a parameter of the port " + i.port->model + " of " + n.identity.id,
                                       v.value(), 0.5 * v.value(), 1.5 * v.value()});
    }
    return out;
}

Result<Prediction> predictDistributedLab(const json& cfg, const std::map<std::string, double>& p, const std::vector<double>& axis, const Project& project)
{
    using R = Result<Prediction>;
    auto ws = distributed::workspaceOf(project);
    if (!ws)
        return R::failure(ws.message());
    const System* found = ws.value().system(cfg.value("system", std::string()));
    if (!found)
        return R::failure("the project has no distributed system '" + cfg.value("system", std::string()) + "'");
    auto s = withDistributedParameters(*found, p);
    if (!s)
        return R::failure(s.message());
    auto materials = networkMaterials(s.value(), project);
    if (!materials)
        return R::failure(materials.message());
    NetworkOptions o;
    o.materials = materials.value();
    const json shunts = cfg.value("shunts", json::object());
    for (const auto& [port, sh] : shunts.items())
        o.shunts[port] = sh.is_string() ? FpcmShunt{sh.get<std::string>(), 0.0, 0.0}
                                        : FpcmShunt{sh.value("kind", std::string("open")), sh.value("capacitance", 0.0), sh.value("resistance", 0.0)};
    const std::string input = cfg.value("input", std::string()), output = cfg.value("output", std::string());
    Prediction out;
    out.axis = axis;
    out.model = kDistributedLabModel;
    out.complex = true;
    out.solver = "coupling/DistributedNetwork: the network operator (" + s.value().identity.id + ")";
    out.axisQuantity = "frequency";
    out.axisUnit = "Hz";
    out.quantity.quantity = experiments::Quantity::Pressure;
    out.unit = "Pa";
    for (double f : axis) {
        auto sol = solveNetwork(s.value(), f, {{input, Complex(1.0, 0.0)}}, o);
        if (!sol)
            return R::failure(sol.message());
        bool found2 = false;
        for (size_t k = 0; k < sol.value().outputs.size(); ++k)
            if (sol.value().outputs[k].id == output) {
                out.values.push_back(sol.value().y[Eigen::Index(k)]);
                found2 = true;
            }
        if (!found2)
            return R::failure("the network has no output '" + output + "'");
    }
    out.details = {{"system", s.value().identity.id}, {"revision", s.value().identity.revision}, {"input", input}, {"output", output},
                   {"note", "the response to a unit volume velocity of the input"}};
    return out;
}

Result<json> calibratedDistributedRevision(const Project& project, const json& cal, const std::string& suffix, const std::string& date)
{
    using R = Result<json>;
    auto ws = distributed::workspaceOf(project);
    if (!ws)
        return R::failure(ws.message());
    const std::string id = cal.value("configuration", json::object()).value("system", std::string());
    const System* original = ws.value().system(id);
    if (!original)
        return R::failure("the project has no distributed system '" + id + "'");
    std::map<std::string, double> values;
    json fitted = json::array();
    for (const json& p : cal.value("result", json::object()).value("parameters", json::array())) {
        values[p.value("id", std::string())] = p.value("estimate", 0.0);
        fitted.push_back({{"id", p.value("id", std::string())}, {"estimate", p.value("estimate", 0.0)}, {"standardError", p.value("standardError", 0.0)}});
    }
    auto revised = withDistributedParameters(*original, values);
    if (!revised)
        return R::failure(revised.message());
    System s = revised.take();
    s.identity.id = id + "-" + suffix;
    s.identity.revision = original->identity.revision + 1;
    s.identity.parentKey = id;
    s.name = original->name + " (calibrated " + date + ")";
    s.provenance.origin = "derived";
    s.provenance.derivedFrom = {id};
    s.provenance.note = "fitted by the laboratory calibration " + cal.value("id", std::string()) + ": " + fitted.dump();
    if (ws.value().system(s.identity.id))
        return R::failure("the system '" + s.identity.id + "' exists already");
    distributed::Workspace w = ws.value();
    w.systems.push_back(s);
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    return json{{"workspace", w.toJson()}, {"system", s.identity.id}, {"from", id}, {"fitted", fitted}};
}

// --- the studio's operations ----------------------------------------------------------------------------

Result<json> distributedLaboratory(const json& r, const Project* project)
{
    using R = Result<json>;
    if (!project)
        return R::failure("the laboratory operations read the project's systems");
    auto ws = distributed::workspaceOf(*project);
    if (!ws)
        return R::failure(ws.message());
    const System* s = ws.value().system(r.value("system", std::string()));
    if (!s)
        return R::failure("the project has no distributed system '" + r.value("system", std::string()) + "'");
    auto materials = networkMaterials(*s, *project);
    if (!materials)
        return R::failure(materials.message());
    NetworkOptions network;
    network.materials = materials.value();
    const std::string analysis = r.value("analysis", std::string());
    std::vector<NodeRecord> records;
    for (const auto& j : r.value("records", json::array())) {
        auto x = NodeRecord::fromJson(j);
        if (!x)
            return R::failure(x.message());
        records.push_back(x.take());
    }
    std::optional<ClockAlignment> alignment;
    if (r.contains("alignment") && !r["alignment"].is_null()) {
        ClockAlignment a;
        a.reference = r["alignment"].value("reference", std::string());
        for (const auto& o : r["alignment"].value("offsets", json::array()))
            a.offsets.push_back({o.value("node", std::string()), o.value("record", std::string()), o.value("lag", 0.0), o.value("propagationDifference", 0.0),
                                 o.value("offset", 0.0), o.value("uncertainty", 0.0)});
        alignment = a;
    }
    auto phasors = [&](const char* key) {
        std::vector<MeasuredPhasor> v;
        for (const auto& j : r.value(key, json::array())) {
            MeasuredPhasor m;
            m.output = j.value("output", std::string());
            const auto pos = j.value("position", std::vector<double>{0.0, 0.0, 0.0});
            if (pos.size() == 3)
                m.position = Vec3(pos[0], pos[1], pos[2]);
            const auto val = j.value("value", std::vector<double>{0.0, 0.0});
            m.value = Complex(val.at(0), val.size() > 1 ? val[1] : 0.0);
            m.uncertainty = j.value("uncertainty", 0.0);
            m.label = j.value("label", std::string("imported"));
            v.push_back(m);
        }
        return v;
    };
    auto drive = driveFromJson(r.value("drive", json()));
    if (!drive)
        return R::failure(drive.message());
    const double f = r.value("frequencyHz", 1000.0);
    json out;
    if (analysis == "associate") {
        out = associateRecords(*s, records);
    } else if (analysis == "align") {
        const auto src = r.value("eventSource", std::vector<double>{0.0, 0.0, 0.0});
        auto a = alignNodeClocks(*s, records, r.value("reference", std::string()), Vec3(src.at(0), src.at(1), src.at(2)), r.value("positionUncertainty", 0.0));
        if (!a)
            return R::failure(a.message());
        out = a.value().toJson();
    } else if (analysis == "nodes") {
        auto c = compareNodeStates(*s, f, drive.value(), phasors("phasors"), network, alignment ? &*alignment : nullptr);
        if (!c)
            return R::failure(c.message());
        out = c.value();
    } else if (analysis == "field") {
        auto c = compareFieldPoints(*s, f, drive.value(), phasors("points"), network);
        if (!c)
            return R::failure(c.message());
        out = c.value();
    } else if (analysis == "channels") {
        std::vector<MessageObservation> log;
        for (const auto& j : r.value("messages", json::array()))
            log.push_back({j.value("channel", std::string()), j.value("from", std::string()), j.value("to", std::string()), j.value("sent", 0.0),
                           j.value("received", 0.0), j.value("lost", false)});
        auto c = evaluateChannels(*s, log, alignment ? &*alignment : nullptr);
        if (!c)
            return R::failure(c.message());
        out = c.value();
    } else if (analysis == "report") {
        out = distributedValidationReport(*s, r.value("analyses", json::object()));
    } else if (analysis == "synthetic") {
        auto c = distributedSyntheticCampaign(*s, r.value("spec", json::object()), network);
        if (!c)
            return R::failure(c.message());
        out = c.value();
    } else {
        return R::failure("a laboratory analysis is associate, align, nodes, field, channels, report or synthetic");
    }
    out["analysis"] = analysis;
    out["system"] = {{"id", s->identity.id}, {"revision", s->identity.revision}};
    return out;
}

}  // namespace resonant::coupling
