// RAPN-1, the reference study of physical computing (REQ-CHAT-20261128-150, RES-PHC-040..042).
#include "coupling/ComputingReferenceStudy.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingBenchmark.h"
#include "coupling/ComputingOperations.h"
#include "manipulators/Helmholtz.h"

#include <cctype>
#include <cmath>
#include <functional>
#include <algorithm>

namespace resonant::coupling {

using nlohmann::json;

namespace {

double num(const json& p, const char* name)
{
    if (!p.contains(name))
        return 0.0;
    const json& v = p[name];
    return v.is_object() ? v.value("value", 0.0) : (v.is_number() ? v.get<double>() : 0.0);
}

std::optional<double> metricOf(const json& comparison, const std::string& id)
{
    std::string key;
    bool up = false;
    for (char ch : id) {
        if (ch == '-') {
            up = true;
            continue;
        }
        key.push_back(up ? static_cast<char>(std::toupper(static_cast<unsigned char>(ch))) : ch);
        up = false;
    }
    std::function<std::optional<double>(const json&)> find = [&](const json& j) -> std::optional<double> {
        if (!j.is_object())
            return std::nullopt;
        if (j.contains(key) && j[key].is_number())
            return j[key].get<double>();
        for (const auto& [k, v] : j.items())
            if (auto r = find(v))
                return r;
        return std::nullopt;
    };
    return find(comparison);
}

}  // namespace

Result<json> runRapnStudy(const computing::PhysicalComputingDesign& source, JobContext* job)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const auto& d = normalized.value();
    if (d.devices.size() != 1 || d.devices[0].backend != "acoustic.helmholtz-network")
        return R::failure("RAPN-1 is one Helmholtz-resonator network: the design has " + std::to_string(d.devices.size()) + " device(s)");
    const auto& dev = d.devices[0];
    std::vector<std::string> configs;
    for (const auto& c : d.configurations)
        configs.push_back(c.identity.id);
    if (configs.size() < 2)
        return R::failure("RAPN-1 compares at least two configurations");
    // The operations' inputs.
    std::map<std::string, std::vector<double>> inputs = {{"a", {0.5}}, {"b", {0.5}}};
    json table = json::array();
    std::map<std::string, std::map<std::string, json>> runs;
    for (const auto& op : d.task.operations)
        for (const auto& cfg : configs) {
            OperationRequest q;
            q.operation = op.id;
            q.configuration = cfg;
            q.inputs = inputs;
            q.sampleRateHz = 16000.0;  // the linear interpolation of the sampled tones stays below 0.1 % up to 500 Hz
            q.outputChannel = op.kind == "feature-extraction" ? "" : "p2";
            q.timeDomain = op.kind == "frequency-selective-filter";
            auto r = runComputingOperation(d, q, job);
            if (!r) {
                table.push_back({{"operation", op.id}, {"configuration", cfg}, {"ran", false}, {"reason", r.message()}});
                continue;
            }
            const json& run = r.value();
            runs[op.id][cfg] = run;
            const auto value = metricOf(run.value("comparison", json::object()), op.precision.metric);
            json row = {{"operation", op.id}, {"kind", op.kind}, {"configuration", cfg}, {"ran", true}, {"key", run["configuration"]["key"]},
                        {"headline", run.value("headline", 0.0)}};
            if (value && op.precision.tolerance > 0.0) {
                row["metric"] = {{"id", op.precision.metric}, {"value", *value}, {"tolerance", op.precision.tolerance}};
                row["realizes"] = std::abs(*value) <= op.precision.tolerance;
            }
            if (run.contains("suppressionDb"))
                row["suppressionDb"] = run["suppressionDb"];
            if (op.kind == "frequency-selective-filter") {
                row["peakHz"] = run["physical"]["outputs"][0]["peakHz"];
                row["bandwidthHz"] = run["physical"]["outputs"][0]["bandwidthHz"];
            }
            if (op.kind == "feature-extraction") {
                json peaks = json::array();
                for (const auto& o : run["physical"]["outputs"])
                    peaks.push_back({{"channel", o["channel"]}, {"peaks", o["peaks"].size()}});
                row["peaks"] = peaks;
            }
            table.push_back(row);
        }
    // What changing the configuration changes, relative to the first one.
    json effect = json::array();
    const std::string base = configs.front();
    for (const auto& [op, byConfig] : runs)
        for (const auto& [cfg, run] : byConfig) {
            if (cfg == base || !byConfig.count(base))
                continue;
            const double h0 = byConfig.at(base).value("headline", 0.0), h1 = run.value("headline", 0.0);
            effect.push_back({{"operation", op}, {"from", base}, {"to", cfg}, {"headline", {h0, h1}}, {"change", h1 - h0},
                              {"relativeChange", h0 != 0.0 ? (h1 - h0) / h0 : 0.0}});
        }
    // Checks: the lumped resonance of each open resonator alone against the plane-wave stepped duct.
    json checks = json::array();
    for (const auto& n : dev.network.nodes) {
        if (n.kind != "helmholtz-resonator" || n.parameters.value("opening", std::string("outside")) != "outside")
            continue;
        manipulators::HelmholtzSpec s;
        s.cavityRadius = num(n.parameters, "cavityRadius");
        s.cavityLength = num(n.parameters, "cavityLength");
        s.neckRadius = num(n.parameters, "neckRadius");
        s.neckLength = num(n.parameters, "neckLength");
        s.flanged = n.parameters.value("flanged", true);
        s.density = 1.204;
        s.soundSpeed = 343.2;
        s.innerCorrection = false;  // the plane-wave model has no inner end correction: compare like with like
        auto lumped = manipulators::analyzeHelmholtz(s);
        auto duct = manipulators::steppedDuctResonance(s);
        if (lumped && duct)
            checks.push_back({{"check", "open resonator alone: lumped against plane-wave stepped duct"},
                              {"resonator", n.id},
                              {"lumpedHz", lumped.value().frequencyHz},
                              {"planeWaveHz", duct.value().frequencyHz},
                              {"relativeDifference", (lumped.value().frequencyHz - duct.value().frequencyHz) / duct.value().frequencyHz},
                              {"note", "two independent models of one resonator (without the inner end correction, which the plane-wave model lacks)"}});
    }
    for (const auto& [op, byConfig] : runs)
        for (const auto& [cfg, run] : byConfig) {
            if (run.contains("signalTest"))
                checks.push_back({{"check", "time integration against the phasor solution"}, {"operation", op}, {"configuration", cfg},
                                  {"value", run["signalTest"]["transientAgainstHarmonic"]}});
            if (run.contains("energy") && run["energy"].contains("balanceResidual"))
                checks.push_back({{"check", "power balance: supplied against radiated and viscous dissipation"}, {"operation", op}, {"configuration", cfg},
                                  {"value", run["energy"]["balanceResidual"]}});
        }
    // The best cancellation frequency of each configuration: where the realized weight of input 4
    // against input 1 at cavity 2 is closest to -1 (|1 + H24 / H21| smallest), found on the transfer
    // between 100 Hz and 1 kHz; the cancellation run again there on a design whose operating
    // frequency is that one (stated: the operating point is chosen from the model).
    json cancellation = json::array();
    const computing::ComputationalOperation* cancelOp = nullptr;
    for (const auto& op : d.task.operations)
        if (op.kind == "cancellation")
            cancelOp = &op;
    if (cancelOp)
        for (const auto& cfg : configs) {
            auto model = buildComputingModel(d, cfg);
            if (!model)
                continue;
            const auto& m = model.value();
            const auto in1 = std::find(m.inputs.begin(), m.inputs.end(), "m1"), in4 = std::find(m.inputs.begin(), m.inputs.end(), "m4");
            const auto out2 = std::find(m.outputs.begin(), m.outputs.end(), "p2");
            if (in1 == m.inputs.end() || in4 == m.inputs.end() || out2 == m.outputs.end())
                continue;
            std::vector<double> f;
            for (double x = 100.0; x <= 1000.0; x += 0.5)
                f.push_back(x);
            auto t = computingTransfer(m, f, job);
            if (!t)
                continue;
            const long o = out2 - m.outputs.begin(), a = in1 - m.inputs.begin(), b = in4 - m.inputs.begin();
            double best = 1e300, bestF = 0.0;
            for (size_t k = 0; k < f.size(); ++k) {
                const double v = std::abs(1.0 + t.value().H[k](o, b) / t.value().H[k](o, a));
                if (v < best) {
                    best = v;
                    bestF = f[k];
                }
            }
            computing::PhysicalComputingDesign tuned = d;
            for (auto& op : tuned.task.operations)
                if (op.id == cancelOp->id)
                    op.parameters["frequency"] = {{"value", bestF}, {"unit", "Hz"}};
            for (auto& e : tuned.encodings)
                if (e.parameters.contains("carrierFrequency"))
                    e.parameters["carrierFrequency"] = {{"value", bestF}, {"unit", "Hz"}};
            OperationRequest q;
            q.operation = cancelOp->id;
            q.configuration = cfg;
            q.inputs = inputs;
            q.outputChannel = "p2";
            q.timeDomain = false;
            auto r = runComputingOperation(tuned, q, job);
            const double designDb = runs.count(cancelOp->id) && runs[cancelOp->id].count(cfg) ? runs[cancelOp->id][cfg].value("suppressionDb", 0.0) : 0.0;
            cancellation.push_back({{"configuration", cfg},
                                    {"designFrequencyHz", num(cancelOp->parameters, "frequency")},
                                    {"designSuppressionDb", designDb},
                                    {"bestFrequencyHz", bestF},
                                    {"bestSuppressionDb", r ? r.value().value("suppressionDb", 0.0) : 20.0 * std::log10(std::max(best, 1e-300))},
                                    {"realizedWeightAtBest", r ? r.value()["weights"][1]["realized"] : json()},
                                    {"note", "the operating frequency at which this configuration's two paths to cavity 2 come closest to cancelling, found from its transfer"}});
        }
    // Measurement through the microphones.
    json measurement;
    if (!d.benchmarks.empty()) {
        BenchmarkRequest b;
        b.benchmark = d.benchmarks.front().id;
        b.inputs = inputs;
        b.sampleRateHz = 16000.0;
        auto bench = runBenchmark(d, b, job);
        measurement = bench ? bench.value() : json{{"reason", bench.message()}};
    }
    // The answers, from the numbers.
    json answers = json::array();
    for (const auto& op : d.task.operations) {
        json realizing = json::array();
        for (const auto& row : table)
            if (row.value("operation", std::string()) == op.id && row.value("realizes", false))
                realizing.push_back(row["configuration"]);
        answers.push_back({{"question", "Which configurations realize '" + op.name + "' within its stated precision?"},
                           {"answer", realizing.empty() ? json("none of them") : realizing}});
    }
    double strongest = 0.0;
    std::string strongestAt;
    for (const auto& row : table)
        if (row.contains("suppressionDb") && row["suppressionDb"].get<double>() < strongest) {
            strongest = row["suppressionDb"].get<double>();
            strongestAt = row["configuration"];
        }
    answers.push_back({{"question", "How deep is the cancellation of input 4 against input 1 in cavity 2 at the design's frequency?"},
                       {"answer", strongestAt.empty() ? json("no configuration suppresses it there") : json(std::to_string(strongest) + " dB in configuration " + strongestAt)}});
    return json{{"study", "RAPN-1"},
                {"design", d.identity.id},
                {"designKey", computing::contentKey(d)},
                {"configurations", configs},
                {"table", table},
                {"effect", effect},
                {"cancellation", cancellation},
                {"checks", checks},
                {"measurement", measurement},
                {"answers", answers},
                {"statement", "every number is computed by the lumped Helmholtz-network model and the readout model; RAPN-1 has not been built or measured"},
                {"limitations", {"lumped acoustic model (no higher cavity modes, no mutual radiation, resistances frozen in time-domain runs)",
                                 "the loudspeakers and microphones are models; the dimensions are illustrative",
                                 "no full-wave model of the network's geometry is compared here"}}};
}

}  // namespace resonant::coupling
