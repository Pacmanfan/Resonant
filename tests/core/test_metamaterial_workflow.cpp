// The guided design workflow of engineered structures (RES-META-031): the workflow actions that define a
// functional structure and run its analysis, and the built-in workflow that takes a unit cell to a band gap,
// a finite slab with its energy balance and a focusing lens, each step checked on computed numbers.
#include "automation/WorkflowEngine.h"
#include "coupling/EngineeredStructureAnalyses.h"
#include "coupling/EngineeredStructureWorkflows.h"
#include "coupling/WorkflowActions.h"
#include "functional/FunctionalStructure.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace resonant;
using namespace resonant::automation;
using nlohmann::json;

namespace {

std::filesystem::path outputDir(const std::string& name)
{
    const auto dir = std::filesystem::temp_directory_path() / ("resonant-metamaterial-workflow-" + name);
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

}  // namespace

TEST(MetamaterialWorkflow, TheGuidedDesignRunsFromTheCellToTheLensOnComputedNumbers)
{
    const auto workflow = WorkflowLibrary::instance().find(coupling::kMetamaterialDesignWorkflow);
    ASSERT_TRUE(workflow.has_value());
    auto project = Project::createNew("design");
    const auto dir = outputDir("design");
    auto run = runWorkflow(*project, *workflow, {}, nullptr, dir);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_EQ(run.value().status, RunStatus::Completed) << run.value().message;
    const json& o = run.value().outputs;
    // The cell has a gap along the propagation direction; the slab stops the wave at its centre; the audit is
    // verified; the lens concentrates.
    const double centre = o["bands"]["values"]["gap_directional_centre"].get<double>();
    EXPECT_NEAR(centre, 0.5 * (5172.0 + 11051.0), 150.0);
    EXPECT_EQ(o["bands"]["fidelity"], "modal model");
    EXPECT_LT(o["transmission"]["values"]["transmission_mean"].get<double>(), 0.05);
    EXPECT_EQ(o["transmission"]["values"]["energy_balanceVerified"], 1.0);
    EXPECT_EQ(o["transmission"]["fidelity"], "transient spatial model");
    EXPECT_GT(o["focus"]["values"]["focus_gain"].get<double>(), 1.2);
    EXPECT_TRUE(std::filesystem::exists(dir / "metamaterial-design.html"));
    // The structures are in the project: the same project and revision model as everything else.
    const auto structures = functional::structuresOf(*project);
    ASSERT_TRUE(structures);
    ASSERT_EQ(structures.value().size(), 3u);
    EXPECT_EQ(structures.value()[0].id, "wf-crystal");
    EXPECT_EQ(structures.value()[2].analysis.kind, coupling::kStructureFocusingAnalysis);
    // A design that does not do what it is for fails the workflow at the check that says why.
    auto thin = Project::createNew("thin");
    auto failed = runWorkflow(*thin, *workflow, {{"rodRadius", 0.002}}, nullptr, outputDir("thin"));
    ASSERT_TRUE(failed.ok()) << failed.message();
    EXPECT_EQ(failed.value().status, RunStatus::Failed);
    // Rods of 2 mm still stop a narrow band along the propagation direction, but four cells of them do not
    // stop the wave: the slab's check fails and says what to change.
    EXPECT_NE(failed.value().message.find("add cells"), std::string::npos) << failed.value().message;
}

TEST(MetamaterialWorkflow, ActionsDefineAndAnalyzeStructuresAndRefuseWhatIsMissing)
{
    const ActionRegistry& registry = ActionRegistry::instance();
    ASSERT_TRUE(registry.knows("functional.define"));
    ASSERT_TRUE(registry.knows("functional.analyze"));
    auto project = Project::createNew("actions");
    const json none = json::object();
    ActionContext context{*project, nullptr, none, outputDir("actions")};
    // Nothing to analyse yet.
    EXPECT_FALSE(registry.run("functional.analyze", context, json::object()));
    EXPECT_FALSE(registry.run("functional.define", context, json::object()));
    json layered{{"id", "s1"}, {"name", "Layers"}, {"domains", {"acoustic"}},
                 {"analysis", {{"kind", "acoustic.periodic-bands"}, {"model", "acoustic.bloch.layered-transfer-matrix"},
                               {"settings", {{"cell", metastructure::layeredCell(0.03, 0.01, "mat-air", "mat-water").toJson()}, {"bands", 3}}}}}};
    auto defined = registry.run("functional.define", context, {{"structure", layered}});
    ASSERT_TRUE(defined) << defined.message();
    EXPECT_EQ(defined.value()["id"], "s1");
    EXPECT_EQ(defined.value()["replaced"], false);
    auto analyzed = registry.run("functional.analyze", context, {{"structure", "s1"}});
    ASSERT_TRUE(analyzed) << analyzed.message();
    EXPECT_GT(analyzed.value()["values"]["gap_count"].get<double>(), 0.0);
    EXPECT_EQ(analyzed.value()["metrics"]["gap.count"], analyzed.value()["values"]["gap_count"]);
    EXPECT_EQ(analyzed.value()["model"], "acoustic.bloch.layered-transfer-matrix");
    // Defining it again replaces it; an unknown structure and a parameter that is not free are refused.
    defined = registry.run("functional.define", context, {{"structure", layered}});
    ASSERT_TRUE(defined);
    EXPECT_EQ(defined.value()["replaced"], true);
    EXPECT_EQ(functional::structuresOf(*project).value().size(), 1u);
    EXPECT_FALSE(registry.run("functional.analyze", context, {{"structure", "nothing"}}));
    EXPECT_FALSE(registry.run("functional.analyze", context, {{"structure", 3}}));
    EXPECT_FALSE(registry.run("functional.analyze", context, {{"structure", "s1"}, {"set", {{"r", 0.01}}}}));
}
