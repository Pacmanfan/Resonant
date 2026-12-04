// The flagship demonstration scenarios (REQ-CHAT-20261128-011, RES-DEMO-011, ADR-000240): the
// electric bell, the energy-focusing metamaterial and the resonant pendulum, each stage naming
// the capability it would use. Every capability named by an available or partial stage exists;
// a missing stage never names something that exists (the readiness would be stale); every
// support the request lists is stated; and the scenarios keep the rules on measured and
// synthetic data.
#include "coupling/CouplingModels.h"
#include "coupling/FunctionalAnalyses.h"
#include "coupling/LaboratoryModels.h"
#include "coupling/MaterialStateModels.h"
#include "coupling/MatterAnalyses.h"
#include "demo/Demo.h"
#include "demo/Scenario.h"
#include "functional/Analysis.h"
#include "project/Project.h"
#include "services/Services.h"
#include "services/Session.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

using namespace resonant;
using namespace resonant::demo;
namespace fs = std::filesystem;
using nlohmann::json;

namespace {

const fs::path kSource = RESONANT_SOURCE_DIR;

// Service/Method pairs of the automation contract, read from its .proto files.
std::set<std::string> contractMethods()
{
    std::set<std::string> out;
    const std::regex service(R"(^service\s+(\w+))"), rpc(R"(^\s*rpc\s+(\w+)\s*\()");
    for (const auto& e : fs::recursive_directory_iterator(kSource / "proto" / "resonant" / "v1")) {
        if (e.path().extension() != ".proto")
            continue;
        std::ifstream in(e.path());
        std::string line, current;
        std::smatch m;
        while (std::getline(in, line)) {
            if (std::regex_search(line, m, service))
                current = m[1];
            else if (!current.empty() && std::regex_search(line, m, rpc))
                out.insert(current + "/" + std::string(m[1]));
        }
    }
    return out;
}

// Whether a capability exists now (and, for a coupling, is not merely planned).
bool exists(const ScenarioCapability& c, const std::set<std::string>& methods, const std::set<std::string>& solvers)
{
    if (c.kind == "matter-capability") {
        for (const auto& m : coupling::matterCapabilities())
            if (m.id == c.id)
                return true;
        return false;
    }
    if (c.kind == "functional-analysis") {
        auto& r = functional::AnalysisRegistry::instance();
        coupling::registerFunctionalAnalyses(r);
        for (const auto& k : r.kinds())
            if (k.id == c.id)
                return true;
        return false;
    }
    if (c.kind == "lab-model")
        return coupling::findLaboratoryModel(c.id) != nullptr;
    if (c.kind == "coupling-model") {
        for (const auto& m : coupling::couplingModels())
            if (m.id == c.id)
                return m.status != "planned";
        return false;
    }
    if (c.kind == "material-state") {
        for (const auto& m : coupling::materialStateModels())
            if (m.id == c.id)
                return m.status == "implemented";
        return false;
    }
    if (c.kind == "simulation-solver")
        return solvers.count(c.id) > 0;
    if (c.kind == "method")
        return methods.count(c.id) > 0;
    if (c.kind == "example")
        return fs::exists(kSource / "examples" / c.id);
    if (c.kind == "demo-action") {
        const auto& a = stepActions();
        return std::find(a.begin(), a.end(), c.id) != a.end();
    }
    return false;  // none
}

// Whether a capability is known at all (planned couplings included): a missing stage names one of these or none.
bool known(const ScenarioCapability& c, const std::set<std::string>& methods, const std::set<std::string>& solvers)
{
    if (c.kind == "coupling-model") {
        for (const auto& m : coupling::couplingModels())
            if (m.id == c.id)
                return true;
        return false;
    }
    return c.kind == "none" || exists(c, methods, solvers);
}

}  // namespace

TEST(DemoScenarios, TheThreeFlagshipScenariosNameOnlyCapabilitiesThatExist)
{
    const ScenarioLibrary lib = loadScenarios(kSource);
    for (const std::string& e : lib.errors)
        ADD_FAILURE() << e;
    std::set<std::string> ids;
    for (const auto& s : lib.scenarios)
        ids.insert(s.id);
    EXPECT_EQ(ids, (std::set<std::string>{"electric-bell", "energy-focusing-metamaterial", "resonant-pendulum"}));

    services::OwnedProjectHost host(Project::createNew("scenarios"));
    services::Session session(host);
    std::set<std::string> solvers;
    const auto listed = session.services().simulation.solvers(services::CallContext{});  // named: a temporary's value() would dangle in the loop
    ASSERT_TRUE(listed);
    for (const auto& s : listed.value())
        solvers.insert(s.id);
    const std::set<std::string> methods = contractMethods();
    ASSERT_GT(methods.size(), 100u);

    for (const DemoScenario& s : lib.scenarios) {
        EXPECT_GE(s.minimumSeconds, 60.0) << s.id;
        EXPECT_LE(s.maximumSeconds, 90.0) << s.id;
        int available = 0;
        for (const ScenarioStage& stage : s.stages) {
            for (const ScenarioCapability& c : stage.capabilities) {
                const std::string where = s.id + "/" + stage.id + ": " + c.kind + " " + c.id;
                if (stage.status == "missing") {
                    EXPECT_TRUE(known(c, methods, solvers)) << where << " is unknown";
                    if (c.kind != "none" && c.kind != "coupling-model") {
                        ADD_FAILURE() << where << ": a missing stage names a capability that exists - update its status";
                    }
                    if (c.kind == "coupling-model") {
                        EXPECT_FALSE(exists(c, methods, solvers)) << where << " exists now: the stage is no longer missing";
                    }
                } else {
                    EXPECT_TRUE(exists(c, methods, solvers)) << where << " does not exist";
                }
            }
            available += stage.status == "available";
        }
        // Readiness follows from the stages: never "ready" with a stage short of available.
        if (s.readiness == "ready") {
            EXPECT_EQ(available, static_cast<int>(s.stages.size())) << s.id;
        }
        // Demonstration J made the energy-focusing scenario ready (REQ-CHAT-20261128-049) and Demonstration N the
        // resonant pendulum (REQ-CHAT-20261128-053); the others are not yet.
        if (s.id != "energy-focusing-metamaterial" && s.id != "resonant-pendulum") {
            EXPECT_NE(s.readiness, "ready") << s.id << ": not ready in this milestone";
        }
        // The rules on measured and synthetic data are stated.
        bool measured = false;
        for (const std::string& r : s.rules)
            measured = measured || r.find("never synthesized") != std::string::npos;
        EXPECT_TRUE(measured) << s.id;
        // No comparison with measurement is claimed without a measured dataset.
        for (const auto& [key, support] : s.supports) {
            if (key == "simulation-measurement-comparison") {
                EXPECT_NE(support.status, "available") << s.id << ": no measured data exists for a flagship scenario";
            }
        }
    }
}

TEST(DemoScenarios, BrokenScenariosAreRefusedWithTheReason)
{
    json good = json::parse(std::ifstream(kSource / "demos" / "scenarios" / "resonant-pendulum.json"));
    ASSERT_TRUE(scenarioFromJson(good)) << scenarioFromJson(good).message();
    // Its last stage made missing again (as it was before Demonstration N), with what it needs: a valid, partly ready scenario.
    good["readiness"] = "partly ready";
    good["stages"][4]["status"] = "missing";
    good["stages"][4]["capabilities"] = json::array({{{"kind", "none"}, {"id", ""}}});
    good["stages"][4]["needed"] = "animation of the motion with its plots";
    ASSERT_TRUE(scenarioFromJson(good)) << scenarioFromJson(good).message();
    json ready = good;
    ready["readiness"] = "ready";
    EXPECT_FALSE(scenarioFromJson(ready));  // a missing stage
    json nothing = good;
    nothing["stages"][0]["capabilities"] = json::array({{{"kind", "none"}, {"id", ""}}});
    EXPECT_FALSE(scenarioFromJson(nothing));  // an available or partial stage names no capability
    json unstated = good;
    unstated["supports"].erase("video-recording");
    EXPECT_FALSE(scenarioFromJson(unstated));
    json silent = good;
    silent["stages"][4]["needed"] = "";
    EXPECT_FALSE(scenarioFromJson(silent));  // a missing stage says what is needed
}
