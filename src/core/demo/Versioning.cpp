// Demonstration versioning (RES-DEMO-030, ADR-000310): the formats, their histories and the chain of
// migrations. See docs/demos/DEMO_VERSIONING.md for the procedure when a format changes.
#include "demo/Versioning.h"

#include "demo/Assets.h"
#include "demo/Coverage.h"
#include "demo/DemoComponents.h"
#include "demo/Package.h"

#include <algorithm>
#include <cctype>
#include <map>

namespace resonant::demo {

using json = nlohmann::json;
using ojson = nlohmann::ordered_json;

namespace {

std::string trim(const std::string& s)
{
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// --- resonant.demo-profile, version 1 to 2 -----------------------------------------------------
// Version 1 named the datasets a demonstration uses as texts, "examples/x.s2p (SYNTHETIC)". Version 2
// describes each one: the file, what it is, its origin, its source, its licence and whether it may
// be passed on (what a package needs to respect licensing and provenance), and gives the
// demonstration its own revision, `profileVersion`.
ojson datasetFromText(const std::string& text, size_t index, MigrationRecord& m)
{
    std::string rest = trim(text);
    std::string origin;
    if (!rest.empty() && rest.back() == ')') {
        if (const auto open = rest.rfind('('); open != std::string::npos) {
            static const std::map<std::string, std::string> labels = {
                {"synthetic", "synthetic"}, {"measured", "measured"}, {"computed", "computed"}, {"supplied", "supplied"}};
            const std::string label = lower(trim(rest.substr(open + 1, rest.size() - open - 2)));
            if (const auto it = labels.find(label); it != labels.end()) {
                origin = it->second;
                rest = trim(rest.substr(0, open));
            }
        }
    }
    ojson dataset = ojson::object();
    const bool isFile = !rest.empty() && rest.find_first_of(" \t") == std::string::npos &&
                        (rest.find('/') != std::string::npos || rest.find('.') != std::string::npos);
    if (isFile)
        dataset["file"] = rest;
    else
        dataset["description"] = rest;
    dataset["origin"] = origin.empty() ? std::string("unstated") : origin;
    m.changes.push_back("data[" + std::to_string(index) + "] \"" + text + "\" became datasets[" + std::to_string(index) + "] " + dataset.dump());
    if (origin.empty())
        m.warnings.push_back("the dataset \"" + text +
                             "\": the version 1 profile does not say where it comes from; state its origin (measured, synthetic, computed or supplied)");
    return dataset;
}

Status profile1To2(ojson& document, MigrationRecord& m)
{
    if (document.contains("datasets"))
        return Status::failure("a version 1 profile has no 'datasets' (its datasets are the texts of 'data')");
    if (document.contains("data") && !document["data"].is_array())
        return Status::failure("'data' must be a list of texts");
    // A new object, so that every key keeps its place: profileVersion follows version, datasets takes data's place.
    ojson out = ojson::object();
    for (auto it = document.begin(); it != document.end(); ++it) {
        if (it.key() == "version") {
            out["version"] = it.value();
            if (!document.contains("profileVersion")) {
                out["profileVersion"] = "1";
                m.changes.push_back("added profileVersion \"1\": the demonstration's own revision, new in version 2");
            }
        } else if (it.key() == "data") {
            ojson datasets = ojson::array();
            size_t index = 0;
            for (const ojson& d : it.value()) {
                if (!d.is_string())
                    return Status::failure("data[" + std::to_string(index) + "] is not a text");
                datasets.push_back(datasetFromText(d.get<std::string>(), index++, m));
            }
            out["datasets"] = datasets;
            if (datasets.empty())
                m.changes.push_back("data [] became datasets []");
        } else
            out[it.key()] = it.value();
    }
    document = std::move(out);
    return Status::success();
}

struct MigrationStep {
    std::string_view format;
    int from = 0;
    Status (*apply)(ojson&, MigrationRecord&) = nullptr;
};

// The chain: one step per version change of a format, from that version to the next.
const std::vector<MigrationStep>& migrationSteps()
{
    static const std::vector<MigrationStep> steps = {
        {kProfileFormat, 1, &profile1To2},
    };
    return steps;
}

std::string describe(std::string_view format)
{
    static const std::map<std::string, std::string, std::less<>> names = {
        {kProfileFormat, "demonstration profile"},   {kSequenceFormat, "demonstration sequence"}, {kTourFormat, "demonstration tour"},
        {kCameraBookmarksFormat, "camera bookmarks"}, {kPackageFormat, "demonstration package"},   {kRunFormat, "demonstration run manifest"},
        {kComponentFormat, "demonstration component"}, {kCoverageFormat, "demonstration coverage registry"},
        {kAssetsFormat, "demonstration asset record"}, {kResultSummaryFormat, "demonstration result summary"}};
    const auto it = names.find(format);
    return it == names.end() ? std::string(format) : it->second;
}

}  // namespace

const std::vector<SchemaInfo>& demonstrationSchemas()
{
    static const std::vector<SchemaInfo> schemas = {
        {kProfileFormat,
         2,
         1,
         {{1, "2026-11-27", "REQ-CHAT-20261126-010",
           "the first profile: identity, story, audience, domain, status, project, sequence, datasets as texts (`data`), expected results, "
           "initial camera and visualization, notes, limitations; the definition's fields (objective, capabilities, simulation, geometry, "
           "materials, timing, verification, export) were added to it as optional fields by REQ-CHAT-20261128-034"},
          {2, "2026-12-04", "REQ-CHAT-20261128-046",
           "`profileVersion` (the demonstration's own revision); `data` (texts) replaced by `datasets` (file or description, origin, source, "
           "licence, redistributable)"}}},
        {kSequenceFormat,
         1,
         1,
         {{1, "2026-11-27", "REQ-CHAT-20261126-010",
           "steps of application-level actions; narration, sounds, notes in parts, callouts and annotations, paces and transitions were "
           "added to it as optional fields (REQ-CHAT-20261128-183, -043, -040, -037); `sequenceVersion` is the sequence's own revision"}}},
        {kTourFormat, 1, 1, {{1, "2026-11-29", "REQ-CHAT-20261128-183", "demonstrations in order, optional stops, introductions"}}},
        {kCameraBookmarksFormat, 1, 1, {{1, "2026-12-03", "REQ-CHAT-20261128-036", "named camera poses"}}},
        {kPackageFormat,
         1,
         1,
         {{1, "2026-12-04", "REQ-CHAT-20261128-046", "a demonstration with its files and the asset manifest (role, origin, provenance, licence, SHA-256)"}}},
        {kRunFormat, 1, 1, {{1, "2026-11-27", "REQ-CHAT-20261126-010", "the record of one run (written by the application, read by --compare-demo-runs)"}}},
        {kComponentFormat,
         1,
         1,
         {{1, "2026-12-04", "REQ-CHAT-20261128-045",
           "a reusable demonstration component: camera sequence, visualization preset, presentation sequence, annotation set, recording "
           "profile or data display, with parameters"}}},
        {kCoverageFormat,
         1,
         1,
         {{1, "2026-12-04", "REQ-CHAT-20261128-054",
           "the capabilities, each with its evidence, the demonstrations meant to show it, what prepares one, its help topic and documentation"}}},
        {kAssetsFormat,
         1,
         1,
         {{1, "2026-12-04", "REQ-CHAT-20261128-055",
           "a demonstration's kept assets (preview, thumbnail, result summary), each with its kind, provenance, source, size and SHA-256, the "
           "run they come from and the command that makes them again"}}},
        {kResultSummaryFormat,
         1,
         1,
         {{1, "2026-12-04", "REQ-CHAT-20261128-055",
           "the scientific result summary of a recorded run: its identity, the verification results, the numbers its calculating steps "
           "recorded, its exports and screenshots"}}},
    };
    return schemas;
}

const SchemaInfo* findSchema(std::string_view format)
{
    for (const SchemaInfo& s : demonstrationSchemas())
        if (s.format == format)
            return &s;
    return nullptr;
}

int currentSchemaVersion(std::string_view format)
{
    const SchemaInfo* s = findSchema(format);
    return s ? s->current : 0;
}

json toJson(const MigrationRecord& m)
{
    json j = {{"format", m.format}, {"from", m.from}, {"to", m.to}, {"changes", m.changes}};
    if (!m.warnings.empty())
        j["warnings"] = m.warnings;
    return j;
}

Result<MigrationRecord> migrateDocument(ojson& document, std::string_view expectedFormat)
{
    using R = Result<MigrationRecord>;
    const std::string what = describe(expectedFormat);
    if (!document.is_object())
        return R::failure("not a " + what + ": not a JSON object");
    const auto format = document.find("format");
    if (format == document.end() || !format->is_string() || format->get<std::string>() != expectedFormat)
        return R::failure("not a " + what + " (format must be '" + std::string(expectedFormat) + "')");
    const SchemaInfo* info = findSchema(expectedFormat);
    if (!info)
        return R::failure("'" + std::string(expectedFormat) + "' is not a demonstration format");
    const auto version = document.find("version");
    if (version == document.end() || !version->is_number_integer())
        return R::failure("the " + what + " has no version (a whole number)");
    int v = version->get<int>();
    const std::string range = info->oldest == info->current ? "version " + std::to_string(info->current)
                                                            : "versions " + std::to_string(info->oldest) + " to " + std::to_string(info->current);
    if (v > info->current)
        return R::failure("unsupported " + what + " version " + std::to_string(v) + ": it was written by a newer Resonant; this one reads " + range +
                          " (open it with a newer Resonant)");
    if (v < info->oldest)
        return R::failure("unsupported " + what + " version " + std::to_string(v) + ": this Resonant reads " + range);
    MigrationRecord m{std::string(expectedFormat), v, v, {}, {}};
    while (v < info->current) {
        const auto& steps = migrationSteps();
        const auto step = std::find_if(steps.begin(), steps.end(), [&](const MigrationStep& s) { return s.format == expectedFormat && s.from == v; });
        if (step == steps.end())
            return R::failure("no migration of the " + what + " from version " + std::to_string(v) + " to " + std::to_string(v + 1));
        if (Status st = step->apply(document, m); !st)
            return R::failure("the " + what + " could not be migrated from version " + std::to_string(v) + " to " + std::to_string(v + 1) + ": " +
                              st.message());
        document["version"] = ++v;
    }
    m.to = v;
    return m;
}

Result<MigrationRecord> migrateDocument(json& document, std::string_view expectedFormat)
{
    // A current document is checked and left alone; an older one is migrated in key order and read back.
    if (document.is_object()) {
        const auto version = document.find("version");
        const auto format = document.find("format");
        if (format != document.end() && format->is_string() && format->get<std::string>() == expectedFormat && version != document.end() &&
            version->is_number_integer() && version->get<int>() == currentSchemaVersion(expectedFormat))
            return MigrationRecord{std::string(expectedFormat), version->get<int>(), version->get<int>(), {}, {}};
    }
    ojson ordered = ojson::parse(document.dump());
    auto m = migrateDocument(ordered, expectedFormat);
    if (m && m.value().migrated())
        document = json::parse(ordered.dump());
    return m;
}

Result<TextMigration> migrateText(const std::string& text)
{
    using R = Result<TextMigration>;
    ojson document;
    try {
        document = ojson::parse(text);
    } catch (const std::exception& e) {
        return R::failure(std::string("not JSON: ") + e.what());
    }
    if (!document.is_object() || !document.contains("format") || !document["format"].is_string())
        return R::failure("not a demonstration file: it has no format");
    const std::string format = document["format"].get<std::string>();
    if (!findSchema(format))
        return R::failure("not a demonstration file: the format '" + format + "' is not one of Resonant's demonstration formats");
    auto m = migrateDocument(document, format);
    if (!m)
        return R::failure(m.message());
    TextMigration out{m.take(), {}};
    if (!out.record.migrated())
        return out;
    // The file's own layout: its indentation (the first indented line), its escaping and its last line end.
    int indent = -1;
    char indentChar = ' ';
    if (const auto newline = text.find('\n'); newline != std::string::npos) {
        size_t k = newline + 1;
        if (k < text.size() && (text[k] == ' ' || text[k] == '\t')) {
            indentChar = text[k];
            indent = 0;
            while (k < text.size() && text[k] == indentChar) {
                ++indent;
                ++k;
            }
        }
    }
    const bool ascii = std::all_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x80; });
    try {
        out.text = document.dump(indent, indentChar, ascii);
    } catch (const std::exception& e) {
        return R::failure(std::string("the migrated document could not be written: ") + e.what());
    }
    if (!text.empty() && text.back() == '\n')
        out.text += '\n';
    return out;
}

}  // namespace resonant::demo
