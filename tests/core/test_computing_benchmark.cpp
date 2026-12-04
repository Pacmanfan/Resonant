// Physical computation against its digital reference, noise, precision and capacity
// (REQ-CHAT-20261128-147, RES-PHC-025..030): repeatability through the readout against its
// prediction, Monte Carlo tolerances against the linear estimate and the closed form, environmental
// drift, input perturbations, distinguishable levels against seeded decisions, and energy only
// inside a stated, complete boundary. REQ-CHAT-20261128-168 (RES-PHC-025, -029, -030, -069, -070):
// the references' provenance, the dynamic range, comparisons only between equivalent boundaries and
// never for a passive network alone, the numerical integrity on request, and programmed devices.
#include "ProgrammableComputingFixture.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingBenchmark.h"
#include "optimization/Random.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::computing;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

json task()
{
    return {{"id", "t"},
            {"representations", json::array({{{"id", "a"}, {"kind", "real-scalar"}, {"minimum", -1.0}, {"maximum", 1.0}},
                                             {{"id", "b"}, {"kind", "real-scalar"}, {"minimum", -1.0}, {"maximum", 1.0}},
                                             {{"id", "s"}, {"kind", "real-scalar"}, {"minimum", -2.0}, {"maximum", 2.0}},
                                             {{"id", "x"}, {"kind", "signal"}},
                                             {{"id", "y"}, {"kind", "signal"}}})},
            {"operations", json::array({{{"id", "sum"}, {"kind", "interference-combination"}, {"inputs", {"a", "b"}}, {"outputs", {"s"}},
                                         {"parameters", {{"frequency", 1000.0}}}, {"precision", {{"metric", "absolute-error"}, {"tolerance", 0.01}}}},
                                        {{"id", "bp"}, {"kind", "frequency-selective-filter"}, {"inputs", {"x"}}, {"outputs", {"y"}},
                                         {"parameters", {{"filterType", "band-pass"}, {"centerFrequency", 100.0}, {"bandwidth", 2.0}}},
                                         {"precision", {{"metric", "relative-rms"}, {"tolerance", 1e-3}}}}})}};
}

json fieldDevice()
{
    return {{"id", "field"},
            {"backend", "acoustic.free-field"},
            {"network",
             {{"nodes", json::array({{{"id", "s1"}, {"kind", "source-point"}, {"parameters", {{"position", {-0.3, 0.0, 0.0}}}}},
                                     {{"id", "s2"}, {"kind", "source-point"}, {"parameters", {{"position", {0.3, 0.0, 0.0}}}}},
                                     {{"id", "mid"}, {"kind", "field-point"}, {"parameters", {{"position", {0.0, 1.0, 0.0}}}}}})},
              {"couplings", json::array({{{"id", "p1"}, {"kind", "acoustic-path"}, {"from", "s1"}, {"to", "mid"}}, {{"id", "p2"}, {"kind", "acoustic-path"}, {"from", "s2"}, {"to", "mid"}}})},
              {"inputs", json::array({{{"id", "q1"}, {"node", "s1"}, {"quantity", "volume-velocity"}}, {{"id", "q2"}, {"node", "s2"}, {"quantity", "volume-velocity"}}})},
              {"outputs", json::array({{{"id", "pm"}, {"node", "mid"}, {"quantity", "pressure"}}})}}},
            {"encodings", json::array({{{"kind", "amplitude"}, {"channels", {"q1", "q2"}}}})}};
}

json resonatorDevice()
{
    const double m = 0.1, k = m * std::pow(2.0 * kPi * 100.0, 2), c = 2.0 * kPi * 2.0 * m;
    return {{"id", "one"},
            {"backend", "mechanical.lumped-network"},
            {"network",
             {{"nodes", json::array({{{"id", "r"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", m}, {"stiffness", k}, {"damping", c}}}}})},
              {"inputs", json::array({{{"id", "f"}, {"node", "r"}, {"quantity", "force"}}})},
              {"outputs", json::array({{{"id", "v"}, {"node", "r"}, {"quantity", "velocity"}}})}}}};
}

json designJson()
{
    json j = {{"format", kDesignFormat},
              {"version", 1},
              {"id", "bench"},
              {"task", task()},
              {"devices", json::array({fieldDevice(), resonatorDevice()})},
              {"configurations", json::array({{{"id", "c"}, {"device", "field"}}, {{"id", "r"}, {"device", "one"}}})},
              {"encodings", json::array({{{"id", "ea"}, {"kind", "amplitude"}, {"representation", "a"}, {"device", "field"}, {"channels", {"q1"}},
                                          {"parameters", {{"referenceAmplitude", 1e-6}, {"signed", true}, {"carrierFrequency", 1000.0}}}},
                                         {{"id", "eb"}, {"kind", "amplitude"}, {"representation", "b"}, {"device", "field"}, {"channels", {"q2"}},
                                          {"parameters", {{"referenceAmplitude", 1e-6}, {"signed", true}, {"carrierFrequency", 1000.0}}}}})},
              {"readouts", json::array({{{"id", "mic"}, {"device", "field"}, {"sampling", {{"rate", 16000.0}, {"duration", 0.064}}},
                                         {"sensors", json::array({{{"id", "m1"}, {"channel", "pm"}, {"kind", "linear"}, {"parameters", {{"noiseRms", 2e-4}}}}})}}})},
              {"noiseModels", json::array({{{"id", "lab"}, {"seed", 3},
                                            {"sources", json::array({{{"kind", "sensor"}, {"target", "m1"}, {"parameters", {{"rms", 1.5e-4}}}},
                                                                     {{"kind", "excitation"}, {"target", "q1"}, {"parameters", {{"rms", 1e-8}}}},
                                                                     {{"kind", "environment"}, {"target", "node:r.stiffness"}, {"parameters", {{"rate", -2e-4}}}},
                                                                     {{"kind", "component"}, {"target", "node:r.stiffness"}, {"parameters", {{"relativeSpread", 0.01}}}}})}}})},
              {"uncertaintyModels", json::array({{{"id", "tol"}, {"method", "monte-carlo"}, {"samples", 300}, {"seed", 11},
                                                  {"parameters", json::array({{{"path", "node:r.mass"}, {"distribution", "uniform"}, {"spread", 0.005}}})}}})},
              {"benchmarks", json::array()}};
    json fieldBench = {{"id", "field-bench"}, {"operations", {"sum"}}, {"configurations", {"c"}}, {"metrics", {"absolute-error", "repeatability", "snr"}},
                       {"repeats", 300}, {"seed", 5}};
    fieldBench["boundary"] = {{"included", {"excitation", "sensing"}},
                              {"figures", {{"excitation", {{"value", 0.5}, {"unit", "W"}, {"source", "illustrative amplifier figure"}}}}}};
    json filterBench = {{"id", "filter-bench"}, {"operations", {"bp"}}, {"configurations", {"r"}}, {"metrics", {"relative-rms", "robustness"}},
                        {"repeats", 1}, {"seed", 1}};
    filterBench["conditions"] = {{"environment", {{"name", "temperature"}, {"span", 10.0}, {"unit", "K"}}},
                                 {"digitalSystem", {{"latency", 1e-3}, {"power", 2.0}, {"source", "illustrative embedded processor figure"},
                                                    {"boundary", {"excitation", "computation"}}}}};
    filterBench["boundary"] = {{"included", {"excitation"}},
                               {"figures", {{"excitation", {{"value", 1.0}, {"unit", "W"}, {"source", "illustrative shaker amplifier"}}}}}};
    j["benchmarks"].push_back(fieldBench);
    j["benchmarks"].push_back(filterBench);
    return j;
}

PhysicalComputingDesign read(const json& j = designJson())
{
    auto d = designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    for (const auto& i : validateDesign(d.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

}  // namespace

TEST(ComputingBenchmark, ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference)
{
    const auto d = read();
    BenchmarkRequest q;
    q.benchmark = "field-bench";
    q.inputs = {{"a", {0.4}}, {"b", {0.5}}};
    auto r = runBenchmark(d, q);
    ASSERT_TRUE(r) << r.message();
    const json& row = r.value()["results"][0];
    ASSERT_TRUE(row["ran"].get<bool>()) << row.dump();
    // The four references: the analytical and digital exist, the simulated is the backend, no measurement exists.
    EXPECT_NE(row["references"]["analytical"].get<std::string>().find("available"), std::string::npos);
    EXPECT_NE(row["references"]["experimental"].get<std::string>().find("none"), std::string::npos);
    EXPECT_LT(row["accuracy"]["absoluteError"].get<double>(), 1e-12);
    // Through the readout (2e-4 Pa of its own, 1.5e-4 Pa from the noise model, in quadrature: 2.5e-4 Pa)
    // the repeatability is the predicted sqrt(2/N) sigma times the decoding factor.
    const json& n = row["noise"];
    ASSERT_TRUE(n["computed"].get<bool>()) << n.dump();
    EXPECT_EQ(n["noiseModelTerms"].size(), 1u);
    EXPECT_NEAR(n["repeatability"].get<double>() / n["predictedDeviation"].get<double>(), 1.0, 0.15);
    EXPECT_NEAR(n["mean"].get<double>(), 0.9, 4.0 * n["repeatability"].get<double>() / std::sqrt(300.0));
    EXPECT_LT(n["normalizedError"].get<double>(), 1.0);
    EXPECT_GT(n["outputSnrDb"].get<double>(), 20.0);
    // The excitation noise: the input's SNR and its propagated deviation.
    ASSERT_EQ(n["inputSnr"].size(), 1u);
    EXPECT_NEAR(n["inputSnr"][0]["snrDb"].get<double>(), 20.0 * std::log10(0.4e-6 / std::sqrt(2.0) / 1e-8), 1e-9);
    EXPECT_GT(n["excitationDeviation"].get<double>(), 0.0);
    // The distinguishable levels follow from the repeatability, with their rule and error probability.
    const json& c = row["capacity"];
    const auto levels = distinguishableLevels(4.0, n["repeatability"].get<double>(), 1e-3);
    EXPECT_EQ(c["levels"].get<int>(), levels.levels);
    EXPECT_LE(c["errorProbability"].get<double>(), 1e-3);
    EXPECT_NE(c["note"].get<std::string>().find("not a Shannon"), std::string::npos);
    // The boundary includes sensing without a figure: no energy or speed comparison is made.
    EXPECT_FALSE(row["cost"]["boundaryComplete"].get<bool>());
    EXPECT_FALSE(row["cost"]["digitalComparison"]["made"].get<bool>());
    EXPECT_NEAR(row["cost"]["latencyParts"]["propagation"].get<double>(), std::hypot(0.3, 1.0) / 343.2, 1e-9);
    // The references' provenance: the routine and its version, the backend with its label, and no
    // experimental reference stated where no measurement exists.
    const json& p = row["referenceProvenance"];
    EXPECT_TRUE(p["analytical"]["available"].get<bool>());
    EXPECT_NE(p["digital"]["implementation"].get<std::string>().find("computing::References"), std::string::npos);
    EXPECT_EQ(p["simulated"]["backend"], "acoustic.free-field");
    EXPECT_NE(p["simulated"]["fidelity"].get<std::string>().find("simulated data"), std::string::npos);
    EXPECT_FALSE(p["experimental"]["available"].get<bool>());
    EXPECT_NE(p["experimental"]["reason"].get<std::string>().find("none is invented"), std::string::npos);
    // The dynamic range of the output: its range over the repeatability.
    EXPECT_NEAR(c["dynamicRangeDb"].get<double>(), 20.0 * std::log10(4.0 / n["repeatability"].get<double>()), 1e-9);
}

TEST(ComputingBenchmark, TolerancesAndTheEnvironmentPropagateThroughTheModel)
{
    const auto d = read();
    BenchmarkRequest q;
    q.benchmark = "filter-bench";
    auto r = runBenchmark(d, q);
    ASSERT_TRUE(r) << r.message();
    const json& row = r.value()["results"][0];
    ASSERT_TRUE(row["ran"].get<bool>()) << row.dump();
    // f0 = sqrt(k/m) / 2 pi: a 1 % normal stiffness spread and a 0.5 % uniform mass spread give
    // sigma_f / f = sqrt((0.01 / 2)^2 + (0.005 / sqrt 3 / 2)^2).
    const double expected = 100.0 * std::sqrt(std::pow(0.005, 2) + std::pow(0.005 / std::sqrt(3.0) / 2.0, 2));
    const json& rb = row["robustness"];
    ASSERT_TRUE(rb["computed"].get<bool>());
    EXPECT_EQ(rb["parameters"].get<int>(), 2);
    EXPECT_NEAR(rb["linearDeviation"].get<double>() / expected, 1.0, 0.02);
    EXPECT_NEAR(rb["headlineDeviation"].get<double>() / expected, 1.0, 0.15);
    EXPECT_NEAR(rb["headlineMean"].get<double>(), 100.0, 0.1);
    // The environment: k (1 + rate dT) over a 10 K span shifts the centre by f0 rate span / 2.
    ASSERT_EQ(row["environment"].size(), 1u);
    // Low end k (1 - rate span / 2) = 1.001 k, high end 0.999 k (the rate is -2e-4 per K).
    EXPECT_NEAR(row["environment"][0]["drift"].get<double>(), 100.0 * (std::sqrt(0.999) - std::sqrt(1.001)), 2e-3);
    // The boundary is complete and a digital system is stated: the comparison is made, labelled.
    const json& cost = row["cost"];
    EXPECT_TRUE(cost["boundaryComplete"].get<bool>());
    ASSERT_NE(cost["digitalComparison"].value("made", true), false);
    EXPECT_EQ(cost["digitalComparison"]["source"], "illustrative embedded processor figure");
    // Latency: settling of the resonator to the operation's tolerance, tau ln(1/tol), tau = 2m/c.
    const double tau = 1.0 / (2.0 * kPi * 2.0 / 2.0);
    EXPECT_NEAR(cost["latencyParts"]["settling"].get<double>(), tau * std::log(1.0 / 1e-3), 1e-9);
    EXPECT_FALSE(row["noise"]["computed"].get<bool>());  // a filter has no decoded value read through a readout here
    EXPECT_FALSE(cost["size"].value("stated", true));
}

TEST(ComputingBenchmark, DistinguishableLevelsFollowTheirErrorProbability)
{
    // L levels over [0, 1] read with Gaussian noise of 0.02, decided by the nearest level.
    const auto levels = distinguishableLevels(1.0, 0.02, 1e-3);
    ASSERT_GT(levels.levels, 2);
    EXPECT_NEAR(levels.errorProbability, 2.0 * (1.0 - 1.0 / levels.levels) * 0.5 * std::erfc(levels.spacing / (2.0 * 0.02) / std::sqrt(2.0)), 1e-15);
    const auto more = distinguishableLevels(1.0, 0.02, 1e-6);
    EXPECT_LT(more.levels, levels.levels);  // a stricter error target allows fewer levels
    // One more level would exceed the target.
    const double spacing = 1.0 / levels.levels;
    EXPECT_GT(2.0 * (1.0 - 1.0 / (levels.levels + 1)) * 0.5 * std::erfc(spacing / (2.0 * 0.02) / std::sqrt(2.0)), 1e-3);
    // Seeded decisions at a looser spacing reproduce the formula's error rate.
    const int L = 12;
    const double sigma = 0.02, step = 1.0 / (L - 1);
    const double pe = 2.0 * (1.0 - 1.0 / L) * 0.5 * std::erfc(step / (2.0 * sigma) / std::sqrt(2.0));
    optimization::Random rng(17);
    int errors = 0;
    const int trials = 20000;
    for (int t = 0; t < trials; ++t) {
        const int level = rng.below(L);
        const double read = level * step + sigma * rng.normal();
        const int decided = std::clamp(static_cast<int>(std::lround(read / step)), 0, L - 1);
        errors += decided != level;
    }
    EXPECT_NEAR(errors, pe * trials, 4.0 * std::sqrt(trials * pe * (1.0 - pe)));
}

TEST(ComputingBenchmark, ADigitalSystemIsComparedOnlyInsideAnEquivalentBoundary)
{
    const auto run = [](const json& digital, const json& included) {
        json j = designJson();
        j["benchmarks"][1]["conditions"]["digitalSystem"] = digital;
        j["benchmarks"][1]["boundary"]["included"] = included;
        if (included.empty())
            j["benchmarks"][1]["boundary"]["figures"] = json::object();
        BenchmarkRequest q;
        q.benchmark = "filter-bench";
        auto r = runBenchmark(read(j), q);
        EXPECT_TRUE(r) << r.message();
        return r ? r.value()["results"][0]["cost"]["digitalComparison"] : json();
    };
    const json figures = {{"latency", 1e-3}, {"power", 2.0}, {"source", "illustrative embedded processor figure"}};
    // Equivalent: both count the excitation (the digital side also its processor, the physical side its network).
    json digital = figures;
    digital["boundary"] = {"excitation", "computation"};
    json c = run(digital, {"excitation"});
    ASSERT_TRUE(c["made"].get<bool>()) << c.dump();
    EXPECT_NEAR(c["throughputRatio"].get<double>() * c["latencyRatio"].get<double>(), 1.0, 1e-12);
    // The digital figure covers sensing and digitization too: not equivalent, no comparison.
    digital["boundary"] = {"excitation", "sensing", "digitization", "computation"};
    c = run(digital, {"excitation"});
    EXPECT_FALSE(c["made"].get<bool>());
    EXPECT_NE(c["reason"].get<std::string>().find("not equivalent"), std::string::npos);
    // A passive network alone is never compared with a digital system.
    digital["boundary"] = {"computation"};
    c = run(digital, json::array());
    EXPECT_FALSE(c["made"].get<bool>());
    EXPECT_NE(c["reason"].get<std::string>().find("passive network alone"), std::string::npos);
    // Digital figures that do not say what they cover establish no equivalence.
    c = run(figures, {"excitation"});
    EXPECT_FALSE(c["made"].get<bool>());
    EXPECT_NE(c["reason"].get<std::string>().find("do not state the components"), std::string::npos);
}

TEST(ComputingBenchmark, TheNumericalIntegrityOfEachConfigurationIsReportedOnRequest)
{
    const auto d = read();
    BenchmarkRequest q;
    q.benchmark = "filter-bench";
    auto plain = runBenchmark(d, q);
    ASSERT_TRUE(plain) << plain.message();
    EXPECT_TRUE(plain.value()["integrity"].empty());
    q.integrity = true;
    auto r = runBenchmark(d, q);
    ASSERT_TRUE(r) << r.message();
    const json& i = r.value()["integrity"]["r"];
    ASSERT_TRUE(i["computed"].get<bool>()) << i.dump();
    EXPECT_TRUE(i["failed"].empty()) << i.dump();
    EXPECT_GE(i["summary"]["verified"].get<int>(), 5);
    EXPECT_NE(i["fidelity"].get<std::string>().find("reduced-order"), std::string::npos);
}

TEST(ComputingBenchmark, AProgrammedDeviceIsBenchmarkedThroughItsMaterialState)
{
    using namespace programmable_computing_test;
    const fpcm::Workspace w = programmableMaterials();
    json j = tunableDesign(w);
    j["task"]["operations"].push_back({{"id", "tune-filter"}, {"kind", "frequency-selective-filter"}, {"inputs", {"x"}}, {"outputs", {"y"}},
                                       {"parameters", {{"filterType", "band-pass"}, {"centerFrequency", 1050.0}, {"bandwidth", 50.0}}}});
    j["benchmarks"] = json::array({{{"id", "tuning"}, {"operations", {"tune-filter"}}, {"configurations", {"t-open", "t-short"}},
                                    {"metrics", {"relative-rms"}}, {"repeats", 1}, {"seed", 1}}});
    auto d = designFromJson(j);
    ASSERT_TRUE(d) << d.message();
    BenchmarkRequest q;
    q.benchmark = "tuning";
    q.integrity = true;
    // Without its materials a programmed configuration cannot run.
    auto bare = runBenchmark(d.value(), q);
    ASSERT_TRUE(bare) << bare.message();
    EXPECT_FALSE(bare.value()["results"][0].value("ran", true));
    auto r = runBenchmark(d.value(), w, q);
    ASSERT_TRUE(r) << r.message();
    double centre[2] = {0.0, 0.0};
    for (int k = 0; k < 2; ++k) {
        const json& row = r.value()["results"][k];
        ASSERT_TRUE(row["ran"].get<bool>()) << row.dump();
        EXPECT_EQ(row["materialState"]["configuration"], row["configuration"]);
        centre[k] = row["headline"].get<double>();
        const json& integrity = r.value()["integrity"][row["configuration"].get<std::string>()];
        ASSERT_TRUE(integrity["computed"].get<bool>()) << integrity.dump();
        bool material = false;
        for (const auto& c : integrity["checks"])
            if (c["id"] == "material-state-validity")
                material = c["status"] == "verified";
        EXPECT_TRUE(material) << integrity.dump();
    }
    // The short-circuited strips are softer than the open ones: the programmed filter's centre is lower.
    EXPECT_LT(centre[1], centre[0]);
}
