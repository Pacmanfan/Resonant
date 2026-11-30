// RAPN-1, the reference study (REQ-CHAT-20261128-150, RES-PHC-040..042): run from a clean project
// state (the example file), every number from the runs, the configurations changing what the
// network computes, the independent checks, the measurement, reproducibility.
#include "computing/ComputingDesign.h"
#include "coupling/ComputingReferenceStudy.h"
#include "coupling/ComputingRequests.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace resonant;
using nlohmann::json;

namespace {

computing::PhysicalComputingDesign rapn()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples/computing/rapn-1.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    const json designs = loaded.value().project->extensions.at("physical-computing")["designs"];
    auto d = computing::designFromJson(designs.at(0));
    EXPECT_TRUE(d) << d.message();
    EXPECT_TRUE(computing::validateDesign(d.value()).empty());
    return d.take();
}

}  // namespace

TEST(ComputingReferenceStudy, RapnRunsItsOperationsOnItsConfigurationsFromACleanProject)
{
    const auto d = rapn();
    auto r = coupling::runRapnStudy(d);
    ASSERT_TRUE(r) << r.message();
    const json& s = r.value();
    ASSERT_EQ(s["table"].size(), 9u);  // three operations, three configurations
    for (const auto& row : s["table"])
        EXPECT_TRUE(row["ran"].get<bool>()) << row.dump();
    auto row = [&](const std::string& op, const std::string& cfg) {
        for (const auto& x : s["table"])
            if (x["operation"] == op && x["configuration"] == cfg)
                return x;
        return json();
    };
    // Lengthening neck 1-2 lowers the band cavity 2 selects; plugging neck 1-3 leaves cavity 3 silent.
    EXPECT_LT(row("filter", "C")["peakHz"].get<double>(), row("filter", "A")["peakHz"].get<double>());
    int peaksA = 0, peaksB = 0;
    const json featuresA = row("features", "A"), featuresB = row("features", "B");  // named: a member of a temporary would dangle
    for (const auto& p : featuresA["peaks"])
        peaksA += p["peaks"].get<int>();
    for (const auto& p : featuresB["peaks"])
        peaksB += p["peaks"].get<int>();
    EXPECT_GT(peaksA, peaksB);
    // The best cancellation frequency of each configuration, found from its realized transfer,
    // cancels at least as deeply as the design's operating frequency does.
    ASSERT_EQ(s["cancellation"].size(), 3u);
    for (const auto& c : s["cancellation"])
        EXPECT_LE(c["bestSuppressionDb"].get<double>(), c["designSuppressionDb"].get<double>() + 1e-9) << c.dump();
    // The independent checks.
    int duct = 0;
    for (const auto& c : s["checks"]) {
        const std::string what = c["check"];
        if (what.find("stepped duct") != std::string::npos) {
            ++duct;
            EXPECT_LT(std::abs(c["relativeDifference"].get<double>()), 0.05) << c.dump();
        } else if (what.find("time integration") != std::string::npos) {
            EXPECT_LT(c["value"].get<double>(), 5e-3) << c.dump();
        } else if (what.find("power balance") != std::string::npos) {
            EXPECT_LT(c["value"].get<double>(), 1e-9) << c.dump();
        }
    }
    EXPECT_EQ(duct, 2);  // the two open resonators
    // The measurement through the microphones, and the answers from the numbers.
    ASSERT_TRUE(s["measurement"].contains("results"));
    EXPECT_TRUE(s["measurement"]["results"][0]["noise"]["computed"].get<bool>());
    EXPECT_EQ(s["answers"].size(), 4u);
    EXPECT_NE(s["statement"].get<std::string>().find("not been built"), std::string::npos);
    // Reproducible: the same file gives the same study.
    auto again = coupling::runComputingRequest(rapn(), {{"kind", "study"}, {"study", "rapn-1"}});
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value()["result"]["table"], s["table"]);
}
