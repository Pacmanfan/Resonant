// RAPN-1, the reference study (REQ-CHAT-20261128-150, RES-PHC-040..042): run from a clean project
// state (the example file), every number from the runs, the configurations changing what the
// network computes, the independent checks, the measurement, reproducibility.
#include "computing/ComputingDesign.h"
#include "coupling/ComputingReferenceStudy.h"
#include "coupling/ComputingRequests.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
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

// PAPN-1, the programmable acoustic processing network (REQ-CHAT-20261128-171, RES-PHC-094..097):
// examples/computing/papn-1.resonant run from its file with its materials.
namespace {

struct Papn {
    computing::PhysicalComputingDesign design;
    fpcm::Workspace materials;
};

Papn papn()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples/computing/papn-1.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    auto w = fpcm::workspaceOf(*loaded.value().project);
    EXPECT_TRUE(w) << w.message();
    auto d = computing::designFromJson(loaded.value().project->extensions.at("physical-computing")["designs"].at(0));
    EXPECT_TRUE(d) << d.message();
    EXPECT_TRUE(computing::validateDesign(d.value()).empty());
    return {d.take(), w.take()};
}

const json& papnStudy()
{
    static const json study = [] {
        const Papn p = papn();
        auto r = coupling::runPapnStudy(p.design, &p.materials);
        EXPECT_TRUE(r) << r.message();
        return r ? r.value() : json::object();
    }();
    return study;
}

json chainOf(const json& s, const std::string& op, const std::string& cfg)
{
    for (const auto& c : s["chains"])
        if (c["operation"] == op && c["configuration"] == cfg)
            return c;
    return json();
}

}  // namespace

TEST(ComputingReferenceStudy, PapnIsASmallProgrammedNetworkWithBoundaryAndMaterialConfigurations)
{
    const Papn p = papn();
    ASSERT_EQ(p.design.devices.size(), 1u);
    const auto& dev = p.design.devices[0];
    EXPECT_EQ(dev.backend, "acoustic.helmholtz-network");
    int resonators = 0;
    for (const auto& n : dev.network.nodes)
        resonators += n.kind == "helmholtz-resonator" || n.kind == "acoustic-cavity" ? 1 : 0;
    EXPECT_GE(resonators, 4);
    EXPECT_GE(dev.network.couplings.size(), 4u);
    EXPECT_GE(dev.network.inputs.size(), 2u);
    EXPECT_GE(dev.network.outputs.size(), 3u);
    ASSERT_EQ(dev.programmableElements.size(), 2u);
    for (const auto& e : dev.programmableElements)
        EXPECT_EQ(e.parameter, "stiffness");
    // Configurations that differ only in their material state, and one that differs only in a boundary condition.
    bool materialOnly = false, boundaryOnly = false;
    for (const auto& a : p.design.configurations)
        for (const auto& b : p.design.configurations) {
            if (&a == &b)
                continue;
            const bool sameNetwork = a.nodeParameters == b.nodeParameters && a.couplingParameters == b.couplingParameters;
            materialOnly = materialOnly || (sameNetwork && a.materialStates != b.materialStates);
            boundaryOnly = boundaryOnly || (!sameNetwork && a.materialStates == b.materialStates);
        }
    EXPECT_TRUE(materialOnly);
    EXPECT_TRUE(boundaryOnly);
    // Without the materials the study refuses: the elements are material.
    auto none = coupling::runPapnStudy(p.design, nullptr);
    EXPECT_FALSE(none);
}

TEST(ComputingReferenceStudy, PapnRunsEveryOperationThroughTheWholeChainOnEveryConfiguration)
{
    const json& s = papnStudy();
    ASSERT_TRUE(s.contains("chains"));
    const size_t operations = 3, configurations = s["configurations"].size();
    ASSERT_GE(configurations, 2u);
    ASSERT_EQ(s["chains"].size(), operations * configurations);
    for (const auto& c : s["chains"]) {
        ASSERT_TRUE(c["ran"].get<bool>()) << c.dump();
        for (const char* stage : {"task", "network", "inputEncoding", "materialConfiguration", "controlField", "physicalResponse", "measured", "decoded",
                                  "reference", "comparison", "uncertainty"})
            EXPECT_TRUE(c.contains(stage) && !c[stage].is_null()) << c["operation"] << " " << c["configuration"] << ": " << stage;
        // The control-field chain ends in the element values the network uses.
        ASSERT_EQ(c["controlField"]["elements"].size(), 2u);
        for (const auto& e : c["controlField"]["elements"]) {
            EXPECT_GT(e["value"][0].get<double>(), 0.0);
            EXPECT_FALSE(e["cells"].empty());
        }
        EXPECT_TRUE(c["uncertainty"]["manufacturing"]["computed"].get<bool>()) << c.dump();
    }
    // The filter: every tone measured through the readout, decoded, compared with the digital band-pass.
    const json f = chainOf(s, "filter", "open");
    ASSERT_EQ(f["measured"]["tones"].size(), 3u);
    for (const auto& t : f["measured"]["tones"]) {
        EXPECT_GT(t["measured"]["repeats"].get<int>(), 1);
        EXPECT_NEAR(t["error"].get<double>(), t["decoded"].get<double>() - t["reference"].get<double>(), 1e-12);
        EXPECT_GT(t["uncertainty"].get<double>(), 0.0);
    }
    // The cancellation: decoded from the readings on input 1's scale; the error is complex.
    const json c = chainOf(s, "cancel", "split");
    const double re = c["decoded"]["mean"]["re"].get<double>(), im = c["decoded"]["mean"]["im"].get<double>();
    EXPECT_NEAR(c["comparison"]["error"].get<double>(), std::hypot(re - c["comparison"]["reference"].get<double>(), im), 1e-12);
    EXPECT_GT(c["uncertainty"]["readout"].get<double>(), 0.0);
    // The decoded reading agrees with the model's own decoded value within the readout's uncertainty and a margin.
    EXPECT_NEAR(c["comparison"]["error"].get<double>(), c["comparison"]["metric"]["value"].get<double>(),
                2.0 * c["uncertainty"]["readout"].get<double>() + 0.01);
    // The features: every peak of every channel measured and set against the model's modes.
    const json fe = chainOf(s, "features", "open");
    for (const auto& ch : fe["measured"]["channels"])
        for (const auto& pk : ch["peaks"]) {
            EXPECT_TRUE(pk["measured"].contains("meanAmplitude")) << pk.dump();
            EXPECT_TRUE(pk.contains("referenceModeHz"));
        }
    EXPECT_LT(fe["comparison"]["largestRelativeDifference"].get<double>(), 0.05);
}

TEST(ComputingReferenceStudy, PapnsMaterialStateChangesWhatTheNetworkComputes)
{
    const json& s = papnStudy();
    ASSERT_TRUE(s.contains("materialEffect"));
    EXPECT_TRUE(s["materialChangesAnOperation"].get<bool>());
    // Shorting every strip softens both suspensions: the band falls and the filter is no longer realized.
    const json open = chainOf(s, "filter", "open"), shorted = chainOf(s, "filter", "short");
    EXPECT_LT(shorted["physicalResponse"]["peakHz"].get<double>(), open["physicalResponse"]["peakHz"].get<double>());
    EXPECT_TRUE(open["comparison"]["realizes"].get<bool>());
    EXPECT_FALSE(shorted["comparison"]["realizes"].get<bool>());
    // The element values the material gives: shorted strips are softer than open ones.
    EXPECT_LT(shorted["controlField"]["elements"][0]["value"][0].get<double>(), open["controlField"]["elements"][0]["value"][0].get<double>());
    // Splitting the states (one piston open, one short) makes the two paths into cavity 2 cancel; equal states add them.
    const json split = chainOf(s, "cancel", "split"), same = chainOf(s, "cancel", "open");
    EXPECT_TRUE(split["comparison"]["realizes"].get<bool>());
    EXPECT_FALSE(same["comparison"]["realizes"].get<bool>());
    EXPECT_LT(split["comparison"]["suppressionDb"].get<double>(), -10.0);
    EXPECT_GT(same["comparison"]["suppressionDb"].get<double>(), 0.0);
    // The boundary condition (the baffles removed) moves the response without changing what is realized.
    ASSERT_FALSE(s["boundaryEffect"].empty());
    for (const auto& e : s["boundaryEffect"][0]["operations"])
        if (e.contains("operationChanges"))
            EXPECT_FALSE(e["operationChanges"].get<bool>()) << e.dump();
    // The operations' profiles agree with the chains; a configuration visited again is the same.
    for (const auto& p : s["profiles"])
        EXPECT_TRUE(p["agree"].get<bool>()) << p.dump();
    EXPECT_TRUE(s["switching"]["reproducible"].get<bool>());
}

TEST(ComputingReferenceStudy, PapnsChecksAndAnswersComeFromTheRuns)
{
    const json& s = papnStudy();
    int timeIntegration = 0, power = 0, resonators = 0;
    for (const auto& c : s["checks"]) {
        const std::string what = c["check"];
        if (what == "time integration against the phasor solution") {
            ++timeIntegration;
            EXPECT_LT(c["value"].get<double>(), 0.02) << c.dump();
        } else if (what.rfind("power balance", 0) == 0) {
            ++power;
            EXPECT_LT(std::abs(c["value"].get<double>()), 1e-9) << c.dump();
        } else if (what.rfind("open resonator alone", 0) == 0) {
            ++resonators;
            EXPECT_LT(std::abs(c["relativeDifference"].get<double>()), 0.2) << c.dump();
        }
    }
    EXPECT_EQ(timeIntegration, static_cast<int>(s["configurations"].size()));
    EXPECT_EQ(power, static_cast<int>(s["configurations"].size()));
    EXPECT_EQ(resonators, 2);
    // The answers name the realizing configurations from the table, and the manufacturing answers
    // compare the Monte Carlo interval with the band's width and the cancellation's tolerance.
    bool tolerances = false;
    for (const auto& a : s["answers"])
        tolerances = tolerances || a["question"].get<std::string>().find("manufacturing tolerances") != std::string::npos;
    EXPECT_TRUE(tolerances);
    // Reproducible: the same design and materials give the same study.
    const Papn p = papn();
    auto again = coupling::runPapnStudy(p.design, &p.materials);
    ASSERT_TRUE(again);
    EXPECT_EQ(again.value()["table"], s["table"]);
    // Through the request funnel.
    auto viaRequest = coupling::runComputingRequest(p.design, {{"kind", "study"}, {"study", "papn-1"}}, nullptr, &p.materials);
    ASSERT_TRUE(viaRequest) << viaRequest.message();
    EXPECT_EQ(viaRequest.value()["result"]["table"], s["table"]);
    EXPECT_FALSE(coupling::runComputingRequest(p.design, {{"kind", "study"}, {"study", "papn-2"}}, nullptr, &p.materials));
}
