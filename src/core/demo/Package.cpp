// Demonstration packages (RES-DEMO-030, ADR-000310): planning, writing, checking and importing.
// See docs/demos/DEMO_PACKAGES.md.
#include "demo/Package.h"

#include "demo/DemoComponents.h"

#include "foundation/Time.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>

namespace resonant::demo {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

// Resonant's own licence (RES-REL-002, the owner's decision of 2026-12-07; the MIT License before it).
constexpr const char* kResourcesLicence =
    "the GNU Lesser General Public License, version 3 (Resonant's licence, LICENSE in its sources and installation)";
constexpr const char* kUserTerms = "the user's own file: its terms are the user's (not stated)";

bool inside(const fs::path& file, const fs::path& folder)
{
    if (folder.empty())
        return false;
    const fs::path rel = file.lexically_relative(folder);
    return !rel.empty() && rel.native() != "." && *rel.begin() != "..";
}

// A path inside a package: relative, with '/', never leaving the package.
bool safePackagePath(const std::string& p)
{
    if (p.empty() || p.size() > 1024 || p.front() == '/' || p.find('\\') != std::string::npos || p.find(':') != std::string::npos)
        return false;
    const fs::path path(p);
    if (path.is_absolute() || path.has_root_name())
        return false;
    for (const fs::path& part : path) {
        const std::string s = part.string();
        if (s.empty() || s == "." || s == "..")
            return false;
    }
    return true;
}

bool safeId(const std::string& id)
{
    return !id.empty() && id.size() <= 128 && id != "." && id != ".." &&
           std::all_of(id.begin(), id.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.'; });
}

std::string readText(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

bool writeText(const fs::path& file, const std::string& text)
{
    std::error_code error;
    fs::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << text;
    return static_cast<bool>(out);
}

void forEachString(json& j, const std::function<void(json&)>& visit)
{
    if (j.is_string())
        visit(j);
    else if (j.is_object() || j.is_array())
        for (auto& child : j)
            forEachString(child, visit);
}

void walkStrings(const json& j, const std::function<void(const std::string&)>& visit)
{
    if (j.is_string())
        visit(j.get_ref<const std::string&>());
    else if (j.is_object() || j.is_array())
        for (const auto& child : j)
            walkStrings(child, visit);
}

// Replaces every string that is exactly a key of `rewrites`; returns how many were replaced.
int rewriteStrings(json& j, const std::map<std::string, std::string>& rewrites)
{
    int count = 0;
    forEachString(j, [&](json& s) {
        if (const auto it = rewrites.find(s.get_ref<const std::string&>()); it != rewrites.end()) {
            s = it->second;
            ++count;
        }
    });
    return count;
}

// The origin a data file states in its own header ("# provenance: synthetic", the laboratory's data
// format); empty when it states none.
std::string statedProvenance(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::string head(2048, '\0');
    in.read(head.data(), static_cast<std::streamsize>(head.size()));
    head.resize(static_cast<size_t>(in.gcount()));
    std::transform(head.begin(), head.end(), head.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto at = head.find("provenance:");
    if (at == std::string::npos)
        return {};
    std::string word;
    for (size_t k = head.find_first_not_of(" \t", at + 11); k < head.size() && std::isalpha(static_cast<unsigned char>(head[k])); ++k)
        word += head[k];
    for (const char* origin : {"measured", "synthetic", "computed", "supplied"})
        if (word == origin)
            return word;
    return {};
}

std::string roleOfStep(const std::string& action)
{
    if (action == "open-project")
        return "configuration";
    if (action == "python")
        return "script";
    if (action == "workflow")
        return "workflow";
    if (action == "experiment-data" || action.rfind("laboratory", 0) == 0)
        return "dataset";
    return "file";
}

// The geometry and the materials a project holds (it is the configuration): scene objects by name and
// kind, materials by id and name with the provenance of their values.
json projectGeometry(const json& project)
{
    json objects = json::array();
    std::function<void(const json&)> walk = [&](const json& list) {
        if (!list.is_array())
            return;
        for (const json& o : list) {
            if (!o.is_object())
                continue;
            std::string kind;
            if (const auto g = o.find("geometry"); g != o.end() && g->is_object())
                kind = g->value("kind", std::string());
            objects.push_back(o.value("name", o.value("id", std::string("?"))) + (kind.empty() ? std::string() : " (" + kind + ")"));
            if (const auto c = o.find("children"); c != o.end())
                walk(*c);
        }
    };
    if (const auto scene = project.find("scene"); scene != project.end() && scene->is_object())
        if (const auto list = scene->find("objects"); list != scene->end())
            walk(*list);
    return objects;
}

json projectMaterials(const json& project)
{
    json materials = json::array();
    const auto list = project.find("materials");
    if (list == project.end() || !list->is_array())
        return materials;
    for (const json& m : *list) {
        if (!m.is_object())
            continue;
        std::set<std::string> provenances;
        std::function<void(const json&)> walk = [&](const json& j) {
            if (!j.is_object())
                return;
            if (const auto p = j.find("provenance"); p != j.end() && p->is_string())
                provenances.insert(p->get<std::string>());
            for (const auto& child : j)
                walk(child);
        };
        walk(m.value("domains", json::object()));
        materials.push_back({{"id", m.value("id", std::string())}, {"name", m.value("name", std::string())},
                             {"valueProvenance", std::vector<std::string>(provenances.begin(), provenances.end())}});
    }
    return materials;
}

struct Planner {
    const LoadedDemo& demo;
    const PackageOptions& options;
    fs::path base, resources;                 // canonical: where the demonstration's paths resolve, the application's resources
    std::map<std::string, json> recorded;     // an imported package's own asset records, by path
    std::vector<PackageAsset> assets;
    std::map<std::string, size_t> bySource;   // canonical source -> asset
    std::set<std::string> paths;              // package paths in use
    std::map<std::string, std::string> rewrites;  // a reference in the definition -> its package path

    std::optional<fs::path> locate(const std::string& reference, const std::vector<fs::path>& folders) const
    {
        if (reference.empty() || reference.size() > 4096 || reference.find('\n') != std::string::npos)
            return std::nullopt;
        std::error_code error;
        const fs::path p(reference);
        for (const fs::path& folder : folders) {
            const fs::path candidate = p.is_absolute() ? p : folder / p;
            if (fs::is_regular_file(candidate, error))
                return fs::weakly_canonical(candidate, error);
            if (p.is_absolute())
                break;
        }
        return std::nullopt;
    }

    std::string placeOf(const fs::path& source)
    {
        if (inside(source, base))
            return source.lexically_relative(base).generic_string();
        if (inside(source, resources))
            return source.lexically_relative(resources).generic_string();
        // The user's own file: under user/, by its name only (never where it lies on the machine).
        const std::string name = source.filename().string();
        std::string path = "user/" + name;
        for (int n = 2; paths.count(path); ++n)
            path = "user/" + std::to_string(n) + "/" + name;
        return path;
    }

    void classify(PackageAsset& a) const
    {
        if (demo.origin == "imported" && inside(a.source, base)) {
            // What the package it came with said about it.
            if (const auto it = recorded.find(a.path); it != recorded.end()) {
                const json& r = it->second;
                a.origin = r.value("origin", std::string("user"));
                a.provenance = r.value("provenance", std::string("unstated"));
                a.licence = r.value("licence", std::string());
                a.redistributable = r.value("redistributable", true);
                return;
            }
            a.origin = "user";
            a.provenance = "unstated";
            a.licence = kUserTerms;
            return;
        }
        if (inside(a.source, resources)) {
            a.origin = "resources";
            a.provenance = "application";
            a.licence = kResourcesLicence;
            return;
        }
        a.origin = "user";
        a.provenance = "unstated";
        a.licence = kUserTerms;
    }

    size_t add(const fs::path& source, const std::string& role, const std::string& by, const std::string& reference,
               const DatasetReference* dataset = nullptr, const std::string& preferred = std::string())
    {
        const std::string key = source.string();
        size_t index = 0;
        if (const auto it = bySource.find(key); it != bySource.end()) {
            index = it->second;
            PackageAsset& a = assets[index];
            if (a.referencedBy.find(by) == std::string::npos)
                a.referencedBy += "; " + by;
        } else {
            PackageAsset a;
            a.source = source;
            a.path = placeOf(source);
            // A file of the user's own with a place the package's loader looks in (a component) keeps that place.
            if (!preferred.empty() && a.path.rfind("user/", 0) == 0 && !paths.count(preferred))
                a.path = preferred;
            a.role = role;
            a.referencedBy = by;
            std::error_code error;
            a.bytes = static_cast<std::uint64_t>(fs::file_size(source, error));
            a.sha256 = sha256OfFile(source);
            classify(a);
            index = assets.size();
            paths.insert(a.path);
            bySource[key] = index;
            assets.push_back(std::move(a));
        }
        PackageAsset& a = assets[index];
        if (!dataset && a.role == "dataset" && a.provenance == "application") {
            // A data file the profile does not declare: the origin its own header states, else none.
            const std::string stated = statedProvenance(a.source);
            a.provenance = stated.empty() ? std::string("unstated") : stated;
        }
        if (dataset) {
            a.role = "dataset";
            a.provenance = dataset->origin;
            if (!dataset->licence.empty())
                a.licence = dataset->licence;
            a.redistributable = dataset->redistributable;
            if (!dataset->source.empty())
                a.note = "source: " + dataset->source;
        }
        if (!reference.empty() && reference != a.path)
            rewrites[reference] = a.path;
        return index;
    }

    void addMissing(const std::string& reference, const std::string& role, const std::string& by)
    {
        PackageAsset a;
        a.path = safePackagePath(reference) ? reference : "user/" + fs::path(reference).filename().string();
        a.role = role;
        a.referencedBy = by;
        a.origin = safePackagePath(reference) ? "resources" : "user";
        a.provenance = "unstated";
        a.included = false;
        a.reason = "it does not exist where it is named";
        assets.push_back(std::move(a));
    }

    PackageAsset& generated(const std::string& path, const std::string& role, const std::string& by, std::string content)
    {
        PackageAsset a;
        a.path = path;
        a.role = role;
        a.referencedBy = by;
        a.origin = demo.origin == "bundled" ? "resources" : "package";
        a.provenance = "application";
        a.licence = demo.origin == "bundled" ? kResourcesLicence : std::string();
        a.content = std::move(content);
        paths.insert(path);
        assets.push_back(std::move(a));
        return assets.back();
    }
};

void seal(PackageAsset& a)
{
    if (a.content) {
        a.sha256 = sha256OfText(*a.content);
        a.bytes = a.content->size();
    }
}

std::string readmeOf(const PackagePlan& plan)
{
    const DemoProfile& p = plan.demo.profile;
    std::ostringstream md;
    md << "# " << p.name << "\n\n"
       << "A Resonant demonstration package (`" << kPackageFormat << "`, version " << currentSchemaVersion(kPackageFormat) << ").\n\n"
       << p.description << "\n\n"
       << "- Demonstration: `" << p.id << "`, version " << p.profileVersion << "; sequence `" << plan.demo.sequence.id << "` version "
       << plan.demo.sequence.version << "; profile format " << currentSchemaVersion(kProfileFormat);
    if (p.migration.migrated())
        md << " (the profile was written in format " << p.migration.from << " and migrated when it was read)";
    md << "\n- Exported by Resonant " << plan.options.applicationVersion << " on " << plan.options.createdUtc << "\n\n";
    if (!p.objective.empty())
        md << "## Objective\n\n" << p.objective << "\n\n";
    md << "## The story\n\n- Problem: " << p.story.problem << "\n- Resonant calculates: " << p.story.calculate
       << "\n- Assumptions and limits: " << p.story.assumptions << "\n\n";
    md << "## What it holds\n\n`package.json` is the asset manifest: every file with its role, origin, provenance, licence and SHA-256.\n\n"
       << "| File | Role | Provenance | Terms |\n|---|---|---|---|\n";
    for (const PackageAsset& a : plan.assets)
        if (a.included && a.path != "README.md")
            md << "| `" << a.path << "` | " << a.role << " | " << a.provenance << " | " << (a.licence.empty() ? "not stated" : a.licence) << " |\n";
    const auto left = plan.leftOut();
    if (!left.empty()) {
        md << "\n## Left out\n\nThese files are named by the demonstration but are not in the package; a step that needs one fails "
              "until it is supplied at the path given.\n\n| File | Role | Why |\n|---|---|---|\n";
        for (const PackageAsset* a : left)
            md << "| `" << a->path << "` | " << a->role << " | " << a->reason << " |\n";
    }
    md << "\n## Licensing and provenance\n\nFiles from Resonant's resources are passed on under " << kResourcesLicence
       << ". Datasets keep the origin their profile states (measured, synthetic, computed, supplied); synthetic data is never a "
          "measurement. The user's own files and datasets marked not redistributable are in a package only with the explicit "
          "authorization recorded in `package.json`.\n";
    if (!p.limitations.empty()) {
        md << "\n## Limitations\n\n";
        for (const std::string& l : p.limitations)
            md << "- " << l << "\n";
    }
    md << "\n## Import\n\nIn Resonant: Demo Studio, Import Package..., or `resonant --import-demo <this folder>`. The package is "
          "checked (every file and its SHA-256, the demonstration loading) and copied into your demonstrations folder.\n";
    return md.str();
}

}  // namespace

const std::vector<std::string>& packageRoles()
{
    static const std::vector<std::string> roles = {"definition", "sequence", "configuration", "dataset", "narration", "sound",
                                                   "camera",     "component", "documentation", "script", "workflow", "file"};
    return roles;
}

json toJson(const PackageAsset& a)
{
    json j = {{"path", a.path},     {"role", a.role},           {"origin", a.origin}, {"provenance", a.provenance},
              {"licence", a.licence}, {"redistributable", a.redistributable}, {"referencedBy", a.referencedBy}};
    if (!a.sha256.empty()) {
        j["sha256"] = a.sha256;
        j["bytes"] = a.bytes;
    }
    if (!a.included)
        j["reason"] = a.reason;
    if (!a.note.empty())
        j["note"] = a.note;
    return j;
}

std::vector<const PackageAsset*> PackagePlan::needingAuthorization() const
{
    std::vector<const PackageAsset*> out;
    for (const PackageAsset& a : assets)
        if (!a.sha256.empty() && (a.origin == "user" || !a.redistributable))
            out.push_back(&a);
    return out;
}

std::vector<const PackageAsset*> PackagePlan::leftOut() const
{
    std::vector<const PackageAsset*> out;
    for (const PackageAsset& a : assets)
        if (!a.included)
            out.push_back(&a);
    return out;
}

Result<PackagePlan> planPackage(const LoadedDemo& demo, const fs::path& resources, const std::vector<CameraBookmark>& bookmarks,
                                const PackageOptions& options)
{
    using R = Result<PackagePlan>;
    const DemoProfile& profile = demo.profile;
    if (!safeId(profile.id))
        return R::failure("the demonstration id '" + profile.id + "' cannot name a package's files (letters, digits, '-', '_' and '.')");
    if (options.includePrivate && options.authorization.empty())
        return R::failure("including the user's own files needs the authorization stated: who authorized it, and on which terms");
    std::error_code error;
    Planner planner{demo, options, fs::weakly_canonical(demo.root.empty() ? resources : demo.root, error),
                    resources.empty() ? fs::path() : fs::weakly_canonical(resources, error), {}, {}, {}, {}, {}};
    if (demo.origin == "imported") {
        try {
            const json manifest = json::parse(readText(planner.base / kPackageManifest));
            for (const json& a : manifest.value("assets", json::array()))
                planner.recorded[a.value("path", std::string())] = a;
        } catch (const std::exception&) {
            // No record: its files are treated as the user's own.
        }
    }
    const std::vector<fs::path> definitionFolders = {planner.base, planner.resources};
    const std::string profilePath = "demos/profiles/" + profile.id + ".json";
    planner.paths.insert(profilePath);

    // The datasets the profile names, with their origin and terms.
    for (const DatasetReference& d : profile.datasets) {
        if (d.file.empty())
            continue;
        if (auto source = planner.locate(d.file, definitionFolders))
            planner.add(*source, "dataset", "the profile's datasets", d.file, &d);
        else
            planner.addMissing(d.file, "dataset", "the profile's datasets");
    }
    // The configuration: the project it opens, and the presenter notes.
    if (!profile.project.empty()) {
        if (auto source = planner.locate(profile.project, definitionFolders))
            planner.add(*source, "configuration", "the profile", profile.project);
        else
            planner.addMissing(profile.project, "configuration", "the profile");
    }
    if (!profile.notes.empty()) {
        if (auto source = planner.locate(profile.notes, definitionFolders))
            planner.add(*source, "documentation", "the profile (presenter notes)", profile.notes);
        else
            planner.addMissing(profile.notes, "documentation", "the profile (presenter notes)");
    }
    // The help's screenshots it corresponds to (documentation).
    for (const std::string& shot : profile.screenshots)
        if (auto source = planner.locate("help/src/images/screenshots/" + shot, definitionFolders))
            planner.add(*source, "documentation", "the profile (screenshots)", std::string());
    // What the steps name: projects, data, scripts, workflows, recorded narration and sounds.
    std::set<std::string> named;
    json visualizationSteps = json::array(), cameraSteps = json::array(), recordings = json::array(), sounds = json::array();
    int narrated = 0;
    for (const DemoStep& step : demo.sequence.steps) {
        const std::string by = "step " + step.id + " (" + step.action + ")";
        const std::string role = roleOfStep(step.action);
        walkStrings(step.params, [&](const std::string& s) {
            if (auto source = planner.locate(s, definitionFolders))
                planner.add(*source, role, by, s);
        });
        if (!step.narration.text.empty())
            ++narrated;
        if (!step.narration.audio.empty()) {
            if (auto source = planner.locate(step.narration.audio, definitionFolders))
                recordings.push_back(planner.assets[planner.add(*source, "narration", by, step.narration.audio)].path);
            else
                planner.addMissing(step.narration.audio, "narration", by);
        }
        for (const StepSound& sound : step.sounds) {
            if (sound.file.empty())
                continue;  // a computed sound is written by the run, not supplied
            if (auto source = planner.locate(sound.file, definitionFolders)) {
                const size_t index = planner.add(*source, "sound", by + ": " + sound.label, sound.file);
                if (planner.assets[index].provenance == "application" || planner.assets[index].provenance == "unstated")
                    planner.assets[index].provenance = "supplied";
                sounds.push_back(planner.assets[index].path);
            } else
                planner.addMissing(sound.file, "sound", by);
        }
        if (step.action == "visualization" || step.action == "layers")
            visualizationSteps.push_back(step.id);
        if (step.action == "camera") {
            cameraSteps.push_back(step.id);
            if (const auto b = step.params.find("bookmark"); b != step.params.end() && b->is_string())
                named.insert(b->get<std::string>());
            if (const auto keys = step.params.find("keys"); keys != step.params.end() && keys->is_array())
                for (const json& key : *keys)
                    if (key.is_object() && key.contains("bookmark") && key["bookmark"].is_string())
                        named.insert(key["bookmark"].get<std::string>());
        }
    }
    // The reusable components its `use` steps and `set` annotations name (RES-DEMO-029), from the demonstration's
    // own demos/components, the resources', then the user's folders.
    std::set<std::string> components;
    for (const DemoStep& step : demo.sequence.steps) {
        if (step.action == "use" && step.params.contains("component") && step.params["component"].is_string())
            components.insert(step.params["component"].get<std::string>());
        for (const StepAnnotation& a : step.annotations)
            if (!a.set.empty())
                components.insert(a.set);
    }
    json componentPaths = json::array();
    for (const std::string& id : components) {
        std::vector<fs::path> folders = {planner.base / "demos" / "components", planner.resources / "demos" / "components"};
        for (const fs::path& f : options.componentFolders)
            folders.push_back(f);
        std::optional<fs::path> found;
        for (const fs::path& folder : folders) {
            std::vector<fs::path> files;
            for (const auto& entry : fs::directory_iterator(folder, error))
                if (entry.path().extension() == ".json")
                    files.push_back(entry.path());
            std::sort(files.begin(), files.end());
            for (const fs::path& file : files) {
                try {
                    if (json::parse(readText(file)).value("id", std::string()) == id) {
                        found = fs::weakly_canonical(file, error);
                        break;
                    }
                } catch (const std::exception&) {
                    // not a component: skipped
                }
            }
            if (found)
                break;
        }
        if (found) {
            const size_t index = planner.add(*found, "component", "the sequence's components (" + id + ")", std::string(), nullptr,
                                             "demos/components/" + found->filename().string());
            componentPaths.push_back(planner.assets[index].path);
        } else
            planner.addMissing("demos/components/" + id + ".json", "component", "the sequence's components (" + id + ")");
    }
    // The projects: the files they name (relative to their own folder), their geometry and materials.
    json geometry = json::array(), materials = json::array(), configuration = json::array();
    const size_t before = planner.assets.size();
    for (size_t i = 0; i < before; ++i) {
        if (planner.assets[i].role != "configuration" || planner.assets[i].source.extension() != ".resonant")
            continue;
        const fs::path projectSource = planner.assets[i].source;
        const std::string projectPath = planner.assets[i].path;
        json project;
        try {
            project = json::parse(readText(projectSource));
        } catch (const std::exception&) {
            continue;  // not JSON: copied as it is
        }
        configuration.push_back(projectPath);
        geometry.push_back({{"project", projectPath}, {"objects", projectGeometry(project)}});
        materials.push_back({{"project", projectPath}, {"materials", projectMaterials(project)}});
        std::map<std::string, std::string> projectRewrites;
        std::vector<std::pair<std::string, fs::path>> found;
        walkStrings(project, [&](const std::string& s) {
            if (auto source = planner.locate(s, {projectSource.parent_path()}); source && *source != projectSource)
                found.emplace_back(s, *source);
        });
        for (const auto& [reference, source] : found) {
            const size_t index = planner.add(source, "dataset", "the project " + projectPath, std::string());
            const std::string wanted = fs::path(planner.assets[index].path).lexically_relative(fs::path(projectPath).parent_path()).generic_string();
            if (wanted != reference)
                projectRewrites[reference] = wanted;
        }
        if (!projectRewrites.empty()) {
            rewriteStrings(project, projectRewrites);
            planner.assets[i].content = project.dump(1) + "\n";
            planner.assets[i].note = "its references to other files were rewritten to the package's paths";
        }
    }
    // The camera bookmarks its camera steps name that are not the sequence's own.
    std::vector<CameraBookmark> used;
    for (const std::string& id : named)
        if (!findBookmark(demo.sequence.bookmarks, id))
            if (const CameraBookmark* b = findBookmark(bookmarks, id))
                used.push_back(*b);
    if (!used.empty())
        planner.generated("demos/cameras/bookmarks.json", "camera", "the camera steps", bookmarkLibraryToJson(used).dump(1) + "\n");

    // The definition, its references made the package's own.
    const std::string sequenceReference = profile.sequence;
    std::string sequencePath = "demos/sequences/" + profile.id + ".json";
    if (!sequenceReference.empty())
        if (auto source = planner.locate(sequenceReference, definitionFolders); source && inside(*source, planner.base))
            sequencePath = source->lexically_relative(planner.base).generic_string();
    if (!sequenceReference.empty() && sequencePath != sequenceReference)
        planner.rewrites[sequenceReference] = sequencePath;
    json sequenceJson = toJson(demo.sequence);
    rewriteStrings(sequenceJson, planner.rewrites);
    json profileJson = toJson(profile);
    rewriteStrings(profileJson, planner.rewrites);
    if (!sequenceReference.empty())
        planner.generated(sequencePath, "sequence", "the profile", sequenceJson.dump(1) + "\n");
    PackageAsset& definition = planner.generated(profilePath, "definition", "the package", profileJson.dump(1) + "\n");
    if (profile.migration.migrated())
        definition.note = "written in profile format " + std::to_string(profile.migration.from) + "; packaged in format " +
                          std::to_string(profile.migration.to);

    // What needs the user's authorization is left out without it.
    for (PackageAsset& a : planner.assets) {
        if (!a.included || a.source.empty())
            continue;  // generated by the package (the definition, the bookmarks) or already left out
        if (a.origin == "user" || !a.redistributable) {
            if (!options.includePrivate) {
                a.included = false;
                a.reason = a.origin == "user" ? "the user's own file (outside Resonant's resources): left out without the explicit authorization to include it"
                                              : "marked not redistributable (" + (a.licence.empty() ? std::string("its terms") : a.licence) +
                                                    "): left out without the explicit authorization to include it";
            } else
                a.note += std::string(a.note.empty() ? "" : "; ") + "included with the authorization recorded in the manifest";
        }
    }
    for (PackageAsset& a : planner.assets)
        seal(a);

    PackagePlan plan;
    plan.demo = demo;
    plan.options = options;
    if (plan.options.createdUtc.empty())
        plan.options.createdUtc = utcNowIso8601();
    json datasets = json::array();
    for (const PackageAsset& a : planner.assets)
        if (a.role == "dataset")
            datasets.push_back({{"path", a.path}, {"provenance", a.provenance}, {"included", a.included}});
    for (const DatasetReference& d : profile.datasets)
        if (d.file.empty())
            datasets.push_back({{"description", d.description}, {"provenance", d.origin}, {"included", false}, {"reason", "not a file"}});
    json documentation = json::array();
    for (const PackageAsset& a : planner.assets)
        if (a.role == "documentation")
            documentation.push_back(a.path);
    documentation.push_back("README.md");
    plan.contents = {{"definition", profilePath},
                     {"sequence", sequenceReference.empty() ? json() : json(sequencePath)},
                     {"configuration", configuration},
                     {"geometry", {{"described", profile.geometry}, {"projects", geometry}}},
                     {"materials", {{"described", profile.materials}, {"projects", materials}}},
                     {"datasets", datasets},
                     {"visualization", {{"initial", profile.visualization}, {"steps", visualizationSteps}}},
                     {"camera", {{"initial", profile.camera}, {"bookmarks", std::vector<std::string>(named.begin(), named.end())}, {"steps", cameraSteps}}},
                     {"narration", {{"narratedSteps", narrated}, {"recordings", recordings}, {"sounds", sounds}}},
                     {"components", componentPaths},
                     {"documentation", documentation}};
    plan.assets = std::move(planner.assets);
    // The documentation of the package itself, written from the plan.
    PackageAsset readme;
    readme.path = "README.md";
    readme.role = "documentation";
    readme.referencedBy = "the package";
    readme.origin = demo.origin == "bundled" ? "resources" : "package";
    readme.provenance = "application";
    readme.licence = demo.origin == "bundled" ? kResourcesLicence : std::string();
    plan.assets.push_back(readme);
    plan.assets.back().content = readmeOf(plan);
    seal(plan.assets.back());
    return plan;
}

json packageManifest(const PackagePlan& plan)
{
    const DemoProfile& p = plan.demo.profile;
    json assets = json::array(), excluded = json::array();
    for (const PackageAsset& a : plan.assets)
        (a.included ? assets : excluded).push_back(toJson(a));
    json m = {{"format", kPackageFormat},
              {"version", currentSchemaVersion(kPackageFormat)},
              {"demonstration",
               {{"id", p.id},
                {"name", p.name},
                {"description", p.description},
                {"profileVersion", p.profileVersion},
                {"sequence", {{"id", plan.demo.sequence.id}, {"version", plan.demo.sequence.version}}},
                {"profileFormat", currentSchemaVersion(kProfileFormat)},
                {"writtenInProfileFormat", p.migration.from},
                {"origin", plan.demo.origin}}},
              {"created", plan.options.createdUtc},
              {"application", {{"name", "Resonant"}, {"version", plan.options.applicationVersion}}},
              {"contents", plan.contents},
              {"assets", assets},
              {"excluded", excluded},
              {"licensing",
               {{"resources", std::string("files from Resonant's resources are passed on under ") + kResourcesLicence},
                {"datasets", "each dataset keeps the origin, source and terms its profile states; synthetic data is never a measurement"},
                {"user", "the user's own files and datasets marked not redistributable are included only with the explicit authorization "
                         "recorded here; otherwise they are listed under 'excluded' by name, role and reason, never by where they lie"}}},
              {"limitations", p.limitations}};
    if (plan.options.includePrivate)
        m["authorization"] = {{"includePrivate", true}, {"statement", plan.options.authorization}};
    if (p.migration.migrated())
        m["migration"] = toJson(p.migration);
    return m;
}

Result<json> writePackage(const PackagePlan& plan, const fs::path& folder)
{
    using R = Result<json>;
    std::error_code error;
    if (fs::exists(folder, error) && !fs::is_empty(folder, error))
        return R::failure("the folder " + folder.filename().string() + " is not empty: a package is written into a new or empty folder");
    fs::create_directories(folder, error);
    if (error)
        return R::failure("the folder " + folder.filename().string() + " could not be made: " + error.message());
    for (const PackageAsset& a : plan.assets) {
        if (!a.included)
            continue;
        if (!safePackagePath(a.path))
            return R::failure("the path '" + a.path + "' cannot be a package's");
        const fs::path target = folder / a.path;
        fs::create_directories(target.parent_path(), error);
        if (a.content) {
            if (!writeText(target, *a.content))
                return R::failure("could not write " + a.path);
        } else {
            fs::copy_file(a.source, target, fs::copy_options::overwrite_existing, error);
            if (error)
                return R::failure("could not copy " + a.path + ": " + error.message());
            if (sha256OfFile(target) != a.sha256)
                return R::failure(a.path + " changed while the package was being written");
        }
    }
    const json manifest = packageManifest(plan);
    if (!writeText(folder / kPackageManifest, manifest.dump(1) + "\n"))
        return R::failure("could not write package.json");
    return manifest;
}

Result<PackageCheck> checkPackage(const fs::path& folder)
{
    using R = Result<PackageCheck>;
    std::error_code error;
    if (!fs::is_regular_file(folder / kPackageManifest, error))
        return R::failure("not a demonstration package: no package.json in " + folder.filename().string());
    PackageCheck check;
    try {
        check.manifest = json::parse(readText(folder / kPackageManifest));
    } catch (const std::exception& e) {
        return R::failure(std::string("package.json is not JSON: ") + e.what());
    }
    auto migration = migrateDocument(check.manifest, kPackageFormat);
    if (!migration)
        return R::failure("package.json: " + migration.message());
    check.migration = migration.take();
    const json demonstration = check.manifest.value("demonstration", json::object());
    check.demonstration = demonstration.is_object() ? demonstration.value("id", std::string()) : std::string();
    check.name = demonstration.is_object() ? demonstration.value("name", std::string()) : std::string();
    if (!safeId(check.demonstration))
        return R::failure("package.json names no usable demonstration id");
    const fs::path root = fs::weakly_canonical(folder, error);
    std::set<std::string> listed;
    const json assets = check.manifest.value("assets", json::array());
    if (!assets.is_array())
        return R::failure("package.json: 'assets' is a list");
    for (const json& a : assets) {
        const std::string path = a.is_object() ? a.value("path", std::string()) : std::string();
        if (!safePackagePath(path))
            return R::failure("package.json lists a path that would leave the package or is not usable: '" + path + "'");
        if (!listed.insert(path).second)
            return R::failure("package.json lists " + path + " twice");
        const fs::path file = folder / path;
        if (fs::is_symlink(file, error))
            return R::failure(path + " is a symbolic link: a package holds files only");
        if (!fs::is_regular_file(file, error))
            return R::failure(path + " is listed but missing");
        if (!inside(fs::weakly_canonical(file, error), root))
            return R::failure(path + " lies outside the package");
        const std::uint64_t bytes = static_cast<std::uint64_t>(fs::file_size(file, error));
        if (a.value("bytes", std::uint64_t(0)) != bytes || a.value("sha256", std::string()) != sha256OfFile(file))
            return R::failure(path + " is not the file the package was written with (its size or SHA-256 differs)");
        check.files.push_back(path);
    }
    for (const json& e : check.manifest.value("excluded", json::array()))
        if (e.is_object())
            check.warnings.push_back("left out by the exporter: " + e.value("path", std::string()) + " (" + e.value("role", std::string()) + ", named by " +
                                     e.value("referencedBy", std::string()) + "): " + e.value("reason", std::string()));
    for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, error), end; it != end; it.increment(error)) {
        if (error)
            break;
        if (it->is_directory(error) && !it->is_symlink(error))
            continue;
        const std::string rel = it->path().lexically_relative(folder).generic_string();
        if (rel != kPackageManifest && !listed.count(rel))
            check.warnings.push_back("not in the asset manifest, so not imported: " + rel);
    }
    // The demonstration loads from it, through the migrations, with nothing else beside it.
    const DemoLibrary library = loadDemoLibrary(folder);
    if (!library.errors.empty()) {
        std::string errors;
        for (const std::string& e : library.errors)
            errors += (errors.empty() ? "" : "; ") + e;
        return R::failure("the package's demonstration does not load: " + errors);
    }
    if (library.demos.size() != 1 || library.demos.front().profile.id != check.demonstration)
        return R::failure("a package holds exactly the demonstration its manifest names ('" + check.demonstration + "')");
    // Its own reusable components are loaded with it and its uses resolve to them (REQ-CHAT-20261204-005):
    // each one reads, through the versioning migrations.
    for (const json& a : assets)
        if (a.value("role", std::string()) == "component") {
            const std::string path = a.value("path", std::string());
            try {
                if (auto c = componentFromJson(json::parse(readText(folder / path))); !c)
                    return R::failure("the package's component " + path + " does not load: " + c.message());
            } catch (const std::exception& e) {
                return R::failure("the package's component " + path + " is not JSON: " + e.what());
            }
        }
    return check;
}

Result<fs::path> importPackage(const fs::path& folder, const fs::path& demonstrations, const std::vector<std::string>& takenIds, bool replace)
{
    using R = Result<fs::path>;
    auto check = checkPackage(folder);
    if (!check)
        return R::failure(check.message());
    const std::string id = check.value().demonstration;
    if (std::find(takenIds.begin(), takenIds.end(), id) != takenIds.end())
        return R::failure("Resonant has its own demonstration '" + id + "': a package cannot replace it");
    std::error_code error;
    const fs::path target = demonstrations / id;
    if (fs::exists(target, error) && !replace)
        return R::failure("the demonstration '" + id + "' is already imported (replace it to update it)");
    const fs::path staging = demonstrations / (".import-" + id);
    fs::remove_all(staging, error);
    fs::create_directories(staging, error);
    if (error)
        return R::failure("the demonstrations folder could not be written: " + error.message());
    // Only what the manifest lists, and the manifest.
    for (const std::string& path : check.value().files) {
        fs::create_directories((staging / path).parent_path(), error);
        fs::copy_file(folder / path, staging / path, fs::copy_options::overwrite_existing, error);
        if (error) {
            fs::remove_all(staging, error);
            return R::failure("could not copy " + path);
        }
    }
    fs::copy_file(folder / kPackageManifest, staging / kPackageManifest, fs::copy_options::overwrite_existing, error);
    const DemoLibrary copied = loadDemoLibrary(staging);
    if (!copied.errors.empty() || copied.demos.size() != 1) {
        fs::remove_all(staging, error);
        return R::failure("the imported copy does not load" + (copied.errors.empty() ? std::string() : ": " + copied.errors.front()));
    }
    fs::remove_all(target, error);
    fs::rename(staging, target, error);
    if (error) {
        fs::remove_all(staging, error);
        return R::failure("the package could not be put in place: " + error.message());
    }
    return target;
}

void addImportedDemonstrations(DemoLibrary& library, const fs::path& demonstrations)
{
    std::error_code error;
    if (!fs::is_directory(demonstrations, error))
        return;
    std::vector<fs::path> folders;
    for (const auto& entry : fs::directory_iterator(demonstrations, error))
        if (entry.is_directory(error) && entry.path().filename().string().rfind('.', 0) != 0 && fs::exists(entry.path() / kPackageManifest, error))
            folders.push_back(entry.path());
    std::sort(folders.begin(), folders.end());
    for (const fs::path& folder : folders) {
        const std::string name = folder.filename().string();
        DemoLibrary imported = loadDemoLibrary(folder);
        for (const std::string& e : imported.errors)
            library.errors.push_back("imported " + name + ": " + e);
        for (LoadedDemo& d : imported.demos) {
            if (library.find(d.profile.id)) {
                library.errors.push_back("imported " + name + ": the demonstration id '" + d.profile.id + "' is already in use; not loaded");
                continue;
            }
            d.origin = "imported";
            d.root = folder;
            for (CameraBookmark b : imported.bookmarks)
                if (!findBookmark(d.sequence.bookmarks, b.id)) {
                    b.origin = "sequence";
                    d.sequence.bookmarks.push_back(b);
                }
            library.demos.push_back(std::move(d));
        }
    }
}

}  // namespace resonant::demo
