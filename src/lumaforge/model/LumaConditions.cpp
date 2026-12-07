#include "LumaConditions.h"

#include <cmath>
#include <set>

namespace lumaforge {

using nlohmann::json;

json IlluminationConditionSettings::toJson() const
{
    json t = lumaforge::toJson(target);
    // The size is the project's; the condition holds what the light should draw.
    for (const char* key : {"width", "height", "image", "imageName", "processing", "fit"})
        t.erase(key);
    return {{"id", id}, {"name", name}, {"light", light}, {"target", t}, {"weight", weight}};
}

namespace {

Result<IlluminationConditionSettings> parseCondition(const json& j, std::size_t index)
{
    using R = Result<IlluminationConditionSettings>;
    const std::string where = "design.advanced.conditions[" + std::to_string(index) + "]";
    if (!j.is_object())
        return R::failure(where + " is an object");
    IlluminationConditionSettings c;
    c.id = j.value("id", std::string());
    if (c.id.empty() || c.id.size() > 64)
        return R::failure(where + ".id: a name of 1 to 64 characters");
    c.name = j.value("name", std::string());
    if (c.name.size() > 120)
        return R::failure(where + ".name is longer than 120 characters");
    c.light = j.value("light", json::object());
    if (!c.light.is_object())
        return R::failure(where + ".light: the light's parameters that differ from the project's, by id");
    for (auto it = c.light.begin(); it != c.light.end(); ++it)
        if (!it.value().is_number() || !std::isfinite(it.value().get<double>()))
            return R::failure(where + ".light." + it.key() + ": a number in SI units");
    const json t = j.value("target", json::object());
    if (!t.is_object())
        return R::failure(where + ".target is an object");
    for (const char* key : {"image", "imageName", "processing"})
        if (t.contains(key))
            return R::failure(where + ".target: a further condition's target is a text, a pattern or a custom definition, not an imported "
                                      "picture");
    auto target = targetFromJson(t, TargetSettings{});
    if (!target)
        return R::failure(where + "." + target.message());
    c.target = target.take();
    if (c.target.kind != "text" && c.target.kind != "pattern" && c.target.kind != "custom")
        return R::failure(where + ".target.kind: text, pattern or custom");
    c.weight = j.value("weight", 1.0);
    if (!j.value("weight", json(1.0)).is_number() || !(c.weight >= 0.1 && c.weight <= 10.0))
        return R::failure(where + ".weight: from 0.1 to 10");
    return c;
}

}  // namespace

Status validateConditions(const json& conditions)
{
    if (!conditions.is_array())
        return Status::failure("design.advanced.conditions is a list of further illumination conditions");
    if (conditions.size() > std::size_t(kMaxExtraConditions))
        return Status::failure("design.advanced.conditions: at most " + std::to_string(kMaxExtraConditions) +
                               " further conditions (four pictures in all) in this version");
    std::set<std::string> ids;
    for (std::size_t k = 0; k < conditions.size(); ++k) {
        auto c = parseCondition(conditions[k], k);
        if (!c)
            return Status::failure(c.message());
        if (!ids.insert(c.value().id).second)
            return Status::failure("design.advanced.conditions: two conditions are called '" + c.value().id + "'");
    }
    return Status::success();
}

std::vector<IlluminationConditionSettings> extraConditions(const LumaProject& project)
{
    std::vector<IlluminationConditionSettings> out;
    const auto it = project.design.advanced.find("conditions");
    if (it == project.design.advanced.end() || !validateConditions(*it))
        return out;
    for (std::size_t k = 0; k < it->size(); ++k)
        out.push_back(parseCondition((*it)[k], k).take());
    return out;
}

bool hasConditions(const LumaProject& project) { return !extraConditions(project).empty(); }

LumaProject conditionProject(const LumaProject& project, std::size_t k)
{
    LumaProject p = project;
    p.design.advanced.erase("conditions");
    const std::vector<IlluminationConditionSettings> extra = extraConditions(project);
    if (k == 0 || k > extra.size())
        return p;
    const IlluminationConditionSettings& c = extra[k - 1];
    for (auto it = c.light.begin(); it != c.light.end(); ++it)
        p.light.parameters[it.key()] = it.value();
    TargetSettings t = c.target;
    t.width = project.target.width;
    t.height = project.target.height;
    t.processing = json::array();
    t.image.clear();
    t.imageName.clear();
    p.target = t;
    return p;
}

std::string conditionName(const LumaProject& project, std::size_t k)
{
    if (k == 0)
        return "Your light";
    const std::vector<IlluminationConditionSettings> extra = extraConditions(project);
    if (k > extra.size())
        return {};
    return extra[k - 1].name.empty() ? extra[k - 1].id : extra[k - 1].name;
}

json conditionsJson(const LumaProject& project)
{
    json list = json::array();
    const std::vector<IlluminationConditionSettings> extra = extraConditions(project);
    for (std::size_t k = 0; k <= extra.size(); ++k) {
        const LumaProject c = conditionProject(project, k);
        list.push_back({{"index", k},
                        {"id", k == 0 ? std::string("light") : extra[k - 1].id},
                        {"name", conditionName(project, k)},
                        {"light", lumaforge::toJson(c.light)},
                        {"target", lumaforge::toJson(c.target)},
                        {"weight", k == 0 ? project.design.advanced.value("conditionWeight", 1.0) : extra[k - 1].weight}});
    }
    return {{"conditions", list}, {"max", kMaxExtraConditions + 1}};
}

IlluminationConditionSettings textCondition(const std::string& id, const std::string& text, double tilt)
{
    IlluminationConditionSettings c;
    c.id = id;
    c.name = "The light at " + std::to_string(int(std::lround(tilt * 180.0 / M_PI))) + "°";
    c.light = {{"tilt", tilt}};
    c.target.kind = "text";
    c.target.text = text;
    return c;
}

}  // namespace lumaforge
