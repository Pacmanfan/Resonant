#include "LumaProject.h"

#include "ChoiceCatalog.h"
#include "DiffractiveDesign.h"
#include "FabricationEngineering.h"
#include "HybridBench.h"
#include "LumaVersion.h"
#include "TargetProcessing.h"

#include "foundation/Id.h"
#include "foundation/Time.h"
#include "foundation/Version.h"
#include "laboratory/Sha256.h"

#include <algorithm>
#include <cmath>

namespace lumaforge {

using nlohmann::json;

namespace {

template <typename T>
Result<T> fail(const std::string& message)
{
    return Result<T>::failure(message);
}

bool contains(const std::vector<std::string>& values, const std::string& value)
{
    return std::find(values.begin(), values.end(), value) != values.end();
}

// Reads an optional string field into `out`; an enumerated field is checked against `allowed`.
Status readString(const json& j, const char* section, const char* key, std::string& out, const std::vector<std::string>* allowed = nullptr)
{
    if (!j.contains(key))
        return Status::success();
    if (!j[key].is_string())
        return Status::failure(std::string(section) + "." + key + " must be a string");
    std::string value = j[key].get<std::string>();
    if (allowed && !contains(*allowed, value))
        return Status::failure(std::string(section) + "." + key + ": unknown value '" + value + "'");
    out = std::move(value);
    return Status::success();
}

Status readChoice(const json& j, const char* section, const char* key, std::string& out, const std::vector<Choice>& choices)
{
    std::vector<std::string> ids;
    for (const Choice& c : choices)
        ids.push_back(c.id);
    return readString(j, section, key, out, &ids);
}

Status readLength(const json& j, const char* section, const char* key, double& out)
{
    if (!j.contains(key))
        return Status::success();
    if (!j[key].is_number())
        return Status::failure(std::string(section) + "." + key + " must be a number (metres)");
    const double value = j[key].get<double>();
    if (!std::isfinite(value) || value <= 0.0 || value > 1000.0)
        return Status::failure(std::string(section) + "." + key + " must be a length between 0 and 1000 m");
    out = value;
    return Status::success();
}

Status readObject(const json& j, const char* section, const char* key, json& out, bool array = false)
{
    if (!j.contains(key))
        return Status::success();
    if (array ? !j[key].is_array() : !j[key].is_object())
        return Status::failure(std::string(section) + "." + key + (array ? " must be an array" : " must be an object"));
    out = j[key];
    return Status::success();
}

#define LF_TRY(expression)                                \
    do {                                                  \
        if (Status lf_status = (expression); !lf_status)  \
            return decltype(result)::failure(lf_status.message()); \
    } while (false)

}  // namespace

bool TargetSettings::hasContent() const
{
    if (kind == "text")
        return text.find_first_not_of(" \t\r\n") != std::string::npos;
    if (kind == "image")
        return !image.empty();
    if (kind == "pattern")
        return !pattern.empty();
    if (kind == "custom")
        return definition.is_object() && !definition.empty();
    return false;
}

const std::vector<std::string>& targetKinds()
{
    static const std::vector<std::string> v = {"none", "text", "image", "pattern", "custom"};
    return v;
}
const std::vector<std::string>& targetModes()
{
    static const std::vector<std::string> v = {"binary", "grayscale"};
    return v;
}
const std::vector<std::string>& qualityLevels()
{
    static const std::vector<std::string> v = {"preview", "design", "validation"};
    return v;
}
const std::vector<std::string>& designGoals()
{
    static const std::vector<std::string> v = {"balanced", "best-image", "best-brightness", "simplest"};
    return v;
}
const std::vector<std::string>& fabricationWorkflows()
{
    static const std::vector<std::string> v = {"none", "negative-mold", "positive-master"};
    return v;
}

const std::vector<std::string>& projectKinds()
{
    static const std::vector<std::string> v = {"freeform", "diffractive", "hologram", "hybrid"};
    return v;
}

json toJson(const TargetSettings& v)
{
    return {{"kind", v.kind},           {"mode", v.mode},   {"text", v.text},         {"weight", v.weight},
            {"pattern", v.pattern},     {"image", v.image}, {"imageName", v.imageName}, {"fit", v.fit},
            {"definition", v.definition}, {"width", v.width}, {"height", v.height},     {"processing", v.processing}};
}
json toJson(const LightSettings& v)
{
    return {{"preset", v.preset}, {"parameters", v.parameters}, {"sources", v.sources}};
}
json toJson(const ProjectionSettings& v)
{
    return {{"preset", v.preset}, {"distance", v.distance}, {"size", v.size}, {"advanced", v.advanced}};
}
json toJson(const DesignSettings& v)
{
    return {{"architecture", v.architecture}, {"material", v.material}, {"goal", v.goal}, {"quality", v.quality}, {"advanced", v.advanced}};
}
json toJson(const FabricationSettings& v)
{
    return {{"workflow", v.workflow}, {"advanced", v.advanced}};
}

Result<TargetSettings> targetFromJson(const json& j, const TargetSettings& base)
{
    Result<TargetSettings> result = base;
    if (!j.is_object())
        return fail<TargetSettings>("target must be an object");
    TargetSettings& v = result.value();
    LF_TRY(readString(j, "target", "kind", v.kind, &targetKinds()));
    LF_TRY(readString(j, "target", "mode", v.mode, &targetModes()));
    LF_TRY(readString(j, "target", "text", v.text));
    LF_TRY(readString(j, "target", "image", v.image));
    LF_TRY(readString(j, "target", "imageName", v.imageName));
    if (j.contains("pattern") && j["pattern"].is_string() && j["pattern"].get<std::string>().empty())
        v.pattern.clear();
    else
        LF_TRY(readChoice(j, "target", "pattern", v.pattern, patternChoices()));
    LF_TRY(readLength(j, "target", "width", v.width));
    LF_TRY(readLength(j, "target", "height", v.height));
    LF_TRY(readObject(j, "target", "processing", v.processing, true));
    static const std::vector<std::string> weights = {"light", "regular", "bold", "black"}, fits = {"contain", "stretch"};
    LF_TRY(readString(j, "target", "weight", v.weight, &weights));
    LF_TRY(readString(j, "target", "fit", v.fit, &fits));
    LF_TRY(readObject(j, "target", "definition", v.definition));
    if (v.text.size() > 200)
        return fail<TargetSettings>("target.text is longer than 200 characters");
    if (Status s = validateProcessing(v.processing); !s)
        return fail<TargetSettings>("target.processing: " + s.message());
    if (!v.definition.empty()) {
        const std::string k = v.definition.value("kind", std::string());
        if (k != "shapes" && k != "points" && k != "values")
            return fail<TargetSettings>("target.definition is an engine target specification of kind shapes, points or values");
    }
    return result;
}

Result<LightSettings> lightFromJson(const json& j, const LightSettings& base)
{
    Result<LightSettings> result = base;
    if (!j.is_object())
        return fail<LightSettings>("light must be an object");
    LF_TRY(readChoice(j, "light", "preset", result.value().preset, lightPresets()));
    LF_TRY(readObject(j, "light", "parameters", result.value().parameters));
    LF_TRY(readObject(j, "light", "sources", result.value().sources, true));
    return result;
}

Result<ProjectionSettings> projectionFromJson(const json& j, const ProjectionSettings& base)
{
    Result<ProjectionSettings> result = base;
    if (!j.is_object())
        return fail<ProjectionSettings>("projection must be an object");
    LF_TRY(readChoice(j, "projection", "preset", result.value().preset, projectionPresets()));
    LF_TRY(readLength(j, "projection", "distance", result.value().distance));
    LF_TRY(readLength(j, "projection", "size", result.value().size));
    LF_TRY(readObject(j, "projection", "advanced", result.value().advanced));
    return result;
}

Result<DesignSettings> designFromJson(const json& j, const DesignSettings& base)
{
    Result<DesignSettings> result = base;
    if (!j.is_object())
        return fail<DesignSettings>("design must be an object");
    LF_TRY(readChoice(j, "design", "architecture", result.value().architecture, architectures()));
    LF_TRY(readChoice(j, "design", "material", result.value().material, materialChoices()));
    LF_TRY(readString(j, "design", "goal", result.value().goal, &designGoals()));
    LF_TRY(readString(j, "design", "quality", result.value().quality, &qualityLevels()));
    LF_TRY(readObject(j, "design", "advanced", result.value().advanced));
    return result;
}

Result<FabricationSettings> fabricationFromJson(const json& j, const FabricationSettings& base)
{
    Result<FabricationSettings> result = base;
    if (!j.is_object())
        return fail<FabricationSettings>("fabrication must be an object");
    LF_TRY(readString(j, "fabrication", "workflow", result.value().workflow, &fabricationWorkflows()));
    LF_TRY(readObject(j, "fabrication", "advanced", result.value().advanced));
    return result;
}

LumaProject LumaProject::create(std::string name)
{
    LumaProject p;
    p.info.id = resonant::Id::generate().str();
    if (!name.empty())
        p.info.name = std::move(name);
    p.info.createdUtc = p.info.modifiedUtc = resonant::utcNowIso8601();
    return p;
}

json LumaProject::designSnapshot() const
{
    json snapshot = {{"target", toJson(target)}, {"light", toJson(light)},           {"projection", toJson(projection)},
                     {"design", toJson(design)}, {"fabrication", toJson(fabrication)}, {"assembly", assembly}};
    if (kind != "freeform") {
        snapshot["kind"] = kind;
        snapshot["diffractive"] = diffractive;
    }
    if (!fabricationEngineering.empty())
        snapshot["fabricationEngineering"] = fabricationEngineering;
    return snapshot;
}

Status LumaProject::restoreSnapshot(const json& snapshot)
{
    if (!snapshot.is_object())
        return Status::failure("a revision snapshot must be an object");
    auto t = targetFromJson(snapshot.value("target", json::object()));
    auto l = lightFromJson(snapshot.value("light", json::object()));
    auto p = projectionFromJson(snapshot.value("projection", json::object()));
    auto d = designFromJson(snapshot.value("design", json::object()));
    auto f = fabricationFromJson(snapshot.value("fabrication", json::object()));
    for (const Status& s : {t ? Status::success() : Status::failure(t.message()), l ? Status::success() : Status::failure(l.message()),
                            p ? Status::success() : Status::failure(p.message()), d ? Status::success() : Status::failure(d.message()),
                            f ? Status::success() : Status::failure(f.message())})
        if (!s)
            return s;
    target = t.take();
    light = l.take();
    projection = p.take();
    design = d.take();
    fabrication = f.take();
    assembly = snapshot.value("assembly", json::object());
    if (snapshot.contains("kind") && snapshot["kind"].is_string())
        kind = snapshot["kind"].get<std::string>();
    if (snapshot.contains("diffractive") && snapshot["diffractive"].is_object())
        diffractive = snapshot["diffractive"];
    if (snapshot.contains("fabricationEngineering") && snapshot["fabricationEngineering"].is_object())
        fabricationEngineering = snapshot["fabricationEngineering"];
    else
        fabricationEngineering = json::object();
    return Status::success();
}

json toDocument(const LumaProject& project)
{
    json files = json::array();
    for (const auto& [path, bytes] : project.blobs)
        files.push_back({{"path", path}, {"bytes", bytes.size()}, {"sha256", resonant::laboratory::sha256Hex(bytes)}});
    json revisions = json::array();
    for (const Revision& r : project.revisions)
        revisions.push_back({{"id", r.id},
                             {"parent", r.parent},
                             {"createdUtc", r.createdUtc},
                             {"summary", r.summary},
                             {"snapshot", r.snapshot},
                             {"metrics", r.metrics}});
    return {{"format", kProjectFormat},
            {"schemaVersion", kProjectSchemaVersion},
            {"application", {{"name", kLumaForgeName}, {"version", kLumaForgeVersion}}},
            {"software",
             {{"resonantCore", resonant::kApplicationVersion},
              {"opticalEngine", "RESONANT src/core/optics (ADR-000336)"},
              {"opticalSceneFormat", "resonant.optical-scene v1"},
              {"serviceApi", kServiceApiVersion}}},
            {"project",
             {{"id", project.info.id},
              {"name", project.info.name},
              {"createdUtc", project.info.createdUtc},
              {"modifiedUtc", project.info.modifiedUtc},
              {"origin", project.info.origin}}},
            {"kind", project.kind},
            {"workflow", {{"confirmed", json(std::vector<int>(project.confirmed.begin(), project.confirmed.end()))}}},
            {"target", toJson(project.target)},
            {"light", toJson(project.light)},
            {"projection", toJson(project.projection)},
            {"design", toJson(project.design)},
            {"fabrication", toJson(project.fabrication)},
            {"assembly", project.assembly},
            {"history", project.history},
            {"exports", project.exports},
            {"diffractive", project.diffractive},
            {"experiments", project.experiments},
            {"calibrations", project.calibrations},
            {"fabricationEngineering", project.fabricationEngineering},
            {"revisions", revisions},
            {"files", files},
            {"extensions", project.extensions}};
}

Result<LumaProject> fromDocument(const json& document, const std::map<std::string, std::string>& blobs)
{
    Result<LumaProject> result = LumaProject{};
    if (!document.is_object())
        return fail<LumaProject>("the project document is not a JSON object");
    if (document.value("format", std::string()) != kProjectFormat)
        return fail<LumaProject>("not a LumaForge project (format is not '" + std::string(kProjectFormat) + "')");
    if (!document.contains("schemaVersion") || !document["schemaVersion"].is_number_integer())
        return fail<LumaProject>("the project has no schemaVersion");
    if (document["schemaVersion"].get<int>() != kProjectSchemaVersion)
        return fail<LumaProject>("the project is schema version " + std::to_string(document["schemaVersion"].get<int>()) +
                                 "; this LumaForge reads version " + std::to_string(kProjectSchemaVersion));
    LumaProject& p = result.value();
    const json info = document.value("project", json::object());
    if (!info.is_object() || !info.contains("id") || !info["id"].is_string() || info["id"].get<std::string>().empty())
        return fail<LumaProject>("project.id is missing");
    p.info.id = info["id"].get<std::string>();
    LF_TRY(readString(info, "project", "name", p.info.name));
    LF_TRY(readString(info, "project", "createdUtc", p.info.createdUtc));
    LF_TRY(readString(info, "project", "modifiedUtc", p.info.modifiedUtc));
    LF_TRY(readString(info, "project", "origin", p.info.origin));

    const json workflow = document.value("workflow", json::object());
    for (const json& stage : workflow.value("confirmed", json::array())) {
        if (!stage.is_number_integer() || stage.get<int>() < 1 || stage.get<int>() > 6)
            return fail<LumaProject>("workflow.confirmed holds a stage that is not 1 to 6");
        p.confirmed.insert(stage.get<int>());
    }
    auto target = targetFromJson(document.value("target", json::object()));
    if (!target)
        return fail<LumaProject>(target.message());
    p.target = target.take();
    auto light = lightFromJson(document.value("light", json::object()));
    if (!light)
        return fail<LumaProject>(light.message());
    p.light = light.take();
    auto projection = projectionFromJson(document.value("projection", json::object()));
    if (!projection)
        return fail<LumaProject>(projection.message());
    p.projection = projection.take();
    auto design = designFromJson(document.value("design", json::object()));
    if (!design)
        return fail<LumaProject>(design.message());
    p.design = design.take();
    auto fabrication = fabricationFromJson(document.value("fabrication", json::object()));
    if (!fabrication)
        return fail<LumaProject>(fabrication.message());
    p.fabrication = fabrication.take();
    LF_TRY(readObject(document, "document", "assembly", p.assembly));
    LF_TRY(readObject(document, "document", "history", p.history, true));
    LF_TRY(readObject(document, "document", "exports", p.exports, true));
    LF_TRY(readObject(document, "document", "extensions", p.extensions));
    LF_TRY(readString(document, "document", "kind", p.kind, &projectKinds()));
    LF_TRY(readObject(document, "document", "diffractive", p.diffractive));
    LF_TRY(readObject(document, "document", "experiments", p.experiments, true));
    LF_TRY(readObject(document, "document", "calibrations", p.calibrations, true));
    LF_TRY(readObject(document, "document", "fabricationEngineering", p.fabricationEngineering));
    LF_TRY(validateFabricationEngineering(p.fabricationEngineering, p.calibrations));
    // The design of the project's kind: a hybrid assembly (HybridBench.h) or a diffractive design.
    if (!p.diffractive.empty() && p.kind == "hybrid") {
        if (auto a = HybridAssembly::fromJson(p.diffractive); !a)
            return fail<LumaProject>("hybrid assembly: " + a.message());
    } else if (!p.diffractive.empty()) {
        if (auto d = diffractiveDesignFromJson(p.diffractive); !d)
            return fail<LumaProject>("diffractive: " + d.message());
    }

    for (const json& r : document.value("revisions", json::array())) {
        if (!r.is_object() || !r.contains("id") || !r["id"].is_string())
            return fail<LumaProject>("a revision has no id");
        Revision revision;
        revision.id = r["id"].get<std::string>();
        LF_TRY(readString(r, "revision", "parent", revision.parent));
        LF_TRY(readString(r, "revision", "createdUtc", revision.createdUtc));
        LF_TRY(readString(r, "revision", "summary", revision.summary));
        revision.snapshot = r.value("snapshot", json::object());
        revision.metrics = r.value("metrics", json::object());
        p.revisions.push_back(std::move(revision));
    }

    // Every listed file must be present and intact; files the document does not list are not part of the project.
    for (const json& f : document.value("files", json::array())) {
        if (!f.is_object() || !f.contains("path") || !f["path"].is_string())
            return fail<LumaProject>("a file entry has no path");
        const std::string path = f["path"].get<std::string>();
        auto found = blobs.find(path);
        if (found == blobs.end())
            return fail<LumaProject>("the project's file '" + path + "' is missing from the package");
        if (f.contains("sha256") && f["sha256"].get<std::string>() != resonant::laboratory::sha256Hex(found->second))
            return fail<LumaProject>("the project's file '" + path + "' is damaged (its SHA-256 does not match)");
        p.blobs[path] = found->second;
    }
    if (p.target.kind == "image" && !p.target.image.empty() && !p.blobs.count(p.target.image))
        return fail<LumaProject>("target.image names '" + p.target.image + "', which the project does not contain");
    return result;
}

}  // namespace lumaforge
