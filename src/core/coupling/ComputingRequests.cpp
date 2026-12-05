// Requests of physical computing as JSON (REQ-CHAT-20261128-149, RES-PHC-038, ADR-000259).
#include "coupling/ComputingRequests.h"

#include "computing/ComputingDesign.h"
#include "computing/Encoding.h"
#include "computing/References.h"
#include "coupling/ComputingAdaptive.h"
#include "coupling/ComputingBenchmark.h"
#include "coupling/ComputingExperiment.h"
#include "coupling/ComputingMaterialState.h"
#include "coupling/ComputingNonlinear.h"
#include "coupling/ComputingNonlinearResponse.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/ComputingReconfiguration.h"
#include "coupling/ComputingFullWave.h"
#include "coupling/ComputingIntegrity.h"
#include "coupling/ComputingReferenceStudy.h"
#include "coupling/ComputingTopology.h"
#include "coupling/ComputingViews.h"

#include <cmath>
#include <numbers>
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
        {"program", {"configuration", "frequency"}},
        {"transfer", {"configuration", "input", "output", "frequencies", "from", "to", "points", "backend", "cellSize"}},
        {"encode", {"encoding", "values", "excitation", "sampleRate", "duration"}},
        {"material-encoding", {"encoding", "values", "samples", "seed", "coverage"}},
        {"reference", {"operation", "inputs", "frequencies"}},
        {"decode", {"encoding", "measured", "label", "analysisStart", "delay", "noiseRms", "quantizationStep"}},
        {"nonlinear-response", {"configuration", "input", "output", "levels", "from", "to", "points", "transferFrequency", "amplitudes", "linearTolerance",
                                "noiseRms", "noiseTrials", "seed", "sensitivity", "lyapunovPeriods"}},
        {"programmability", {"device", "frequency"}},
        {"operation-profile", {"operation", "device"}},
        {"switching", {"sequence", "frequencies", "switchEnergyPerCell", "transient", "amplitude", "frequency", "input", "output", "tolerance"}},
        {"adaptive", {"configurations", "schedule", "controller", "sensing", "input", "output", "amplitude", "duration", "sampleRate", "noiseRms", "seed",
                      "window", "controlPeriod", "hysteresis", "dwell", "requireLock", "switchEnergyPerCell", "settlingTolerance"}},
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

const fpcm::Workspace& noMaterials()
{
    static const fpcm::Workspace none;
    return none;
}

json complexJson(std::complex<double> z) { return {{"re", z.real()}, {"im", z.imag()}, {"magnitude", std::abs(z)}, {"phase", std::arg(z)}}; }

json signalsJson(const computing::SampledSignals& s)
{
    json channels = json::array();
    for (const auto& c : s.channels)
        channels.push_back({{"channel", c.channel}, {"quantity", c.quantity}, {"unit", c.unit}, {"samples", c.samples}});
    return {{"sampleRateHz", s.sampleRateHz}, {"startTime", s.startTime}, {"channels", channels}};
}

std::vector<double> frequencyGrid(const json& r)
{
    std::vector<double> f = r.value("frequencies", std::vector<double>());
    if (!f.empty())
        return f;
    const double lo = r.value("from", 0.0), hi = r.value("to", 0.0);
    const int n = r.value("points", 200);
    if (lo > 0.0 && hi > lo && n >= 2)
        for (int k = 0; k < n; ++k)
            f.push_back(lo * std::pow(hi / lo, static_cast<double>(k) / (n - 1)));
    return f;
}

// The first channel a configuration uses on its device (inputs or outputs).
std::string firstChannel(const computing::PhysicalComputingDesign& d, const std::string& configuration, bool input)
{
    const computing::Configuration* c = d.configuration(configuration);
    const computing::PhysicalComputingDevice* dev = c ? d.device(c->device) : nullptr;
    if (!dev)
        return {};
    const auto& active = input ? c->activeInputs : c->activeOutputs;
    if (!active.empty())
        return active.front();
    if (input)
        return dev->network.inputs.empty() ? std::string() : dev->network.inputs.front().id;
    return dev->network.outputs.empty() ? std::string() : dev->network.outputs.front().id;
}

bool programmedConfiguration(const computing::PhysicalComputingDesign& d, const std::string& configuration)
{
    const computing::Configuration* c = d.configuration(configuration);
    const computing::PhysicalComputingDevice* dev = c ? d.device(c->device) : nullptr;
    return dev && !dev->programmableElements.empty();
}

json settingJson(const computing::MaterialStateSetting& s)
{
    json controls = json::object();
    for (const auto& [channel, v] : s.controls)
        controls[channel] = v;
    json out = {{"region", s.region}, {"cells", s.cells}, {"controls", controls}, {"snapshot", s.snapshot}, {"materialRevision", s.materialRevision}};
    if (s.shunt)
        out["shunt"] = {{"kind", s.shunt->kind}, {"capacitance", s.shunt->capacitance}, {"resistance", s.shunt->resistance}};
    return out;
}

// The material programming of a configuration (RES-PHC-074): every stage, the operating limits and the
// electrical control of each setting.
Result<json> programRequest(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* materials, const json& r)
{
    using R = Result<json>;
    const std::string id = r.value("configuration", std::string());
    if (computing::hasMaterialConfiguration(design) && !materials)
        return R::failure("the design's material configuration is computed with the project's field-programmable materials");
    const fpcm::Workspace& w = materials ? *materials : noMaterials();
    auto programmed = programConfiguration(design, w, id, r.value("frequency", 0.0));
    if (!programmed)
        return R::failure(programmed.message());
    json out = programmed.value().toJson();
    out["format"] = "resonant.computing-program";
    const computing::Configuration* c = design.configuration(id);
    json settings = json::array(), control = json::array();
    for (const auto& s : c->materialStates) {
        settings.push_back(settingJson(s));
        json entry = {{"region", s.region}, {"cells", s.cells}};
        if (s.shunt) {
            entry["control"] = "shunt (" + s.shunt->kind + ") across the cells' electrodes";
            entry["field"] = "none applied: a passive shunt sets the electrical boundary condition of the electrodes, it drives no field";
        } else if (!s.snapshot.empty()) {
            entry["control"] = "the commanded snapshot " + s.snapshot;
        }
        if (!s.controls.empty()) {
            // No implemented mechanism programs an element's parameter by a voltage (RES-PHC-068): a valid
            // design has no such setting. Were one present, its field would be the field-programmable
            // materials' (solveControlField, RES-FPCM-010), not computed here.
            entry["control"] = "channel voltages";
            entry["voltages"] = settingJson(s)["controls"];
            entry["field"] = "not solved here: the field of driven electrodes is the field-programmable materials' (RES-FPCM-010)";
        }
        control.push_back(entry);
    }
    out["settings"] = settings;
    out["electricalControl"] = control;
    if (materials) {
        const auto report = computing::checkMaterialReferences(design, w);
        json stale = json::array(), warnings = json::array();
        for (const auto& i : report.stale)
            stale.push_back({{"path", i.path}, {"message", i.message}});
        for (const auto& i : report.warnings)
            warnings.push_back({{"path", i.path}, {"message", i.message}});
        out["limits"] = {{"stale", stale}, {"outsideValidated", warnings}};
    }
    if (programmed.value().elements.empty())
        out["fixed"] = "the device has no programmable element: its parameters are its network's";
    // The last stage: the network the material state resolves, and how every stage is obtained (RES-PHC-083).
    auto network = networkResponseStage(design, materials, id, r.value("frequency", 0.0));
    out["network"] = network ? network.value() : json{{"stage", "network response"}, {"calculated", false}, {"reason", network.message()}};
    out["mapping"] = json::array(
        {{{"stage", "control input"}, {"calculated", true}, {"how", "the configuration's settings: the shunt across the cells' electrodes, channel values, a snapshot"}},
         {{"stage", "material state"}, {"calculated", true}, {"how", "each cell's state from the setting that covers it (coupling/ComputingMaterialState)"}},
         {{"stage", "constitutive response"},
          {"calculated", true},
          {"how", "the mechanism's law at a material point (coupling/FpcmMechanisms)"},
          {"approximation", "a material point per cell; uniform field between full face electrodes"}},
         {{"stage", "element parameter"},
          {"calculated", true},
          {"how", "the axial strips k = sum Y_eff w t / L (coupling/ComputingProgrammable)"},
          {"approximation", "quasi-static strips, refused above half their first longitudinal resonance"}},
         {{"stage", "network response"},
          {"calculated", network ? network.value().value("calculated", false) : false},
          {"how", "the backend's model of the resolved network: its modes and largest responses (coupling/ComputingReconfiguration)"},
          {"approximation", "the device's lumped model (reduced-order)"}}});
    computing::ComputationRecord rec;
    rec.computation = computing::ComputationClass::ReducedOrder;
    rec.label = computing::DataLabel::Simulated;
    rec.producedBy = "coupling/ComputingProgrammable (coupling/FpcmMechanisms at material points, axial strips)";
    rec.producedByVersion = "1";
    rec.configurationKey = programmed.value().configurationKey;
    rec.assumptions = {"each cell at a material point with its region's thickness and its electrode area", "axial strips: k = Y_eff w t / L, quasi-static"};
    rec.omittedEffects = {"the strips' own mass and longitudinal dynamics (reported)", "end fixtures and bonding layers",
                          "fringing between cells (the solved control field shows it where channels drive electrodes)"};
    out["record"] = computing::toJson(rec);
    return out;
}

Result<json> transferRequest(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* materials, const json& r, JobContext* job)
{
    using R = Result<json>;
    const std::string id = r.value("configuration", std::string());
    const std::vector<double> freqs = frequencyGrid(r);
    if (freqs.empty())
        return R::failure("a transfer request gives its frequencies, or from, to and points");
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return R::failure(normalized.message());
    const std::string input = r.value("input", firstChannel(normalized.value(), id, true));
    const std::string output = r.value("output", firstChannel(normalized.value(), id, false));
    ModelOptions options;
    options.backend = r.value("backend", std::string());
    options.fdtdCellSize = r.value("cellSize", 0.0);
    json out;
    if (programmedConfiguration(normalized.value(), id)) {
        if (!materials)
            return R::failure("the configuration " + id + " is programmed: its transfer is computed through the project's field-programmable materials");
        auto t = programmedTransfer(design, *materials, id, input, output, freqs, options, job);
        if (!t)
            return R::failure(t.message());
        out = computing::toJson(t.value());
        auto pc = programConfiguration(design, *materials, id, freqs.front());
        if (pc)
            out["materialState"] = {{"configuration", id}, {"configurationKey", pc.value().configurationKey}, {"programmed", pc.value().toJson()}};
    } else {
        auto model = buildComputingModel(normalized.value(), id, options);
        if (!model)
            return R::failure(model.message());
        const ComputingModel& m = model.value();
        const auto in = std::find(m.inputs.begin(), m.inputs.end(), input);
        const auto ou = std::find(m.outputs.begin(), m.outputs.end(), output);
        if (in == m.inputs.end() || ou == m.outputs.end())
            return R::failure("the configuration " + id + " does not use the channels '" + input + "' and '" + output + "'");
        auto tr = computingTransfer(m, freqs, job);
        if (!tr)
            return R::failure(tr.message());
        computing::TransferRelationship t;
        t.device = m.device;
        t.configuration = m.configuration;
        t.configurationKey = m.configurationKey;
        t.input = input;
        t.output = output;
        t.unit = m.outputUnits[static_cast<size_t>(ou - m.outputs.begin())] + " per " + m.inputUnits[static_cast<size_t>(in - m.inputs.begin())];
        t.frequenciesHz = freqs;
        for (size_t k = 0; k < freqs.size(); ++k)
            t.values.push_back(tr.value().H[k](ou - m.outputs.begin(), in - m.inputs.begin()));
        t.record = tr.value().record;
        if (Status s = computing::validate(t); !s)
            return R::failure(s.message());
        out = computing::toJson(t);
        out["materialState"] = {{"configuration", id}, {"fixed", "the device has no programmable element"}};
    }
    out["format"] = "resonant.transfer-relationship";
    return out;
}

Result<json> encodeRequest(const computing::PhysicalComputingDesign& design, const json& r)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& d = normalized.value();
    const double fs = r.value("sampleRate", 8000.0), duration = r.value("duration", 0.0);
    if (r.contains("excitation")) {
        if (r.contains("encoding"))
            return R::failure("an encode request names an encoding with its values, or an excitation");
        const std::string id = r.value("excitation", std::string());
        auto signals = excitationSignals(d, id, fs, duration > 0.0 ? duration : 0.1);
        if (!signals)
            return R::failure(signals.message());
        std::string kind;
        for (const auto& e : d.excitations)
            if (e.id == id)
                kind = e.kind;
        return json{{"format", "resonant.computing-encoding"}, {"excitation", id}, {"kind", kind}, {"waveforms", signalsJson(signals.value())},
                    {"label", "synthetic"},
                    {"note", "the excitation's formula sampled: a drive, not a measurement"}};
    }
    const std::string id = r.value("encoding", std::string());
    const computing::InformationEncoding* enc = nullptr;
    for (const auto& e : d.encodings)
        if (e.id == id)
            enc = &e;
    if (!enc)
        return R::failure("the design has no encoding '" + id + "'");
    if (enc->kind == "material-state")
        return R::failure("a material-state encoding carries its value in a material state, not a waveform: its round trip is the material-encoding request");
    auto e = computing::encode(d, *enc, r.value("values", std::vector<double>()), {fs, duration});
    if (!e)
        return R::failure(e.message());
    const computing::EncodedInput& x = e.value();
    json harmonic = json::object();
    if (x.steady) {
        json ch = json::array();
        for (const auto& c : x.harmonic.channels)
            ch.push_back({{"channel", c.channel}, {"amplitude", complexJson(c.amplitude)}});
        harmonic = {{"frequencyHz", x.harmonic.frequencyHz}, {"channels", ch}};
    }
    return json{{"format", "resonant.computing-encoding"}, {"encoding", x.encoding}, {"kind", x.kind}, {"values", x.values},
                {"waveforms", signalsJson(x.waveforms)}, {"steady", x.steady}, {"harmonic", harmonic}, {"symbolDuration", x.symbolDuration},
                {"notes", x.notes}, {"label", "synthetic"},
                {"note", "the encoding's transformation of the values: the drive the channels receive, not a measurement"}};
}

Result<json> referenceRequest(const computing::PhysicalComputingDesign& design, const json& r)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& d = normalized.value();
    const std::string id = r.value("operation", std::string());
    const computing::ComputationalOperation* op = d.operation(id);
    if (!op)
        return R::failure("the task has no operation '" + id + "'");
    const json& p = op->parameters;
    auto num = [&](const char* k, double fallback) {
        if (!p.contains(k))
            return fallback;
        const json& v = p[k].is_object() && p[k].contains("value") ? p[k]["value"] : p[k];
        return v.is_number() ? v.get<double>() : fallback;
    };
    auto list = [&](const char* k) {
        std::vector<double> out;
        if (!p.contains(k))
            return out;
        const json& v = p[k].is_object() && p[k].contains("value") ? p[k]["value"] : p[k];
        if (v.is_array())
            for (const json& x : v)
                out.push_back(x.get<double>());
        return out;
    };
    computing::ComputationRecord rec;
    rec.computation = computing::ComputationClass::Digital;
    rec.label = computing::DataLabel::Reference;
    rec.producedByVersion = computing::kReferencesVersion;
    rec.assumptions = {"double-precision arithmetic on the operation's own parameters and the given inputs; it performs no physical computation"};
    json out = {{"format", "resonant.computing-reference"}, {"operation", {{"id", op->id}, {"kind", op->kind}, {"parameters", op->parameters}}}};
    const std::string& k = op->kind;
    if (k == "weighted-combination" || k == "interference-combination" || k == "cancellation") {
        std::vector<std::complex<double>> weights;
        if (k == "cancellation")
            weights = {1.0, -1.0};
        else if (k == "interference-combination")
            weights.assign(op->inputs.size(), 1.0);
        else {
            const auto re = list("weights"), wr = list("weightsReal"), wi = list("weightsImaginary");
            if (re.empty() && wr.empty())
                return R::failure("a weighted combination states its weights");
            for (size_t i = 0; i < op->inputs.size(); ++i)
                weights.push_back(!re.empty() ? std::complex<double>(i < re.size() ? re[i] : 0.0, 0.0)
                                              : std::complex<double>(i < wr.size() ? wr[i] : 0.0, i < wi.size() ? wi[i] : 0.0));
        }
        std::vector<std::complex<double>> values;
        const json inputs = r.value("inputs", json::object());
        for (const auto& rep : op->inputs) {
            if (!inputs.contains(rep))
                return R::failure("the request gives no value of the input '" + rep + "'");
            const json& v = inputs[rep];
            values.push_back(v.is_array() ? (v.empty() ? 0.0 : v[0].get<double>()) : v.get<double>());
        }
        const auto ref = computing::weightedSum(weights, values);
        json w = json::array();
        for (const auto& x : weights)
            w.push_back(complexJson(x));
        out["reference"] = {{"value", complexJson(ref)}, {"weights", w}, {"inputs", inputs}, {"relation", "sum w_i v_i"}};
        rec.producedBy = "computing::References (weightedSum)";
    } else if (k == "frequency-selective-filter" || k == "band-separation") {
        std::vector<double> centres = k == "band-separation" ? list("bandCenters") : std::vector<double>{num("centerFrequency", 0.0)};
        const double b = num("bandwidth", 0.0);
        if (centres.empty() || !(centres.front() > 0.0) || !(b > 0.0))
            return R::failure("the operation states its centre frequency (or band centres) and bandwidth");
        std::vector<double> f = r.value("frequencies", std::vector<double>());
        if (f.empty()) {
            const double lo = *std::min_element(centres.begin(), centres.end()) / 4.0, hi = *std::max_element(centres.begin(), centres.end()) * 4.0;
            for (int i = 0; i < 301; ++i)
                f.push_back(lo * std::pow(hi / lo, i / 300.0));
        }
        json bands = json::array();
        for (double f0 : centres) {
            json samples = json::array();
            for (double x : f) {
                const auto h = computing::secondOrderBandPass(x, f0, b);
                samples.push_back({x, h.real(), h.imag()});
            }
            bands.push_back({{"centerHz", f0}, {"bandwidthHz", b}, {"transfer", samples}});
        }
        out["reference"] = {{"kind", "second-order band-pass"}, {"bands", bands},
                            {"relation", "H(f) = j f B / (f0^2 - f^2 + j f B)"}};
        if (k == "band-separation")
            out["reference"]["separation"] = "ideal band separation: each output passes its own band (the identity matrix)";
        rec.producedBy = "computing::References (secondOrderBandPass)";
    } else if (k == "phase-shift") {
        out["reference"] = {{"phase", num("phase", 0.0)}, {"frequencyHz", num("frequency", 0.0)}};
        rec.producedBy = "computing::References (phase shift)";
    } else if (k == "delay") {
        out["reference"] = {{"delay", num("delay", 0.0)}};
        rec.producedBy = "computing::References (delay)";
    } else {
        return R::failure("the reference of " + k + " is computed from the network's own response (its realized matrix, impulse response or measured "
                          "outputs): run the operation, whose result carries it");
    }
    out["record"] = computing::toJson(rec);
    out["note"] = "a conventional digital computation of what the operation should give: labelled reference, never a physical result";
    return out;
}

Result<json> decodeRequest(const computing::PhysicalComputingDesign& design, const json& r)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& d = normalized.value();
    const auto label = computing::dataLabelFromString(r.value("label", std::string()));
    if (!label)
        return R::failure("a decode request states the label of its samples (synthetic, simulated, imported-experimental, live-experimental, ...)");
    const std::string id = r.value("encoding", std::string());
    const computing::InformationEncoding* enc = nullptr;
    for (const auto& e : d.encodings)
        if (e.id == id)
            enc = &e;
    if (!enc)
        return R::failure("the design has no encoding '" + id + "'");
    const json measured = r.value("measured", json::object());
    computing::SampledSignals s;
    s.sampleRateHz = measured.value("sampleRate", 0.0);
    s.startTime = measured.value("startTime", 0.0);
    if (!(s.sampleRateHz > 0.0) || !measured.contains("channels") || !measured["channels"].is_object())
        return R::failure("the measured samples are {\"sampleRate\", \"channels\": {\"<channel>\": [samples]}}");
    const json channels = measured["channels"];  // named: items() of a temporary would dangle
    for (const auto& [ch, v] : channels.items())
        s.channels.push_back({ch, "", "", v.get<std::vector<double>>()});
    computing::DecodeOptions o;
    o.analysisStart = r.value("analysisStart", 0.0);
    o.delay = r.value("delay", 0.0);
    o.noiseRms = r.value("noiseRms", 0.0);
    o.quantizationStep = r.value("quantizationStep", 0.0);
    auto decoded = computing::decode(d, *enc, s, o);
    if (!decoded)
        return R::failure(decoded.message());
    const computing::DecodedOutput& x = decoded.value();
    json amplitudes = json::array();
    for (const auto& a : x.measuredAmplitudes)
        amplitudes.push_back(complexJson(a));
    return json{{"format", "resonant.computing-decoded"}, {"encoding", x.encoding}, {"kind", x.kind}, {"values", x.values},
                {"standardUncertainty", x.standardUncertainty}, {"margins", x.margins}, {"errorProbability", x.errorProbability},
                {"measuredAmplitudes", amplitudes}, {"notes", x.notes}, {"label", std::string(computing::toString(*label))},
                {"decoding", "the encoding's decoder: digital processing of the samples; the decoded values keep the samples' label"}};
}

// A request of a kind that runs on a network (compare, topology, transition, field, characterize,
// full-wave) on a programmed design: the network its materials resolve, with their states reported.
struct Resolved {
    computing::PhysicalComputingDesign design;
    json materials = json::object(), unresolved = json::object();
    bool programmed = false;
};
Result<Resolved> resolveFor(const computing::PhysicalComputingDesign& design, const fpcm::Workspace* materials, const std::vector<std::string>& configurations)
{
    using R = Result<Resolved>;
    Resolved out;
    out.design = design;
    if (!computing::hasMaterialConfiguration(design))
        return out;
    if (!materials)
        return R::failure("the design has a material configuration: it runs with the project's field-programmable materials");
    auto resolved = resolveMaterialConfiguration(design, *materials, 0.0);
    if (!resolved)
        return R::failure(resolved.message());
    for (const auto& c : configurations)
        if (resolved.value().unresolved.contains(c))
            return R::failure("the configuration " + c + " has no frequency-independent network (" + resolved.value().unresolved[c].get<std::string>() +
                              "): its transfer relationship is computed instead");
    out.design = resolved.value().design;
    out.materials = resolved.value().materials;
    out.unresolved = resolved.value().unresolved;
    out.programmed = true;
    return out;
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
        {"study", "a reference study of the design (rapn-1, or papn-1 for a programmed network): its operations on its configurations, checks, measurement, answers"},
        {"full-wave", "a Helmholtz network's own geometry in the acoustic FDTD solver, driven above a mouth: the cavity pressures against the "
                      "lumped network, the modes, the staircase, and frames of the field on two planes"},
        {"program", "the material programming of a configuration stage by stage - electrical control, material state, constitutive response, "
                    "element parameter - with its operating limits"},
        {"transfer", "the transfer relationship H(omega; q, c) of a configuration from one input to one output, computed by its model (through its "
                     "material state when it is programmed)"},
        {"encode", "the waveforms an encoding makes of values on its channels, or an excitation's signals: amplitude, phase, frequency, timing"},
        {"material-encoding", "the round trip of values carried by a material state: mapped and quantized control, actual state, property, decoded "
                              "value, its error and uncertainty, and the encoding's resolution"},
        {"reference", "the conventional digital reference of an operation from its own parameters (digital, labelled reference); refused where the "
                      "reference is the network's own response"},
        {"decode", "recorded samples decoded by an encoding's decoder, with their uncertainty; the samples' data label is stated and carried"},
        {"nonlinear-response", "a nonlinear configuration as a processing system: frequency sweeps up and down with jumps and hysteresis (the harmonic "
                               "balance of a Duffing resonator as reference), the nonlinear transfer and its linear operating range, coupled modes, "
                               "initial-condition dependence, noise, sensitivity, deterministic or chaotic, and the register of nonlinear operations"},
        {"programmability", "what a device's field-programmable materials can change - stiffness, effective coupling, damping, resonances, wave "
                            "impedance, coupling paths, boundary conditions - computed with their ranges, and what they cannot (anisotropy, orientation)"},
        {"operation-profile", "an operation on a device: task, mechanism, material family, structure, encodings, controls, operating range, measurement, "
                              "decoder, reference, fidelity, limitations; what each configuration performs (calculated) and the feasibility before optimization"},
        {"switching", "a sequence of configurations programmed step by step: keys and responses checked for reproducibility, each switch's cells, "
                      "control energy and transient"},
        {"adaptive", "an adaptive run in time: a sensor, the resonance tracker and a controller selecting among material states as the drive "
                     "changes - lock, settling, switching overhead, stability; labelled hybrid with a controller"}};
    for (const auto& [k, f] : fields())
        kinds.push_back({{"kind", k}, {"fields", std::vector<std::string>(f.begin(), f.end())}, {"meaning", meaning.at(k)}});
    return {{"requests", kinds}, {"resultFormat", kComputingResultFormat}};
}

Result<json> runComputingRequest(const computing::PhysicalComputingDesign& design, const json& r, JobContext* job, const fpcm::Workspace* materials)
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
    Resolved resolved;               // a programmed design resolved through its materials (kinds that run on a network)
    std::vector<std::string> involved;
    try {
        if (kind == "operation") {
            out = materials && computing::hasMaterialConfiguration(design) ? runProgrammedOperation(design, *materials, operationOf(r), job)
                                                                           : runComputingOperation(design, operationOf(r), job);
        } else if (kind == "benchmark") {
            BenchmarkRequest q;
            q.benchmark = r.value("benchmark", std::string());
            q.inputs = inputsOf(r);
            q.sampleRateHz = r.value("sampleRate", 8000.0);
            q.monteCarloSamples = r.value("monteCarloSamples", 0);
            q.targetErrorProbability = r.value("targetErrorProbability", 1e-3);
            q.integrity = r.value("integrity", false);
            out = materials && computing::hasMaterialConfiguration(design) ? runBenchmark(design, *materials, q, job) : runBenchmark(design, q, job);
        } else if (kind == "integrity") {
            IntegrityOptions o;
            o.frequencyHz = r.value("frequency", 0.0);
            o.frequenciesHz = r.value("frequencies", std::vector<double>());
            o.sampleRateHz = r.value("sampleRate", 0.0);
            o.settlingTolerance = r.value("settlingTolerance", o.settlingTolerance);
            o.maximumDuration = r.value("maximumDuration", o.maximumDuration);
            o.model.backend = r.value("backend", std::string());
            o.model.fdtdCellSize = r.value("cellSize", 0.0);
            out = checkNumericalIntegrity(design, r.value("configuration", std::string()), o, materials, job);
        } else if (kind == "compare") {
            OperationRequest q = operationOf(r);
            q.timeDomain = false;
            const auto configurations = r.value("configurations", std::vector<std::string>());
            auto on = resolveFor(design, materials, configurations);
            if (!on)
                return R::failure(on.message());
            resolved = on.take();
            involved = configurations;
            out = compareConfigurations(resolved.design, q, configurations, job);
        } else if (kind == "topology") {
            auto on = resolveFor(design, materials, {r.value("configuration", std::string())});
            if (!on)
                return R::failure(on.message());
            resolved = on.take();
            involved = {r.value("configuration", std::string())};
            out = computingTopology(resolved.design, r.value("configuration", std::string()));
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
            auto on = resolveFor(design, materials, {r.value("from", std::string()), r.value("to", std::string())});
            if (!on)
                return R::failure(on.message());
            resolved = on.take();
            involved = {r.value("from", std::string()), r.value("to", std::string())};
            out = simulateTransition(resolved.design, r.value("from", std::string()), r.value("to", std::string()), o, job);
        } else if (kind == "characterize") {
            NonlinearCharacterizationOptions o;
            o.noiseRms = r.value("noiseRms", 0.0);
            o.noiseTrials = r.value("noiseTrials", 40);
            o.basinGrid = r.value("basinGrid", 9);
            o.driveAmplitude = r.value("driveAmplitude", 0.0);
            o.driveFrequencyHz = r.value("driveFrequency", 0.0);
            o.lyapunovPeriods = r.value("lyapunovPeriods", 300.0);
            o.seed = r.value("seed", 1);
            auto on = resolveFor(design, materials, {r.value("configuration", std::string())});
            if (!on)
                return R::failure(on.message());
            resolved = on.take();
            involved = {r.value("configuration", std::string())};
            out = characterizeNonlinear(resolved.design, r.value("configuration", std::string()), o, job);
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
            auto on = resolveFor(design, materials, {o.configuration});
            if (!on)
                return R::failure(on.message());
            resolved = on.take();
            involved = {o.configuration};
            out = runHelmholtzFullWave(resolved.design, o, job);
        } else if (kind == "study") {
            const std::string study = r.value("study", std::string());
            if (study == "rapn-1")
                out = runRapnStudy(design, job);
            else if (study == "papn-1")
                out = runPapnStudy(design, materials, job);
            else
                return R::failure("the reference studies are 'rapn-1' and 'papn-1'");
        } else if (kind == "program") {
            out = programRequest(design, materials, r);
        } else if (kind == "transfer") {
            out = transferRequest(design, materials, r, job);
        } else if (kind == "encode") {
            out = encodeRequest(design, r);
        } else if (kind == "material-encoding") {
            if (!materials)
                return R::failure("a material-state encoding is computed with the project's field-programmable materials");
            MaterialRoundTripOptions o;
            o.samples = r.value("samples", o.samples);
            o.seed = r.value("seed", o.seed);
            o.coverage = r.value("coverage", o.coverage);
            out = materialStateRoundTrip(design, *materials, r.value("encoding", std::string()), r.value("values", std::vector<double>()), o);
        } else if (kind == "reference") {
            out = referenceRequest(design, r);
        } else if (kind == "decode") {
            out = decodeRequest(design, r);
        } else if (kind == "nonlinear-response") {
            NonlinearResponseOptions o;
            o.input = r.value("input", std::string());
            o.output = r.value("output", std::string());
            o.levels = r.value("levels", std::vector<double>());
            o.fromHz = r.value("from", 0.0);
            o.toHz = r.value("to", 0.0);
            o.points = r.value("points", o.points);
            o.transferFrequencyHz = r.value("transferFrequency", 0.0);
            o.amplitudes = r.value("amplitudes", std::vector<double>());
            o.linearTolerance = r.value("linearTolerance", o.linearTolerance);
            o.noiseRms = r.value("noiseRms", 0.0);
            o.noiseTrials = r.value("noiseTrials", o.noiseTrials);
            o.seed = r.value("seed", static_cast<std::uint64_t>(1));
            o.sensitivity = r.value("sensitivity", true);
            o.lyapunovPeriods = r.value("lyapunovPeriods", o.lyapunovPeriods);
            auto on = resolveFor(design, materials, {r.value("configuration", std::string())});
            if (!on)
                return R::failure(on.message());
            resolved = on.take();
            involved = {r.value("configuration", std::string())};
            out = nonlinearResponse(resolved.design, r.value("configuration", std::string()), o, job);
        } else if (kind == "programmability") {
            const std::string device = r.value("device", std::string());
            const computing::PhysicalComputingDevice* dev = design.device(device);
            if (dev && !dev->programmableElements.empty() && !materials)
                return R::failure("the device is programmed: what its materials can change is computed with the project's field-programmable materials");
            out = programmableChanges(design, materials ? *materials : noMaterials(), device, r.value("frequency", 0.0));
        } else if (kind == "operation-profile") {
            out = operationProfile(design, materials, r.value("operation", std::string()), r.value("device", std::string()), job);
        } else if (kind == "switching") {
            SwitchingOptions o;
            o.frequenciesHz = r.value("frequencies", std::vector<double>());
            o.switchEnergyPerCell = r.value("switchEnergyPerCell", 0.0);
            o.transient = r.value("transient", true);
            o.amplitude = r.value("amplitude", 1.0);
            o.frequencyHz = r.value("frequency", 0.0);
            o.input = r.value("input", std::string());
            o.output = r.value("output", std::string());
            o.tolerance = r.value("tolerance", o.tolerance);
            out = switchConfigurations(design, materials, r.value("sequence", std::vector<std::string>()), o, job);
        } else if (kind == "adaptive") {
            AdaptiveComputingOptions o;
            o.configurations = r.value("configurations", std::vector<std::string>());
            if (r.contains("schedule") && r["schedule"].is_array())
                for (const json& p : r["schedule"]) {
                    if (!p.is_array() || p.size() != 2)
                        return R::failure("the schedule is a list of [time, frequency] pairs");
                    o.schedule.push_back({p[0].get<double>(), p[1].get<double>()});
                }
            o.controller = r.value("controller", o.controller);
            o.sensing = r.value("sensing", o.sensing);
            o.input = r.value("input", std::string());
            o.output = r.value("output", std::string());
            o.amplitude = r.value("amplitude", o.amplitude);
            o.duration = r.value("duration", 0.0);
            o.sampleRateHz = r.value("sampleRate", 0.0);
            o.noiseRms = r.value("noiseRms", 0.0);
            o.seed = r.value("seed", static_cast<std::uint64_t>(1));
            o.windowSeconds = r.value("window", 0.0);
            o.controlPeriod = r.value("controlPeriod", 0.0);
            o.hysteresisHz = r.value("hysteresis", 0.0);
            o.dwell = r.value("dwell", 0.0);
            o.requireLock = r.value("requireLock", true);
            o.switchEnergyPerCell = r.value("switchEnergyPerCell", 0.0);
            o.settlingTolerance = r.value("settlingTolerance", o.settlingTolerance);
            out = runAdaptiveComputing(design, materials, o, job);
        } else {
            std::map<std::string, std::complex<double>> in;
            if (r.contains("inputs") && r["inputs"].is_object())
                for (const auto& [k, v] : r["inputs"].items())
                    in[k] = v.is_array() && v.size() == 2 ? std::complex<double>(v[0].get<double>(), v[1].get<double>()) : std::complex<double>(v.get<double>(), 0.0);
            FieldPlane plane;
            plane.samplesU = plane.samplesV = r.value("samples", 81);
            plane.margin = r.value("margin", 0.3);
            auto on = resolveFor(design, materials, {r.value("configuration", std::string())});
            if (!on)
                return R::failure(on.message());
            resolved = on.take();
            involved = {r.value("configuration", std::string())};
            out = interferenceField(resolved.design, r.value("configuration", std::string()), r.value("frequency", 0.0), in, plane);
        }
    } catch (const json::exception& e) {
        return R::failure("the " + kind + " request is malformed: " + e.what());
    }
    if (!out)
        return out;
    json result = out.take();
    if (resolved.programmed && result.is_object()) {
        // The material state of every configuration the result rests on (RES-PHC-073).
        json states = json::object();
        for (const auto& c : involved)
            if (resolved.materials.contains(c))
                states[c] = resolved.materials[c];
        result["materialStates"] = states;
    }
    return json{{"format", kComputingResultFormat}, {"kind", kind}, {"request", r}, {"designKey", computing::contentKey(design)}, {"result", result}};
}

}  // namespace resonant::coupling
