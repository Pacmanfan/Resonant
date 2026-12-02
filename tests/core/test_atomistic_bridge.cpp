// The atomistic-to-continuum bridge as a workflow (REQ-CHAT-20261128-107, RES-MSC-020): the
// steps from an atomistic model to a derived revision of an architecture, with an engine that
// runs here (the in-house static lattice) and with engines that do not.
#include "MatterFixture.h"

#include "atomistic/ForceField.h"
#include "atomistic/LatticeStatics.h"
#include "coupling/AtomisticBridge.h"
#include "coupling/MatterAnalyses.h"
#include "matter/ArchitectureElements.h"
#include "materials/MaterialField.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace matter_test;
using namespace resonant::matter;
using coupling::AtomisticTask;

namespace {

AtomisticTask argon()
{
    AtomisticTask t;
    t.property = "elastic-constants";
    t.structure = atomistic::cubicCrystal("fcc", 5.26e-10, "Ar").value();
    t.forceField = "lj.argon";
    return t;
}

}  // namespace

TEST(AtomisticBridge, TheWorkflowRunsItsStepsAndRecordsWhatEachFound)
{
    const auto w = coupling::runBridgeWorkflow("resonant.lattice-statics", argon());
    ASSERT_TRUE(w.complete) << w.toJson().dump(1);
    ASSERT_EQ(w.steps.size(), 6u);
    const char* names[6] = {"define", "execute", "validate", "extract", "uncertainty", "units"};
    for (int k = 0; k < 6; ++k) {
        EXPECT_EQ(w.steps[k].number, k + 1);
        EXPECT_EQ(w.steps[k].name, names[k]);
        EXPECT_EQ(w.steps[k].status, "done") << w.steps[k].detail;
    }
    // The model is recorded.
    EXPECT_EQ(w.step(1)->data["composition"]["Ar"], 4);
    EXPECT_EQ(w.step(1)->data["forceField"], "lj.argon");
    // Validation: converged in the strain amplitude; a stable cubic solid; and the Cauchy relation
    // of a pair potential, which is the limit of what these constants can mean.
    const json& v = w.step(3)->data;
    EXPECT_LT(v["convergence"]["largestRelativeChange"].get<double>(), 0.01);
    EXPECT_TRUE(v["mechanicallyStable"].get<bool>());
    EXPECT_EQ(v["symmetry"], "cubic");
    EXPECT_TRUE(v.value("cauchyRelation", false));
    bool zeroKelvin = false;
    for (const auto& s : v["scope"])
        zeroKelvin = zeroKelvin || s.get<std::string>().find("0 K") != std::string::npos;
    EXPECT_TRUE(zeroKelvin);
    // The result is the engine's own: the same constants as a direct call.
    ASSERT_EQ(w.properties.size(), 1u);
    const auto& ff = *atomistic::findForceField("lj.argon");
    auto relaxed = atomistic::relaxIsotropic(argon().structure, ff);
    auto direct = atomistic::elasticConstants(relaxed.value().crystal, ff, {}, 1e-4);
    ASSERT_TRUE(direct.ok());
    EXPECT_NEAR(w.properties.front().values[0], direct.value().C(0, 0), 1e-9 * direct.value().C(0, 0));
    EXPECT_EQ(w.properties.front().unit, "Pa");
    EXPECT_NE(w.properties.front().uncertaintyKind, "none");
    // A result that is not converged is refused, and nothing is extracted: at a strain amplitude
    // of 1e-3 neighbours cross the potential's cutoff and C12 changes by more than a tenth.
    const auto strict = coupling::runBridgeWorkflow("resonant.lattice-statics", argon(), {{"coarseStrain", 1e-3}});
    EXPECT_GT(strict.step(3)->data["convergence"]["largestRelativeChange"].get<double>(), 0.05);
    EXPECT_FALSE(strict.complete);
    EXPECT_EQ(strict.step(3)->status, "refused");
    EXPECT_EQ(strict.step(4)->status, "skipped");
    EXPECT_TRUE(strict.properties.empty());
}

TEST(AtomisticBridge, AnEngineThatIsNotHereStopsTheWorkflowAndNothingIsInvented)
{
    // LAMMPS is not installed on the verification machine; where it is, this case does not apply.
    auto lammps = coupling::engineAdapter("lammps");
    ASSERT_TRUE(lammps);
    if (lammps->available())
        GTEST_SKIP() << "LAMMPS is available here";
    const auto w = coupling::runBridgeWorkflow("lammps", argon());
    EXPECT_FALSE(w.complete);
    EXPECT_EQ(w.step(1)->status, "done");
    EXPECT_EQ(w.step(2)->status, "not-available");
    EXPECT_FALSE(w.step(2)->detail.empty());
    for (int k = 3; k <= 6; ++k)
        EXPECT_EQ(w.step(k)->status, "skipped");
    EXPECT_TRUE(w.properties.empty());
    // And there is nothing to transfer.
    auto project = example("a-homogeneous-plate.resonant");
    ASSERT_TRUE(project);
    const Architecture a = architecture(*project, "arch-plate");
    auto plan = coupling::bridgeTransferPlan(a, w, a.regions.front().id, "rep-argon");
    ASSERT_FALSE(plan);
    EXPECT_NE(plan.message().find("step 2"), std::string::npos) << plan.message();
    // An engine without an adapter, and a force field that does not cover the species.
    EXPECT_EQ(coupling::runBridgeWorkflow("quantum-espresso", argon()).step(1)->status, "refused");
    AtomisticTask copper = argon();
    copper.structure = atomistic::cubicCrystal("fcc", 3.6e-10, "Cu").value();
    const auto wrong = coupling::runBridgeWorkflow("resonant.lattice-statics", copper);
    EXPECT_FALSE(wrong.complete);
    EXPECT_EQ(wrong.step(1)->status, "refused");
    EXPECT_NE(wrong.step(1)->detail.find("Cu"), std::string::npos);
}

TEST(AtomisticBridge, TheResultBecomesADerivedRevisionThatTheContinuumReads)
{
    auto project = example("a-homogeneous-plate.resonant");
    ASSERT_TRUE(project);
    const Architecture a = architecture(*project, "arch-plate");
    const std::string region = a.regions.front().id;
    const auto w = coupling::runBridgeWorkflow("resonant.lattice-statics", argon());
    ASSERT_TRUE(w.complete);
    auto plan = coupling::bridgeTransferPlan(a, w, region, "rep-argon");
    ASSERT_TRUE(plan) << plan.message();
    // The plan changes nothing; it is a document to derive a revision from.
    EXPECT_TRUE(a.transfers.empty());
    auto changed = Architecture::fromJson(plan.value()["architecture"]);
    ASSERT_TRUE(changed) << changed.message();
    ASSERT_EQ(changed.value().transfers.size(), 1u);
    const Transfer& t = changed.value().transfers.front();
    EXPECT_EQ(t.sourceKind, "atomistic");
    EXPECT_EQ(t.region, region);
    EXPECT_EQ(t.validity, "not-assessed");
    EXPECT_FALSE(t.modelKey.empty());  // the digest of the engine's input
    EXPECT_NE(t.method.find("lj.argon"), std::string::npos);
    ASSERT_EQ(t.assigned.size(), 1u);
    // The record validates, and the field is a computed stiffness of the region.
    EXPECT_FALSE(hasErrors(validate(changed.value(), project.get())));
    const materials::MaterialField* field = nullptr;
    for (const auto& f : changed.value().materialFields)
        if (f.id == t.assigned.front())
            field = &f;
    ASSERT_TRUE(field);
    EXPECT_EQ(field->source, "computed");
    EXPECT_EQ(field->region, region);
    // The warning says what the transfer assumes.
    ASSERT_FALSE(plan.value()["warnings"].empty());
    EXPECT_NE(plan.value()["warnings"][0].get<std::string>().find("single perfect crystal"), std::string::npos);
    // The continuum reads it: the three-dimensional solid accepts the stack with the field, and
    // its first mode moves from the plate's own to that of the much softer crystal.
    auto before = coupling::analyzeStack(a, a.stacks.front().id, "layered-solid", {{"study", "modes"}, {"elements", 4}}, project->materials);
    auto after = coupling::analyzeStack(changed.value(), a.stacks.front().id, "layered-solid", {{"study", "modes"}, {"elements", 4}}, project->materials);
    ASSERT_TRUE(before) << before.message();
    ASSERT_TRUE(after) << after.message();
    EXPECT_LT(after.value()["metrics"]["f1"].get<double>(), 0.5 * before.value()["metrics"]["f1"].get<double>());
    // A second transfer of the same source is refused, and so is a region that does not exist.
    EXPECT_FALSE(coupling::bridgeTransferPlan(changed.value(), w, region, "rep-argon"));
    EXPECT_FALSE(coupling::bridgeTransferPlan(a, w, "no-region", "rep-argon"));
}
