// The adaptive-system study kinds (REQ-CHAT-20261128-128, RES-ADS-020..022): the
// adaptive-resonator study with its fixed comparison and honest verdict, and the tunable
// band gap of a locally resonant lattice against its closed form and its Bloch decay.
#include "coupling/AdaptiveStudies.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {
constexpr double kTwoPi = 6.28318530717958647692;

// A small piezoelectric harvester at 60 Hz with a tuning spring of 25 % of its stiffness.
// theta = 3e-4 N/V is a weak coupling (theta^2 / (k C) = 0.004): a narrow resonance.
json harvesterStudy(double fromHz, double toHz, double theta = 3e-4)
{
    const double m = 0.005, k = m * std::pow(kTwoPi * 60.0, 2), c = 2 * 0.01 * std::sqrt(k * m), cap = 30e-9;
    const double load = 1.0 / (kTwoPi * 60.0 * cap);
    return {{"kind", "adaptive-resonator"},
            {"plant", {{"units", {{{"name", "harvester"}, {"mass", m}, {"damping", c}, {"stiffness", k}, {"coupling", theta}, {"capacitance", cap}, {"load", load},
                                   {"tuning", {{"minimum", 0.0}, {"maximum", 0.25 * k}}}}}}}},
            {"loop",
             {{"sensor", {{"sampleRateHz", 2000.0}, {"noiseRms", 0.01}, {"seed", 2}}},
              {"tracker", {{"windowSeconds", 0.4}, {"updateSeconds", 0.2}, {"minHz", 30.0}, {"maxHz", 120.0}}},
              {"actuator", {{"minimum", 0.0}, {"maximum", 0.25 * k}, {"timeConstant", 0.05}, {"rateLimit", 0.1 * k}, {"holdingPower", 2e-7}}},
              {"controlPeriod", 0.2},
              {"target", "mid"},
              {"deadbandHz", 0.2},
              {"verifySeconds", 1.0},
              {"sensorPower", 5e-7},
              {"electronicsPower", 5e-7}}},
            {"environment", {{"baseAcceleration", {{"frequencyHz", {{2.0, fromHz}, {16.0, toHz}}}, {"amplitude", 2.0}}}}},
            {"duration", 20.0},
            {"samples", 100}};
}
}  // namespace

TEST(AdaptiveSystemStudies, AnAdaptiveHarvesterIsComparedWithItsFixedSelfAndTheVerdictIsStated)
{
    // The excitation drifts from 60 Hz to 64 Hz: the fixed harvester falls out of resonance.
    auto run = runAdaptiveStudy(harvesterStudy(60.0, 64.0));
    ASSERT_TRUE(run) << run.message();
    const json& r = run.value();
    EXPECT_NE(r.at("provenance").get<std::string>().find("no hardware"), std::string::npos);
    EXPECT_NE(r.at("adaptation").get<std::string>().find("idealized"), std::string::npos);
    const json& c = r.at("comparison");
    EXPECT_EQ(c.at("objective"), "net-energy");
    EXPECT_TRUE(c.at("improved").get<bool>());
    EXPECT_GT(c.at("adaptive").get<double>(), 2.0 * c.at("fixed").get<double>());
    // Gross, control by term, and net are separate numbers that add up.
    const json& e = r.at("energy");
    EXPECT_GT(e.at("control").get<double>(), 0.0);
    EXPECT_NEAR(e.at("control").get<double>(),
                e.at("sensor").get<double>() + e.at("electronics").get<double>() + e.at("standby").get<double>() + e.at("actuator").get<double>() +
                    e.at("parametricSupplied").get<double>(),
                1e-15);
    EXPECT_NEAR(e.at("net").get<double>(), e.at("gross").get<double>() - e.at("control").get<double>(), 1e-15);
    EXPECT_NEAR(e.at("sensor").get<double>(), 5e-7 * 20.0, 1e-12);
    EXPECT_LT(r.at("metrics").at("ledgerResidual").get<double>(), 1e-4);
    EXPECT_GT(r.at("metrics").at("retunes").get<int>(), 3);
    EXPECT_LT(r.at("metrics").at("trackingErrorRmsHz").get<double>(), 0.5 * r.at("fixed").at("metrics").at("trackingErrorRmsHz").get<double>());
    EXPECT_EQ(r.at("series").at("resonanceHz").at("harvester").size(), 100u);
    EXPECT_FALSE(r.at("events").empty());
    EXPECT_TRUE(r.at("events")[0].contains("powerBefore"));
    bool idealized = false;
    for (const json& w : r.at("warnings"))
        idealized = idealized || w.get<std::string>().find("idealized control input") != std::string::npos;
    EXPECT_TRUE(idealized);
    // The boundary is part of the result: without the control terms the net equals the gross.
    json free = harvesterStudy(60.0, 64.0);
    free["boundary"] = {{"sensor", false}, {"electronics", false}, {"standby", false}, {"actuator", false}, {"parametric", false}};
    auto unbounded = runAdaptiveStudy(free);
    ASSERT_TRUE(unbounded);
    EXPECT_DOUBLE_EQ(unbounded.value().at("energy").at("net").get<double>(), unbounded.value().at("energy").at("gross").get<double>());
    EXPECT_EQ(unbounded.value().at("study").at("boundary").at("actuator"), false);

    // A steady excitation at the resonance: there is nothing to follow. The loop makes no
    // adjustment, costs its sensor and electronics, and the study says adaptation did not help.
    json steady = harvesterStudy(60.0, 60.0);
    steady["loop"]["sensorPower"] = 2e-5;  // a sensor that draws more than the harvester's margin
    auto idle = runAdaptiveStudy(steady);
    ASSERT_TRUE(idle) << idle.message();
    EXPECT_EQ(idle.value().at("metrics").at("retunes"), 0);
    EXPECT_FALSE(idle.value().at("comparison").at("improved").get<bool>());
    EXPECT_NE(idle.value().at("comparison").at("statement").get<std::string>().find("did NOT improve"), std::string::npos);
    EXPECT_LT(idle.value().at("comparison").at("difference").get<double>(), 0.0);
    EXPECT_NEAR(idle.value().at("energy").at("gross").get<double>() / idle.value().at("fixed").at("energy").at("gross").get<double>(), 1.0, 1e-5);
    // A strongly coupled harvester (theta^2 / (k C) = 0.1) with its matched load resonates
    // between its short-circuit and open-circuit frequencies. A loop told to put the
    // SHORT-CIRCUIT resonance on the excitation tracks faithfully and gains nothing: it places
    // the wrong frequency. The study reports that, with the numbers. Told to place the mid
    // resonance - a change of the controller's target, not of the structure - it does gain.
    json mistargeted = harvesterStudy(60.0, 64.0, 1.5e-3);
    mistargeted["loop"]["target"] = "short-circuit";
    auto wrong = runAdaptiveStudy(mistargeted);
    ASSERT_TRUE(wrong) << wrong.message();
    EXPECT_LT(wrong.value().at("metrics").at("trackingErrorRmsHz").get<double>(), 0.3);
    EXPECT_GT(wrong.value().at("metrics").at("retunes").get<int>(), 5);
    EXPECT_FALSE(wrong.value().at("comparison").at("improved").get<bool>());
    EXPECT_LT(wrong.value().at("metrics").at("retunesImproved").get<int>(), wrong.value().at("metrics").at("retunesVerified").get<int>() / 2);
    auto right = runAdaptiveStudy(harvesterStudy(60.0, 64.0, 1.5e-3));
    ASSERT_TRUE(right) << right.message();
    EXPECT_TRUE(right.value().at("comparison").at("improved").get<bool>());
    EXPECT_GT(right.value().at("energy").at("net").get<double>(), 1.15 * wrong.value().at("energy").at("net").get<double>());
    // The result's own study runs again to the same numbers.
    auto again = runAdaptiveStudy(r.at("study"));
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().at("energy"), e);
}

TEST(AdaptiveSystemStudies, InvalidAdaptiveStudiesAreRefused)
{
    const auto reason = [](json s) { return validateAdaptiveStudy(s).message(); };
    json s = harvesterStudy(60.0, 64.0);
    s["objective"] = "profit";
    EXPECT_NE(reason(s).find("net-energy, absorbed-energy or tracking"), std::string::npos);
    s = harvesterStudy(60.0, 64.0);
    s["plant"]["units"][0].erase("coupling");
    EXPECT_NE(reason(s).find("no transducer"), std::string::npos);
    s = harvesterStudy(60.0, 64.0);
    s["loop"]["actuator"]["maximum"] = 1e9;
    EXPECT_NE(reason(s).find("outside its range"), std::string::npos);
    s = harvesterStudy(60.0, 64.0);
    s["loop"]["mechanism"] = {{"kind", "telekinesis"}};
    EXPECT_NE(reason(s).find("unknown tuning mechanism"), std::string::npos);
    s = harvesterStudy(60.0, 64.0);
    s["loop"]["sensed"] = "harvester.temperature";
    EXPECT_TRUE(validateAdaptiveStudy(s));  // the name is checked against the plant's outputs when the study runs
    auto run = runAdaptiveStudy(s);
    ASSERT_FALSE(run);
    EXPECT_NE(run.message().find("not a measurable output"), std::string::npos);
    s = harvesterStudy(60.0, 64.0);
    s["environment"].erase("baseAcceleration");
    EXPECT_NE(reason(s).find("baseAcceleration"), std::string::npos);
    s = harvesterStudy(60.0, 64.0);
    s["boundary"] = {{"conditioningEfficiency", 1.5}};
    EXPECT_NE(reason(s).find("(0, 1]"), std::string::npos);
    s = harvesterStudy(60.0, 64.0);
    s["loop"]["hardwareOutput"] = "dac0";  // there is no such thing here
    EXPECT_NE(reason(s).find("no field 'hardwareOutput'"), std::string::npos);
}

TEST(AdaptiveSystemStudies, TheBandGapOfALocallyResonantLatticeMovesWithItsResonatorStiffness)
{
    // m1 = 1, k1 = 1000, m2 = 0.5: the negative-mass band is [f2, f2 sqrt(1 + m2 / m1)] with
    // f2 = sqrt(k2 / m2) / 2 pi, and the Bragg-free lattice's gap starts at f2's side.
    const json study = {{"kind", "tunable-bandgap"},
                        {"cell", {{"hostMass", 1.0}, {"hostStiffness", 1000.0}, {"resonatorMass", 0.5}, {"resonatorStiffness", 100.0}, {"spacing", 0.1}}},
                        {"tuning", {{"from", 50.0}, {"to", 200.0}, {"points", 7}}},
                        {"cells", 16},
                        {"probeHz", 2.6}};
    auto run = runAdaptiveStudy(study);
    ASSERT_TRUE(run) << run.message();
    const json& c = run.value().at("curves");
    EXPECT_NE(run.value().at("variation").get<std::string>().find("static parameter variation"), std::string::npos);
    ASSERT_EQ(c.at("resonatorStiffness").size(), 7u);
    for (size_t i = 0; i < 7; ++i) {
        const double k2 = c.at("resonatorStiffness")[i].get<double>(), f2 = std::sqrt(k2 / 0.5) / kTwoPi;
        EXPECT_NEAR(c.at("localResonanceHz")[i].get<double>(), f2, 1e-9);
        // The gap contains the local resonance and ends at the negative-mass band's upper edge.
        EXPECT_LT(c.at("gapLowerHz")[i].get<double>(), f2);
        EXPECT_NEAR(c.at("gapUpperHz")[i].get<double>(), f2 * std::sqrt(1.5), 1e-6 * f2) << k2;
        if (i > 0) {
            EXPECT_GT(c.at("gapLowerHz")[i].get<double>(), c.at("gapLowerHz")[i - 1].get<double>());  // stiffer resonators: a higher gap
            EXPECT_GT(c.at("gapUpperHz")[i].get<double>(), c.at("gapUpperHz")[i - 1].get<double>());
        }
        // The finite chain agrees with the infinite lattice: inside the gap the 16-cell chain
        // attenuates by about exp(-15 * decay per cell); outside it transmits.
        const double transmission = c.at("transmission")[i].get<double>(), decay = c.at("attenuationPerCell")[i].get<double>();
        if (c.at("probeInGap")[i].get<bool>()) {
            EXPECT_GT(decay, 0.05);
            EXPECT_LT(transmission, 4.0 * std::exp(-15.0 * decay)) << k2;
            EXPECT_GT(transmission, 0.25 * std::exp(-15.0 * decay)) << k2;
        } else {
            EXPECT_LT(decay, 1e-9);
            EXPECT_GT(transmission, 0.05) << k2;
        }
    }
    // The probe at 2.6 Hz is inside the gap for the middle stiffnesses and outside at the ends:
    // tuning the resonators switches the chain between blocking and passing that frequency.
    EXPECT_FALSE(c.at("probeInGap")[0].get<bool>());
    EXPECT_TRUE(c.at("probeInGap")[3].get<bool>());
    EXPECT_LT(run.value().at("metrics").at("transmissionMinimum").get<double>(), 1e-3);
    EXPECT_GT(run.value().at("metrics").at("transmissionMaximum").get<double>(), 0.05);
    json bad = study;
    bad["tuning"]["from"] = 0.0;
    EXPECT_FALSE(validateAdaptiveStudy(bad));
    bad = study;
    bad["cell"].erase("hostMass");
    EXPECT_NE(validateAdaptiveStudy(bad).message().find("hostMass"), std::string::npos);
}
