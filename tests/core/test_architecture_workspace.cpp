// The Architected Matter workspace (REQ-CHAT-20261128-111, RES-FAM-055): the fifteen parts of the work
// on an architecture and the fourteen steps of the guided workflow, each read from the project with its
// evidence and where it is done; the comparison aspects the analyses do not give - geometry,
// constituent and effective properties, the mass of a stack against the hand sum of density times
// thickness, the uncertainty of the stated values and the laboratory's agreement.
#include "LaboratoryFixture.h"
#include "MatterFixture.h"

#include "automation/WorkflowEngine.h"
#include "coupling/ArchitectureWorkspace.h"
#include "coupling/MatterMicrostructure.h"
#include "coupling/MatterWorkflows.h"
#include "materials/Material.h"
#include "matter/MatterArchitecture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

const json& step(const json& guide, int n)
{
    return guide["steps"][static_cast<size_t>(n - 1)];
}

double libraryValue(const Project& p, const std::string& material, PhysicsDomain domain, const std::string& key)
{
    const Material* m = p.materials.find(Id(material));
    EXPECT_NE(m, nullptr) << material;
    const PropertyValue* v = m ? m->property(domain, key) : nullptr;
    EXPECT_NE(v, nullptr) << material << " " << key;
    return v ? v->value : 0.0;
}

}  // namespace

TEST(ArchitectureWorkspace, TheGuideReadsEveryStepFromTheProjectAndNamesWhereItIsDone)
{
    auto project = matter_test::example("f-multimaterial-structure.resonant");
    ASSERT_TRUE(project);
    auto w = matter::workspaceOf(*project);
    ASSERT_TRUE(w) << w.message();
    json guide = architectureWorkspace(w.value(), *project, "arch-multi");
    ASSERT_TRUE(guide.is_object());
    ASSERT_EQ(guide["items"].size(), 15u);
    ASSERT_EQ(guide["steps"].size(), 14u);
    for (int n = 1; n <= 14; ++n) {
        EXPECT_EQ(step(guide, n)["step"], n);
        const std::string s = step(guide, n)["status"].get<std::string>();
        EXPECT_TRUE(s == "done" || s == "open" || s == "attention" || s == "not-applicable") << n << " " << s;
        EXPECT_TRUE(step(guide, n)["where"].contains("service")) << n;
    }
    // What the example holds: regions with their materials and a process; nothing from the laboratory,
    // no optimization, no revision.
    EXPECT_EQ(step(guide, 3)["status"], "done");
    EXPECT_EQ(step(guide, 6)["status"], "done");
    EXPECT_EQ(step(guide, 10)["status"], "open");
    EXPECT_EQ(step(guide, 11)["status"], "open");
    EXPECT_EQ(step(guide, 12)["status"], "open");
    EXPECT_EQ(step(guide, 13)["status"], "open");
    EXPECT_EQ(step(guide, 14)["status"], "open");
    EXPECT_EQ(step(guide, 11)["where"]["dock"], "Laboratory");
    EXPECT_EQ(step(guide, 7)["where"]["tab"], "Manufacture");
    ASSERT_TRUE(guide["next"].is_object());
    EXPECT_NE(guide["next"]["status"], "done");

    // A lattice in the core: a family is selected and the cell has something to homogenize.
    matter::Architecture a = *w.value().find("arch-multi");
    matter::Feature lattice;
    lattice.id = "core-lattice";
    lattice.kind = "lattice";
    lattice.region = "core";
    lattice.materialId = "mat-fam-al6061";
    lattice.shape = "strut-network";
    lattice.family = "cubic";
    lattice.dimensions["cellSize"] = matter::SourcedValue{4e-3, "m", "assumed"};
    lattice.dimensions["strutDiameter"] = matter::SourcedValue{8e-4, "m", "assumed"};
    a.features.push_back(lattice);
    // A revision derived from it, recorded in its history.
    matter::RevisionRecord record;
    record.revision = matter::revision(a);
    record.from = "arch-multi@" + guide["revision"].get<std::string>();
    record.reason = "derived";
    a.history.push_back(record);
    matter::Workspace changed = w.value();
    *changed.find("arch-multi") = a;
    const json after = architectureWorkspace(changed, *project, "arch-multi");
    EXPECT_EQ(step(after, 1)["status"], "done");
    EXPECT_EQ(step(after, 1)["evidence"]["families"][0], "cubic");
    EXPECT_EQ(step(after, 9)["status"], "open");  // a cell to homogenize, no transfer yet
    EXPECT_EQ(step(after, 14)["status"], "done");
    EXPECT_EQ(after["items"][1]["evidence"]["features"]["lattice"], 1);
    EXPECT_TRUE(architectureWorkspace(w.value(), *project, "arch-none").is_null());
}

TEST(ArchitectureWorkspace, ComparisonAspectsAddGeometryPropertiesMassUncertaintyAndExperiment)
{
    auto project = matter_test::example("b-energy-converter.resonant");
    ASSERT_TRUE(project);
    const matter::Architecture bonded = matter_test::architecture(*project, "arch-bonded");
    const json aspects = comparisonAspects(bonded, *project);
    const json& rows = aspects["rows"];
    EXPECT_EQ(rows["geometry.layers"], 6);
    // The mass of the stack per area: density times thickness, summed by hand from the library.
    double mass = 0.0, thickness = 0.0;
    for (const auto& l : bonded.stacks.front().layers) {
        const matter::FunctionalRegion* r = bonded.region(l.region);
        ASSERT_NE(r, nullptr);
        mass += libraryValue(*project, r->materialId, PhysicsDomain::Mechanical, "density") * l.thickness;
        thickness += l.thickness;
    }
    EXPECT_NEAR(rows["mass.perArea"].get<double>(), mass, 1e-9 * mass);
    EXPECT_NEAR(rows["geometry.thickness"].get<double>(), thickness, 1e-15);
    // A region of one library material: its constituent and its effective value are the library's.
    const double steel = libraryValue(*project, "mat-fam-steel316", PhysicsDomain::Mechanical, "youngsModulus");
    EXPECT_NEAR(rows["constituents.substrate.mat-fam-steel316.mechanical.youngsModulus"].get<double>(), steel, 1e-9 * steel);
    EXPECT_NEAR(rows["effective.substrate.mechanical.youngsModulus"].get<double>(), steel, 1e-9 * steel);
    // The stated values and their uncertainty add up; the laboratory holds nothing on it.
    EXPECT_EQ(rows["uncertainty.statedValues"].get<int>(), rows["uncertainty.withUncertainty"].get<int>() + rows["uncertainty.withoutUncertainty"].get<int>());
    EXPECT_EQ(rows["experiment.studies"], 0);
    EXPECT_EQ(rows["experiment.validationStatus"], "no validation");
}

TEST(ArchitectureWorkspace, TheServiceGivesTheGuideAndComparesArchitecturesByEveryAspect)
{
    laboratory_test::Fixture f("b-energy-converter.resonant", "matter");
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto guide = f.s.matter.evaluate(f.local(), "arch-bonded", "workspace", json::object());
    ASSERT_TRUE(guide) << guide.error().message;
    EXPECT_EQ(guide.value()["steps"].size(), 14u);
    EXPECT_EQ(guide.value()["operation"], "workspace");
    // The comparison: the analyses' metrics and manufacturing, then geometry, properties, mass, uncertainty
    // and experiment for both architectures.
    auto compared = f.s.matter.compare(f.local(), {{"architectures", {"arch-bonded", "arch-film"}}, {"analyses", json::array({{{"analysis", "laminate"}}})}});
    ASSERT_TRUE(compared) << compared.error().message;
    const json& table = compared.value().result["metrics"];
    for (const char* row : {"manufacturing.status", "geometry.layers", "geometry.thickness", "mass.perArea", "uncertainty.statedValues",
                            "experiment.validationStatus", "effective.substrate.mechanical.youngsModulus"}) {
        ASSERT_TRUE(table.contains(row)) << row;
        EXPECT_TRUE(table[row].contains("arch-bonded")) << row;
        EXPECT_TRUE(table[row].contains("arch-film")) << row;
    }
    EXPECT_EQ(table["geometry.layers"]["arch-bonded"], 6);
    EXPECT_EQ(table["geometry.layers"]["arch-film"], 5);
    // The film is thinner: less mass per area.
    EXPECT_LT(table["mass.perArea"]["arch-film"].get<double>(), table["mass.perArea"]["arch-bonded"].get<double>());
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);  // reading changes nothing
}

TEST(ArchitectureWorkspace, TheGuidedReviewWalksAnArchitectureThroughTheWorkflowEngine)
{
    // The built-in review on the multimaterial example with a lattice in its core: the guide, the
    // manufacturability, the cell homogenized - the same value as the homogenization itself - and a report.
    auto project = matter_test::example("f-multimaterial-structure.resonant");
    ASSERT_TRUE(project);
    matter::Architecture a = matter_test::architecture(*project, "arch-multi");
    matter::Feature lattice;
    lattice.id = "core-lattice";
    lattice.kind = "lattice";
    lattice.region = "core";
    lattice.materialId = "mat-fam-al6061";
    lattice.shape = "strut-network";
    lattice.family = "cubic";
    lattice.dimensions["cellSize"] = matter::SourcedValue{4e-3, "m", "assumed"};
    lattice.dimensions["strutDiameter"] = matter::SourcedValue{8e-4, "m", "assumed"};
    lattice.distribution = "periodic";
    a.features.push_back(lattice);
    matter_test::put(*project, a);
    const auto workflow = automation::WorkflowLibrary::instance().find(kArchitectureReviewWorkflow);
    ASSERT_TRUE(workflow.has_value());
    const auto dir = std::filesystem::temp_directory_path() / "resonant-architecture-review";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    auto run = automation::runWorkflow(*project, *workflow, {{"voxels", 40}}, nullptr, dir);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_EQ(run.value().status, automation::RunStatus::Completed) << run.value().message;
    const json& o = run.value().outputs;
    EXPECT_EQ(o["guide"]["values"]["step_1"], "done");  // a family is chosen
    EXPECT_EQ(o["guide"]["steps"].size(), 14u);
    const auto direct = homogenizeMicrostructure(a, *project, {{"feature", "core-lattice"}, {"voxels", 40}, {"property", "thermal"}, {"voidConductivity", 0.026}});
    ASSERT_TRUE(direct) << direct.message();
    EXPECT_NEAR(o["cell"]["values"]["kxx"].get<double>(), direct.value()["tensor"][0][0].get<double>(), 1e-12);
    EXPECT_TRUE(std::filesystem::exists(dir / "architecture-review.html"));
    // A feature the architecture does not have stops the review at the homogenization, with the reason.
    auto missing = automation::runWorkflow(*project, *workflow, {{"feature", "no-feature"}, {"voxels", 20}}, nullptr, dir);
    ASSERT_TRUE(missing.ok()) << missing.message();
    EXPECT_EQ(missing.value().status, automation::RunStatus::Failed);

    // Step 14 through the engine: a derived revision; the source stays as it was.
    const std::string before = matter::revision(a);
    const auto& actions = automation::ActionRegistry::instance();
    ASSERT_TRUE(actions.knows("matter.revise"));
    json outputs = json::object();
    automation::ActionContext context{*project, nullptr, outputs, dir};
    matter::Architecture thicker = a;
    thicker.features.back().dimensions["strutDiameter"].value = 9e-4;
    // Nothing changed is no revision.
    EXPECT_FALSE(actions.run("matter.revise", context, {{"architecture", "arch-multi"}, {"newId", "arch-multi-r0"}, {"reason", "derived"},
                                                       {"basis", "the guided review"}}));
    auto revised = actions.run("matter.revise", context, {{"architecture", "arch-multi"}, {"architectureDocument", thicker.toJson()}, {"newId", "arch-multi-r1"},
                                                         {"reason", "derived"}, {"basis", "the guided review"}, {"date", "2026-12-04"}});
    ASSERT_TRUE(revised) << revised.message();
    EXPECT_EQ(revised.value()["architecture"], "arch-multi-r1");
    EXPECT_EQ(matter::revision(matter_test::architecture(*project, "arch-multi")), before);
    const json guide = architectureWorkspace(matter::workspaceOf(*project).value(), *project, "arch-multi");
    EXPECT_EQ(guide["steps"][13]["status"], "done");
    EXPECT_FALSE(actions.run("matter.revise", context, {{"architecture", "arch-multi"}, {"newId", "arch-multi"}, {"reason", "derived"}, {"basis", "x"}}));
}
