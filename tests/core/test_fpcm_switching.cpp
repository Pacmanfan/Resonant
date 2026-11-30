// Switching, control energy, limits and uncertainty (Prompt 36, REQ-CHAT-20261128-156,
// RES-FPCM-013..016): the actual state follows the command through the drive; the supply's work,
// the drive's loss and the layer's store against their closed forms and as a chain whose join
// closes; the cost of a cycle and its limits; a property's spread from the parameters'
// uncertainties.
#include "coupling/FpcmSwitching.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;

namespace {

fpcm::FieldResponsiveMaterial layer()
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt5a";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = "piezoelectric.induced-strain";
    m.state = {{"electricField", "E", "V/m", materialstate::VariableClass::Reversible, ""}};
    m.controls = {{"voltage", "electric-potential", "V", ""}};
    m.transition.kind = "first-order";
    m.transition.parameters["tau"] = {2e-5, "s", "assumed", "the drive's output resistance times the layer's capacitance", std::nullopt, {}};
    fpcm::Limit f;
    f.quantity = "switching-frequency";
    f.unit = "Hz";
    f.validatedMax = 1e3;
    f.documentedMax = 1e4;
    f.hardMax = 1e5;
    f.source = "illustrative";
    fpcm::Limit n;
    n.quantity = "cycles";
    n.unit = "1";
    n.validatedMax = 1e6;
    n.documentedMax = 1e8;
    n.source = "illustrative fatigue endurance";
    m.envelope.limits = {f, n};
    return m;
}

}  // namespace

TEST(FpcmSwitching, TheStateFollowsTheCommandThroughTheDriveAndTheEnergyCloses)
{
    const fpcm::FieldResponsiveMaterial m = layer();
    const double C = 2e-9, V1 = 0.0, V2 = 100.0, duration = 1e-4;  // five time constants
    auto r = simulateTransition(m, {C, 0.0}, V1, V2, duration, 4000);
    ASSERT_TRUE(r.ok()) << r.message();
    const FpcmTransition& t = r.value();
    const double tau = 2e-5;
    EXPECT_NEAR(t.tau, tau, 1e-15);
    EXPECT_NEAR(t.settlingTime, tau * std::log(100.0), 1e-12);
    // The actual voltage lags the commanded one.
    EXPECT_LT(t.samples[t.samples.size() / 10].actual, V2);
    EXPECT_EQ(t.samples[t.samples.size() / 10].commanded, V2);
    // The energies at the end against the closed forms of a finite run.
    const double x = std::exp(-duration / tau);
    EXPECT_NEAR(t.supplied, C * V2 * (V2 - V1) * (1 - x), 1e-4 * C * V2 * V2);
    EXPECT_NEAR(t.dissipated, 0.5 * C * (V2 - V1) * (V2 - V1) * (1 - x * x), 1e-4 * C * V2 * V2);
    EXPECT_NEAR(t.storedChange, 0.5 * C * (std::pow(V2 + (V1 - V2) * x, 2) - V1 * V1), 1e-9 * C * V2 * V2);
    // Supplied = dissipated + stored, and the drive and the layer join.
    EXPECT_NEAR(t.supplied, t.dissipated + t.storedChange, 1e-4 * t.supplied);
    EXPECT_TRUE(t.verified) << t.report.toJson().dump();
    ASSERT_EQ(t.report.links.size(), 1u);
    EXPECT_TRUE(t.report.links[0].joined);
    // Quasi-static, labelled so; a hysteretic law needs a model.
    fpcm::FieldResponsiveMaterial q = m;
    q.transition = {};
    auto quasi = simulateTransition(q, {C, 0.0}, V1, V2, duration, 50);
    ASSERT_TRUE(quasi.ok());
    EXPECT_NE(quasi.value().fidelity.find("quasi-static"), std::string::npos);
    EXPECT_NEAR(quasi.value().dissipated, 0.5 * C * V2 * V2, 1e-15);
    fpcm::FieldResponsiveMaterial h = m;
    h.transition.kind = "hysteresis";
    h.transition.hysteresisModel = "preisach";
    EXPECT_FALSE(simulateTransition(h, {C, 0.0}, V1, V2, duration).ok());
}

TEST(FpcmSwitching, ACycleCostsCVSquaredAndItsLimitsAreChecked)
{
    const fpcm::FieldResponsiveMaterial m = layer();
    const double C = 2e-9;
    auto c = cycleCost(m, {C, 0.0}, 100.0, 500.0, 1e7, 50.0);
    ASSERT_TRUE(c.ok()) << c.message();
    EXPECT_DOUBLE_EQ(c.value().perCycle, C * 1e4);
    EXPECT_DOUBLE_EQ(c.value().recoverable, 0.5 * C * 1e4);
    EXPECT_DOUBLE_EQ(c.value().averagePower, 500.0 * C * 1e4);
    EXPECT_DOUBLE_EQ(c.value().temperatureRise, 500.0 * C * 1e4 * 50.0);
    EXPECT_EQ(c.value().envelope.at("switching-frequency"), "within the validated operating range");
    EXPECT_EQ(c.value().envelope.at("cycles"), "within a documented but unvalidated range");
    EXPECT_EQ(c.value().envelope.at("temperature-rise"), "physically unsupported");  // no temperature range stated
    auto fast = cycleCost(m, {C, 0.0}, 100.0, 2e5);
    ASSERT_TRUE(fast.ok());
    EXPECT_EQ(fast.value().envelope.at("switching-frequency"), "physically unsupported");
}

TEST(FpcmSwitching, APropertysSpreadFollowsItsParametersUncertainty)
{
    fpcm::FieldResponsiveMaterial m = layer();
    FpcmCellInput in;
    in.controls["voltage"] = 100.0;
    in.thickness = 0.5e-3;
    EXPECT_FALSE(propagateUncertainty(m, in, "mechanical.prestress").ok());  // nothing states an uncertainty
    m.parameters["d31"] = {-1.71e-10, "C/N", "literature", "PZT-5A, batches differ", 0.171e-10, {}};  // 10 %
    auto s = propagateUncertainty(m, in, "mechanical.prestress", 0, 4000, 7);
    ASSERT_TRUE(s.ok()) << s.message();
    // The prestress is linear in d31: its relative spread is d31's.
    EXPECT_NEAR(s.value().mean / s.value().nominal, 1.0, 0.01);
    EXPECT_NEAR(s.value().standardDeviation / std::abs(s.value().nominal), 0.1, 0.01);
    EXPECT_LT(s.value().lower, s.value().nominal);
    EXPECT_GT(s.value().upper, s.value().nominal);
    // Reproducible with its seed.
    auto again = propagateUncertainty(m, in, "mechanical.prestress", 0, 4000, 7);
    EXPECT_EQ(again.value().mean, s.value().mean);
}
