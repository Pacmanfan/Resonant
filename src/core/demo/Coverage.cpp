// Demonstration coverage (RES-DEMO-031, ADR-000317): the registry, its assessment against the
// demonstrations, and the report. See docs/demos/DEMONSTRATION_COVERAGE.md (generated) and
// docs/demos/DEMO_COVERAGE_SYSTEM.md.
#include "demo/Coverage.h"

#include <algorithm>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

namespace resonant::demo {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

std::vector<std::string> strings(const json& j, const char* key)
{
    std::vector<std::string> out;
    for (const json& v : j.value(key, json::array()))
        out.push_back(v.get<std::string>());
    return out;
}

bool contains(const std::vector<std::string>& list, const std::string& value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

std::string join(const std::vector<std::string>& items, const char* separator = ", ")
{
    std::string out;
    for (const std::string& s : items)
        out += (out.empty() ? "" : separator) + s;
    return out;
}

// A demonstration's short name: its letter ("B") from "demo-b-acoustic-focusing"; a series' letter with the series'
// name ("Optics A") from "demo-optics-a-refractive-typography" (Sculpting Light, REQ-CHAT-20261206-007).
std::string letterOf(const std::string& id)
{
    const auto upper = [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); };
    if (id.rfind("demo-", 0) == 0 && id.size() > 6 && id[6] == '-')
        return std::string(1, upper(id[5]));
    if (const std::string series = "demo-optics-"; id.rfind(series, 0) == 0 && id.size() > series.size() + 1 && id[series.size() + 1] == '-')
        return "Optics " + std::string(1, upper(id[series.size()]));
    return id;
}

std::string cell(std::string s)
{
    std::replace(s.begin(), s.end(), '|', '/');
    std::replace(s.begin(), s.end(), '\n', ' ');
    return s.empty() ? std::string("-") : s;
}

}  // namespace

std::string_view toString(CoverageCategory category)
{
    switch (category) {
    case CoverageCategory::Demonstrated: return "demonstrated";
    case CoverageCategory::Partial: return "partially demonstrated";
    case CoverageCategory::Prepared: return "demonstration prepared";
    case CoverageCategory::NotDemonstrated: return "not demonstrated";
    case CoverageCategory::NotSupported: return "not currently supported";
    }
    return "not demonstrated";
}

bool CoverageEvidence::matches(const DemoStep& step) const
{
    if (step.action == "run" && contains(runs, step.params.value("what", std::string())))
        return true;
    if (contains(actions, step.action))
        return true;
    if (step.action == "project-action" && contains(projectActions, step.params.value("id", std::string())))
        return true;
    const auto op = step.params.find("op");
    if (op != step.params.end() && op->is_string() && contains(operations, step.action + ":" + op->get<std::string>()))
        return true;
    // A camera shot's operation may be inferred (RES-DEMO-024): a step with seconds or keys is a shot.
    if (step.action == "camera" && op == step.params.end() && contains(operations, std::string("camera:shot")) &&
        (step.params.contains("seconds") || step.params.contains("keys") || step.params.contains("path")))
        return true;
    for (const std::string& field : fields) {
        if ((field == "annotations" && !step.annotations.empty()) || (field == "transition" && !step.transition.empty()) ||
            (field == "pace" && !step.pace.empty()) || (field == "narration" && !step.narration.empty()) || (field == "sounds" && !step.sounds.empty()))
            return true;
    }
    return false;
}

Status CoverageEntry::validate() const
{
    if (id.empty() || name.empty())
        return Status::failure("a capability needs an id and a name");
    if (introduced != "existing" && introduced != "new")
        return Status::failure(id + ": introduced is existing or new");
    if (!supported && unsupported.empty())
        return Status::failure(id + ": a capability that is not supported says what is missing");
    if (!supported && !demonstrations.empty())
        return Status::failure(id + ": a capability that is not supported cannot be demonstrated");
    if (!demonstrations.empty() && evidence.empty())
        return Status::failure(id + ": a demonstrated capability names the steps that show it (evidence)");
    std::set<std::string> seen;
    for (const CoverageDemonstration& d : demonstrations) {
        if (d.id.empty() || !seen.insert(d.id).second)
            return Status::failure(id + ": a demonstration is named once, by its id");
        if (d.partial && d.scope.empty())
            return Status::failure(id + ": the demonstration " + d.id + " shows a part: say which (scope)");
    }
    return Status::success();
}

const CoverageEntry* CoverageRegistry::find(const std::string& id) const
{
    for (const CoverageEntry& e : entries)
        if (e.id == id)
            return &e;
    return nullptr;
}

Result<CoverageRegistry> coverageFromJson(const json& input)
{
    using R = Result<CoverageRegistry>;
    try {
        json j = input;
        if (auto m = migrateDocument(j, kCoverageFormat); !m)
            return R::failure(m.message());
        CoverageRegistry r;
        std::set<std::string> ids;
        for (const json& c : j.at("capabilities")) {
            CoverageEntry e;
            e.id = c.at("id").get<std::string>();
            e.name = c.at("name").get<std::string>();
            e.domain = c.value("domain", std::string());
            e.introduced = c.value("introduced", std::string("existing"));
            e.supported = c.value("supported", true);
            e.unsupported = c.value("unsupported", std::string());
            e.helpTopic = c.value("helpTopic", std::string());
            e.documentation = c.value("documentation", std::string());
            const json ev = c.value("evidence", json::object());
            e.evidence = {strings(ev, "runs"), strings(ev, "actions"), strings(ev, "projectActions"), strings(ev, "operations"), strings(ev, "fields")};
            for (const json& d : c.value("demonstrations", json::array())) {
                if (d.is_string())
                    e.demonstrations.push_back({d.get<std::string>(), false, {}});
                else
                    e.demonstrations.push_back({d.at("id").get<std::string>(), d.value("partial", false), d.value("scope", std::string())});
            }
            e.prepared = strings(c, "prepared");
            e.screenshots = strings(c, "screenshots");
            e.topicScreenshots = c.value("topicScreenshots", true);
            e.notes = c.value("notes", std::string());
            if (Status st = e.validate(); !st)
                return R::failure(st.message());
            if (!ids.insert(e.id).second)
                return R::failure("the capability '" + e.id + "' is listed twice");
            r.entries.push_back(std::move(e));
        }
        return r;
    } catch (const std::exception& e) {
        return R::failure(std::string("demonstration coverage: ") + e.what());
    }
}

json toJson(const CoverageEntry& e)
{
    json evidence = json::object();
    const auto put = [&](const char* key, const std::vector<std::string>& v) {
        if (!v.empty())
            evidence[key] = v;
    };
    put("runs", e.evidence.runs);
    put("actions", e.evidence.actions);
    put("projectActions", e.evidence.projectActions);
    put("operations", e.evidence.operations);
    put("fields", e.evidence.fields);
    json demonstrations = json::array();
    for (const CoverageDemonstration& d : e.demonstrations)
        demonstrations.push_back(d.partial ? json{{"id", d.id}, {"partial", true}, {"scope", d.scope}} : json(d.id));
    json j = {{"id", e.id}, {"name", e.name}, {"domain", e.domain}, {"introduced", e.introduced}};
    if (!e.supported) {
        j["supported"] = false;
        j["unsupported"] = e.unsupported;
    }
    j["helpTopic"] = e.helpTopic;
    j["documentation"] = e.documentation;
    if (!evidence.empty())
        j["evidence"] = evidence;
    j["demonstrations"] = demonstrations;
    if (!e.prepared.empty())
        j["prepared"] = e.prepared;
    if (!e.screenshots.empty())
        j["screenshots"] = e.screenshots;
    if (!e.topicScreenshots)
        j["topicScreenshots"] = false;
    if (!e.notes.empty())
        j["notes"] = e.notes;
    return j;
}

Result<CoverageRegistry> loadCoverage(const fs::path& file)
{
    std::ifstream in(file);
    if (!in)
        return Result<CoverageRegistry>::failure("cannot read " + file.filename().string());
    try {
        return coverageFromJson(json::parse(in));
    } catch (const std::exception& e) {
        return Result<CoverageRegistry>::failure(file.filename().string() + ": " + e.what());
    }
}

std::map<std::string, HelpTopicInfo> readHelpTopics(const fs::path& helpSource)
{
    std::map<std::string, HelpTopicInfo> topics;
    std::error_code error;
    static const std::regex image(R"(images/screenshots/([A-Za-z0-9_.-]+\.png))");
    for (fs::recursive_directory_iterator it(helpSource, error), end; it != end; it.increment(error)) {
        if (error)
            break;
        if (it->path().extension() != ".md")
            continue;
        std::ifstream in(it->path());
        std::string line;
        HelpTopicInfo t;
        t.file = it->path().lexically_relative(helpSource).generic_string();
        bool front = false, first = true;
        std::set<std::string> shots;
        while (std::getline(in, line)) {
            if (first && line == "---") {
                front = true;
                first = false;
                continue;
            }
            first = false;
            if (front) {
                if (line == "---") {
                    front = false;
                    continue;
                }
                const auto colon = line.find(':');
                if (colon == std::string::npos)
                    continue;
                const std::string key = line.substr(0, colon);
                std::string value = line.substr(colon + 1);
                value.erase(0, value.find_first_not_of(' '));
                if (key == "id")
                    t.id = value;
                else if (key == "title")
                    t.title = value;
                else if (key == "status")
                    t.status = value;
                continue;
            }
            for (std::sregex_iterator m(line.begin(), line.end(), image), last; m != last; ++m)
                if (shots.insert((*m)[1].str()).second)
                    t.screenshots.push_back((*m)[1].str());
        }
        if (!t.id.empty())
            topics[t.id] = t;
    }
    return topics;
}

std::vector<std::string> visualizationTechniques(const DemoSequence& sequence)
{
    std::set<std::string> out;
    for (const DemoStep& s : sequence.steps) {
        const std::string op = s.params.value("op", std::string());
        if (s.action == "visualization") {
            const std::string domain = s.params.value("domain", std::string()), quantity = s.params.value("quantity", std::string());
            if (!quantity.empty())
                out.insert((domain.empty() ? std::string("field") : domain) + " field: " + quantity);
        } else if (s.action == "layers") {
            if (op == "add" || op == "ensemble") {
                std::vector<json> layers;
                if (op == "add")
                    layers.push_back(s.params.value("layer", json::object()));
                else
                    for (const json& l : s.params.value("layers", json::array()))
                        layers.push_back(l);
                for (const json& l : layers)
                    if (l.is_object() && l.contains("technique") && l["technique"].is_string())
                        out.insert("layer: " + l["technique"].get<std::string>());
            } else if (op == "animate")
                out.insert("layer transitions");
            else if (op == "spotlight")
                out.insert("spotlight");
            else if (op == "sync")
                out.insert("synchronized views");
            else if (op == "compare")
                out.insert("comparison (" + s.params.value("mode", std::string("dissolve")) + ")");
            else if (op == "transition")
                out.insert("presentation-state transition");
            else if (op == "probe")
                out.insert("probe readout");
        } else if (s.action == "camera") {
            const bool shot = !op.empty() || s.params.contains("seconds") || s.params.contains("keys") || s.params.contains("path");
            out.insert(shot ? "camera: " + (op.empty() ? std::string("shot") : op) : std::string("camera: fixed view"));
        } else if (s.action == "animate")
            out.insert("wave animation");
        else if (s.action == "playback")
            out.insert("scientific animation: " + s.params.value("kind", std::string("playback")));
        else if (s.action == "bell" || s.action == "pendulum" || s.action == "fabricator")
            out.insert("presentation controller (" + s.action + ")");
        else if (s.action == "show" && s.params.contains("result"))
            out.insert("results shown in their panel");
        for (const StepAnnotation& a : s.annotations)
            out.insert("annotation: " + a.kind);
        if (!s.transition.empty())
            out.insert("scene " + s.transition.kind);
    }
    return {out.begin(), out.end()};
}

CoverageReport assessCoverage(const CoverageRegistry& registry, const DemoLibrary& library, const fs::path& root)
{
    CoverageReport report;
    const auto topics = readHelpTopics(root / "help" / "src");
    std::set<std::string> captured;
    try {
        const json manifest = json::parse(std::ifstream(root / "help" / "screenshots" / "manifest.json"));
        for (const json& s : manifest.value("screenshots", json::array())) {
            const std::string name = s.value("name", std::string());
            captured.insert(name);
            if (s.contains("capture") && s["capture"].contains("annotations") && name.size() > 4)
                captured.insert(name.substr(0, name.size() - 4) + "-annotated.png");
        }
    } catch (const std::exception&) {
        report.problems.push_back("the screenshot manifest help/screenshots/manifest.json cannot be read");
    }
    for (CoverageCategory c : {CoverageCategory::Demonstrated, CoverageCategory::Partial, CoverageCategory::Prepared, CoverageCategory::NotDemonstrated,
                               CoverageCategory::NotSupported})
        report.counts[c] = 0;
    for (const CoverageEntry& e : registry.entries) {
        CoverageAssessment a;
        a.entry = e;
        if (!e.helpTopic.empty()) {
            const auto t = topics.find(e.helpTopic);
            a.helpStatus = t == topics.end() ? std::string("missing") : t->second.status;
            if (t == topics.end())
                a.problems.push_back("no help topic '" + e.helpTopic + "'");
            else if (e.topicScreenshots)
                a.screenshots = t->second.screenshots;
        } else
            a.helpStatus = "-";
        for (const std::string& s : e.screenshots)
            if (!contains(a.screenshots, s))
                a.screenshots.push_back(s);
        a.screenshotsCaptured = !a.screenshots.empty();
        for (const std::string& s : a.screenshots) {
            if (!fs::exists(root / "help" / "src" / "images" / "screenshots" / s)) {
                a.problems.push_back("the screenshot " + s + " does not exist");
                a.screenshotsCaptured = false;
            } else if (!captured.count(s)) {
                a.problems.push_back("the screenshot " + s + " is not captured from the application (not in help/screenshots/manifest.json)");
                a.screenshotsCaptured = false;
            }
        }
        if (!e.documentation.empty() && !fs::exists(root / e.documentation))
            a.problems.push_back("no document " + e.documentation);
        // Shown only by an available demonstration that runs a step that does it.
        std::vector<std::string> objectives;
        std::set<std::string> techniques;
        int criteria = 0;
        bool expectations = false;
        std::vector<std::string> checked;
        for (const CoverageDemonstration& listed : e.demonstrations) {
            const LoadedDemo* d = library.find(listed.id);
            if (!d) {
                a.problems.push_back("no demonstration '" + listed.id + "'");
                continue;
            }
            if (d->profile.status == "planned") {
                a.problems.push_back("the demonstration '" + listed.id + "' is planned: list it under prepared");
                continue;
            }
            CoverageAssessment::Shown shown{d->profile.id, d->profile.name, d->profile.status, listed.partial || d->profile.status == "partial", listed.scope, {}};
            for (const DemoStep& s : d->sequence.steps)
                if (e.evidence.matches(s)) {
                    shown.steps.push_back(s.id);
                    expectations = expectations || !s.expect.empty();
                }
            if (shown.steps.empty()) {
                a.problems.push_back("the demonstration '" + listed.id + "' is listed, but none of its steps shows the capability (evidence)");
                continue;
            }
            if (shown.partial && shown.scope.empty())
                shown.scope = "the demonstration itself is partial: " + join(d->profile.remaining, "; ");
            objectives.push_back(letterOf(d->profile.id) + ": " + (d->profile.objective.empty() ? d->profile.description : d->profile.objective));
            for (const std::string& t : visualizationTechniques(d->sequence))
                techniques.insert(t);
            // Numerically checked: a criterion of the demonstration reads a step that shows the capability.
            std::vector<std::string> ids;
            for (const VerificationCriterion& c : d->profile.verification)
                if (!c.step.empty() && contains(shown.steps, c.step))
                    ids.push_back(c.id);
            if (!ids.empty()) {
                criteria += static_cast<int>(ids.size());
                checked.push_back(letterOf(d->profile.id) + " (" + join(ids) + ")");
            }
            a.shownBy.push_back(std::move(shown));
        }
        for (const std::string& p : e.prepared) {
            const bool file = p.find('/') != std::string::npos;
            const LoadedDemo* planned = file ? nullptr : library.find(p);
            if ((file && !fs::exists(root / p)) || (!file && (!planned || planned->profile.status != "planned")))
                a.problems.push_back("nothing prepares it at '" + p + "' (a scenario file or a planned demonstration)");
        }
        a.objective = join(objectives, "; ");
        a.visualization.assign(techniques.begin(), techniques.end());
        if (!e.supported)
            a.category = CoverageCategory::NotSupported;
        else if (std::any_of(a.shownBy.begin(), a.shownBy.end(), [](const CoverageAssessment::Shown& s) { return !s.partial; }))
            a.category = CoverageCategory::Demonstrated;
        else if (!a.shownBy.empty())
            a.category = CoverageCategory::Partial;
        else if (!e.prepared.empty())
            a.category = CoverageCategory::Prepared;
        else
            a.category = CoverageCategory::NotDemonstrated;
        if (a.shownBy.empty())
            a.verification = "-";
        else if (criteria > 0)
            a.verification = "numerically checked: " + join(checked);
        else if (expectations)
            a.verification = "checked by its steps' expected states";
        else
            a.verification = "shown, not checked numerically";
        report.counts[a.category] += 1;
        report.withScreenshots += a.screenshotsCaptured ? 1 : 0;
        report.numericallyChecked += criteria > 0 ? 1 : 0;
        for (const std::string& p : a.problems)
            report.problems.push_back(e.id + ": " + p);
        report.rows.push_back(std::move(a));
    }
    return report;
}

std::string CoverageReport::markdown() const
{
    std::ostringstream md;
    const auto count = [&](CoverageCategory c) {
        const auto it = counts.find(c);
        return it == counts.end() ? 0 : it->second;
    };
    int existing = 0;
    for (const CoverageAssessment& a : rows)
        existing += a.entry.introduced == "existing" ? 1 : 0;
    md << "# Demonstration coverage\n\n"
       << "Generated by `resonant --demo-coverage docs/demos/DEMONSTRATION_COVERAGE.md` from the coverage registry\n"
       << "`demos/coverage.json`, the demonstrations (`demos/profiles`, `demos/sequences`), the help's source\n"
       << "pages and the screenshot manifest (RES-DEMO-031; `DEMO_COVERAGE_SYSTEM.md`). The test\n"
       << "`DemoCoverage.TheBundledCoverageHasNoProblemAndItsReportIsCurrent` fails when it is out of date.\n\n"
       << "A capability is demonstrated only when an available demonstration runs a step that does it (the\n"
       << "registry's evidence). A panel visible in a screenshot is never evidence. A demonstration that shows\n"
       << "a part of a capability, or is itself partial, makes it partially demonstrated.\n\n"
       << "**" << rows.size() << " capabilities** (" << existing << " in the earlier documentation coverage report, " << rows.size() - existing
       << " new): demonstrated " << count(CoverageCategory::Demonstrated) << ", partially demonstrated " << count(CoverageCategory::Partial)
       << ", demonstration prepared " << count(CoverageCategory::Prepared) << ", not demonstrated " << count(CoverageCategory::NotDemonstrated)
       << ", not currently supported " << count(CoverageCategory::NotSupported) << ". Checked numerically by a demonstration: "
       << numericallyChecked << ". With a screenshot captured from the application: " << withScreenshots << ".\n\n";
    md << "## Capabilities\n\n"
       << "| Capability | Introduced | Category | Demonstrations | Verification | Screenshots | Help topic | Documentation |\n"
       << "|---|---|---|---|---|---|---|---|\n";
    for (const CoverageAssessment& a : rows) {
        std::vector<std::string> shown;
        for (const auto& s : a.shownBy)
            shown.push_back(letterOf(s.id) + (s.partial ? " (partial)" : "") + " [" + join(s.steps) + "]");
        md << "| " << cell(a.entry.name) << " | " << a.entry.introduced << " | " << toString(a.category) << " | " << cell(join(shown, "; ")) << " | "
           << cell(a.verification) << " | " << cell(join(a.screenshots)) << " | "
           << (a.entry.helpTopic.empty() ? std::string("-") : "`" + a.entry.helpTopic + "` (" + a.helpStatus + ")") << " | "
           << (a.entry.documentation.empty() ? std::string("-") : "`" + a.entry.documentation + "`") << " |\n";
    }
    md << "\n## What the demonstrations show\n\n"
       << "The scientific objective of each demonstration that shows the capability, and the visualization\n"
       << "techniques its sequence uses (read from its steps).\n\n"
       << "| Capability | Objective | Visualization techniques |\n|---|---|---|\n";
    for (const CoverageAssessment& a : rows)
        if (!a.shownBy.empty()) {
            std::string objective = a.objective;
            for (const auto& s : a.shownBy)
                if (s.partial && !s.scope.empty())
                    objective += " (" + letterOf(s.id) + " shows a part: " + s.scope + ")";
            md << "| " << cell(a.entry.name) << " | " << cell(objective) << " | " << cell(join(a.visualization)) << " |\n";
        }
    for (CoverageCategory c : {CoverageCategory::Prepared, CoverageCategory::NotDemonstrated, CoverageCategory::NotSupported}) {
        std::string title(toString(c));
        title[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(title[0])));
        md << "\n## " << title << "\n\n";
        bool any = false;
        for (const CoverageAssessment& a : rows) {
            if (a.category != c)
                continue;
            any = true;
            md << "- **" << a.entry.name << "**";
            if (c == CoverageCategory::NotSupported)
                md << ": " << a.entry.unsupported;
            if (c == CoverageCategory::Prepared)
                md << ": prepared by " << join(a.entry.prepared);
            if (!a.entry.notes.empty())
                md << (c == CoverageCategory::NotDemonstrated ? ": " : ". ") << a.entry.notes;
            md << "\n";
        }
        if (!any)
            md << "None.\n";
    }
    md << "\n## Problems\n\n";
    if (problems.empty())
        md << "None: every demonstration, help topic, document and screenshot the registry names exists, every\n"
              "demonstration listed runs a step that shows its capability, and every screenshot is captured from the\n"
              "application.\n";
    for (const std::string& p : problems)
        md << "- " << p << "\n";
    return md.str();
}

}  // namespace resonant::demo
