#include "demo/Scenario.h"

#include <algorithm>
#include <fstream>
#include <set>

namespace resonant::demo {

using nlohmann::json;

namespace {

constexpr const char* kScenarioFormat = "resonant.demo-scenario";

bool oneOf(const std::string& v, const std::vector<std::string>& set)
{
    return std::find(set.begin(), set.end(), v) != set.end();
}

const std::vector<std::string>& statuses()
{
    static const std::vector<std::string> s = {"available", "partial", "missing"};
    return s;
}

}  // namespace

const std::vector<std::string>& scenarioCapabilityKinds()
{
    static const std::vector<std::string> k = {"matter-capability", "functional-analysis", "lab-model", "coupling-model", "material-state",
                                               "simulation-solver", "method",              "example",   "demo-action",    "none"};
    return k;
}

const std::vector<std::string>& scenarioSupports()
{
    static const std::vector<std::string> s = {"reproducible-setup",     "deterministic-configuration", "controlled-excitation",
                                               "observable-quantities",  "synchronized-visualization",  "simulation-measurement-comparison",
                                               "energy-accounting",      "exportable-results",          "screenshots",
                                               "interaction-traces",     "video-recording"};
    return s;
}

Status DemoScenario::validate() const
{
    if (id.empty() || title.empty() || chain.empty())
        return Status::failure("a scenario needs an id, a title and its chain");
    if (readiness != "ready" && readiness != "partly ready" && readiness != "not ready")
        return Status::failure(id + ": readiness is ready, partly ready or not ready");
    if (!(minimumSeconds > 0.0 && maximumSeconds >= minimumSeconds))
        return Status::failure(id + ": the duration range is invalid");
    if (stages.empty())
        return Status::failure(id + ": a scenario has stages");
    std::set<std::string> ids;
    bool allAvailable = true;
    for (const ScenarioStage& s : stages) {
        if (s.id.empty() || !ids.insert(s.id).second)
            return Status::failure(id + ": every stage has a distinct id");
        if (!oneOf(s.status, statuses()))
            return Status::failure(id + "/" + s.id + ": the status is available, partial or missing");
        if (s.capabilities.empty())
            return Status::failure(id + "/" + s.id + ": a stage names its capability (kind none when nothing exists)");
        for (const ScenarioCapability& c : s.capabilities) {
            if (!oneOf(c.kind, scenarioCapabilityKinds()))
                return Status::failure(id + "/" + s.id + ": unknown capability kind '" + c.kind + "'");
            if (c.kind == "none" && s.status != "missing")
                return Status::failure(id + "/" + s.id + ": only a missing stage can name no capability");
            if (c.kind != "none" && c.id.empty())
                return Status::failure(id + "/" + s.id + ": a capability of kind " + c.kind + " needs an id");
        }
        if (s.status != "available" && s.needed.empty())
            return Status::failure(id + "/" + s.id + ": a stage that is not available says what is needed");
        allAvailable = allAvailable && s.status == "available";
    }
    if (readiness == "ready" && !allAvailable)
        return Status::failure(id + ": a scenario with a stage that is not available is not ready");
    if (supports.size() != scenarioSupports().size())
        return Status::failure(id + ": the scenario states every support (" + std::to_string(scenarioSupports().size()) + ")");
    for (size_t k = 0; k < supports.size(); ++k) {
        if (supports[k].first != scenarioSupports()[k])
            return Status::failure(id + ": the supports are listed in order; expected '" + scenarioSupports()[k] + "'");
        if (!oneOf(supports[k].second.status, statuses()) || supports[k].second.how.empty())
            return Status::failure(id + ": the support '" + supports[k].first + "' needs a status and how it is met");
    }
    return Status::success();
}

json DemoScenario::toJson() const
{
    json st = json::array();
    for (const ScenarioStage& s : stages) {
        json caps = json::array();
        for (const ScenarioCapability& c : s.capabilities)
            caps.push_back({{"kind", c.kind}, {"id", c.id}});
        st.push_back({{"id", s.id}, {"title", s.title}, {"status", s.status}, {"capabilities", caps}, {"needed", s.needed}, {"request", s.request}});
    }
    json sup = json::object();
    for (const auto& [key, s] : supports)
        sup[key] = {{"status", s.status}, {"how", s.how}};
    return {{"format", kScenarioFormat}, {"version", 1}, {"id", id}, {"title", title}, {"chain", chain}, {"readiness", readiness},
            {"durationSeconds", {minimumSeconds, maximumSeconds}}, {"stages", st}, {"supports", sup}, {"rules", rules}};
}

Result<DemoScenario> scenarioFromJson(const json& j)
{
    using R = Result<DemoScenario>;
    try {
        if (j.value("format", std::string()) != kScenarioFormat)
            return R::failure(std::string("not a ") + kScenarioFormat + " document");
        DemoScenario s;
        s.id = j.at("id").get<std::string>();
        s.title = j.value("title", std::string());
        s.chain = j.value("chain", std::string());
        s.readiness = j.value("readiness", std::string());
        if (j.contains("durationSeconds")) {
            s.minimumSeconds = j["durationSeconds"].at(0).get<double>();
            s.maximumSeconds = j["durationSeconds"].at(1).get<double>();
        }
        for (const json& st : j.at("stages")) {
            ScenarioStage stage;
            stage.id = st.value("id", std::string());
            stage.title = st.value("title", std::string());
            stage.status = st.value("status", std::string());
            for (const json& c : st.value("capabilities", json::array()))
                stage.capabilities.push_back({c.value("kind", std::string()), c.value("id", std::string())});
            stage.needed = st.value("needed", std::string());
            stage.request = st.value("request", std::string());
            s.stages.push_back(stage);
        }
        const json sup = j.value("supports", json::object());
        for (const std::string& key : scenarioSupports())
            if (sup.contains(key))
                s.supports.push_back({key, {sup[key].value("status", std::string()), sup[key].value("how", std::string())}});
        s.rules = j.value("rules", std::vector<std::string>{});
        if (Status v = s.validate(); !v)
            return R::failure(v.message());
        return s;
    } catch (const std::exception& e) {
        return R::failure(std::string("demonstration scenario: ") + e.what());
    }
}

ScenarioLibrary loadScenarios(const std::filesystem::path& root)
{
    ScenarioLibrary out;
    const std::filesystem::path dir = root / "demos" / "scenarios";
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        out.errors.push_back("no scenarios folder: demos/scenarios");
        return out;
    }
    std::vector<std::filesystem::path> files;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        if (e.path().extension() == ".json")
            files.push_back(e.path());
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        std::ifstream in(f);
        json j = json::parse(in, nullptr, false);
        if (j.is_discarded()) {
            out.errors.push_back(f.filename().string() + ": not valid JSON");
            continue;
        }
        auto s = scenarioFromJson(j);
        if (!s)
            out.errors.push_back(f.filename().string() + ": " + s.message());
        else
            out.scenarios.push_back(s.take());
    }
    return out;
}

}  // namespace resonant::demo
