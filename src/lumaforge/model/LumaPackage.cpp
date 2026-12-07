#include "LumaPackage.h"

#include "LumaVersion.h"

#include "archive/ZipArchive.h"

#include <fstream>
#include <sstream>
#include <system_error>

namespace lumaforge {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr const char* kNotesName = "notes.md";

Result<std::string> readFile(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Result<std::string>::failure("cannot read " + path.filename().string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

Status writeFileAtomically(const fs::path& path, const std::string& bytes)
{
    fs::path temporary = path;
    temporary += ".tmp-write";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out)
            return Status::failure("cannot write " + path.filename().string());
        out.write(bytes.data(), std::streamsize(bytes.size()));
        if (!out.flush())
            return Status::failure("cannot write " + path.filename().string());
    }
    std::error_code error;
    fs::rename(temporary, path, error);
    if (error)
        return Status::failure("cannot replace " + path.filename().string() + ": " + error.message());
    return Status::success();
}

Result<LoadedLumaProject> fromEntries(const std::map<std::string, std::string>& entries)
{
    auto document = entries.find(kProjectDocumentName);
    if (document == entries.end())
        return Result<LoadedLumaProject>::failure(std::string("not a LumaForge project: it has no ") + kProjectDocumentName);
    json parsed = json::parse(document->second, nullptr, false);
    if (parsed.is_discarded())
        return Result<LoadedLumaProject>::failure(std::string(kProjectDocumentName) + " is not valid JSON");
    std::map<std::string, std::string> blobs = entries;
    blobs.erase(kProjectDocumentName);
    std::string notes;
    if (auto n = blobs.find(kNotesName); n != blobs.end()) {
        notes = n->second;
        blobs.erase(n);
    }
    auto loaded = loadLumaDocument(std::move(parsed), blobs, lumaMigrationSteps(), kProjectSchemaVersion);
    if (loaded)
        loaded.value().project.notes = notes;
    return loaded;
}

}  // namespace

const resonant::MigrationSteps& lumaMigrationSteps()
{
    // 1 -> 2 (REQ-CHAT-20261206-023, RES-LUMA-036): every version-1 project is a freeform design;
    // it keeps its fields where they are and gains the empty sections of version 2.
    static const resonant::MigrationSteps steps = {
        {1, [](json& document) {
             if (!document.is_object())
                 return resonant::Status::failure("the document is not an object");
             document["kind"] = "freeform";
             document["diffractive"] = json::object();
             document["experiments"] = json::array();
             document["calibrations"] = json::array();
             return resonant::Status::success();
         }},
    };
    return steps;
}

std::vector<std::pair<std::string, std::string>> packageEntries(const LumaProject& project)
{
    std::vector<std::pair<std::string, std::string>> entries;
    entries.emplace_back(kProjectDocumentName, toDocument(project).dump(2) + "\n");
    entries.emplace_back(kNotesName, project.notes);
    for (const auto& [path, bytes] : project.blobs)
        entries.emplace_back(path, bytes);
    return entries;
}

Status saveLumaPackage(const LumaProject& project, const fs::path& file)
{
    std::vector<resonant::archive::ZipEntry> entries;
    for (auto& [name, data] : packageEntries(project))
        entries.push_back({name, data});
    return resonant::archive::writeZipFile(file, entries);
}

Status saveLumaFolder(const LumaProject& project, const fs::path& folder)
{
    std::error_code error;
    fs::create_directories(folder, error);
    if (error)
        return Status::failure("cannot create the folder " + folder.filename().string() + ": " + error.message());
    for (auto& [name, data] : packageEntries(project)) {
        std::string why;
        if (!resonant::archive::validEntryName(name, &why))
            return Status::failure("project file '" + name + "': " + why);
        const fs::path target = folder / fs::path(name);
        fs::create_directories(target.parent_path(), error);
        if (error)
            return Status::failure("cannot create a folder for " + name + ": " + error.message());
        if (Status s = writeFileAtomically(target, data); !s)
            return s;
    }
    return Status::success();
}

Result<LoadedLumaProject> loadLumaDocument(json document, const std::map<std::string, std::string>& blobs,
                                           const resonant::MigrationSteps& steps, int targetVersion)
{
    LoadedLumaProject loaded;
    if (!document.is_object() || document.value("format", std::string()) != kProjectFormat)
        return Result<LoadedLumaProject>::failure("not a LumaForge project (format is not '" + std::string(kProjectFormat) + "')");
    if (document.contains("schemaVersion") && document["schemaVersion"].is_number_integer() &&
        document["schemaVersion"].get<int>() > targetVersion)
        return Result<LoadedLumaProject>::failure("the project was made by a newer LumaForge (schema version " +
                                                  std::to_string(document["schemaVersion"].get<int>()) + "; this version reads up to " +
                                                  std::to_string(targetVersion) + ")");
    if (Status s = resonant::migrateDocument(document, steps, targetVersion, loaded.notes); !s)
        return Result<LoadedLumaProject>::failure("the project cannot be migrated: " + s.message());
    auto project = fromDocument(document, blobs);
    if (!project)
        return Result<LoadedLumaProject>::failure(project.message());
    loaded.project = project.take();
    for (const auto& [path, bytes] : blobs)
        if (!loaded.project.blobs.count(path))
            loaded.notes.push_back("ignored a file the project does not list: " + path);
    return loaded;
}

Result<LoadedLumaProject> loadLumaProject(const fs::path& path)
{
    std::error_code error;
    if (fs::is_directory(path, error)) {
        std::map<std::string, std::string> entries;
        for (auto it = fs::recursive_directory_iterator(path, error); !error && it != fs::recursive_directory_iterator(); it.increment(error)) {
            if (!it->is_regular_file())
                continue;
            const std::string name = fs::relative(it->path(), path).generic_string();
            auto bytes = readFile(it->path());
            if (!bytes)
                return Result<LoadedLumaProject>::failure(bytes.message());
            entries[name] = bytes.take();
        }
        if (error)
            return Result<LoadedLumaProject>::failure("cannot read the folder " + path.filename().string() + ": " + error.message());
        return fromEntries(entries);
    }
    auto read = resonant::archive::readZipFile(path);
    if (!read)
        return Result<LoadedLumaProject>::failure(path.filename().string() + ": " + read.message());
    std::map<std::string, std::string> entries;
    for (auto& e : read.value())
        entries[e.name] = std::move(e.data);
    return fromEntries(entries);
}

}  // namespace lumaforge
