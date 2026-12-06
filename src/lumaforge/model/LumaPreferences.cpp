#include "LumaPreferences.h"

#include "ChoiceCatalog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;

namespace {

void readEnum(const json& j, const char* key, std::string& out, const std::vector<std::string>& allowed, std::vector<std::string>* notes)
{
    if (!j.contains(key))
        return;
    if (j[key].is_string() && std::find(allowed.begin(), allowed.end(), j[key].get<std::string>()) != allowed.end()) {
        out = j[key].get<std::string>();
        return;
    }
    if (notes)
        notes->push_back(std::string("preference '") + key + "' ignored: not one of the allowed values");
}

std::vector<std::string> idsOf(const std::vector<Choice>& choices)
{
    std::vector<std::string> ids;
    for (const Choice& c : choices)
        ids.push_back(c.id);
    return ids;
}

void readLength(const json& j, const char* key, double& out, std::vector<std::string>* notes)
{
    if (!j.contains(key))
        return;
    if (j[key].is_number() && std::isfinite(j[key].get<double>()) && j[key].get<double>() > 0.0 && j[key].get<double>() <= 1000.0) {
        out = j[key].get<double>();
        return;
    }
    if (notes)
        notes->push_back(std::string("preference '") + key + "' ignored: not a length between 0 and 1000 m");
}

}  // namespace

json LumaPreferences::toJson() const
{
    return {{"theme", theme},
            {"units", units},
            {"defaultLight", defaultLight},
            {"defaultMaterial", defaultMaterial},
            {"defaultProjection", defaultProjection},
            {"defaultDistance", defaultDistance},
            {"defaultSize", defaultSize},
            {"defaultQuality", defaultQuality},
            {"compute", compute},
            {"advancedMode", advancedMode},
            {"recentLimit", recentLimit},
            {"projectFolder", projectFolder},
            {"examplesFolder", examplesFolder},
            {"logLevel", logLevel},
            {"logToFile", logToFile}};
}

LumaPreferences LumaPreferences::fromJson(const json& j, std::vector<std::string>* notes)
{
    LumaPreferences p;
    if (!j.is_object())
        return p;
    readEnum(j, "theme", p.theme, {"dark", "light"}, notes);
    readEnum(j, "units", p.units, {"mm", "cm", "m"}, notes);
    readEnum(j, "defaultLight", p.defaultLight, idsOf(lightPresets()), notes);
    readEnum(j, "defaultMaterial", p.defaultMaterial, idsOf(materialChoices()), notes);
    readEnum(j, "defaultProjection", p.defaultProjection, idsOf(projectionPresets()), notes);
    readLength(j, "defaultDistance", p.defaultDistance, notes);
    readLength(j, "defaultSize", p.defaultSize, notes);
    readEnum(j, "defaultQuality", p.defaultQuality, qualityLevels(), notes);
    readEnum(j, "compute", p.compute, {"cpu", "gpu"}, notes);
    readEnum(j, "logLevel", p.logLevel, {"debug", "info", "warning", "error"}, notes);
    if (j.contains("advancedMode") && j["advancedMode"].is_boolean())
        p.advancedMode = j["advancedMode"].get<bool>();
    if (j.contains("logToFile") && j["logToFile"].is_boolean())
        p.logToFile = j["logToFile"].get<bool>();
    if (j.contains("recentLimit") && j["recentLimit"].is_number_integer())
        p.recentLimit = std::clamp(j["recentLimit"].get<int>(), 0, 50);
    if (j.contains("projectFolder") && j["projectFolder"].is_string())
        p.projectFolder = j["projectFolder"].get<std::string>();
    if (j.contains("examplesFolder") && j["examplesFolder"].is_string())
        p.examplesFolder = j["examplesFolder"].get<std::string>();
    return p;
}

void LumaPreferences::applyTo(LumaProject& project) const
{
    project.light.preset = defaultLight;
    project.design.material = defaultMaterial;
    project.projection.preset = defaultProjection;
    project.projection.distance = defaultDistance;
    project.projection.size = defaultSize;
    project.design.quality = defaultQuality;
}

std::string formatLength(double metres, const std::string& units)
{
    double value = metres * 1000.0;
    const char* unit = "mm";
    if (units == "cm") {
        value = metres * 100.0;
        unit = "cm";
    } else if (units == "m") {
        value = metres;
        unit = "m";
    }
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.4g %s", value, unit);
    return buffer;
}

}  // namespace lumaforge
