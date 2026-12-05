// CAN-1, the Cooperative Acoustic Network (Prompt 38 stage 7, REQ-CHAT-20261128-179, RES-DPS-040, -041):
// every experiment from the distributed models on examples/distributed/can-1.resonant; independent
// operation against its closed form; the energy balance of every field; synchronization against the
// coherence its clock offsets predict; options that change the study. No outcome is assigned.
#include "coupling/DistributedCan1.h"
#include "coupling/DistributedMaterials.h"
#include "coupling/DistributedOperations.h"
#include "distributed/DistributedSystem.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

std::unique_ptr<Project> example()
{
    auto loaded = loadProjectFile(std::string(RESONANT_SOURCE_DIR) + "/examples/distributed/can-1.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    return std::move(loaded.value().project);
}

const json& experiment(const json& study, const std::string& id)
{
    for (const auto& e : study["experiments"])
        if (e["id"] == id)
            return e;
    static const json none;
    ADD_FAILURE() << "no experiment " << id;
    return none;
}

}  // namespace

TEST(Can1, EveryExperimentIsCalculatedFromTheDistributedModels)
{
    auto p = example();
    auto run = runCan1(*p, Can1Options{});
    ASSERT_TRUE(run.ok()) << run.message();
    const json s = run.value().toJson();
    EXPECT_EQ(s["format"], kCan1StudyFormat);
    ASSERT_EQ(s["experiments"].size(), 6u);
    for (const auto& e : s["experiments"])
        EXPECT_EQ(e["status"], "computed") << e["id"];
    EXPECT_EQ(run.value().cooperating.size(), 4u);
    // Every field balances its energy: what the drivers inject is radiated or absorbed.
    for (const char* id : {"A", "B", "C"}) {
        const json& field = experiment(s, id)["results"]["field"];
        const double injected = field["energy"]["injected"].get<double>();
        EXPECT_GT(injected, 0.0) << id;
        EXPECT_LT(std::abs(field["energy"]["residual"].get<double>()), 1e-9 * injected) << id;
    }
    // A: the nodes on their own; B and C: coordinated, close to the optimum, and the target gains.
    const json &A = experiment(s, "A"), &B = experiment(s, "B"), &C = experiment(s, "C");
    EXPECT_LT(A["results"]["fractionOfOptimum"].get<double>(), 0.5);
    EXPECT_GT(B["results"]["run"]["finalEfficiency"].get<double>(), 0.98);
    EXPECT_GT(C["results"]["run"]["finalEfficiency"].get<double>(), 0.98);
    EXPECT_GT(B["results"]["field"]["targetPressure"].get<double>(), 2.0 * A["results"]["field"]["targetPressure"].get<double>());
    EXPECT_GT(B["results"]["field"]["concentration"].get<double>(), A["results"]["field"]["concentration"].get<double>());
    EXPECT_GT(B["results"]["run"]["convergenceTime"].get<double>(), 0.0);
    EXPECT_GT(C["results"]["optimization"]["messages"].get<long>(), B["results"]["optimization"]["messages"].get<long>());
    EXPECT_EQ(C["results"]["latency"].size(), 8u);  // four latencies, two architectures
    // D: the material states chosen together are at least as good as those chosen alone, for both objectives.
    const json& D = experiment(s, "D")["results"];
    EXPECT_GE(D["comparison"]["cooperativeObjective"].get<double>(), D["comparison"]["independentObjective"].get<double>() - 1e-12);
    EXPECT_LE(D["quietZone"]["cooperativeObjective"].get<double>(), D["quietZone"]["independentObjective"].get<double>() + 1e-12);
    EXPECT_LE(D["quietZone"]["cooperativeObjective"].get<double>(), D["quietZone"]["initialObjective"].get<double>());
    EXPECT_EQ(D["chains"].size(), 4u);
    // E: the shutdown is detected, degrades the target and is recovered from.
    const json& E = experiment(s, "E")["results"];
    EXPECT_GT(E["shutdown"]["detectionLatency"].get<double>(), 0.0);
    EXPECT_LT(E["shutdown"]["detectionLatency"].get<double>(), 1.0);
    EXPECT_LT(E["shutdown"]["minimumEfficiency"].get<double>(), 0.9);
    EXPECT_GT(E["shutdown"]["finalEfficiency"].get<double>(), 0.95);
    // F: unsynchronized, the efficiency is the coherence the clocks' offsets predict; synchronized, it is recovered.
    for (const auto& r : experiment(s, "F")["results"]["runs"]) {
        if (r["synchronization"] == "none" && r["driftPpm"].get<double>() == 0.0) {
            EXPECT_NEAR(r["finalEfficiency"].get<double>(), r["predictedCoherence"].get<double>(), 0.02) << r.dump();
        }
        if (r["synchronization"] == "reference") {
            EXPECT_GT(r["finalEfficiency"].get<double>(), 0.95) << r.dump();
        }
    }
    EXPECT_EQ(s["table"].size(), 3u);
    EXPECT_FALSE(s["limitations"].empty());
}

TEST(Can1, IndependentOperationIsItsClosedFormAndOptionsChangeTheStudy)
{
    auto p = example();
    const distributed::System s = *distributed::workspaceOf(*p).value().system("can-1");
    auto materials = networkMaterials(s, *p);
    ASSERT_TRUE(materials.ok()) << materials.message();
    NetworkOptions network;
    network.materials = materials.value();
    // Independent operation: |sum A_i H_i| at the target, written out from the network's transfer.
    std::map<std::string, Complex> drive;
    for (const char* n : {"N1", "N2", "N3", "N4"})
        drive[std::string(n) + "/driver"] = Complex(2e-3, 0.0);
    auto sol = solveNetwork(s, 1000.0, drive, network);
    ASSERT_TRUE(sol.ok()) << sol.message();
    Complex sum{0.0, 0.0};
    for (size_t i = 0; i < sol.value().outputs.size(); ++i)
        if (sol.value().outputs[i].id == "T/mic")
            for (size_t k = 0; k < sol.value().inputs.size(); ++k)
                if (drive.count(sol.value().inputs[k].id))
                    sum += sol.value().H(Eigen::Index(i), Eigen::Index(k)) * drive.at(sol.value().inputs[k].id);
    auto field = measureCan1Field(s, Can1Options{}, drive, network);
    ASSERT_TRUE(field.ok()) << field.message();
    EXPECT_NEAR(field.value().targetPressure, std::abs(sum), 1e-12 * std::abs(sum));
    EXPECT_EQ(field.value().sweep.size(), 5u);
    // Through the studio's evaluation, with changes to the reference options: another fault node, fewer runs.
    auto r = evaluateDistributed({{"operation", "can1"},
                                  {"system", "can-1"},
                                  {"options", {{"faultNode", "N1"}, {"latencies", {0.002}}, {"losses", {0.0}}, {"clockOffsets", {0.0, 100e-6}}, {"sweep", {1000.0}}}}},
                                 p.get());
    ASSERT_TRUE(r.ok()) << r.message();
    const json& st = r.value()["result"];
    EXPECT_EQ(experiment(st, "E")["results"]["faultNode"], "N1");
    EXPECT_EQ(experiment(st, "C")["results"]["latency"].size(), 2u);
    // What does not fit is refused.
    EXPECT_FALSE(can1OptionsFromJson({{"epoch", 0.0}}).ok());
    EXPECT_FALSE(can1OptionsFromJson({{"faultStart", 9.0}, {"faultEnd", 5.0}}).ok());
    EXPECT_FALSE(evaluateDistributed({{"operation", "can1"}, {"system", "nowhere"}}, p.get()).ok());
}
