// REH-1A, the adaptive resonant energy harvester (REQ-CHAT-20261128-129, RES-ADS-023..025):
// the baseline against the existing cantilever harvester model, the operating modes under
// one environment, gross output and control consumption kept apart, the net energy, and the
// cases in which adaptation costs more than it gains.
#include "coupling/AdaptiveHarvester.h"
#include "coupling/AdaptiveStudies.h"
#include "mechanics/PiezoelectricBeam.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

json study(double fromFactor, double toFactor, std::vector<std::string> modes)
{
    const ReferenceHarvester ref = referenceCantilever().value();
    const double f0 = ref.shortCircuitHz, k = ref.unit.stiffness;
    const double amplitude = harmonicResponse(ref.unit, 0.0, f0, 2.0).displacement;
    return {{"kind", "adaptive-harvester"},
            {"modes", modes},
            {"nonlinear", {{"cubic", 0.3 * k / (amplitude * amplitude)}}},
            {"tuning", {{"fraction", 0.2}}},
            {"array", {{"count", 3}}},
            {"loop",
             {{"sensor", {{"sampleRateHz", 4000.0}, {"noiseRms", 0.01}}},
              {"tracker", {{"windowSeconds", 0.25}, {"updateSeconds", 0.125}, {"minHz", 0.5 * f0}, {"maxHz", 2.0 * f0}}},
              {"actuator", {{"timeConstant", 0.05}, {"rateLimit", 0.1 * k}, {"holdingPower", 1e-6}}},
              {"controlPeriod", 0.125},
              {"deadbandHz", 0.5},
              {"target", "mid"},
              {"verifySeconds", 0.5},
              {"sensorPower", 2e-6},
              {"electronicsPower", 3e-6}}},
            {"environment", {{"baseAcceleration", {{"frequencyHz", {{1.0, fromFactor * f0}, {9.0, toFactor * f0}}}, {"amplitude", 2.0}}}}},
            {"duration", 12.0},
            {"samples", 60}};
}

json row(const json& result, const std::string& mode)
{
    for (const json& r : result.at("table"))
        if (r.at("mode") == mode)
            return r;
    ADD_FAILURE() << "no row for " << mode;
    return result.at("table")[0];
}
}  // namespace

TEST(AdaptiveHarvester, TheBaselineIsTheExistingCantileverHarvester)
{
    auto built = referenceCantilever();
    ASSERT_TRUE(built) << built.message();
    const ReferenceHarvester& ref = built.value();
    // The same cantilever through the mechanics model, built here independently.
    mechanics::HarvesterSpec s;
    s.plies = {mechanics::Ply::isotropic("steel", 0.5e-3, 200e9, 0.29, 7850), mechanics::Ply::isotropic("pzt", 0.2e-3, 61e9, 0.35, 7750)};
    s.width = 0.01;
    s.length = 0.04;
    s.tipMass = 0.002;
    s.dampingRatio = 0.01;
    s.piezo = {{1, -171e-12, 1700.0, +1, 0.0, 1.0}};
    const mechanics::HarvesterModel h = mechanics::harvesterModel(s).value();
    EXPECT_DOUBLE_EQ(ref.unit.stiffness, h.stiffness);
    EXPECT_DOUBLE_EQ(ref.unit.coupling, h.theta);
    EXPECT_DOUBLE_EQ(ref.unit.capacitance, h.capacitance);
    EXPECT_DOUBLE_EQ(ref.shortCircuitHz, h.shortCircuitHz);
    EXPECT_DOUBLE_EQ(ref.unit.load, mechanics::optimalLoad(h, h.shortCircuitHz));  // the matched load of the mechanics model
    EXPECT_NE(ref.description.find("PZT-5A"), std::string::npos);
    // The fixed mode under a steady excitation at resonance settles at the phasor model's power.
    json steady = study(1.0, 1.0, {"fixed"});
    auto run = runAdaptiveStudy(steady);
    ASSERT_TRUE(run) << run.message();
    const double reference = mechanics::harvesterResponse(h, h.shortCircuitHz, ref.unit.load, 2.0).electricalPower;
    const json& power = run.value().at("cases").at("fixed").at("series").at("loadPower").at("REH-1A");
    EXPECT_NEAR(power.back().get<double>() / reference, 1.0, 1e-2);  // the mean over a stored interval that is not a whole number of periods
    EXPECT_NE(run.value().at("baseline").get<std::string>().find("REH-1A baseline"), std::string::npos);
    EXPECT_DOUBLE_EQ(row(run.value(), "fixed").at("controlEnergy").get<double>(), 0.0);
    EXPECT_LT(row(run.value(), "fixed").at("ledgerResidual").get<double>(), 1e-4);
}

TEST(AdaptiveHarvester, TheArrayUsesTheSameMaterialAndSaysWhetherItIsCoupled)
{
    HarvesterModes m;
    m.base = referenceCantilever().value().unit;
    m.arrayCount = 4;
    m.arrayLowHz = 120.0;
    m.arrayHighHz = 140.0;
    auto array = harvesterMode(m, "multi-resonator");
    ASSERT_TRUE(array) << array.message();
    double mass = 0.0, capacitance = 0.0, coupling = 0.0, conductance = 0.0;
    for (size_t i = 0; i < 4; ++i) {
        const ResonatorUnit& u = array.value().plant.units[i];
        mass += u.mass;
        capacitance += u.capacitance;
        coupling += u.coupling;
        conductance += 1.0 / u.load;
        EXPECT_NEAR(shortCircuitHz(u, 0.0), 120.0 + 20.0 * (i + 0.5) / 4, 1e-9);
    }
    EXPECT_NEAR(mass, m.base.mass, 1e-15);
    EXPECT_NEAR(capacitance, m.base.capacitance, 1e-20);
    EXPECT_NEAR(coupling, m.base.coupling, 1e-15);
    EXPECT_NEAR(conductance, 1.0 / m.base.load, 1e-12);
    EXPECT_FALSE(array.value().mechanicallyCoupled);
    EXPECT_NE(array.value().description.find("not a coupled array"), std::string::npos);
    m.arrayCoupling = 5.0;
    auto coupled = harvesterMode(m, "multi-resonator");
    ASSERT_TRUE(coupled);
    EXPECT_TRUE(coupled.value().mechanicallyCoupled);
    EXPECT_EQ(coupled.value().plant.couplings.size(), 3u);
    EXPECT_FALSE(harvesterMode(m, "passive-nonlinear"));  // no cubic stiffness given
    EXPECT_NE(harvesterMode(m, "perpetual").message().find("unknown harvester mode"), std::string::npos);
    m.arrayCount = 1;
    EXPECT_FALSE(harvesterMode(m, "multi-resonator"));
}

TEST(AdaptiveHarvester, TheModesAreComparedOnNetEnergyUnderOneEnvironment)
{
    // The excitation drifts from the resonance to 6 % above it in 8 s.
    auto run = runAdaptiveStudy(study(1.0, 1.06, {"fixed", "passive-nonlinear", "active", "multi-resonator", "adaptive-multi"}));
    ASSERT_TRUE(run) << run.message();
    const json& r = run.value();
    ASSERT_EQ(r.at("table").size(), 5u);
    const json fixed = row(r, "fixed"), active = row(r, "active"), passive = row(r, "passive-nonlinear"), array = row(r, "multi-resonator");
    // Gross and control are separate, and the net is their difference.
    for (const json& t : r.at("table")) {
        EXPECT_NEAR(t.at("netEnergy").get<double>(), t.at("grossEnergy").get<double>() - t.at("controlEnergy").get<double>(), 1e-15) << t.at("mode");
        EXPECT_LT(t.at("ledgerResidual").get<double>(), 1e-4) << t.at("mode");
    }
    EXPECT_DOUBLE_EQ(fixed.at("controlEnergy").get<double>(), 0.0);
    EXPECT_DOUBLE_EQ(passive.at("controlEnergy").get<double>(), 0.0);  // passive adaptation costs nothing to run
    EXPECT_DOUBLE_EQ(array.at("controlEnergy").get<double>(), 0.0);
    EXPECT_GT(active.at("controlEnergy").get<double>(), 5e-6 * 12.0);   // at least the sensor and the electronics
    const json& energy = r.at("cases").at("active").at("energy");
    EXPECT_NEAR(energy.at("sensor").get<double>(), 2e-6 * 12.0, 1e-12);
    EXPECT_NEAR(energy.at("electronics").get<double>(), 3e-6 * 12.0, 1e-12);
    EXPECT_GE(energy.at("actuator").get<double>(), 1e-6 * 12.0 - 1e-12);
    // Under this drift the tuned harvester follows and delivers most, also after its costs;
    // the hardening one follows the upward drift a little; the array covers the band.
    EXPECT_EQ(r.at("comparison").at("best"), "active");
    EXPECT_GT(active.at("netEnergy").get<double>(), 1.5 * fixed.at("netEnergy").get<double>());
    EXPECT_LT(active.at("trackingErrorRmsHz").get<double>(), 0.25 * fixed.at("trackingErrorRmsHz").get<double>());
    EXPECT_GT(passive.at("netEnergy").get<double>(), fixed.at("netEnergy").get<double>());
    EXPECT_GT(array.at("netEnergy").get<double>(), fixed.at("netEnergy").get<double>());
    EXPECT_TRUE(active.at("betterThanFixed").get<bool>());
    EXPECT_NEAR(active.at("netGainOverFixed").get<double>(), active.at("netEnergy").get<double>() - fixed.at("netEnergy").get<double>(), 1e-15);
    EXPECT_NE(r.at("equivalence").get<std::string>().find("same base acceleration"), std::string::npos);
    EXPECT_EQ(r.at("cases").at("passive-nonlinear").at("adaptationKind"), "passive");
    EXPECT_FALSE(r.at("cases").at("multi-resonator").at("mechanicallyCoupled").get<bool>());
    // The result's own study reproduces it.
    auto again = runAdaptiveStudy(r.at("study"));
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().at("table"), r.at("table"));
}

TEST(AdaptiveHarvester, AdaptationThatCostsMoreThanItGainsIsReportedAsWorse)
{
    // The same drift with a sensor and electronics that draw 150 microwatts, more than the
    // harvester delivers: the tuned harvester still generates more, and nets less.
    json costly = study(1.0, 1.06, {"fixed", "active"});
    costly["loop"]["sensorPower"] = 1e-4;
    costly["loop"]["electronicsPower"] = 5e-5;
    auto run = runAdaptiveStudy(costly);
    ASSERT_TRUE(run) << run.message();
    const json active = row(run.value(), "active");
    EXPECT_GT(active.at("grossGainOverFixed").get<double>(), 0.0);
    EXPECT_LT(active.at("netGainOverFixed").get<double>(), 0.0);
    EXPECT_FALSE(active.at("betterThanFixed").get<bool>());
    EXPECT_EQ(run.value().at("comparison").at("best"), "fixed");
    ASSERT_EQ(run.value().at("comparison").at("verdicts").size(), 1u);
    const std::string verdict = run.value().at("comparison").at("verdicts")[0];
    EXPECT_NE(verdict.find("more gross energy"), std::string::npos);
    EXPECT_NE(verdict.find("NOT more net energy"), std::string::npos);
    // With those terms outside the boundary the same run is counted as better: the boundary decides, and is in the result.
    costly["boundary"] = {{"sensor", false}, {"electronics", false}};
    auto outside = runAdaptiveStudy(costly);
    ASSERT_TRUE(outside);
    EXPECT_TRUE(row(outside.value(), "active").at("betterThanFixed").get<bool>());
    EXPECT_EQ(outside.value().at("study").at("boundary").at("sensor"), false);
    // A steady excitation at the resonance: nothing to adapt to. The hardening harvester is
    // detuned by its own amplitude and the tuned one only pays for its loop.
    auto steady = runAdaptiveStudy(study(1.0, 1.0, {"fixed", "passive-nonlinear", "active"}));
    ASSERT_TRUE(steady) << steady.message();
    EXPECT_FALSE(row(steady.value(), "passive-nonlinear").at("betterThanFixed").get<bool>());
    EXPECT_FALSE(row(steady.value(), "active").at("betterThanFixed").get<bool>());
    EXPECT_EQ(row(steady.value(), "active").at("retunes"), 0);
    EXPECT_EQ(steady.value().at("comparison").at("best"), "fixed");
    for (const json& v : steady.value().at("comparison").at("verdicts"))
        EXPECT_NE(v.get<std::string>().find("NOT"), std::string::npos);
    // Refusals.
    json bad = study(1.0, 1.06, {"fixed", "active"});
    bad["loop"]["unit"] = "REH-1A";
    EXPECT_NE(validateAdaptiveStudy(bad).message().find("names no resonator"), std::string::npos);
    bad = study(1.0, 1.06, {"fixed", "active"});
    bad.erase("loop");
    EXPECT_NE(validateAdaptiveStudy(bad).message().find("need a 'loop'"), std::string::npos);
    bad = study(1.0, 1.06, {"fixed"});
    bad["harvester"] = {{"preset", "reh-9"}};
    EXPECT_FALSE(validateAdaptiveStudy(bad));
    bad = study(1.0, 1.06, {"turbo"});
    EXPECT_NE(validateAdaptiveStudy(bad).message().find("unknown harvester mode"), std::string::npos);
}
