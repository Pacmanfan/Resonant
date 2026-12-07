#include "ExampleCatalog.h"

#include "foundation/Id.h"
#include "foundation/Time.h"

#include <fstream>
#include <set>
#include <sstream>

namespace lumaforge {

namespace fs = std::filesystem;
using nlohmann::json;

const ExampleEntry* ExampleCatalog::find(const std::string& id) const
{
    for (const ExampleEntry& e : entries)
        if (e.id == id)
            return &e;
    return nullptr;
}

json ExampleCatalog::toJson() const
{
    json list = json::array();
    for (const ExampleEntry& e : entries)
        list.push_back({{"id", e.id},
                        {"name", e.name},
                        {"category", e.category},
                        {"description", e.description},
                        {"difficulty", e.difficulty},
                        {"light", e.light},
                        {"opticalType", e.opticalType},
                        {"learn", e.learn},
                        {"thumbnail", e.thumbnail},
                        {"status", e.status},
                        {"statusNote", e.statusNote},
                        {"expected", e.expected.is_object() ? e.expected : json(nullptr)}});
    return list;
}

Result<ExampleCatalog> loadExampleCatalog(const fs::path& root)
{
    using R = Result<ExampleCatalog>;
    std::ifstream in(root / "catalog.json");
    if (!in)
        return R::failure("the example library has no catalog.json");
    std::stringstream text;
    text << in.rdbuf();
    json j = json::parse(text.str(), nullptr, false);
    if (j.is_discarded() || !j.is_object())
        return R::failure("the example catalogue is not valid JSON");
    if (j.value("format", std::string()) != "lumaforge-example-catalog")
        return R::failure("the example catalogue's format is not 'lumaforge-example-catalog'");
    ExampleCatalog catalog;
    catalog.root = root;
    std::set<std::string> ids;
    const json examples = j.value("examples", json::array());
    for (const json& e : examples) {
        if (!e.is_object() || !e.contains("id") || !e["id"].is_string() || !e.contains("name") || !e["name"].is_string())
            return R::failure("an example in the catalogue has no id or name");
        ExampleEntry entry;
        entry.id = e["id"].get<std::string>();
        if (!ids.insert(entry.id).second)
            return R::failure("the example id '" + entry.id + "' appears twice");
        entry.name = e["name"].get<std::string>();
        auto str = [&](const char* key) { return e.contains(key) && e[key].is_string() ? e[key].get<std::string>() : std::string(); };
        entry.category = str("category");
        entry.description = str("description");
        entry.difficulty = str("difficulty");
        entry.light = str("light");
        entry.opticalType = str("opticalType");
        entry.thumbnail = str("thumbnail");
        entry.folder = str("folder");
        entry.status = e.contains("status") ? str("status") : "available";
        entry.statusNote = str("statusNote");
        if (entry.status != "available" && entry.status != "in-preparation")
            return R::failure("the example '" + entry.id + "' has an unknown status '" + entry.status + "'");
        if (e.contains("recipe")) {
            if (!e["recipe"].is_object() || !e["recipe"].contains("steps") || !e["recipe"]["steps"].is_array())
                return R::failure("the example '" + entry.id + "' has a recipe without steps");
            if (e["recipe"].contains("studies")) {
                const json& studies = e["recipe"]["studies"];
                if (!studies.is_array())
                    return R::failure("the example '" + entry.id + "' recipe's studies are a list of colour | robustness");
                for (const json& k : studies)
                    if (!k.is_string() || (k.get<std::string>() != "colour" && k.get<std::string>() != "robustness"))
                        return R::failure("the example '" + entry.id + "' recipe's studies are a list of colour | robustness");
            }
            entry.recipe = e["recipe"];
        }
        if (e.contains("expected")) {
            if (!e["expected"].is_object() || !e["expected"].contains("metrics"))
                return R::failure("the example '" + entry.id + "' has expected metrics without values");
            entry.expected = e["expected"];
        }
        for (const json& l : e.value("learn", json::array()))
            if (l.is_string())
                entry.learn.push_back(l.get<std::string>());
        if (entry.available() && (entry.folder.empty() || !fs::is_directory(root / entry.folder)))
            return R::failure("the example '" + entry.id + "' has no project folder");
        catalog.entries.push_back(std::move(entry));
    }
    return catalog;
}

Result<LoadedLumaProject> openExampleCopy(const ExampleCatalog& catalog, const std::string& id)
{
    const ExampleEntry* entry = catalog.find(id);
    if (!entry)
        return Result<LoadedLumaProject>::failure("there is no example '" + id + "'");
    if (!entry->available())
        return Result<LoadedLumaProject>::failure("the example '" + entry->name + "' is in preparation and cannot be opened yet");
    auto loaded = loadLumaProject(catalog.root / entry->folder);
    if (!loaded)
        return Result<LoadedLumaProject>::failure("the example '" + entry->name + "' cannot be opened: " + loaded.message());
    LumaProject& p = loaded.value().project;
    p.info.id = resonant::Id::generate().str();
    p.info.origin = "example:" + entry->id;
    p.info.name = entry->name;
    p.info.createdUtc = p.info.modifiedUtc = resonant::utcNowIso8601();
    return loaded;
}

}  // namespace lumaforge
