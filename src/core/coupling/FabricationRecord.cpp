#include "coupling/FabricationRecord.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace resonant::coupling {
namespace {

using json = nlohmann::json;

json vecs(const std::vector<Vec3>& v)
{
    json a = json::array();
    for (const Vec3& x : v)
        a.push_back({x.x(), x.y(), x.z()});
    return a;
}

Result<std::vector<Vec3>> vecsFrom(const json& a, const std::string& what)
{
    using R = Result<std::vector<Vec3>>;
    if (!a.is_array())
        return R::failure(what + " must be a list of [x, y, z]");
    std::vector<Vec3> out;
    for (const auto& p : a) {
        if (!p.is_array() || p.size() != 3 || !p[0].is_number() || !p[1].is_number() || !p[2].is_number())
            return R::failure(what + " must be a list of [x, y, z]");
        out.emplace_back(p[0].get<double>(), p[1].get<double>(), p[2].get<double>());
    }
    return out;
}

std::string lower(std::string_view text)
{
    std::string s(text);
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

const char* kNoneModelled = "none modelled";
const char* kTemporary = "temporary arrangement held by the field";

Result<RecordValue> valueFrom(const json& j)
{
    using R = Result<RecordValue>;
    if (!j.is_object() || !j.contains("key") || !j.contains("value") || !j["value"].is_number())
        return R::failure("a value needs a key and a number");
    RecordValue v;
    v.key = j["key"].get<std::string>();
    v.unit = j.value("unit", "");
    v.value = j["value"].get<double>();
    v.uncertainty = j.contains("uncertainty") && j["uncertainty"].is_number() ? j["uncertainty"].get<double>() : -1.0;
    auto origin = evidenceOriginFrom(j.value("origin", ""));
    if (!origin)
        return R::failure("value " + v.key + ": " + origin.message());
    v.origin = origin.value();
    v.source = j.value("source", "");
    return v;
}

Result<std::vector<RecordValue>> valuesFrom(const json& a)
{
    using R = Result<std::vector<RecordValue>>;
    std::vector<RecordValue> out;
    if (!a.is_array())
        return R::failure("values must be a list");
    for (const auto& j : a) {
        auto v = valueFrom(j);
        if (!v)
            return R::failure(v.message());
        out.push_back(v.value());
    }
    return out;
}

json valuesJson(const std::vector<RecordValue>& values)
{
    json a = json::array();
    for (const RecordValue& v : values)
        a.push_back(v.toJson());
    return a;
}

}  // namespace

std::string toString(EvidenceOrigin origin)
{
    switch (origin) {
    case EvidenceOrigin::Stated:
        return "stated";
    case EvidenceOrigin::Simulated:
        return "simulated";
    case EvidenceOrigin::Measured:
        return "measured";
    }
    return "stated";
}

Result<EvidenceOrigin> evidenceOriginFrom(std::string_view text)
{
    if (text == "stated")
        return EvidenceOrigin::Stated;
    if (text == "simulated")
        return EvidenceOrigin::Simulated;
    if (text == "measured")
        return EvidenceOrigin::Measured;
    return Result<EvidenceOrigin>::failure("the evidence origin '" + std::string(text) + "' is none of stated, simulated, measured");
}

json RecordValue::toJson() const
{
    json j = {{"key", key}, {"unit", unit}, {"value", value}, {"origin", toString(origin)}, {"source", source}};
    if (uncertainty >= 0.0)
        j["uncertainty"] = uncertainty;
    return j;
}

const RecordValue* Feedstock::value(std::string_view key) const
{
    for (const auto* list : {&particle, &carrierValues})
        for (const RecordValue& v : *list)
            if (v.key == key)
                return &v;
    return nullptr;
}

double FieldProgramRecord::energy() const
{
    double e = 0.0;
    for (const FieldProgramStep& s : steps)
        e += s.energy;
    return e;
}

const std::vector<std::string>& researchOnlyConsolidations()
{
    static const std::vector<std::string> kinds = {"photopolymer cure", "photopolymerization", "thermal cure", "sintering", "binding",
                                                   "binder", "gelation", "polymerization", "crosslinking", "drying", "welding",
                                                   "ultrasonic welding", "electrodeposition", "compaction"};
    return kinds;
}

Result<Consolidation> consolidationFor(std::string_view mechanism)
{
    using R = Result<Consolidation>;
    const std::string m = lower(mechanism);
    if (m.empty() || m == "none" || m == kNoneModelled) {
        Consolidation c;
        c.mechanism = kNoneModelled;
        c.statement = "No consolidation is performed: no consolidation mechanism has a validated model in Resonant (photopolymer "
                      "cure, sintering, binding, gelation, polymerization and drying are research-only, RES-FPM-011). The "
                      "arrangement is not bonded.";
        return c;
    }
    const auto& kinds = researchOnlyConsolidations();
    if (std::find(kinds.begin(), kinds.end(), m) != kinds.end())
        return R::failure("refused: " + m + " has no model in Resonant (research-only, RES-FPM-011): no consolidation mechanism is "
                          "recorded without its model");
    return R::failure("refused: '" + std::string(mechanism) + "' is not a modelled consolidation mechanism: none is (RES-FPM-011)");
}

const std::vector<std::string>& fabricationOperations()
{
    static const std::vector<std::string> ops = {"O1 transport",
                                                 "O2 positioning and spatial organization",
                                                 "O3 orientation and alignment",
                                                 "O4 concentration and packing",
                                                 "O5 contact formation",
                                                 "O6 compaction and densification",
                                                 "O7 chemical or physical bonding",
                                                 "O8 thermal transformation and sintering",
                                                 "O9 polymerization and crosslinking",
                                                 "O10 consolidation and characterization",
                                                 "field removal"};
    return ops;
}

json RemovalDecay::toJson() const
{
    return {{"mode", mode},
            {"regime", regime},
            {"computedTime", computedTime},
            {"time", time},
            {"particleTimes", particleTimes},
            {"referenceTime", referenceTime},
            {"settlingSpeed", settlingSpeed},
            {"terminalSpeed", terminalSpeed},
            {"shapeDeviation", shapeDeviation},
            {"label", label},
            {"statement", statement}};
}

Result<RemovalDecay> RemovalDecay::fromJson(const json& j)
{
    using R = Result<RemovalDecay>;
    try {
        RemovalDecay d;
        d.mode = j.value("mode", "");
        d.regime = j.value("regime", "");
        d.computedTime = j.value("computedTime", 0.0);
        d.time = j.value("time", -1.0);
        d.particleTimes = j.value("particleTimes", std::vector<double>{});
        d.referenceTime = j.value("referenceTime", -1.0);
        d.settlingSpeed = j.value("settlingSpeed", 0.0);
        d.terminalSpeed = j.value("terminalSpeed", 0.0);
        d.shapeDeviation = j.value("shapeDeviation", 0.0);
        d.label = j.value("label", "");
        d.statement = j.value("statement", "");
        return d;
    } catch (const std::exception& e) {
        return R::failure(std::string("invalid stability: ") + e.what());
    }
}

Status FabricationRecord::validate() const
{
    if (feedstock.particleMaterial.empty() || feedstock.count < 1 || feedstock.carrier.empty())
        return Status::failure("the feedstock needs its particle material, count and carrier");
    if (program.steps.empty())
        return Status::failure("the field program has no steps");
    const auto& ops = fabricationOperations();
    for (const FieldProgramStep& s : program.steps) {
        if (std::find(ops.begin(), ops.end(), s.operation) == ops.end())
            return Status::failure("step '" + s.name + "': the operation '" + s.operation + "' is not one of the frame's (O1-O10, field removal)");
        if (s.model.empty())
            return Status::failure("step '" + s.name + "' does not name the model that computed it");
        if (s.operation.rfind("O7", 0) == 0 || s.operation.rfind("O8", 0) == 0 || s.operation.rfind("O9", 0) == 0 ||
            s.operation.rfind("O10", 0) == 0)
            return Status::failure("step '" + s.name + "': " + s.operation + " needs a modelled mechanism and none is modelled (RES-FPM-011)");
    }
    if (consolidation.mechanism != kNoneModelled)
        return Status::failure("refused: the consolidation '" + consolidation.mechanism +
                               "' has no model; the record's consolidation is \"none modelled\" (RES-FPM-011)");
    if (structure.geometry.empty())
        return Status::failure("the final structure has no geometry");
    if (structure.materials.size() != structure.geometry.size() || structure.radii.size() != structure.geometry.size())
        return Status::failure("the final structure needs a material and a radius for each particle");
    const std::string label = lower(structure.label);
    for (const char* word : {"permanent", "consolidated", "bonded", "solid structure", "stable material"})
        if (label.find(word) != std::string::npos && label.find("not " + std::string(word)) == std::string::npos)
            return Status::failure("refused: the final structure is labelled '" + structure.label +
                                   "' without a modelled retaining mechanism (RES-VMF-007)");
    if (structure.stability.time >= 0.0 && structure.label != kTemporary)
        return Status::failure("the arrangement leaves its tolerance without the field: it is a " + std::string(kTemporary) +
                               ", not '" + structure.label + "'");
    return Status::success();
}

json FabricationRecord::toJson() const
{
    json steps = json::array();
    for (const FieldProgramStep& s : program.steps)
        steps.push_back({{"name", s.name},
                         {"operation", s.operation},
                         {"start", s.start},
                         {"duration", s.duration},
                         {"energy", s.energy},
                         {"results", s.results},
                         {"model", s.model},
                         {"validity", s.validity}});
    json structureJson = {{"geometry", vecs(structure.geometry)},
                          {"materials", structure.materials},
                          {"radii", structure.radii},
                          {"packingFraction", structure.packingFraction ? json(*structure.packingFraction) : json(nullptr)},
                          {"packingNote", structure.packingNote},
                          {"label", structure.label},
                          {"stability", structure.stability.toJson()},
                          {"origin", toString(structure.origin)},
                          {"provenance", structure.provenance}};
    return {{"format", kFabricationRecordFormat},
            {"version", kFabricationRecordVersion},
            {"id", id},
            {"name", name},
            {"created", created},
            {"feedstock",
             {{"particleMaterial", feedstock.particleMaterial},
              {"shape", feedstock.shape},
              {"count", feedstock.count},
              {"particle", valuesJson(feedstock.particle)},
              {"carrier", feedstock.carrier},
              {"carrierValues", valuesJson(feedstock.carrierValues)}}},
            {"fieldProgram",
             {{"family", program.family},
              {"sources", program.sources},
              {"adapter", program.adapter},
              {"reference", program.reference},
              {"energy", program.energy()},
              {"steps", steps}}},
            {"consolidation",
             {{"mechanism", consolidation.mechanism},
              {"statement", consolidation.statement},
              {"conditions", consolidation.conditions},
              {"energy", consolidation.energy},
              {"time", consolidation.time}}},
            {"finalStructure", structureJson},
            {"assumptions", assumptions}};
}

Result<FabricationRecord> FabricationRecord::fromJson(const json& d)
{
    using R = Result<FabricationRecord>;
    try {
        if (d.value("format", "") != kFabricationRecordFormat)
            return R::failure(std::string("not a fabrication record (format ") + kFabricationRecordFormat + ")");
        if (d.value("version", 0) != kFabricationRecordVersion)
            return R::failure("fabrication record version " + std::to_string(d.value("version", 0)) + " is not supported (1)");
        FabricationRecord r;
        r.id = d.value("id", "");
        r.name = d.value("name", "");
        r.created = d.value("created", "");
        const json& f = d.at("feedstock");
        r.feedstock.particleMaterial = f.value("particleMaterial", "");
        r.feedstock.shape = f.value("shape", "sphere");
        r.feedstock.count = f.value("count", 0);
        r.feedstock.carrier = f.value("carrier", "");
        auto pv = valuesFrom(f.value("particle", json::array()));
        if (!pv)
            return R::failure("feedstock: " + pv.message());
        r.feedstock.particle = pv.value();
        auto cv = valuesFrom(f.value("carrierValues", json::array()));
        if (!cv)
            return R::failure("feedstock: " + cv.message());
        r.feedstock.carrierValues = cv.value();
        const json& p = d.at("fieldProgram");
        r.program.family = p.value("family", "");
        r.program.sources = p.value("sources", "");
        r.program.adapter = p.value("adapter", "");
        r.program.reference = p.value("reference", json::object());
        for (const auto& s : p.value("steps", json::array()))
            r.program.steps.push_back(FieldProgramStep{s.value("name", ""), s.value("operation", ""), s.value("start", 0.0),
                                                       s.value("duration", 0.0), s.value("energy", 0.0), s.value("results", json::object()),
                                                       s.value("model", ""), s.value("validity", "")});
        const json& c = d.at("consolidation");
        r.consolidation.mechanism = c.value("mechanism", "");
        r.consolidation.statement = c.value("statement", "");
        r.consolidation.conditions = c.value("conditions", json::object());
        r.consolidation.energy = c.value("energy", 0.0);
        r.consolidation.time = c.value("time", 0.0);
        const json& s = d.at("finalStructure");
        auto geometry = vecsFrom(s.value("geometry", json::array()), "the geometry");
        if (!geometry)
            return R::failure(geometry.message());
        r.structure.geometry = geometry.value();
        r.structure.materials = s.value("materials", std::vector<std::string>{});
        r.structure.radii = s.value("radii", std::vector<double>{});
        if (s.contains("packingFraction") && s["packingFraction"].is_number())
            r.structure.packingFraction = s["packingFraction"].get<double>();
        r.structure.packingNote = s.value("packingNote", "");
        r.structure.label = s.value("label", "");
        auto stability = RemovalDecay::fromJson(s.value("stability", json::object()));
        if (!stability)
            return R::failure(stability.message());
        r.structure.stability = stability.value();
        auto origin = evidenceOriginFrom(s.value("origin", ""));
        if (!origin)
            return R::failure("final structure: " + origin.message());
        r.structure.origin = origin.value();
        r.structure.provenance = s.value("provenance", "");
        r.assumptions = d.value("assumptions", std::vector<std::string>{});
        if (Status v = r.validate(); !v)
            return R::failure(v.message());
        return r;
    } catch (const std::exception& e) {
        return R::failure(std::string("invalid fabrication record: ") + e.what());
    }
}

materialstate::StateRecord processStateRecord(const FabricationRecord& record)
{
    materialstate::StateRecord s;
    s.id = record.id.empty() ? "fabrication" : record.id;
    s.name = record.name.empty() ? "fabrication record" : record.name;
    s.model = record.program.adapter;
    s.kind = "process";
    s.material = record.feedstock.particleMaterial;
    s.region = record.feedstock.carrier;
    s.created = record.created;
    s.settings = {{"fabricationRecord", kFabricationRecordFormat},
                  {"consolidation", record.consolidation.mechanism},
                  {"variables",
                   json::array({materialstate::StateVariable{"position", "particle position", "m", materialstate::VariableClass::Reversible,
                                                             "held only while the field acts"}
                                    .toJson()})}};
    for (const FieldProgramStep& step : record.program.steps)
        s.history.push_back({{"step", step.name}, {"time", step.start + step.duration}, {"operation", step.operation}, {"energy", step.energy}});
    s.final = {{"position", vecs(record.structure.geometry)}, {"material", record.structure.materials}, {"radius", record.structure.radii}};
    s.summary = {{"label", record.structure.label}, {"stability", record.structure.stability.toJson()}};
    s.committable = json::array();  // no consolidated material: nothing to commit
    return s;
}

}  // namespace resonant::coupling
