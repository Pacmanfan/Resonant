// Requests of physical computing as JSON (REQ-CHAT-20261128-149, RES-PHC-038, ADR-000259).
#include "coupling/ComputingRequests.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingBenchmark.h"
#include "coupling/ComputingNonlinear.h"
#include "coupling/ComputingFullWave.h"
#include "coupling/ComputingIntegrity.h"
#include "coupling/ComputingReferenceStudy.h"
#include "coupling/ComputingTopology.h"
#include "coupling/ComputingViews.h"

#include <set>

namespace resonant::coupling {

using nlohmann::json;

namespace {

const std::map<std::string, std::set<std::string>>& fields()
{
    static const std::map<std::string, std::set<std::string>> f = {
        {"operation", {"operation", "configuration", "inputs", "frequencies", "sampleRate", "duration", "output", "sensitivity", "backend", "cellSize"}},
        {"benchmark", {"benchmark", "inputs", "sampleRate", "monteCarloSamples", "targetErrorProbability", "integrity"}},
        {"integrity", {"configuration", "frequency", "frequencies", "sampleRate", "settlingTolerance", "maximumDuration", "backend", "cellSize"}},
        {"compare", {"operation", "configurations", "inputs", "frequencies", "output", "sampleRate"}},
        {"topology", {"configuration"}},
        {"transition", {"from", "to", "rateLimit", "timeConstant", "holdingPower", "powerPerUnitRate", "idealized", "channel", "amplitude", "frequency",
                        "tolerance", "output", "before", "after"}},
        {"characterize", {"configuration", "noiseRms", "noiseTrials", "basinGrid", "driveAmplitude", "driveFrequency", "lyapunovPeriods", "seed"}},
        {"field", {"configuration", "frequency", "inputs", "samples", "margin"}},
        {"study", {"study"}},
        {"full-wave", {"configuration", "drive", "cellSize", "duration", "sourceHeight", "waveform", "frequency", "cycles", "backend", "frames",
                       "frameStride", "viscous", "recorded", "useRecorded"}},
    };
    return f;
}

std::map<std::string, std::vector<double>> inputsOf(const json& r)
{
    std::map<std::string, std::vector<double>> out;
    if (r.contains("inputs") && r["inputs"].is_object())
        for (const auto& [k, v] : r["inputs"].items())
            out[k] = v.is_array() ? v.get<std::vector<double>>() : std::vector<double>{v.get<double>()};
    return out;
}

OperationRequest operationOf(const json& r)
{
    OperationRequest q;
    q.operation = r.value("operation", std::string());
    q.configuration = r.value("configuration", std::string());
    q.inputs = inputsOf(r);
    q.frequenciesHz = r.value("frequencies", std::vector<double>());
    q.sampleRateHz = r.value("sampleRate", 8000.0);
    q.duration = r.value("duration", 0.0);
    q.outputChannel = r.value("output", std::string());
    q.sensitivity = r.value("sensitivity", false);
    q.model.backend = r.value("backend", std::string());
    q.model.fdtdCellSize = r.value("cellSize", 0.0);
    return q;
}

}  // namespace

json computingRequestCatalog()
{
    json kinds = json::array();
    const std::map<std::string, std::string> meaning = {
        {"operation", "runs one operation of the task on one configuration end to end (encode, backend, read, decode, reference, compare)"},
        {"benchmark", "runs a benchmark of the design: references with their provenance, accuracy, noise, robustness, capacity, cost inside the system "
                      "boundary (a digital system compared only inside an equivalent boundary); with integrity, each configuration's numerical integrity"},
        {"integrity", "the numerical integrity of a configuration's model: convergence, time step, frequency resolution, boundary, mesh, dispersion, "
                      "energy conservation, phase accuracy, coupling stability, settling, sampling, material state; and the claims its record permits"},
        {"compare", "runs one operation on several configurations of one structure"},
        {"topology", "the physical graph of a configuration with the model's coupling coefficients and effective transfer"},
        {"transition", "a change between two configurations by an actuator under the operating drive: ledger, settling, cost"},
        {"characterize", "the states, loop, threshold, noise tolerance, basins and chaos of a nonlinear configuration"},
        {"field", "the pressure field of a free-field configuration on a plane, as a visualization dataset"},
        {"study", "a reference study of the design (rapn-1): its operations on its configurations, checks, measurement, answers"},
        {"full-wave", "a Helmholtz network's own geometry in the acoustic FDTD solver, driven above a mouth: the cavity pressures against the "
                      "lumped network, the modes, the staircase, and frames of the field on two planes"}};
    for (const auto& [k, f] : fields())
        kinds.push_back({{"kind", k}, {"fields", std::vector<std::string>(f.begin(), f.end())}, {"meaning", meaning.at(k)}});
    return {{"requests", kinds}, {"resultFormat", kComputingResultFormat}};
}

Result<json> runComputingRequest(const computing::PhysicalComputingDesign& design, const json& r, JobContext* job)
{
    using R = Result<json>;
    if (!r.is_object() || !r.contains("kind") || !r["kind"].is_string())
        return R::failure("a request is an object with its kind");
    const std::string kind = r["kind"];
    const auto it = fields().find(kind);
    if (it == fields().end())
        return R::failure("unknown request kind '" + kind + "'");
    for (const auto& [k, ignored] : r.items())
        if (k != "kind" && k != "design" && k != "designId" && !it->second.count(k))
            return R::failure("'" + k + "' is not a field of a " + kind + " request");
    Result<json> out = R::failure("not run");
    try {
        if (kind == "operation") {
            out = runComputingOperation(design, operationOf(r), job);
        } else if (kind == "benchmark") {
            BenchmarkRequest q;
            q.benchmark = r.value("benchmark", std::string());
            q.inputs = inputsOf(r);
            q.sampleRateHz = r.value("sampleRate", 8000.0);
            q.monteCarloSamples = r.value("monteCarloSamples", 0);
            q.targetErrorProbability = r.value("targetErrorProbability", 1e-3);
            q.integrity = r.value("integrity", false);
            out = runBenchmark(design, q, job);
        } else if (kind == "integrity") {
            IntegrityOptions o;
            o.frequencyHz = r.value("frequency", 0.0);
            o.frequenciesHz = r.value("frequencies", std::vector<double>());
            o.sampleRateHz = r.value("sampleRate", 0.0);
            o.settlingTolerance = r.value("settlingTolerance", o.settlingTolerance);
            o.maximumDuration = r.value("maximumDuration", o.maximumDuration);
            o.model.backend = r.value("backend", std::string());
            o.model.fdtdCellSize = r.value("cellSize", 0.0);
            out = checkNumericalIntegrity(design, r.value("configuration", std::string()), o, nullptr, job);
        } else if (kind == "compare") {
            OperationRequest q = operationOf(r);
            q.timeDomain = false;
            out = compareConfigurations(design, q, r.value("configurations", std::vector<std::string>()), job);
        } else if (kind == "topology") {
            out = computingTopology(design, r.value("configuration", std::string()));
        } else if (kind == "transition") {
            TransitionOptions o;
            o.rateLimit = r.value("rateLimit", 0.0);
            o.timeConstant = r.value("timeConstant", 0.0);
            o.holdingPower = r.value("holdingPower", 0.0);
            o.powerPerUnitRate = r.value("powerPerUnitRate", 0.0);
            o.idealized = r.value("idealized", false);
            o.channel = r.value("channel", std::string());
            o.amplitude = r.value("amplitude", 1.0);
            o.frequencyHz = r.value("frequency", 0.0);
            o.tolerance = r.value("tolerance", 0.02);
            o.output = r.value("output", std::string());
            o.before = r.value("before", 0.0);
            o.after = r.value("after", 0.0);
            out = simulateTransition(design, r.value("from", std::string()), r.value("to", std::string()), o, job);
        } else if (kind == "characterize") {
            NonlinearCharacterizationOptions o;
            o.noiseRms = r.value("noiseRms", 0.0);
            o.noiseTrials = r.value("noiseTrials", 40);
            o.basinGrid = r.value("basinGrid", 9);
            o.driveAmplitude = r.value("driveAmplitude", 0.0);
            o.driveFrequencyHz = r.value("driveFrequency", 0.0);
            o.lyapunovPeriods = r.value("lyapunovPeriods", 300.0);
            o.seed = r.value("seed", 1);
            out = characterizeNonlinear(design, r.value("configuration", std::string()), o, job);
        } else if (kind == "full-wave") {
            FullWaveOptions o;
            o.configuration = r.value("configuration", std::string());
            o.drive = r.value("drive", std::string());
            o.cellSize = r.value("cellSize", o.cellSize);
            o.duration = r.value("duration", o.duration);
            o.sourceHeight = r.value("sourceHeight", o.sourceHeight);
            o.waveform = r.value("waveform", o.waveform);
            o.frequencyHz = r.value("frequency", o.frequencyHz);
            o.cycles = r.value("cycles", o.cycles);
            o.backend = r.value("backend", o.backend);
            o.frames = r.value("frames", o.frames);
            o.frameStride = r.value("frameStride", o.frameStride);
            o.viscousLumped = r.value("viscous", false);
            out = runHelmholtzFullWave(design, o, job);
        } else if (kind == "study") {
            if (r.value("study", std::string()) != "rapn-1")
                return R::failure("the reference study is 'rapn-1'");
            out = runRapnStudy(design, job);
        } else {
            std::map<std::string, std::complex<double>> in;
            if (r.contains("inputs") && r["inputs"].is_object())
                for (const auto& [k, v] : r["inputs"].items())
                    in[k] = v.is_array() && v.size() == 2 ? std::complex<double>(v[0].get<double>(), v[1].get<double>()) : std::complex<double>(v.get<double>(), 0.0);
            FieldPlane plane;
            plane.samplesU = plane.samplesV = r.value("samples", 81);
            plane.margin = r.value("margin", 0.3);
            out = interferenceField(design, r.value("configuration", std::string()), r.value("frequency", 0.0), in, plane);
        }
    } catch (const json::exception& e) {
        return R::failure("the " + kind + " request is malformed: " + e.what());
    }
    if (!out)
        return out;
    json result = out.take();
    return json{{"format", kComputingResultFormat}, {"kind", kind}, {"request", r}, {"designKey", computing::contentKey(design)}, {"result", result}};
}

}  // namespace resonant::coupling
