// The physical computing design as a document: strict JSON, validation against the catalog
// and against itself, content keys and revisions (REQ-CHAT-20261128-143, RES-PHC-005,
// RES-PHC-006, ADR-000259).
#include "computing/ComputingDesign.h"

#include "fpcm/FieldProgrammableMaterial.h"
#include "fpcm/Mechanisms.h"

#include "computing/ComputingCatalog.h"
#include "foundation/Dimensions.h"
#include "laboratory/Sha256.h"
#include "metastructure/Fidelity.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace resonant::computing {

using nlohmann::json;

namespace {

// --- strict reading ----------------------------------------------------------------------------

struct ReadError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

void allowOnly(const json& j, const std::string& path, std::initializer_list<const char*> keys)
{
    if (!j.is_object())
        throw ReadError(path + ": an object is expected");
    for (const auto& [key, ignored] : j.items()) {
        bool known = false;
        for (const char* k : keys)
            known = known || key == k;
        if (!known)
            throw ReadError(path + ": unknown field '" + key + "'");
    }
}

std::string str(const json& j, const char* key, const std::string& path, std::string fallback = "")
{
    if (!j.contains(key) || j[key].is_null())
        return fallback;
    if (!j[key].is_string())
        throw ReadError(path + "." + key + ": a text is expected");
    return j[key].get<std::string>();
}

int integer(const json& j, const char* key, const std::string& path, int fallback)
{
    if (!j.contains(key) || j[key].is_null())
        return fallback;
    // An integral number written as a floating-point value (a protobuf Struct carries doubles) is an integer.
    if (j[key].is_number_float() && std::floor(j[key].get<double>()) == j[key].get<double>() && std::abs(j[key].get<double>()) < 2e9)
        return static_cast<int>(j[key].get<double>());
    if (!j[key].is_number_integer())
        throw ReadError(path + "." + key + ": an integer is expected");
    return j[key].get<int>();
}

double number(const json& j, const char* key, const std::string& path, double fallback)
{
    if (!j.contains(key) || j[key].is_null())
        return fallback;
    if (!j[key].is_number())
        throw ReadError(path + "." + key + ": a number is expected");
    return j[key].get<double>();
}

bool boolean(const json& j, const char* key, const std::string& path, bool fallback)
{
    if (!j.contains(key) || j[key].is_null())
        return fallback;
    if (!j[key].is_boolean())
        throw ReadError(path + "." + key + ": true or false is expected");
    return j[key].get<bool>();
}

std::optional<double> optionalNumber(const json& j, const char* key, const std::string& path)
{
    if (!j.contains(key) || j[key].is_null())
        return std::nullopt;
    return number(j, key, path, 0.0);
}

std::vector<std::string> strings(const json& j, const char* key, const std::string& path)
{
    std::vector<std::string> out;
    if (!j.contains(key) || j[key].is_null())
        return out;
    if (!j[key].is_array())
        throw ReadError(path + "." + key + ": a list of texts is expected");
    for (const json& v : j[key]) {
        if (!v.is_string())
            throw ReadError(path + "." + key + ": a list of texts is expected");
        out.push_back(v.get<std::string>());
    }
    return out;
}

json object(const json& j, const char* key, const std::string& path)
{
    if (!j.contains(key) || j[key].is_null())
        return json::object();
    if (!j[key].is_object())
        throw ReadError(path + "." + key + ": an object is expected");
    return j[key];
}

template <typename T, typename F>
std::vector<T> listOf(const json& j, const char* key, const std::string& path, F read)
{
    std::vector<T> out;
    if (!j.contains(key) || j[key].is_null())
        return out;
    if (!j[key].is_array())
        throw ReadError(path + "." + key + ": a list is expected");
    for (size_t i = 0; i < j[key].size(); ++i)
        out.push_back(read(j[key][i], path + "." + key + "[" + std::to_string(i) + "]"));
    return out;
}

Provenance readProvenance(const json& j, const std::string& path)
{
    Provenance p;
    if (j.is_null())
        return p;
    allowOnly(j, path, {"origin", "author", "tool", "created", "derivedFrom", "note"});
    p.origin = str(j, "origin", path, "authored");
    p.author = str(j, "author", path);
    p.tool = str(j, "tool", path);
    p.created = str(j, "created", path);
    p.derivedFrom = strings(j, "derivedFrom", path);
    p.note = str(j, "note", path);
    return p;
}

Identity readIdentity(const json& j, const std::string& path)
{
    Identity id;
    id.id = str(j, "id", path);
    id.revision = integer(j, "revision", path, 1);
    id.parentKey = str(j, "parentKey", path);
    return id;
}

json provenanceJson(const Provenance& p)
{
    return {{"origin", p.origin}, {"author", p.author}, {"tool", p.tool}, {"created", p.created}, {"derivedFrom", p.derivedFrom}, {"note", p.note}};
}

InformationRepresentation readRepresentation(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "kind", "length", "unit", "minimum", "maximum", "resolution", "alphabet"});
    InformationRepresentation r;
    r.id = str(j, "id", path);
    r.name = str(j, "name", path);
    r.kind = str(j, "kind", path, "real-vector");
    r.length = integer(j, "length", path, 1);
    r.unit = str(j, "unit", path, "1");
    r.minimum = optionalNumber(j, "minimum", path);
    r.maximum = optionalNumber(j, "maximum", path);
    r.resolution = number(j, "resolution", path, 0.0);
    r.alphabet = integer(j, "alphabet", path, 0);
    return r;
}

ComputationalOperation readOperation(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "kind", "inputs", "outputs", "parameters", "precision", "references"});
    ComputationalOperation o;
    o.id = str(j, "id", path);
    o.name = str(j, "name", path);
    o.kind = str(j, "kind", path);
    o.inputs = strings(j, "inputs", path);
    o.outputs = strings(j, "outputs", path);
    o.parameters = object(j, "parameters", path);
    const json pr = object(j, "precision", path);
    allowOnly(pr, path + ".precision", {"metric", "tolerance"});
    o.precision.metric = str(pr, "metric", path + ".precision", "relative-rms");
    o.precision.tolerance = number(pr, "tolerance", path + ".precision", 0.0);
    o.references = strings(j, "references", path);
    return o;
}

OperationSequence readSequence(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "steps"});
    OperationSequence s;
    s.id = str(j, "id", path);
    s.name = str(j, "name", path);
    s.steps = listOf<SequenceStep>(j, "steps", path, [](const json& st, const std::string& p) {
        allowOnly(st, p, {"operation", "bindings"});
        SequenceStep step;
        step.operation = str(st, "operation", p);
        auto b = listOf<std::pair<std::string, std::string>>(st, "bindings", p, [](const json& bj, const std::string& bp) {
            allowOnly(bj, bp, {"input", "from"});
            return std::make_pair(str(bj, "input", bp), str(bj, "from", bp));
        });
        step.bindings = b;
        return step;
    });
    return s;
}

ComputationalNode readNode(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "kind", "domain", "parameters", "physicalRef"});
    ComputationalNode n;
    n.id = str(j, "id", path);
    n.name = str(j, "name", path);
    n.kind = str(j, "kind", path);
    n.domain = str(j, "domain", path);
    n.parameters = object(j, "parameters", path);
    n.physicalRef = str(j, "physicalRef", path);
    return n;
}

PhysicalCoupling readCoupling(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "kind", "from", "to", "parameters", "physicalRef"});
    PhysicalCoupling c;
    c.id = str(j, "id", path);
    c.name = str(j, "name", path);
    c.kind = str(j, "kind", path);
    c.from = str(j, "from", path);
    c.to = str(j, "to", path);
    c.parameters = object(j, "parameters", path);
    c.physicalRef = str(j, "physicalRef", path);
    return c;
}

template <typename Channel>
Channel readChannel(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "node", "quantity", "limits"});
    Channel c;
    c.id = str(j, "id", path);
    c.name = str(j, "name", path);
    c.node = str(j, "node", path);
    c.quantity = str(j, "quantity", path);
    c.limits = object(j, "limits", path);
    return c;
}

std::vector<int> cellList(const json& j, const char* key, const std::string& path)
{
    std::vector<int> out;
    if (!j.contains(key) || j[key].is_null())
        return out;
    if (!j[key].is_array())
        throw ReadError(path + "." + key + ": a list of cell indices is expected");
    for (const json& v : j[key]) {
        if (v.is_number_integer())
            out.push_back(v.get<int>());
        else if (v.is_number_float() && std::floor(v.get<double>()) == v.get<double>() && std::abs(v.get<double>()) < 2e9)
            out.push_back(static_cast<int>(v.get<double>()));
        else
            throw ReadError(path + "." + key + ": a list of cell indices is expected");
    }
    return out;
}

ProgrammableElement readProgrammableElement(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "target", "parameter", "region", "cells", "geometry", "geometryParameters", "materialRevision"});
    ProgrammableElement e;
    e.id = str(j, "id", path);
    e.name = str(j, "name", path);
    e.target = str(j, "target", path);
    e.parameter = str(j, "parameter", path);
    e.region = str(j, "region", path);
    e.cells = cellList(j, "cells", path);
    e.geometry = str(j, "geometry", path);
    e.geometryParameters = object(j, "geometryParameters", path);
    e.materialRevision = str(j, "materialRevision", path);
    return e;
}

MaterialStateSetting readMaterialState(const json& j, const std::string& path)
{
    allowOnly(j, path, {"region", "cells", "controls", "shunt", "snapshot", "materialRevision"});
    MaterialStateSetting s;
    s.region = str(j, "region", path);
    s.cells = cellList(j, "cells", path);
    const json controls = object(j, "controls", path);
    for (const auto& [channel, value] : controls.items()) {
        if (!value.is_number())
            throw ReadError(path + ".controls." + channel + ": a number (in the channel's input unit) is expected");
        s.controls[channel] = value.get<double>();
    }
    if (j.contains("shunt") && !j["shunt"].is_null()) {
        const json& sh = j["shunt"];
        const std::string sp = path + ".shunt";
        allowOnly(sh, sp, {"kind", "capacitance", "resistance"});
        MaterialShunt m;
        m.kind = str(sh, "kind", sp, "open");
        m.capacitance = number(sh, "capacitance", sp, 0.0);
        m.resistance = number(sh, "resistance", sp, 0.0);
        s.shunt = m;
    }
    s.snapshot = str(j, "snapshot", path);
    s.materialRevision = str(j, "materialRevision", path);
    return s;
}

PhysicalComputingDevice readDevice(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "revision", "parentKey", "name", "description", "backend", "modelFidelity", "network", "encodings", "programmableElements",
                        "limitations", "provenance"});
    PhysicalComputingDevice d;
    d.identity = readIdentity(j, path);
    d.name = str(j, "name", path);
    d.description = str(j, "description", path);
    d.backend = str(j, "backend", path);
    d.modelFidelity = str(j, "modelFidelity", path);
    const json n = object(j, "network", path);
    const std::string np = path + ".network";
    allowOnly(n, np, {"nodes", "couplings", "inputs", "outputs"});
    d.network.nodes = listOf<ComputationalNode>(n, "nodes", np, readNode);
    d.network.couplings = listOf<PhysicalCoupling>(n, "couplings", np, readCoupling);
    d.network.inputs = listOf<InputChannel>(n, "inputs", np, readChannel<InputChannel>);
    d.network.outputs = listOf<OutputChannel>(n, "outputs", np, readChannel<OutputChannel>);
    d.encodings = listOf<EncodingSupport>(j, "encodings", path, [](const json& e, const std::string& p) {
        allowOnly(e, p, {"kind", "channels", "limits", "note"});
        EncodingSupport s;
        s.kind = str(e, "kind", p);
        s.channels = strings(e, "channels", p);
        s.limits = object(e, "limits", p);
        s.note = str(e, "note", p);
        return s;
    });
    d.programmableElements = listOf<ProgrammableElement>(j, "programmableElements", path, readProgrammableElement);
    d.limitations = strings(j, "limitations", path);
    d.provenance = readProvenance(j.value("provenance", json()), path + ".provenance");
    return d;
}

Configuration readConfiguration(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "revision", "parentKey", "name", "description", "device", "nodeParameters", "couplingParameters", "disabledCouplings",
                        "activeInputs", "activeOutputs", "materialStates", "provenance"});
    Configuration c;
    c.identity = readIdentity(j, path);
    c.name = str(j, "name", path);
    c.description = str(j, "description", path);
    c.device = str(j, "device", path);
    c.nodeParameters = object(j, "nodeParameters", path);
    c.couplingParameters = object(j, "couplingParameters", path);
    c.disabledCouplings = strings(j, "disabledCouplings", path);
    c.activeInputs = strings(j, "activeInputs", path);
    c.activeOutputs = strings(j, "activeOutputs", path);
    c.materialStates = listOf<MaterialStateSetting>(j, "materialStates", path, readMaterialState);
    c.provenance = readProvenance(j.value("provenance", json()), path + ".provenance");
    return c;
}

InformationEncoding readEncoding(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "kind", "representation", "device", "channels", "parameters"});
    InformationEncoding e;
    e.id = str(j, "id", path);
    e.name = str(j, "name", path);
    e.kind = str(j, "kind", path);
    e.representation = str(j, "representation", path);
    e.device = str(j, "device", path);
    e.channels = strings(j, "channels", path);
    e.parameters = object(j, "parameters", path);
    return e;
}

ExcitationProtocol readExcitation(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "kind", "device", "channels", "parameters", "phaseReference"});
    ExcitationProtocol e;
    e.id = str(j, "id", path);
    e.name = str(j, "name", path);
    e.kind = str(j, "kind", path);
    e.device = str(j, "device", path);
    e.channels = strings(j, "channels", path);
    e.parameters = object(j, "parameters", path);
    e.phaseReference = str(j, "phaseReference", path);
    return e;
}

Readout readReadout(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "device", "sensors", "sampling", "decoding", "decodingParameters", "calibration"});
    Readout r;
    r.id = str(j, "id", path);
    r.name = str(j, "name", path);
    r.device = str(j, "device", path);
    r.sensors = listOf<Sensor>(j, "sensors", path, [](const json& s, const std::string& p) {
        allowOnly(s, p, {"id", "name", "channel", "kind", "parameters"});
        Sensor x;
        x.id = str(s, "id", p);
        x.name = str(s, "name", p);
        x.channel = str(s, "channel", p);
        x.kind = str(s, "kind", p, "ideal");
        x.parameters = object(s, "parameters", p);
        return x;
    });
    r.sampling = object(j, "sampling", path);
    r.decoding = str(j, "decoding", path);
    r.decodingParameters = object(j, "decodingParameters", path);
    r.calibration = str(j, "calibration", path);
    return r;
}

CalibrationProfile readCalibration(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "readout", "channels", "label", "validUntil", "provenance"});
    CalibrationProfile c;
    c.id = str(j, "id", path);
    c.name = str(j, "name", path);
    c.readout = str(j, "readout", path);
    c.channels = object(j, "channels", path);
    c.label = str(j, "label", path, "synthetic");
    c.validUntil = str(j, "validUntil", path);
    c.provenance = readProvenance(j.value("provenance", json()), path + ".provenance");
    return c;
}

NoiseModel readNoise(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "sources", "seed"});
    NoiseModel n;
    n.id = str(j, "id", path);
    n.name = str(j, "name", path);
    n.sources = listOf<NoiseSource>(j, "sources", path, [](const json& s, const std::string& p) {
        allowOnly(s, p, {"kind", "target", "parameters"});
        NoiseSource x;
        x.kind = str(s, "kind", p);
        x.target = str(s, "target", p);
        x.parameters = object(s, "parameters", p);
        return x;
    });
    const int seed = integer(j, "seed", path, 1);
    if (seed < 0)
        throw ReadError(path + ".seed: a seed is not negative");
    n.seed = static_cast<unsigned>(seed);
    return n;
}

UncertaintyModel readUncertainty(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "method", "samples", "seed", "parameters"});
    UncertaintyModel u;
    u.id = str(j, "id", path);
    u.name = str(j, "name", path);
    u.method = str(j, "method", path, "monte-carlo");
    u.samples = integer(j, "samples", path, 200);
    const int seed = integer(j, "seed", path, 1);
    if (seed < 0)
        throw ReadError(path + ".seed: a seed is not negative");
    u.seed = static_cast<unsigned>(seed);
    u.parameters = listOf<UncertainParameter>(j, "parameters", path, [](const json& s, const std::string& p) {
        allowOnly(s, p, {"path", "distribution", "spread", "relative"});
        UncertainParameter x;
        x.path = str(s, "path", p);
        x.distribution = str(s, "distribution", p, "normal");
        x.spread = number(s, "spread", p, 0.0);
        x.relative = boolean(s, "relative", p, true);
        return x;
    });
    return u;
}

DigitalReference readReference(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "operation", "method", "parameters"});
    DigitalReference r;
    r.id = str(j, "id", path);
    r.name = str(j, "name", path);
    r.operation = str(j, "operation", path);
    r.method = str(j, "method", path, "digital");
    r.parameters = object(j, "parameters", path);
    return r;
}

BenchmarkDefinition readBenchmark(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "operations", "configurations", "metrics", "conditions", "boundary", "repeats", "seed"});
    BenchmarkDefinition b;
    b.id = str(j, "id", path);
    b.name = str(j, "name", path);
    b.operations = strings(j, "operations", path);
    b.configurations = strings(j, "configurations", path);
    b.metrics = strings(j, "metrics", path);
    b.conditions = object(j, "conditions", path);
    const json bd = object(j, "boundary", path);
    allowOnly(bd, path + ".boundary", {"included", "figures", "note"});
    b.boundary.included = strings(bd, "included", path + ".boundary");
    b.boundary.figures = object(bd, "figures", path + ".boundary");
    b.boundary.note = str(bd, "note", path + ".boundary");
    b.repeats = integer(j, "repeats", path, 1);
    const int seed = integer(j, "seed", path, 1);
    if (seed < 0)
        throw ReadError(path + ".seed: a seed is not negative");
    b.seed = static_cast<unsigned>(seed);
    return b;
}

ValidationRecord readValidation(const json& j, const std::string& path)
{
    allowOnly(j, path, {"id", "name", "configuration", "datasets", "results", "provenance"});
    ValidationRecord v;
    v.id = str(j, "id", path);
    v.name = str(j, "name", path);
    v.configuration = str(j, "configuration", path);
    v.datasets = listOf<ValidationDataset>(j, "datasets", path, [](const json& s, const std::string& p) {
        allowOnly(s, p, {"id", "role", "label", "sha256", "source"});
        ValidationDataset d;
        d.id = str(s, "id", p);
        d.role = str(s, "role", p);
        d.label = str(s, "label", p);
        d.sha256 = str(s, "sha256", p);
        d.source = str(s, "source", p);
        return d;
    });
    v.results = object(j, "results", path);
    v.provenance = readProvenance(j.value("provenance", json()), path + ".provenance");
    return v;
}

// --- writing -----------------------------------------------------------------------------------

json identityJson(const Identity& i, json j)
{
    j["id"] = i.id;
    j["revision"] = i.revision;
    j["parentKey"] = i.parentKey;
    return j;
}

json toJsonElement(const ProgrammableElement& e)
{
    return {{"id", e.id},
            {"name", e.name},
            {"target", e.target},
            {"parameter", e.parameter},
            {"region", e.region},
            {"cells", e.cells},
            {"geometry", e.geometry},
            {"geometryParameters", e.geometryParameters},
            {"materialRevision", e.materialRevision}};
}

json toJsonMaterialState(const MaterialStateSetting& s)
{
    json controls = json::object();
    for (const auto& [channel, value] : s.controls)
        controls[channel] = value;
    json out = {{"region", s.region}, {"cells", s.cells}, {"controls", controls}, {"snapshot", s.snapshot}, {"materialRevision", s.materialRevision}};
    if (s.shunt)
        out["shunt"] = {{"kind", s.shunt->kind}, {"capacitance", s.shunt->capacitance}, {"resistance", s.shunt->resistance}};
    return out;
}

json toJsonDevice(const PhysicalComputingDevice& d)
{
    json nodes = json::array(), couplings = json::array(), inputs = json::array(), outputs = json::array(), encodings = json::array();
    for (const auto& n : d.network.nodes)
        nodes.push_back({{"id", n.id}, {"name", n.name}, {"kind", n.kind}, {"domain", n.domain}, {"parameters", n.parameters}, {"physicalRef", n.physicalRef}});
    for (const auto& c : d.network.couplings)
        couplings.push_back({{"id", c.id}, {"name", c.name}, {"kind", c.kind}, {"from", c.from}, {"to", c.to}, {"parameters", c.parameters},
                             {"physicalRef", c.physicalRef}});
    for (const auto& c : d.network.inputs)
        inputs.push_back({{"id", c.id}, {"name", c.name}, {"node", c.node}, {"quantity", c.quantity}, {"limits", c.limits}});
    for (const auto& c : d.network.outputs)
        outputs.push_back({{"id", c.id}, {"name", c.name}, {"node", c.node}, {"quantity", c.quantity}, {"limits", c.limits}});
    for (const auto& e : d.encodings)
        encodings.push_back({{"kind", e.kind}, {"channels", e.channels}, {"limits", e.limits}, {"note", e.note}});
    return identityJson(d.identity, {{"name", d.name},
                                     {"description", d.description},
                                     {"backend", d.backend},
                                     {"modelFidelity", d.modelFidelity},
                                     {"network", {{"nodes", nodes}, {"couplings", couplings}, {"inputs", inputs}, {"outputs", outputs}}},
                                     {"encodings", encodings},
                                     {"programmableElements", [&] {
                                          json a = json::array();
                                          for (const auto& e : d.programmableElements)
                                              a.push_back(toJsonElement(e));
                                          return a;
                                      }()},
                                     {"limitations", d.limitations},
                                     {"provenance", provenanceJson(d.provenance)}});
}

json toJsonConfiguration(const Configuration& c)
{
    return identityJson(c.identity, {{"name", c.name},
                                     {"description", c.description},
                                     {"device", c.device},
                                     {"nodeParameters", c.nodeParameters},
                                     {"couplingParameters", c.couplingParameters},
                                     {"disabledCouplings", c.disabledCouplings},
                                     {"activeInputs", c.activeInputs},
                                     {"activeOutputs", c.activeOutputs},
                                     {"materialStates", [&] {
                                          json a = json::array();
                                          for (const auto& s : c.materialStates)
                                              a.push_back(toJsonMaterialState(s));
                                          return a;
                                      }()},
                                     {"provenance", provenanceJson(c.provenance)}});
}

// The canonical content of an object for its key: without the descriptive and identity fields of
// the model's objects (those with an "id"), and never descending into parameter values.
void stripDescriptive(json& j, bool top)
{
    static const std::set<std::string> opaque = {"parameters", "nodeParameters", "couplingParameters", "limits", "conditions", "figures",
                                                 "results", "channels", "sampling", "decodingParameters"};
    if (j.is_array()) {
        for (json& x : j)
            stripDescriptive(x, false);
        return;
    }
    if (!j.is_object())
        return;
    if (j.contains("id") || top) {
        for (const char* k : {"name", "description", "provenance", "revision", "parentKey", "note"})
            j.erase(k);
        if (top)
            j.erase("id");
    }
    for (auto& [key, value] : j.items())
        if (!opaque.count(key))
            stripDescriptive(value, false);
}

std::string keyOf(json j)
{
    stripDescriptive(j, true);
    return laboratory::sha256Hex(j.dump()).substr(0, 16);
}

// --- validation --------------------------------------------------------------------------------

struct Issues {
    std::vector<DesignIssue> list;
    void add(std::string path, std::string message) { list.push_back({std::move(path), std::move(message)}); }
};

template <typename T, typename Id>
void uniqueIds(const std::vector<T>& items, Id id, const std::string& path, const char* what, Issues& issues)
{
    std::set<std::string> seen;
    for (size_t i = 0; i < items.size(); ++i) {
        const std::string& v = id(items[i]);
        const std::string p = path + "[" + std::to_string(i) + "]";
        if (v.empty())
            issues.add(p, std::string("the ") + what + " has no id");
        else if (!seen.insert(v).second)
            issues.add(p, std::string("the ") + what + " id '" + v + "' is used twice");
    }
}

bool contains(const std::vector<std::string>& v, std::string_view x) { return std::find(v.begin(), v.end(), x) != v.end(); }

std::vector<std::string> jsonStrings(const json& j, const char* key)
{
    std::vector<std::string> out;
    if (j.contains(key) && j[key].is_array())
        for (const json& v : j[key])
            if (v.is_string())
                out.push_back(v.get<std::string>());
    return out;
}

// The limits a channel or an encoding support may state.
// The limits of a material-state encoding support (RES-PHC-057): the control, its range and its
// step in the control's unit ("@control": F for a shunt capacitance, V for a channel's voltage).
const KindSpec& materialSupportKind()
{
    static const KindSpec k = [] {
        KindSpec s;
        s.id = "material-state limits";
        auto add = [&](const char* name, const char* type, const char* meaning, bool required) {
            ParameterSpec p;
            p.name = name;
            p.type = type;
            p.unit = std::string(type) == "string" ? "" : "@control";
            p.meaning = meaning;
            p.required = required;
            if (std::string(type) == "string" && std::string(name) == "control")
                p.choices = {"shunt-capacitance", "electric-potential"};
            s.parameters.push_back(p);
        };
        add("control", "string", "what carries the state: the shunt capacitance or a channel's voltage", true);
        add("channel", "string", "the channel of an electric-potential control", false);
        add("minimum", "quantity", "the lowest control the encoding uses", true);
        add("maximum", "quantity", "the highest control the encoding uses", true);
        add("resolution", "quantity", "the control's step (a capacitor bank's, a DAC's)", true);
        add("levels", "list", "the controls of the symbols of a symbol alphabet", false);
        return s;
    }();
    return k;
}

const KindSpec& limitsKind()
{
    static const KindSpec k = [] {
        KindSpec s;
        s.id = "limits";
        auto add = [&](const char* name, const char* unit, const char* meaning) {
            ParameterSpec p;
            p.name = name;
            p.unit = unit;
            p.meaning = meaning;
            p.minimum = 0.0;
            s.parameters.push_back(p);
        };
        add("maximumAmplitude", "@channel", "the largest amplitude the channel accepts or measures");
        add("minimumAmplitude", "@channel", "the smallest resolvable amplitude");
        add("lowFrequency", "Hz", "the lower edge of the usable band");
        add("highFrequency", "Hz", "the upper edge of the usable band");
        add("dynamicRange", "dB", "the usable dynamic range");
        add("phaseStability", "rad", "the standard deviation of the phase over the operation");
        add("frequencyResolution", "Hz", "the smallest distinguishable frequency difference");
        add("timeResolution", "s", "the smallest distinguishable time difference");
        add("settlingTime", "s", "the time for a response to settle");
        return s;
    }();
    return k;
}

std::string channelUnit(std::string_view quantity)
{
    if (const KindSpec* q = findKind(CatalogSection::ChannelQuantity, quantity))
        return q->extra.value("unit", std::string("1"));
    return "1";
}

// Arity of a catalog entry ("inputs": 2, "two or more", "one or more", "one per band").
std::string arityProblem(const json& extra, const char* key, size_t n)
{
    if (!extra.contains(key))
        return "";
    const json& a = extra[key];
    if (a.is_number_integer() && static_cast<size_t>(a.get<int>()) != n)
        return "needs " + std::to_string(a.get<int>()) + " " + key + ", not " + std::to_string(n);
    if (a.is_string()) {
        const std::string s = a.get<std::string>();
        if (s == "two or more" && n < 2)
            return std::string("needs two or more ") + key;
        if ((s == "one or more" || s.rfind("one per", 0) == 0) && n < 1)
            return std::string("needs at least one of its ") + key;
    }
    return "";
}

struct Validator {
    const PhysicalComputingDesign& d;
    Issues issues;
    PhysicalComputingDesign normalized;

    explicit Validator(const PhysicalComputingDesign& design) : d(design), normalized(design) {}

    json params(const KindSpec& kind, const json& value, const std::string& path, const std::map<std::string, std::string>& units = {})
    {
        auto r = normalizeParameters(kind, value, path, units);
        if (!r) {
            issues.add(path, r.message());
            return value;
        }
        return r.take();
    }

    // The kind of a node or coupling with the parameters programmable elements determine made
    // optional: they are computed from the material state (RES-PHC-054), and the device does not
    // state them (a stated value would be a disconnected copy).
    KindSpec programmedKind(const PhysicalComputingDevice& dev, const std::string& target, const KindSpec& kind, const json& values, const std::string& q)
    {
        KindSpec relaxed = kind;
        for (auto& p : relaxed.parameters)
            for (const auto& e : dev.programmableElements)
                if (e.target == target && e.parameter == p.name) {
                    p.required = false;
                    if (values.is_object() && values.contains(p.name))
                        issues.add(q, "the " + p.name + " of '" + target + "' is computed from the material state: the device does not state it");
                }
        return relaxed;
    }

    // Partial parameters (a configuration's overrides): unknown names and wrong units refused, nothing required.
    json partialParams(const KindSpec& kind, const json& value, const std::string& path)
    {
        KindSpec relaxed = kind;
        for (auto& p : relaxed.parameters)
            p.required = false;
        return params(relaxed, value, path);
    }

    void run()
    {
        if (d.identity.id.empty())
            issues.add("id", "the design has no id");
        if (d.identity.revision < 1)
            issues.add("revision", "a revision starts at 1");
        task();
        for (size_t i = 0; i < d.devices.size(); ++i)
            device(i);
        uniqueIds(d.devices, [](const auto& x) -> const std::string& { return x.identity.id; }, "devices", "device", issues);
        uniqueIds(d.configurations, [](const auto& x) -> const std::string& { return x.identity.id; }, "configurations", "configuration", issues);
        for (size_t i = 0; i < d.configurations.size(); ++i)
            configuration(i);
        uniqueIds(d.encodings, [](const auto& x) -> const std::string& { return x.id; }, "encodings", "encoding", issues);
        for (size_t i = 0; i < d.encodings.size(); ++i)
            encoding(i);
        uniqueIds(d.excitations, [](const auto& x) -> const std::string& { return x.id; }, "excitations", "excitation", issues);
        for (size_t i = 0; i < d.excitations.size(); ++i)
            excitation(i);
        uniqueIds(d.readouts, [](const auto& x) -> const std::string& { return x.id; }, "readouts", "readout", issues);
        for (size_t i = 0; i < d.readouts.size(); ++i)
            readout(i);
        uniqueIds(d.calibrations, [](const auto& x) -> const std::string& { return x.id; }, "calibrations", "calibration", issues);
        for (size_t i = 0; i < d.calibrations.size(); ++i)
            calibration(i);
        uniqueIds(d.noiseModels, [](const auto& x) -> const std::string& { return x.id; }, "noiseModels", "noise model", issues);
        for (size_t i = 0; i < d.noiseModels.size(); ++i)
            noise(i);
        uniqueIds(d.uncertaintyModels, [](const auto& x) -> const std::string& { return x.id; }, "uncertaintyModels", "uncertainty model", issues);
        for (size_t i = 0; i < d.uncertaintyModels.size(); ++i)
            uncertainty(i);
        uniqueIds(d.references, [](const auto& x) -> const std::string& { return x.id; }, "references", "reference", issues);
        for (size_t i = 0; i < d.references.size(); ++i)
            reference(i);
        uniqueIds(d.benchmarks, [](const auto& x) -> const std::string& { return x.id; }, "benchmarks", "benchmark", issues);
        for (size_t i = 0; i < d.benchmarks.size(); ++i)
            benchmark(i);
        uniqueIds(d.validations, [](const auto& x) -> const std::string& { return x.id; }, "validations", "validation record", issues);
        for (size_t i = 0; i < d.validations.size(); ++i)
            validation(i);
    }

    void task()
    {
        const ComputingTask& t = d.task;
        uniqueIds(t.representations, [](const auto& x) -> const std::string& { return x.id; }, "task.representations", "representation", issues);
        uniqueIds(t.operations, [](const auto& x) -> const std::string& { return x.id; }, "task.operations", "operation", issues);
        uniqueIds(t.sequences, [](const auto& x) -> const std::string& { return x.id; }, "task.sequences", "sequence", issues);
        for (size_t i = 0; i < t.representations.size(); ++i) {
            const auto& r = t.representations[i];
            const std::string p = "task.representations[" + std::to_string(i) + "]";
            if (!findKind(CatalogSection::Representation, r.kind))
                issues.add(p, "unknown representation kind '" + r.kind + "'");
            if (r.length < 1)
                issues.add(p, "a representation has at least one element");
            if (!parseUnit(r.unit))
                issues.add(p, "the unit '" + r.unit + "' is not understood");
            if (r.minimum && r.maximum && !(*r.minimum < *r.maximum))
                issues.add(p, "the range needs minimum < maximum");
            if (r.resolution < 0.0)
                issues.add(p, "a resolution is not negative");
            if (r.kind == "symbols" && r.alphabet < 2)
                issues.add(p, "a symbol sequence needs an alphabet of at least two symbols");
        }
        for (size_t i = 0; i < t.operations.size(); ++i) {
            const auto& o = t.operations[i];
            const std::string p = "task.operations[" + std::to_string(i) + "]";
            const KindSpec* k = findKind(CatalogSection::Operation, o.kind);
            if (!k) {
                issues.add(p, "unknown operation kind '" + o.kind + "'");
                continue;
            }
            for (const auto& in : o.inputs)
                if (!d.representation(in))
                    issues.add(p, "the input '" + in + "' is not a representation of the task");
            for (const auto& out : o.outputs)
                if (!d.representation(out))
                    issues.add(p, "the output '" + out + "' is not a representation of the task");
            if (std::string a = arityProblem(k->extra, "inputs", o.inputs.size()); !a.empty())
                issues.add(p, o.kind + " " + a);
            if (std::string a = arityProblem(k->extra, "outputs", o.outputs.size()); !a.empty())
                issues.add(p, o.kind + " " + a);
            std::map<std::string, std::string> units;
            if (!o.inputs.empty())
                if (const auto* r = d.representation(o.inputs.front()))
                    units["@input"] = r->unit;
            normalized.task.operations[i].parameters = params(*k, o.parameters, p + ".parameters", units);
            if (!findKind(CatalogSection::Metric, o.precision.metric))
                issues.add(p + ".precision", "unknown metric '" + o.precision.metric + "'");
            if (o.precision.tolerance < 0.0)
                issues.add(p + ".precision", "a tolerance is not negative");
            const auto offered = jsonStrings(k->extra, "references");
            for (const auto& ref : o.references) {
                if (!findKind(CatalogSection::ReferenceMethod, ref))
                    issues.add(p, "unknown reference '" + ref + "'");
                else if ((ref == "analytical" || ref == "digital") && !contains(offered, ref))
                    issues.add(p, o.kind + " has no " + ref + " reference");
            }
        }
        for (size_t i = 0; i < t.sequences.size(); ++i) {
            const auto& s = t.sequences[i];
            const std::string p = "task.sequences[" + std::to_string(i) + "]";
            std::set<std::string> produced;
            for (size_t k = 0; k < s.steps.size(); ++k) {
                const auto& step = s.steps[k];
                const std::string sp = p + ".steps[" + std::to_string(k) + "]";
                const ComputationalOperation* o = d.operation(step.operation);
                if (!o) {
                    issues.add(sp, "the operation '" + step.operation + "' is not part of the task");
                    continue;
                }
                for (const auto& [input, from] : step.bindings) {
                    if (!contains(o->inputs, input))
                        issues.add(sp, "'" + input + "' is not an input of " + o->id);
                    if (!produced.count(from))
                        issues.add(sp, "'" + from + "' is not an output of an earlier step");
                }
                for (const auto& out : o->outputs)
                    produced.insert(out);
            }
        }
    }

    void device(size_t index)
    {
        const PhysicalComputingDevice& dev = d.devices[index];
        PhysicalComputingDevice& out = normalized.devices[index];
        const std::string p = "devices[" + std::to_string(index) + "]";
        if (dev.identity.revision < 1)
            issues.add(p, "a revision starts at 1");
        const KindSpec* backend = findKind(CatalogSection::Backend, dev.backend);
        if (!backend)
            issues.add(p, "unknown backend '" + dev.backend + "'");
        if (dev.modelFidelity.empty()) {
            if (backend)
                out.modelFidelity = backend->extra.value("modelFidelity", std::string());
        } else {
            metastructure::Fidelity f;
            if (!metastructure::fidelityFromString(dev.modelFidelity, f))
                issues.add(p, "unknown model fidelity '" + dev.modelFidelity + "'");
        }
        const PhysicalNetwork& net = dev.network;
        const std::string np = p + ".network";
        uniqueIds(net.nodes, [](const auto& x) -> const std::string& { return x.id; }, np + ".nodes", "node", issues);
        uniqueIds(net.couplings, [](const auto& x) -> const std::string& { return x.id; }, np + ".couplings", "coupling", issues);
        uniqueIds(net.inputs, [](const auto& x) -> const std::string& { return x.id; }, np + ".inputs", "input channel", issues);
        uniqueIds(net.outputs, [](const auto& x) -> const std::string& { return x.id; }, np + ".outputs", "output channel", issues);
        std::map<std::string, std::string> domainOf;
        const auto backendNodes = backend ? jsonStrings(backend->extra, "nodes") : std::vector<std::string>();
        const auto backendCouplings = backend ? jsonStrings(backend->extra, "couplings") : std::vector<std::string>();
        for (size_t i = 0; i < net.nodes.size(); ++i) {
            const auto& n = net.nodes[i];
            const std::string q = np + ".nodes[" + std::to_string(i) + "]";
            const KindSpec* k = findKind(CatalogSection::Node, n.kind);
            if (!k) {
                issues.add(q, "unknown node kind '" + n.kind + "'");
                continue;
            }
            const std::string domain = k->extra.value("domain", std::string());
            if (!n.domain.empty() && n.domain != domain)
                issues.add(q, "a " + n.kind + " is " + domain + ", not " + n.domain);
            out.network.nodes[i].domain = domain;
            domainOf[n.id] = domain;
            if (backend && !backendNodes.empty() && !contains(backendNodes, n.kind))
                issues.add(q, "the backend " + dev.backend + " does not model a " + n.kind);
            out.network.nodes[i].parameters = params(programmedKind(dev, n.id, *k, n.parameters, q), n.parameters, q + ".parameters");
        }
        for (size_t i = 0; i < net.couplings.size(); ++i) {
            const auto& c = net.couplings[i];
            const std::string q = np + ".couplings[" + std::to_string(i) + "]";
            const KindSpec* k = findKind(CatalogSection::Coupling, c.kind);
            if (!k) {
                issues.add(q, "unknown coupling kind '" + c.kind + "'");
                continue;
            }
            if (!domainOf.count(c.from))
                issues.add(q, "the coupling starts at '" + c.from + "', which is not a node of the device");
            if (!c.to.empty() && !domainOf.count(c.to))
                issues.add(q, "the coupling ends at '" + c.to + "', which is not a node of the device");
            if (c.from == c.to)
                issues.add(q, "a coupling joins two different nodes");
            const bool physical = k->extra.value("physical", true);
            const std::string domain = k->extra.value("domain", std::string());
            if (physical) {
                for (const std::string& end : {c.from, c.to})
                    if (domainOf.count(end) && domainOf[end] != domain)
                        issues.add(q, "a " + c.kind + " is a " + domain + " element; the node '" + end + "' is " + domainOf[end] +
                                          ": a graph edge does not make a physical path");
                if (backend && !backendCouplings.empty() && !contains(backendCouplings, c.kind))
                    issues.add(q, "the backend " + dev.backend + " does not model a " + c.kind);
            }
            out.network.couplings[i].parameters = params(programmedKind(dev, c.id, *k, c.parameters, q), c.parameters, q + ".parameters");
        }
        const auto backendIn = backend ? jsonStrings(backend->extra, "inputs") : std::vector<std::string>();
        const auto backendOut = backend ? jsonStrings(backend->extra, "outputs") : std::vector<std::string>();
        auto channel = [&](const auto& c, const std::string& q, bool input, json& limitsOut) {
            const KindSpec* k = findKind(CatalogSection::ChannelQuantity, c.quantity);
            if (!domainOf.count(c.node))
                issues.add(q, "the channel is at '" + c.node + "', which is not a node of the device");
            if (!k) {
                issues.add(q, "unknown channel quantity '" + c.quantity + "'");
                return;
            }
            if (!k->extra.value(input ? "input" : "output", false))
                issues.add(q, c.quantity + " cannot be " + (input ? "an input" : "an output") + " channel");
            const auto& allowed = input ? backendIn : backendOut;
            if (backend && !allowed.empty() && !contains(allowed, c.quantity))
                issues.add(q, "the backend " + dev.backend + " does not " + (input ? "drive " : "compute ") + c.quantity);
            limitsOut = params(limitsKind(), c.limits, q + ".limits", {{"@channel", channelUnit(c.quantity)}});
        };
        for (size_t i = 0; i < net.inputs.size(); ++i)
            channel(net.inputs[i], np + ".inputs[" + std::to_string(i) + "]", true, out.network.inputs[i].limits);
        for (size_t i = 0; i < net.outputs.size(); ++i)
            channel(net.outputs[i], np + ".outputs[" + std::to_string(i) + "]", false, out.network.outputs[i].limits);
        for (size_t i = 0; i < dev.encodings.size(); ++i) {
            const auto& e = dev.encodings[i];
            const std::string q = p + ".encodings[" + std::to_string(i) + "]";
            if (!findKind(CatalogSection::Encoding, e.kind))
                issues.add(q, "unknown encoding kind '" + e.kind + "'");
            if (e.channels.empty())
                issues.add(q, "an encoding support names the channels that carry it");
            if (e.kind == "material-state") {
                materialSupport(dev, e, q, out.encodings[i]);
                continue;
            }
            std::string quantity;
            for (const auto& ch : e.channels) {
                const auto it = std::find_if(net.inputs.begin(), net.inputs.end(), [&](const InputChannel& c) { return c.id == ch; });
                if (it == net.inputs.end())
                    issues.add(q, "'" + ch + "' is not an input channel of the device");
                else
                    quantity = it->quantity;
            }
            out.encodings[i].limits = params(limitsKind(), e.limits, q + ".limits", {{"@channel", channelUnit(quantity)}});
        }
        programmable(dev, p, out);
    }

    // A material-state encoding support (RES-PHC-057): carried by programmable elements; its
    // limits state the control, its range and its step.
    void materialSupport(const PhysicalComputingDevice& dev, const EncodingSupport& e, const std::string& q, EncodingSupport& out)
    {
        for (const auto& ch : e.channels)
            if (std::none_of(dev.programmableElements.begin(), dev.programmableElements.end(), [&](const ProgrammableElement& x) { return x.id == ch; }))
                issues.add(q, "'" + ch + "' is not a programmable element of the device: a material state is carried by one");
        const std::string control = e.limits.contains("control") && e.limits["control"].is_string() ? e.limits["control"].get<std::string>() : "";
        const std::string unit = control == "shunt-capacitance" ? "F" : control == "electric-potential" ? "V" : "";
        if (unit.empty()) {
            issues.add(q + ".limits", "a material-state support names its control: shunt-capacitance or electric-potential");
            return;
        }
        if (control == "electric-potential" && !(e.limits.contains("channel") && e.limits["channel"].is_string()))
            issues.add(q + ".limits", "an electric-potential control names its channel");
        out.limits = params(materialSupportKind(), e.limits, q + ".limits", {{"@control", unit}});
    }

    // The material configuration (RES-PHC-054): each programmable element determines one
    // parameter of a node or coupling of the device through a geometry whose targets include it;
    // no parameter is determined twice.
    void programmable(const PhysicalComputingDevice& dev, const std::string& p, PhysicalComputingDevice& out)
    {
        uniqueIds(dev.programmableElements, [](const auto& x) -> const std::string& { return x.id; }, p + ".programmableElements",
                  "programmable element", issues);
        std::set<std::string> bound;
        for (size_t i = 0; i < dev.programmableElements.size(); ++i) {
            const ProgrammableElement& e = dev.programmableElements[i];
            const std::string q = p + ".programmableElements[" + std::to_string(i) + "]";
            std::string targetKind;
            for (const auto& n : dev.network.nodes)
                if (n.id == e.target)
                    targetKind = n.kind;
            for (const auto& c : dev.network.couplings)
                if (c.id == e.target)
                    targetKind = c.kind;
            if (targetKind.empty())
                issues.add(q, "the element determines a parameter of '" + e.target + "', which is not a node or coupling of the device");
            if (e.region.empty())
                issues.add(q, "the element names the programmable region it is made of");
            for (int cell : e.cells)
                if (cell < 0)
                    issues.add(q + ".cells", "a cell index is zero or more");
            if (std::set<int>(e.cells.begin(), e.cells.end()).size() != e.cells.size())
                issues.add(q + ".cells", "a cell is listed twice");
            const KindSpec* g = findKind(CatalogSection::ProgrammableGeometry, e.geometry);
            if (!g) {
                issues.add(q, "unknown programmable geometry '" + e.geometry + "'");
                continue;
            }
            const json targets = g->extra.value("targets", json::array());
            bool targeted = false;
            for (const json& t : targets)
                targeted = targeted || (t.value("kind", std::string()) == targetKind && t.value("parameter", std::string()) == e.parameter);
            if (!targetKind.empty() && !targeted)
                issues.add(q, "the geometry " + e.geometry + " does not determine the " + e.parameter + " of a " + targetKind);
            if (!bound.insert(e.target + "." + e.parameter).second)
                issues.add(q, "the " + e.parameter + " of '" + e.target + "' is determined by two programmable elements");
            out.programmableElements[i].geometryParameters = params(*g, e.geometryParameters, q + ".geometryParameters");
        }
    }

    // The material-state configuration (RES-PHC-054): a setting names a region the device's
    // elements are made of; no cell has two settings; a setting is controls and a shunt, or a
    // snapshot; every listed cell of every element has a setting (the cell counts of regions whose
    // elements use all their cells are checked against the workspace); no configuration sets a
    // parameter an element determines.
    void materialStates(const PhysicalComputingDevice& dev, const Configuration& c, const std::string& p)
    {
        auto determined = [&](const std::string& target, const std::string& parameter) {
            return std::any_of(dev.programmableElements.begin(), dev.programmableElements.end(),
                               [&](const ProgrammableElement& e) { return e.target == target && e.parameter == parameter; });
        };
        for (const json* overrides : {&c.nodeParameters, &c.couplingParameters})
            for (const auto& [id, values] : overrides->items())
                if (values.is_object())
                    for (const auto& [name, ignored] : values.items())
                        if (determined(id, name))
                            issues.add(p, "the " + name + " of '" + id + "' is computed from the material state: a configuration does not set it");
        std::map<std::string, std::vector<int>> covered;  // region -> cells with a setting (-1: all)
        for (size_t i = 0; i < c.materialStates.size(); ++i) {
            const MaterialStateSetting& s = c.materialStates[i];
            const std::string q = p + ".materialStates[" + std::to_string(i) + "]";
            if (std::none_of(dev.programmableElements.begin(), dev.programmableElements.end(),
                             [&](const ProgrammableElement& e) { return e.region == s.region; }))
                issues.add(q, "the region '" + s.region + "' is not one the programmable elements of " + dev.identity.id + " are made of");
            std::vector<int>& seen = covered[s.region];
            const std::vector<int> cells = s.cells.empty() ? std::vector<int>{-1} : s.cells;
            for (int cell : cells) {
                if (!s.cells.empty() && cell < 0) {
                    issues.add(q + ".cells", "a cell index is zero or more");
                    continue;
                }
                const bool overlap = std::find(seen.begin(), seen.end(), cell) != seen.end() || std::find(seen.begin(), seen.end(), -1) != seen.end() ||
                                     (cell == -1 && !seen.empty());
                if (overlap) {
                    issues.add(q, "a cell of '" + s.region + "' has two settings in one configuration");
                    break;
                }
                seen.push_back(cell);
            }
            if (!s.snapshot.empty() && (!s.controls.empty() || s.shunt))
                issues.add(q, "a setting is a state snapshot, or controls and a shunt - not both");
            if (s.snapshot.empty() && s.controls.empty() && !s.shunt)
                issues.add(q, "a setting states control values, a shunt or a state snapshot");
            for (const auto& [channel, value] : s.controls)
                if (!std::isfinite(value))
                    issues.add(q + ".controls." + channel, "a control value is finite");
            if (s.shunt) {
                const MaterialShunt& sh = *s.shunt;
                if (!contains(shuntKinds(), sh.kind))
                    issues.add(q + ".shunt", "unknown shunt kind '" + sh.kind + "'");
                if ((sh.kind == "capacitance" || sh.kind == "resistance-capacitance") && !(sh.capacitance > 0.0))
                    issues.add(q + ".shunt", "a " + sh.kind + " shunt states a positive capacitance (F)");
                if ((sh.kind == "resistance" || sh.kind == "resistance-capacitance") && !(sh.resistance > 0.0))
                    issues.add(q + ".shunt", "a " + sh.kind + " shunt states a positive resistance (ohm)");
                if (sh.capacitance < 0.0 || sh.resistance < 0.0)
                    issues.add(q + ".shunt", "a passive shunt has no negative capacitance or resistance (an active one is not modelled)");
            }
        }
        for (const ProgrammableElement& e : dev.programmableElements) {
            const auto it = covered.find(e.region);
            const bool all = it != covered.end() && std::find(it->second.begin(), it->second.end(), -1) != it->second.end();
            if (all)
                continue;
            if (it == covered.end()) {
                issues.add(p, "the configuration states no material state of the region '" + e.region + "' (element " + e.id + ")");
                continue;
            }
            for (int cell : e.cells)
                if (std::find(it->second.begin(), it->second.end(), cell) == it->second.end())
                    issues.add(p, "the configuration states no material state of cell " + std::to_string(cell) + " of '" + e.region + "' (element " + e.id +
                                      ")");
        }
    }

    const PhysicalComputingDevice* deviceAt(const std::string& id, const std::string& p, const char* who)
    {
        const PhysicalComputingDevice* dev = d.device(id);
        if (!dev)
            issues.add(p, std::string("the ") + who + " names the device '" + id + "', which the design does not have");
        return dev;
    }

    void configuration(size_t index)
    {
        const Configuration& c = d.configurations[index];
        const std::string p = "configurations[" + std::to_string(index) + "]";
        if (c.identity.revision < 1)
            issues.add(p, "a revision starts at 1");
        const PhysicalComputingDevice* dev = deviceAt(c.device, p, "configuration");
        if (!dev)
            return;
        Configuration& out = normalized.configurations[index];
        for (const auto& [node, values] : c.nodeParameters.items()) {
            const auto it = std::find_if(dev->network.nodes.begin(), dev->network.nodes.end(), [&](const ComputationalNode& n) { return n.id == node; });
            if (it == dev->network.nodes.end()) {
                issues.add(p + ".nodeParameters", "'" + node + "' is not a node of " + dev->identity.id);
                continue;
            }
            if (const KindSpec* k = findKind(CatalogSection::Node, it->kind))
                out.nodeParameters[node] = partialParams(*k, values, p + ".nodeParameters." + node);
        }
        for (const auto& [coupling, values] : c.couplingParameters.items()) {
            const auto it = std::find_if(dev->network.couplings.begin(), dev->network.couplings.end(),
                                         [&](const PhysicalCoupling& x) { return x.id == coupling; });
            if (it == dev->network.couplings.end()) {
                issues.add(p + ".couplingParameters", "'" + coupling + "' is not a coupling of " + dev->identity.id);
                continue;
            }
            if (const KindSpec* k = findKind(CatalogSection::Coupling, it->kind))
                out.couplingParameters[coupling] = partialParams(*k, values, p + ".couplingParameters." + coupling);
        }
        for (const auto& x : c.disabledCouplings)
            if (std::none_of(dev->network.couplings.begin(), dev->network.couplings.end(), [&](const PhysicalCoupling& k) { return k.id == x; }))
                issues.add(p + ".disabledCouplings", "'" + x + "' is not a coupling of " + dev->identity.id);
        for (const auto& x : c.activeInputs)
            if (std::none_of(dev->network.inputs.begin(), dev->network.inputs.end(), [&](const InputChannel& k) { return k.id == x; }))
                issues.add(p + ".activeInputs", "'" + x + "' is not an input channel of " + dev->identity.id);
        for (const auto& x : c.activeOutputs)
            if (std::none_of(dev->network.outputs.begin(), dev->network.outputs.end(), [&](const OutputChannel& k) { return k.id == x; }))
                issues.add(p + ".activeOutputs", "'" + x + "' is not an output channel of " + dev->identity.id);
        materialStates(*dev, c, p);
    }

    const InputChannel* inputOf(const PhysicalComputingDevice& dev, const std::string& id)
    {
        for (const auto& c : dev.network.inputs)
            if (c.id == id)
                return &c;
        return nullptr;
    }

    void encoding(size_t index)
    {
        const InformationEncoding& e = d.encodings[index];
        const std::string p = "encodings[" + std::to_string(index) + "]";
        const KindSpec* k = findKind(CatalogSection::Encoding, e.kind);
        if (!k) {
            issues.add(p, "unknown encoding kind '" + e.kind + "'");
            return;
        }
        if (!d.representation(e.representation))
            issues.add(p, "the representation '" + e.representation + "' is not part of the task");
        const PhysicalComputingDevice* dev = deviceAt(e.device, p, "encoding");
        if (!dev)
            return;
        if (e.channels.empty())
            issues.add(p, "an encoding names the channels that carry it");
        if (e.kind == "material-state") {
            if (e.channels.size() > 1)
                issues.add(p, "a material-state encoding is carried by one programmable element");
            for (const auto& ch : e.channels) {
                const bool declared = std::any_of(dev->encodings.begin(), dev->encodings.end(),
                                                  [&](const EncodingSupport& s) { return s.kind == e.kind && contains(s.channels, ch); });
                if (!declared)
                    issues.add(p, "the device " + dev->identity.id + " does not declare material-state encoding on its element '" + ch + "'");
            }
            normalized.encodings[index].parameters = params(*k, e.parameters, p + ".parameters");
            const std::string base = e.parameters.contains("base") && e.parameters["base"].is_string() ? e.parameters["base"].get<std::string>() : "";
            const Configuration* b = d.configuration(base);
            if (!b || b->device != dev->identity.id)
                issues.add(p, "the base configuration '" + base + "' is not a configuration of " + dev->identity.id);
            if (const InformationRepresentation* r = d.representation(e.representation); r && r->kind != "real-scalar" && r->kind != "symbols")
                issues.add(p, "a material-state encoding carries a real scalar or a symbol, not a " + r->kind);
            return;
        }
        std::string quantity;
        for (const auto& ch : e.channels) {
            const InputChannel* c = inputOf(*dev, ch);
            if (!c) {
                issues.add(p, "'" + ch + "' is not an input channel of " + dev->identity.id);
                continue;
            }
            if (!quantity.empty() && quantity != c->quantity)
                issues.add(p, "the channels of one encoding carry one quantity");
            quantity = c->quantity;
            // The device must declare this encoding on this channel (section 3).
            const bool declared = std::any_of(dev->encodings.begin(), dev->encodings.end(),
                                              [&](const EncodingSupport& s) { return s.kind == e.kind && contains(s.channels, ch); });
            if (!declared)
                issues.add(p, "the device " + dev->identity.id + " does not declare " + e.kind + " encoding on the channel '" + ch + "'");
        }
        const json values = params(*k, e.parameters, p + ".parameters", {{"@channel", channelUnit(quantity)}});
        normalized.encodings[index].parameters = values;
        // Inside the declared limits of the support (normalized there).
        for (const auto& s : normalized.devices.empty() ? std::vector<EncodingSupport>() : normalizedDevice(dev->identity.id).encodings) {
            if (s.kind != e.kind)
                continue;
            const json& lim = s.limits;
            auto value = [&](const char* name) -> std::optional<double> {
                if (values.contains(name) && values[name].is_object() && values[name]["value"].is_number())
                    return values[name]["value"].get<double>();
                return std::nullopt;
            };
            auto limit = [&](const char* name) -> std::optional<double> {
                if (lim.contains(name) && lim[name].is_object() && lim[name]["value"].is_number())
                    return lim[name]["value"].get<double>();
                return std::nullopt;
            };
            if (auto a = value("referenceAmplitude"); a && limit("maximumAmplitude") && *a > *limit("maximumAmplitude"))
                issues.add(p, "the reference amplitude exceeds the device's maximum amplitude for " + e.kind + " encoding");
            if (auto f = value("carrierFrequency"); f) {
                if (limit("lowFrequency") && *f < *limit("lowFrequency"))
                    issues.add(p, "the carrier is below the device's usable band for " + e.kind + " encoding");
                if (limit("highFrequency") && *f > *limit("highFrequency"))
                    issues.add(p, "the carrier is above the device's usable band for " + e.kind + " encoding");
            }
        }
    }

    const PhysicalComputingDevice& normalizedDevice(const std::string& id)
    {
        for (const auto& dv : normalized.devices)
            if (dv.identity.id == id)
                return dv;
        return normalized.devices.front();
    }

    void excitation(size_t index)
    {
        const ExcitationProtocol& e = d.excitations[index];
        const std::string p = "excitations[" + std::to_string(index) + "]";
        const KindSpec* k = findKind(CatalogSection::Excitation, e.kind);
        if (!k) {
            issues.add(p, "unknown excitation kind '" + e.kind + "'");
            return;
        }
        const PhysicalComputingDevice* dev = deviceAt(e.device, p, "excitation");
        if (!dev)
            return;
        std::string quantity;
        for (const auto& ch : e.channels) {
            const InputChannel* c = inputOf(*dev, ch);
            if (!c) {
                issues.add(p, "'" + ch + "' is not an input channel of " + dev->identity.id);
                continue;
            }
            if (!quantity.empty() && quantity != c->quantity)
                issues.add(p, "the channels of one excitation carry one quantity");
            quantity = c->quantity;
        }
        if (!e.phaseReference.empty() && !contains(e.channels, e.phaseReference) && e.phaseReference != "clock")
            issues.add(p, "the phase reference is one of the excitation's channels or 'clock'");
        normalized.excitations[index].parameters = params(*k, e.parameters, p + ".parameters", {{"@channel", channelUnit(quantity)}});
        const json& v = normalized.excitations[index].parameters;
        for (const char* perChannel : {"amplitudes", "phases"})
            if (v.contains(perChannel) && v[perChannel].is_object() && v[perChannel]["value"].is_array() && e.kind == "harmonic" &&
                v[perChannel]["value"].size() != e.channels.size())
                issues.add(p, std::string("a harmonic excitation has one entry of ") + perChannel + " per channel");
    }

    void readout(size_t index)
    {
        const Readout& r = d.readouts[index];
        const std::string p = "readouts[" + std::to_string(index) + "]";
        uniqueIds(r.sensors, [](const auto& x) -> const std::string& { return x.id; }, p + ".sensors", "sensor", issues);
        if (!r.decoding.empty() && !findKind(CatalogSection::Decoding, r.decoding))
            issues.add(p, "unknown decoding '" + r.decoding + "'");
        if (!r.calibration.empty()) {
            const auto it = std::find_if(d.calibrations.begin(), d.calibrations.end(), [&](const CalibrationProfile& c) { return c.id == r.calibration; });
            if (it == d.calibrations.end())
                issues.add(p, "the calibration '" + r.calibration + "' is not part of the design");
            else if (it->readout != r.id)
                issues.add(p, "the calibration '" + r.calibration + "' belongs to the readout '" + it->readout + "'");
        }
        for (const char* key : {"rate", "duration", "referenceFrequency"})
            if (r.sampling.contains(key) && (!r.sampling[key].is_number() || r.sampling[key].get<double>() <= 0.0))
                issues.add(p + ".sampling", std::string(key) + " is a positive number (Hz, s, Hz)");
        for (const auto& [key, ignored] : r.sampling.items())
            if (key != "rate" && key != "duration" && key != "referenceFrequency")
                issues.add(p + ".sampling", "unknown field '" + key + "' (rate in Hz, duration in s, referenceFrequency in Hz)");
        const PhysicalComputingDevice* dev = deviceAt(r.device, p, "readout");
        if (!dev)
            return;
        for (size_t i = 0; i < r.sensors.size(); ++i) {
            const auto& s = r.sensors[i];
            const std::string q = p + ".sensors[" + std::to_string(i) + "]";
            const auto it = std::find_if(dev->network.outputs.begin(), dev->network.outputs.end(), [&](const OutputChannel& c) { return c.id == s.channel; });
            if (it == dev->network.outputs.end()) {
                issues.add(q, "'" + s.channel + "' is not an output channel of " + dev->identity.id);
                continue;
            }
            const KindSpec* k = findKind(CatalogSection::Sensor, s.kind);
            if (!k) {
                issues.add(q, "unknown sensor kind '" + s.kind + "'");
                continue;
            }
            normalized.readouts[index].sensors[i].parameters = params(*k, s.parameters, q + ".parameters", {{"@channel", channelUnit(it->quantity)}});
        }
    }

    void calibration(size_t index)
    {
        const CalibrationProfile& c = d.calibrations[index];
        const std::string p = "calibrations[" + std::to_string(index) + "]";
        const auto r = std::find_if(d.readouts.begin(), d.readouts.end(), [&](const Readout& x) { return x.id == c.readout; });
        if (r == d.readouts.end())
            issues.add(p, "the readout '" + c.readout + "' is not part of the design");
        auto label = dataLabelFromString(c.label);
        if (!label || *label == DataLabel::Reference || *label == DataLabel::CalibratedModel || *label == DataLabel::IndependentlyValidated)
            issues.add(p, "a calibration is made from synthetic, simulated, imported-experimental or live-experimental data, not '" + c.label + "'");
        for (const auto& [sensor, values] : c.channels.items()) {
            if (r != d.readouts.end() && std::none_of(r->sensors.begin(), r->sensors.end(), [&](const Sensor& s) { return s.id == sensor; }))
                issues.add(p + ".channels", "'" + sensor + "' is not a sensor of the readout");
            if (!values.is_object()) {
                issues.add(p + ".channels." + sensor, "an object of gain, phase, offset and their uncertainties is expected");
                continue;
            }
            for (const auto& [key, v] : values.items()) {
                static const std::set<std::string> known = {"gain", "phase", "offset", "gainUncertainty", "phaseUncertainty", "offsetUncertainty"};
                if (!known.count(key))
                    issues.add(p + ".channels." + sensor, "unknown field '" + key + "'");
                else if (!v.is_number())
                    issues.add(p + ".channels." + sensor, key + " is a number");
                else if (key.find("Uncertainty") != std::string::npos && v.get<double>() < 0.0)
                    issues.add(p + ".channels." + sensor, key + " is not negative");
            }
        }
    }

    void noise(size_t index)
    {
        const NoiseModel& n = d.noiseModels[index];
        const std::string p = "noiseModels[" + std::to_string(index) + "]";
        for (size_t i = 0; i < n.sources.size(); ++i) {
            const auto& s = n.sources[i];
            const std::string q = p + ".sources[" + std::to_string(i) + "]";
            const KindSpec* k = findKind(CatalogSection::Noise, s.kind);
            if (!k) {
                issues.add(q, "unknown noise kind '" + s.kind + "'");
                continue;
            }
            if (s.target.empty())
                issues.add(q, "a noise source names what it acts on (target)");
            normalized.noiseModels[index].sources[i].parameters = params(*k, s.parameters, q + ".parameters");
        }
    }

    bool parameterPathResolves(const std::string& path)
    {
        const auto colon = path.find(':');
        const auto dot = path.rfind('.');
        if (colon == std::string::npos || dot == std::string::npos || dot < colon)
            return false;
        const std::string what = path.substr(0, colon), id = path.substr(colon + 1, dot - colon - 1), param = path.substr(dot + 1);
        auto hasParameter = [&](const KindSpec* k) {
            return k && std::any_of(k->parameters.begin(), k->parameters.end(), [&](const ParameterSpec& s) { return s.name == param; });
        };
        for (const auto& dev : d.devices) {
            if (what == "node")
                for (const auto& n : dev.network.nodes)
                    if (n.id == id && hasParameter(findKind(CatalogSection::Node, n.kind)))
                        return true;
            if (what == "coupling")
                for (const auto& c : dev.network.couplings)
                    if (c.id == id && hasParameter(findKind(CatalogSection::Coupling, c.kind)))
                        return true;
        }
        if (what == "sensor")
            for (const auto& r : d.readouts)
                for (const auto& s : r.sensors)
                    if (s.id == id && hasParameter(findKind(CatalogSection::Sensor, s.kind)))
                        return true;
        return false;
    }

    void uncertainty(size_t index)
    {
        const UncertaintyModel& u = d.uncertaintyModels[index];
        const std::string p = "uncertaintyModels[" + std::to_string(index) + "]";
        if (!findKind(CatalogSection::Uncertainty, u.method))
            issues.add(p, "unknown uncertainty method '" + u.method + "'");
        if (u.method == "monte-carlo" && u.samples < 2)
            issues.add(p, "a Monte Carlo propagation needs at least two samples");
        for (size_t i = 0; i < u.parameters.size(); ++i) {
            const auto& x = u.parameters[i];
            const std::string q = p + ".parameters[" + std::to_string(i) + "]";
            if (!parameterPathResolves(x.path))
                issues.add(q, "'" + x.path + "' is not a parameter of the design (node:<id>.<parameter>, coupling:<id>.<parameter>, sensor:<id>.<parameter>)");
            if (x.distribution != "normal" && x.distribution != "uniform")
                issues.add(q, "the distribution is normal or uniform");
            if (x.spread < 0.0)
                issues.add(q, "a spread is not negative");
        }
    }

    void reference(size_t index)
    {
        const DigitalReference& r = d.references[index];
        const std::string p = "references[" + std::to_string(index) + "]";
        const ComputationalOperation* o = d.operation(r.operation);
        if (!o) {
            issues.add(p, "the operation '" + r.operation + "' is not part of the task");
            return;
        }
        if (r.method != "analytical" && r.method != "digital") {
            issues.add(p, "a reference is analytical or digital, not '" + r.method + "'");
            return;
        }
        if (const KindSpec* k = findKind(CatalogSection::Operation, o->kind); k && !contains(jsonStrings(k->extra, "references"), r.method))
            issues.add(p, o->kind + " has no " + r.method + " reference");
    }

    void benchmark(size_t index)
    {
        const BenchmarkDefinition& b = d.benchmarks[index];
        const std::string p = "benchmarks[" + std::to_string(index) + "]";
        for (const auto& o : b.operations)
            if (!d.operation(o))
                issues.add(p, "the operation '" + o + "' is not part of the task");
        for (const auto& c : b.configurations)
            if (!d.configuration(c))
                issues.add(p, "the configuration '" + c + "' is not part of the design");
        for (const auto& m : b.metrics)
            if (!findKind(CatalogSection::Metric, m))
                issues.add(p, "unknown metric '" + m + "'");
        for (const auto& c : b.boundary.included)
            if (!findKind(CatalogSection::BoundaryComponent, c))
                issues.add(p + ".boundary", "unknown system-boundary component '" + c + "'");
        for (const auto& [component, figure] : b.boundary.figures.items()) {
            if (!contains(b.boundary.included, component))
                issues.add(p + ".boundary", "a figure for '" + component + "', which the boundary does not include");
            if (!figure.is_object() || !figure.contains("value") || !figure["value"].is_number() || !figure.contains("unit") || !figure.contains("source"))
                issues.add(p + ".boundary.figures." + component, "a figure is {value, unit, source}: a number without its source is not counted");
            else {
                const std::string unit = figure["unit"].get<std::string>();
                if (!hasDimension(unit, parseUnit("W").value().dimension) && !hasDimension(unit, parseUnit("J").value().dimension))
                    issues.add(p + ".boundary.figures." + component, "a figure is a power (W) or an energy (J), not " + unit);
            }
        }
        if (b.repeats < 1)
            issues.add(p, "a benchmark runs at least once");
    }

    void validation(size_t index)
    {
        const ValidationRecord& v = d.validations[index];
        const std::string p = "validations[" + std::to_string(index) + "]";
        if (!d.configuration(v.configuration))
            issues.add(p, "the configuration '" + v.configuration + "' is not part of the design");
        uniqueIds(v.datasets, [](const auto& x) -> const std::string& { return x.id; }, p + ".datasets", "dataset", issues);
        for (size_t i = 0; i < v.datasets.size(); ++i) {
            const auto& s = v.datasets[i];
            const std::string q = p + ".datasets[" + std::to_string(i) + "]";
            if (s.role != "calibration" && s.role != "validation")
                issues.add(q, "a dataset is used for calibration (fitting) or held out for validation, not '" + s.role + "'");
            auto label = dataLabelFromString(s.label);
            if (!label || (*label != DataLabel::Synthetic && *label != DataLabel::Simulated && *label != DataLabel::ImportedExperimental &&
                           *label != DataLabel::LiveExperimental))
                issues.add(q, "a dataset is synthetic, simulated, imported-experimental or live-experimental, not '" + s.label + "'");
            for (size_t k = 0; k < i; ++k)
                if (!s.sha256.empty() && v.datasets[k].sha256 == s.sha256 && v.datasets[k].role != s.role)
                    issues.add(q, "the measurement " + s.sha256.substr(0, 12) + " is used both to calibrate and to validate: independent validation "
                                  "uses measurements not consumed by the fit");
            if (label && *label == DataLabel::ImportedExperimental) {
                const bool hex = s.sha256.size() == 64 && std::all_of(s.sha256.begin(), s.sha256.end(), [](char ch) { return std::isxdigit(static_cast<unsigned char>(ch)); });
                if (!hex)
                    issues.add(q, "imported data carries the SHA-256 of its original file");
            }
        }
    }
};

}  // namespace

json toJson(const PhysicalComputingDesign& d)
{
    json reps = json::array(), ops = json::array(), seqs = json::array();
    for (const auto& r : d.task.representations) {
        json j = {{"id", r.id}, {"name", r.name}, {"kind", r.kind}, {"length", r.length}, {"unit", r.unit}, {"resolution", r.resolution}, {"alphabet", r.alphabet}};
        j["minimum"] = r.minimum ? json(*r.minimum) : json();
        j["maximum"] = r.maximum ? json(*r.maximum) : json();
        reps.push_back(j);
    }
    for (const auto& o : d.task.operations)
        ops.push_back({{"id", o.id},
                       {"name", o.name},
                       {"kind", o.kind},
                       {"inputs", o.inputs},
                       {"outputs", o.outputs},
                       {"parameters", o.parameters},
                       {"precision", {{"metric", o.precision.metric}, {"tolerance", o.precision.tolerance}}},
                       {"references", o.references}});
    for (const auto& s : d.task.sequences) {
        json steps = json::array();
        for (const auto& st : s.steps) {
            json b = json::array();
            for (const auto& [input, from] : st.bindings)
                b.push_back({{"input", input}, {"from", from}});
            steps.push_back({{"operation", st.operation}, {"bindings", b}});
        }
        seqs.push_back({{"id", s.id}, {"name", s.name}, {"steps", steps}});
    }
    json devices = json::array(), configurations = json::array();
    for (const auto& x : d.devices)
        devices.push_back(toJsonDevice(x));
    for (const auto& x : d.configurations)
        configurations.push_back(toJsonConfiguration(x));
    json encodings = json::array(), excitations = json::array(), readouts = json::array(), calibrations = json::array();
    for (const auto& e : d.encodings)
        encodings.push_back({{"id", e.id}, {"name", e.name}, {"kind", e.kind}, {"representation", e.representation}, {"device", e.device},
                             {"channels", e.channels}, {"parameters", e.parameters}});
    for (const auto& e : d.excitations)
        excitations.push_back({{"id", e.id}, {"name", e.name}, {"kind", e.kind}, {"device", e.device}, {"channels", e.channels},
                               {"parameters", e.parameters}, {"phaseReference", e.phaseReference}});
    for (const auto& r : d.readouts) {
        json sensors = json::array();
        for (const auto& s : r.sensors)
            sensors.push_back({{"id", s.id}, {"name", s.name}, {"channel", s.channel}, {"kind", s.kind}, {"parameters", s.parameters}});
        readouts.push_back({{"id", r.id}, {"name", r.name}, {"device", r.device}, {"sensors", sensors}, {"sampling", r.sampling},
                            {"decoding", r.decoding}, {"decodingParameters", r.decodingParameters}, {"calibration", r.calibration}});
    }
    for (const auto& c : d.calibrations)
        calibrations.push_back({{"id", c.id}, {"name", c.name}, {"readout", c.readout}, {"channels", c.channels}, {"label", c.label},
                                {"validUntil", c.validUntil}, {"provenance", provenanceJson(c.provenance)}});
    json noise = json::array(), uncertainty = json::array(), references = json::array(), benchmarks = json::array(), validations = json::array();
    for (const auto& n : d.noiseModels) {
        json sources = json::array();
        for (const auto& s : n.sources)
            sources.push_back({{"kind", s.kind}, {"target", s.target}, {"parameters", s.parameters}});
        noise.push_back({{"id", n.id}, {"name", n.name}, {"sources", sources}, {"seed", n.seed}});
    }
    for (const auto& u : d.uncertaintyModels) {
        json params = json::array();
        for (const auto& x : u.parameters)
            params.push_back({{"path", x.path}, {"distribution", x.distribution}, {"spread", x.spread}, {"relative", x.relative}});
        uncertainty.push_back({{"id", u.id}, {"name", u.name}, {"method", u.method}, {"samples", u.samples}, {"seed", u.seed}, {"parameters", params}});
    }
    for (const auto& r : d.references)
        references.push_back({{"id", r.id}, {"name", r.name}, {"operation", r.operation}, {"method", r.method}, {"parameters", r.parameters}});
    for (const auto& b : d.benchmarks)
        benchmarks.push_back({{"id", b.id},
                              {"name", b.name},
                              {"operations", b.operations},
                              {"configurations", b.configurations},
                              {"metrics", b.metrics},
                              {"conditions", b.conditions},
                              {"boundary", {{"included", b.boundary.included}, {"figures", b.boundary.figures}, {"note", b.boundary.note}}},
                              {"repeats", b.repeats},
                              {"seed", b.seed}});
    for (const auto& v : d.validations) {
        json sets = json::array();
        for (const auto& s : v.datasets)
            sets.push_back({{"id", s.id}, {"role", s.role}, {"label", s.label}, {"sha256", s.sha256}, {"source", s.source}});
        validations.push_back({{"id", v.id}, {"name", v.name}, {"configuration", v.configuration}, {"datasets", sets}, {"results", v.results},
                               {"provenance", provenanceJson(v.provenance)}});
    }
    return identityJson(d.identity, {{"format", kDesignFormat},
                                     {"version", kDesignVersion},
                                     {"name", d.name},
                                     {"description", d.description},
                                     {"provenance", provenanceJson(d.provenance)},
                                     {"task",
                                      {{"id", d.task.id},
                                       {"name", d.task.name},
                                       {"description", d.task.description},
                                       {"representations", reps},
                                       {"operations", ops},
                                       {"sequences", seqs}}},
                                     {"devices", devices},
                                     {"configurations", configurations},
                                     {"encodings", encodings},
                                     {"excitations", excitations},
                                     {"readouts", readouts},
                                     {"calibrations", calibrations},
                                     {"noiseModels", noise},
                                     {"uncertaintyModels", uncertainty},
                                     {"references", references},
                                     {"benchmarks", benchmarks},
                                     {"validations", validations}});
}

Result<PhysicalComputingDesign> designFromJson(const json& j)
{
    using R = Result<PhysicalComputingDesign>;
    if (!j.is_object())
        return R::failure("a physical computing design is a JSON object");
    if (j.value("format", std::string()) != kDesignFormat)
        return R::failure(std::string("not a physical computing design: the format is '") + j.value("format", std::string()) + "', not " + kDesignFormat);
    if (!j.contains("version") || !j["version"].is_number() || std::floor(j["version"].get<double>()) != j["version"].get<double>())
        return R::failure("the design has no version");
    const int version = static_cast<int>(j["version"].get<double>());
    if (version > kDesignVersion)
        return R::failure("the design is of version " + std::to_string(version) + "; this application reads versions up to " +
                          std::to_string(kDesignVersion) + ": it was written by a later application");
    if (version < 1)
        return R::failure("the design version " + std::to_string(version) + " is not a version of this format");
    try {
        allowOnly(j, "design", {"format", "version", "id", "revision", "parentKey", "name", "description", "provenance", "task", "devices",
                                "configurations", "encodings", "excitations", "readouts", "calibrations", "noiseModels", "uncertaintyModels",
                                "references", "benchmarks", "validations"});
        PhysicalComputingDesign d;
        d.identity = readIdentity(j, "design");
        d.name = str(j, "name", "design");
        d.description = str(j, "description", "design");
        d.provenance = readProvenance(j.value("provenance", json()), "provenance");
        const json t = object(j, "task", "design");
        allowOnly(t, "task", {"id", "name", "description", "representations", "operations", "sequences"});
        d.task.id = str(t, "id", "task");
        d.task.name = str(t, "name", "task");
        d.task.description = str(t, "description", "task");
        d.task.representations = listOf<InformationRepresentation>(t, "representations", "task", readRepresentation);
        d.task.operations = listOf<ComputationalOperation>(t, "operations", "task", readOperation);
        d.task.sequences = listOf<OperationSequence>(t, "sequences", "task", readSequence);
        d.devices = listOf<PhysicalComputingDevice>(j, "devices", "design", readDevice);
        d.configurations = listOf<Configuration>(j, "configurations", "design", readConfiguration);
        d.encodings = listOf<InformationEncoding>(j, "encodings", "design", readEncoding);
        d.excitations = listOf<ExcitationProtocol>(j, "excitations", "design", readExcitation);
        d.readouts = listOf<Readout>(j, "readouts", "design", readReadout);
        d.calibrations = listOf<CalibrationProfile>(j, "calibrations", "design", readCalibration);
        d.noiseModels = listOf<NoiseModel>(j, "noiseModels", "design", readNoise);
        d.uncertaintyModels = listOf<UncertaintyModel>(j, "uncertaintyModels", "design", readUncertainty);
        d.references = listOf<DigitalReference>(j, "references", "design", readReference);
        d.benchmarks = listOf<BenchmarkDefinition>(j, "benchmarks", "design", readBenchmark);
        d.validations = listOf<ValidationRecord>(j, "validations", "design", readValidation);
        return d;
    } catch (const ReadError& e) {
        return R::failure(e.what());
    } catch (const json::exception& e) {
        return R::failure(std::string("the design is malformed: ") + e.what());
    }
}

std::vector<DesignIssue> validateDesign(const PhysicalComputingDesign& design)
{
    Validator v(design);
    v.run();
    return v.issues.list;
}

Result<PhysicalComputingDesign> normalizeDesign(const PhysicalComputingDesign& design)
{
    Validator v(design);
    v.run();
    if (!v.issues.list.empty()) {
        std::string message = "the design is not valid: ";
        for (size_t i = 0; i < v.issues.list.size() && i < 6; ++i)
            message += (i ? "; " : "") + v.issues.list[i].path + ": " + v.issues.list[i].message;
        if (v.issues.list.size() > 6)
            message += "; and " + std::to_string(v.issues.list.size() - 6) + " more";
        return Result<PhysicalComputingDesign>::failure(message);
    }
    return v.normalized;
}

std::string contentKey(const PhysicalComputingDesign& design) { return keyOf(toJson(design)); }
std::string contentKey(const PhysicalComputingDevice& device) { return keyOf(toJsonDevice(device)); }
std::string contentKey(const Configuration& configuration) { return keyOf(toJsonConfiguration(configuration)); }

std::string configurationKey(const PhysicalComputingDesign& design, const Configuration& configuration)
{
    const PhysicalComputingDevice* device = design.device(configuration.device);
    const json j = {{"device", device ? contentKey(*device) : std::string("missing")}, {"configuration", contentKey(configuration)}};
    return laboratory::sha256Hex(j.dump()).substr(0, 16);
}

namespace {
template <typename T>
Result<T> revise(const T& previous, T changed, const char* what)
{
    if (changed.identity.id != previous.identity.id)
        return Result<T>::failure(std::string("a revision keeps the ") + what + "'s id: '" + previous.identity.id + "' cannot become '" + changed.identity.id + "'");
    const std::string parent = contentKey(previous);
    changed.identity = previous.identity;
    if (contentKey(changed) == parent)
        return Result<T>::failure(std::string("nothing physical changed: the ") + what + " keeps its revision " + std::to_string(previous.identity.revision));
    changed.identity.revision = previous.identity.revision + 1;
    changed.identity.parentKey = parent;
    return changed;
}
}  // namespace

Result<Configuration> reviseConfiguration(const Configuration& previous, Configuration changed) { return revise(previous, std::move(changed), "configuration"); }
Result<PhysicalComputingDevice> reviseDevice(const PhysicalComputingDevice& previous, PhysicalComputingDevice changed)
{
    return revise(previous, std::move(changed), "device");
}

json effectiveNodeParameters(const PhysicalComputingDevice& device, const Configuration& configuration, std::string_view node)
{
    json out = json::object();
    for (const auto& n : device.network.nodes)
        if (n.id == node)
            out = n.parameters;
    const std::string key(node);
    if (configuration.nodeParameters.contains(key))
        for (const auto& [name, value] : configuration.nodeParameters[key].items())
            out[name] = value;
    return out;
}

json effectiveCouplingParameters(const PhysicalComputingDevice& device, const Configuration& configuration, std::string_view coupling)
{
    json out = json::object();
    for (const auto& c : device.network.couplings)
        if (c.id == coupling)
            out = c.parameters;
    const std::string key(coupling);
    if (configuration.couplingParameters.contains(key))
        for (const auto& [name, value] : configuration.couplingParameters[key].items())
            out[name] = value;
    return out;
}

bool couplingActive(const Configuration& configuration, std::string_view coupling) { return !contains(configuration.disabledCouplings, coupling); }

std::vector<Realizability> realizability(const PhysicalComputingDesign& design, std::string_view operationId)
{
    std::vector<Realizability> out;
    const ComputationalOperation* op = design.operation(operationId);
    for (const auto& dev : design.devices) {
        Realizability r;
        r.device = dev.identity.id;
        if (!op) {
            r.reasons.push_back("the operation '" + std::string(operationId) + "' is not part of the task");
            out.push_back(r);
            continue;
        }
        bool ok = true;
        const KindSpec* backend = findKind(CatalogSection::Backend, dev.backend);
        if (!backend) {
            r.reasons.push_back("the backend '" + dev.backend + "' is unknown");
            out.push_back(r);
            continue;
        }
        if (!contains(jsonStrings(backend->extra, "operations"), op->kind)) {
            ok = false;
            r.reasons.push_back("the backend " + dev.backend + " does not realize " + op->kind);
        }
        size_t encodable = 0;
        for (const auto& c : dev.network.inputs)
            if (std::any_of(dev.encodings.begin(), dev.encodings.end(), [&](const EncodingSupport& s) { return contains(s.channels, c.id); }))
                ++encodable;
        const bool multiplexing = std::any_of(dev.encodings.begin(), dev.encodings.end(), [](const EncodingSupport& s) {
            return s.kind == "frequency" || s.kind == "time" || s.kind == "multichannel";
        });
        if ((encodable == 0 && !op->inputs.empty()) || (encodable < op->inputs.size() && !multiplexing)) {
            ok = false;
            r.reasons.push_back("the device has " + std::to_string(encodable) + " input channel(s) with a declared encoding for " +
                                std::to_string(op->inputs.size()) + " input(s), and no multiplexing encoding");
        }
        if (dev.network.outputs.size() < std::min<size_t>(op->outputs.size(), 1)) {
            ok = false;
            r.reasons.push_back("the device has no output channel");
        }
        if (ok && backend->status != "implemented")
            r.reasons.push_back("possible in principle; the backend " + dev.backend + " is executed from " + backend->stage);
        r.possible = ok;
        out.push_back(r);
    }
    return out;
}

json layerMap(const PhysicalComputingDesign& d)
{
    auto ids = [](const auto& items, auto id) {
        json a = json::array();
        for (const auto& x : items)
            a.push_back(id(x));
        return a;
    };
    auto plain = [](const auto& x) { return x.id; };
    json network = json::array();
    for (const auto& dev : d.devices)
        for (const auto& n : dev.network.nodes)
            network.push_back(dev.identity.id + "/" + n.id);
    json model = json::array();
    for (const auto& dev : d.devices)
        model.push_back({{"device", dev.identity.id}, {"backend", dev.backend}, {"modelFidelity", dev.modelFidelity}});
    json calibration = ids(d.calibrations, plain);
    for (const auto& n : d.noiseModels)
        calibration.push_back(n.id);
    for (const auto& u : d.uncertaintyModels)
        calibration.push_back(u.id);
    json encoding = ids(d.encodings, plain);
    for (const auto& e : d.excitations)
        encoding.push_back(e.id);
    json evaluation = ids(d.benchmarks, plain);
    for (const auto& v : d.validations)
        evaluation.push_back(v.id);
    json out = json::array();
    auto add = [&](Layer l, json objects) {
        out.push_back({{"layer", toString(l)}, {"meaning", meaningOf(l)}, {"objects", objects}});
    };
    add(Layer::Representation, ids(d.task.representations, plain));
    add(Layer::Operation, ids(d.task.operations, plain));
    json material = json::array();
    for (const auto& dev : d.devices)
        for (const auto& e : dev.programmableElements)
            material.push_back(dev.identity.id + "/" + e.id);
    for (const auto& c : d.configurations)
        for (const auto& s : c.materialStates)
            material.push_back(c.identity.id + "/" + s.region);
    if (material.empty())
        material.push_back("fixed: no device has programmable elements");
    add(Layer::Network, network);
    add(Layer::Material, material);
    add(Layer::Model, model);
    add(Layer::Encoding, encoding);
    add(Layer::Propagation, json::array({"computed by the backend's solver"}));
    add(Layer::Readout, ids(d.readouts, plain));
    add(Layer::Calibration, calibration);
    add(Layer::Reference, ids(d.references, plain));
    add(Layer::Evaluation, evaluation);
    return out;
}

json exampleDesignJson()
{
    // Two devices for one task (RES-PHC-002): a pair of coupled mass-spring resonators (100 Hz and
    // 120 Hz, a coupling spring) and a pair of Helmholtz resonators joined by a neck. The numbers
    // are illustrative: chosen to give resonances in the audio band, not taken from hardware.
    const json mechanical = {
        {"id", "mech-pair"},
        {"name", "Coupled mass-spring pair"},
        {"backend", "mechanical.lumped-network"},
        {"network",
         {{"nodes",
           {{{"id", "r1"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", 0.1}, {"stiffness", 39478.4}, {"damping", 0.5}}}},
            {{"id", "r2"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", 0.1}, {"stiffness", 56848.9}, {"damping", 0.5}}}}}},
          {"couplings", {{{"id", "k12"}, {"kind", "spring"}, {"from", "r1"}, {"to", "r2"}, {"parameters", {{"stiffness", 2000.0}}}}}},
          {"inputs", {{{"id", "in1"}, {"node", "r1"}, {"quantity", "force"}, {"limits", {{"maximumAmplitude", 10.0}, {"lowFrequency", 1.0}, {"highFrequency", 1000.0}}}},
                      {{"id", "in2"}, {"node", "r2"}, {"quantity", "force"}, {"limits", {{"maximumAmplitude", 10.0}}}}}},
          {"outputs", {{{"id", "out1"}, {"node", "r1"}, {"quantity", "displacement"}}, {{"id", "out2"}, {"node", "r2"}, {"quantity", "displacement"}}}}}},
        {"encodings",
         {{{"kind", "amplitude"}, {"channels", {"in1", "in2"}}, {"limits", {{"maximumAmplitude", 10.0}, {"lowFrequency", 1.0}, {"highFrequency", 1000.0}}}},
          {{"kind", "phase"}, {"channels", {"in1", "in2"}}, {"limits", {{"lowFrequency", 1.0}, {"highFrequency", 1000.0}}}},
          {{"kind", "frequency"}, {"channels", {"in1"}}, {"limits", {{"lowFrequency", 1.0}, {"highFrequency", 1000.0}}}}}},
        {"limitations", {"linear lumped model: no geometric nonlinearity, no distributed modes of the masses or springs"}}};
    const json acoustic = {
        {"id", "helmholtz-pair"},
        {"name", "Helmholtz resonator pair"},
        {"backend", "acoustic.helmholtz-network"},
        {"network",
         {{"nodes",
           {{{"id", "h1"},
             {"kind", "helmholtz-resonator"},
             {"parameters", {{"cavityRadius", 0.03}, {"cavityLength", 0.06}, {"neckRadius", 0.008}, {"neckLength", 0.02}, {"flanged", true}, {"opening", "outside"}}}},
            {{"id", "h2"}, {"kind", "acoustic-cavity"}, {"parameters", {{"volume", {{"value", 120.0}, {"unit", "cm^3"}}}}}}}},
          {"couplings", {{{"id", "n12"}, {"kind", "acoustic-neck"}, {"from", "h1"}, {"to", "h2"}, {"parameters", {{"radius", 0.005}, {"length", 0.03}}}}}},
          {"inputs", {{{"id", "mouth"}, {"node", "h1"}, {"quantity", "pressure"}, {"limits", {{"maximumAmplitude", 20.0}}}}}},
          {"outputs", {{{"id", "p1"}, {"node", "h1"}, {"quantity", "pressure"}}, {{"id", "p2"}, {"node", "h2"}, {"quantity", "pressure"}}}}}},
        {"encodings", {{{"kind", "amplitude"}, {"channels", {"mouth"}}, {"limits", {{"maximumAmplitude", 20.0}}}},
                       {{"kind", "frequency"}, {"channels", {"mouth"}}}}},
        {"limitations", {"lumped (ka, kL << 1): no higher cavity modes; resistances evaluated at the resonance"}}};
    return {
        {"format", kDesignFormat},
        {"version", kDesignVersion},
        {"id", "example-two-resonator-filter"},
        {"name", "Two-resonator band filter"},
        {"description", "one task (select a band, combine two inputs) on two physical networks; illustrative parameters"},
        {"provenance", {{"origin", "generated"}, {"author", "resonant"}, {"note", "the catalog's example design"}}},
        {"task",
         {{"id", "band-task"},
          {"representations",
           {{{"id", "x"}, {"kind", "signal"}, {"length", 4096}, {"unit", "1"}, {"minimum", -1.0}, {"maximum", 1.0}},
            {{"id", "a"}, {"kind", "real-scalar"}, {"minimum", -1.0}, {"maximum", 1.0}, {"resolution", 0.01}},
            {{"id", "b"}, {"kind", "real-scalar"}, {"minimum", -1.0}, {"maximum", 1.0}, {"resolution", 0.01}},
            {{"id", "y"}, {"kind", "signal"}, {"length", 4096}, {"unit", "1"}},
            {{"id", "s"}, {"kind", "real-scalar"}}}},
          {"operations",
           {{{"id", "select"},
             {"kind", "frequency-selective-filter"},
             {"inputs", {"x"}},
             {"outputs", {"y"}},
             {"parameters", {{"filterType", "band-pass"}, {"centerFrequency", 100.0}, {"bandwidth", 10.0}}},
             {"precision", {{"metric", "relative-rms"}, {"tolerance", 0.05}}},
             {"references", {"analytical", "digital", "simulated"}}},
            {{"id", "combine"},
             {"kind", "weighted-combination"},
             {"inputs", {"a", "b"}},
             {"outputs", {"s"}},
             {"parameters", {{"weights", {1.0, -1.0}}}},
             {"precision", {{"metric", "absolute-error"}, {"tolerance", 0.02}}},
             {"references", {"analytical", "simulated"}}}}},
          {"sequences", {{{"id", "filter-only"}, {"steps", {{{"operation", "select"}}}}}}}}},
        {"devices", {mechanical, acoustic}},
        {"configurations",
         {{{"id", "coupled"}, {"device", "mech-pair"}, {"name", "coupled"}},
          {{"id", "uncoupled"}, {"device", "mech-pair"}, {"name", "coupling spring removed"}, {"disabledCouplings", {"k12"}}},
          {{"id", "detuned"}, {"device", "mech-pair"}, {"nodeParameters", {{"r2", {{"stiffness", {{"value", 45.0}, {"unit", "kN/m"}}}}}}}},
          {{"id", "acoustic"}, {"device", "helmholtz-pair"}}}},
        {"encodings",
         {{{"id", "amp-ab"}, {"kind", "amplitude"}, {"representation", "a"}, {"device", "mech-pair"}, {"channels", {"in1"}},
           {"parameters", {{"referenceAmplitude", 1.0}, {"signed", true}, {"carrierFrequency", 100.0}}}}}},
        {"excitations",
         {{{"id", "drive"}, {"kind", "harmonic"}, {"device", "mech-pair"}, {"channels", {"in1", "in2"}}, {"phaseReference", "in1"},
           {"parameters", {{"frequency", 100.0}, {"amplitudes", {1.0, 1.0}}, {"phases", {0.0, 3.141592653589793}}}}}}},
        {"readouts",
         {{{"id", "displacements"},
           {"device", "mech-pair"},
           {"sensors", {{{"id", "s1"}, {"channel", "out1"}, {"kind", "linear"},
                         {"parameters", {{"noiseRms", {{"value", 0.1}, {"unit", "um"}}}, {"bits", 16}, {"range", 0.001}, {"phaseUncertainty", 0.01}}}},
                        {{"id", "s2"}, {"channel", "out2"}, {"kind", "ideal"}}}},
           {"sampling", {{"rate", 8000.0}, {"duration", 1.0}}},
           {"decoding", "amplitude"},
           {"calibration", "cal-1"}}}},
        {"calibrations",
         {{{"id", "cal-1"}, {"readout", "displacements"}, {"label", "synthetic"}, {"channels", {{"s1", {{"gain", 1.0}, {"gainUncertainty", 0.01}, {"phase", 0.0}}}}}}}},
        {"noiseModels", {{{"id", "bench-noise"}, {"seed", 7}, {"sources", {{{"kind", "sensor"}, {"target", "s1"}, {"parameters", {{"rms", 1e-7}}}}}}}}},
        {"uncertaintyModels",
         {{{"id", "tolerances"}, {"method", "monte-carlo"}, {"samples", 100}, {"seed", 3},
           {"parameters", {{{"path", "node:r1.stiffness"}, {"distribution", "normal"}, {"spread", 0.01}},
                           {{"path", "coupling:k12.stiffness"}, {"distribution", "uniform"}, {"spread", 0.05}}}}}}},
        {"references", {{{"id", "select-digital"}, {"operation", "select"}, {"method", "digital"}}, {{"id", "combine-exact"}, {"operation", "combine"}, {"method", "analytical"}}}},
        {"benchmarks",
         {{{"id", "filter-bench"},
           {"operations", {"select"}},
           {"configurations", {"coupled", "detuned"}},
           {"metrics", {"relative-rms", "phase-error", "latency"}},
           {"conditions", {{"temperature", "20 degC"}}},
           {"boundary", {{"included", {"excitation", "sensing", "digitization"}}, {"note", "figures are entered when measured"}}},
           {"repeats", 3}}}},
        {"validations",
         {{{"id", "planned-validation"},
           {"configuration", "coupled"},
           {"datasets", {{{"id", "fit-run"}, {"role", "calibration"}, {"label", "synthetic"}}, {{"id", "check-run"}, {"role", "validation"}, {"label", "synthetic"}}}}}}}};
}

// --- the material references (Prompt 37, RES-PHC-055) ------------------------------------------

bool hasMaterialConfiguration(const PhysicalComputingDesign& design)
{
    for (const auto& d : design.devices)
        if (!d.programmableElements.empty())
            return true;
    for (const auto& c : design.configurations)
        if (!c.materialStates.empty())
            return true;
    return false;
}

MaterialReferenceReport checkMaterialReferences(const PhysicalComputingDesign& design, const fpcm::Workspace& w)
{
    MaterialReferenceReport out;
    auto issue = [&](std::string path, std::string message) { out.issues.push_back({std::move(path), std::move(message)}); };
    auto fmt = [](double v) {
        std::ostringstream s;
        s << v;
        return s.str();
    };
    // The region's material and its mechanism, or why not.
    struct Resolved {
        const fpcm::ProgrammableRegion* region = nullptr;
        const fpcm::FieldResponsiveMaterial* material = nullptr;
        const fpcm::Mechanism* mechanism = nullptr;
    };
    auto resolve = [&](const std::string& id, const std::string& path) {
        Resolved r;
        r.region = w.region(id);
        if (!r.region) {
            issue(path, "the programmable region '" + id + "' is not in the project's field-programmable materials");
            return r;
        }
        r.material = w.material(r.region->material);
        if (!r.material) {
            issue(path, "the region '" + id + "' names the material '" + r.region->material + "', which is not defined");
            return r;
        }
        r.mechanism = fpcm::findMechanism(r.material->mechanism);
        if (!r.mechanism)
            issue(path, "the material " + r.material->id + " names the unknown mechanism '" + r.material->mechanism + "'");
        return r;
    };
    auto revision = [&](const std::string& recorded, const fpcm::FieldResponsiveMaterial& m, const std::string& path, const char* what) {
        const std::string current = m.revision();
        if (recorded.empty())
            issue(path, std::string("the ") + what + " records the revision of the material " + m.id + " it was made for (now " + current + ")");
        else if (recorded != current)
            out.stale.push_back({path, std::string("the ") + what + " was made for revision " + recorded + " of " + m.id + "; the material is now at " +
                                           current + ": recompute before using it"});
    };
    auto cellsFit = [&](const std::vector<int>& cells, const fpcm::ProgrammableRegion& region, const std::string& path) {
        for (int cell : cells)
            if (cell >= region.cellCount())
                issue(path + ".cells", "the region '" + region.id + "' has " + std::to_string(region.cellCount()) + " cells: there is no cell " +
                                           std::to_string(cell));
    };

    for (size_t di = 0; di < design.devices.size(); ++di) {
        const PhysicalComputingDevice& dev = design.devices[di];
        for (size_t i = 0; i < dev.programmableElements.size(); ++i) {
            const ProgrammableElement& e = dev.programmableElements[i];
            const std::string q = "devices[" + std::to_string(di) + "].programmableElements[" + std::to_string(i) + "]";
            const Resolved r = resolve(e.region, q);
            if (!r.region)
                continue;
            cellsFit(e.cells, *r.region, q);
            if (!r.material || !r.mechanism)
                continue;
            if (r.mechanism->status != "implemented") {
                std::string missing;
                for (const auto& m : r.mechanism->missing)
                    missing += (missing.empty() ? "" : "; ") + m;
                issue(q, "the mechanism " + r.mechanism->id + " of " + r.material->id + " is an interface, not implemented" +
                             (missing.empty() ? std::string() : " (missing: " + missing + ")") + ": it cannot program a network");
            }
            const KindSpec* g = findKind(CatalogSection::ProgrammableGeometry, e.geometry);
            const std::string property = g ? g->extra.value("property", std::string()) : std::string();
            if (!property.empty() && std::none_of(r.mechanism->changes.begin(), r.mechanism->changes.end(),
                                                  [&](const fpcm::PropertyChange& c) { return c.property == property; }))
                issue(q, "the mechanism " + r.mechanism->id + " does not change " + property + ", which the geometry " + e.geometry + " needs");
            revision(e.materialRevision, *r.material, q, "element");
        }
    }

    for (size_t ci = 0; ci < design.configurations.size(); ++ci) {
        const Configuration& c = design.configurations[ci];
        const PhysicalComputingDevice* dev = design.device(c.device);
        if (!dev)
            continue;
        const std::string p = "configurations[" + std::to_string(ci) + "]";
        for (size_t i = 0; i < c.materialStates.size(); ++i) {
            const MaterialStateSetting& s = c.materialStates[i];
            const std::string q = p + ".materialStates[" + std::to_string(i) + "]";
            const Resolved r = resolve(s.region, q);
            if (!r.region)
                continue;
            cellsFit(s.cells, *r.region, q);
            if (!r.material)
                continue;
            const fpcm::FieldResponsiveMaterial& m = *r.material;
            if (!s.snapshot.empty()) {
                const auto snap = std::find_if(w.history.begin(), w.history.end(), [&](const fpcm::StateSnapshot& x) { return x.id == s.snapshot; });
                if (snap == w.history.end())
                    issue(q, "the state snapshot '" + s.snapshot + "' is not in the project's field-programmable materials");
                else if (snap->region != s.region)
                    issue(q, "the state snapshot '" + s.snapshot + "' is of the region '" + snap->region + "', not '" + s.region + "'");
                else if (snap->kind != "commanded")
                    issue(q, "a configuration commands a state: the snapshot '" + s.snapshot + "' is " + snap->kind);
                else if (snap->materialRevision != m.revision())
                    out.stale.push_back({q, "the state snapshot '" + s.snapshot + "' was made for revision " + snap->materialRevision + " of " + m.id +
                                                "; the material is now at " + m.revision()});
            }
            for (const auto& [channelId, value] : s.controls) {
                const std::string cq = q + ".controls." + channelId;
                const fpcm::ControlChannel* channel = w.channel(channelId);
                if (!channel) {
                    issue(cq, "'" + channelId + "' is not a control channel of the project's field-programmable materials");
                    continue;
                }
                const auto input = std::find_if(m.controls.begin(), m.controls.end(), [&](const fpcm::ControlInput& x) { return x.id == channel->input; });
                if (input == m.controls.end()) {
                    issue(cq, "the channel drives '" + channel->input + "', which is not a control input of the material " + m.id);
                    continue;
                }
                if (!r.region->electrodes.empty() && std::none_of(r.region->electrodes.begin(), r.region->electrodes.end(),
                                                                  [&](const fpcm::Electrode& el) { return el.channel == channelId; }))
                    issue(cq, "no electrode of the region '" + r.region->id + "' is connected to the channel " + channelId);
                if ((channel->minimum && value < *channel->minimum) || (channel->maximum && value > *channel->maximum))
                    issue(cq, fmt(value) + " " + input->unit + " is outside the channel's range");
                const fpcm::Envelope env = m.envelope.classify(input->kind, value);
                if (env == fpcm::Envelope::Unsupported)
                    issue(cq, fmt(value) + " " + input->unit + " of " + input->kind + " is unsupported by " + m.id +
                                  " (beyond its hard limit, or it states no limit for it)");
                else if (env != fpcm::Envelope::Validated)
                    out.warnings.push_back({cq, fmt(value) + " " + input->unit + " of " + input->kind + " is " + std::string(fpcm::toString(env)) +
                                                    " for " + m.id});
            }
            if (s.shunt && std::none_of(m.controls.begin(), m.controls.end(), [](const fpcm::ControlInput& x) { return x.kind == "shunt-impedance"; }))
                issue(q + ".shunt", "the material " + m.id + " takes no shunt: none of its control inputs is a shunt-impedance");
            revision(s.materialRevision, m, q, "setting");
        }
        // Every cell of every element has a setting: the region's cell count is known here.
        for (const ProgrammableElement& e : dev->programmableElements) {
            const fpcm::ProgrammableRegion* region = w.region(e.region);
            if (!region || !e.cells.empty())
                continue;
            for (int cell = 0; cell < region->cellCount(); ++cell) {
                const bool set = std::any_of(c.materialStates.begin(), c.materialStates.end(), [&](const MaterialStateSetting& s) {
                    return s.region == e.region && (s.cells.empty() || std::find(s.cells.begin(), s.cells.end(), cell) != s.cells.end());
                });
                if (!set)
                    issue(p, "the configuration states no material state of cell " + std::to_string(cell) + " of '" + e.region + "' (element " + e.id + ")");
            }
        }
    }
    return out;
}

}  // namespace resonant::computing
