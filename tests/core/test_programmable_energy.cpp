// Programmable structures, stage 7 (REQ-CHAT-20261128-139, RES-PGM-035..037): transition and
// operating ledgers in the accounting framework, the holding cost of a configuration, the
// useful output of a reconfigurable harvester and the economics of reconfiguring.
#include "ProgrammableFixture.h"
#include "accounting/Conservation.h"
#include "accounting/ControlVolume.h"
#include "coupling/ProgrammableEnergy.h"
#include "coupling/ProgrammableTransitions.h"
#include "programmable/TransitionPlanning.h"

#include <gtest/gtest.h>

using namespace programmable_fixture;
namespace pg = resonant::programmable;

namespace {

// The latched carriage of the transition tests: 2 kg on a 0.1 m guide, 1 N of friction, a drive
// of 80 % efficiency recovering half its braking power, 2 W to hold away from home; latches
// that hold 0.5 W each while locked; 0.3 W of standby per actuator.
Structure carriage()
{
    Structure s = makeStructure("carriage", "Carriage");
    EXPECT_TRUE(addMechanism(s, {"drive", "Drive", MechanismKind::Actuator, "linear",
                                 {{"maxForce", 50.0}, {"maxSpeed", 0.2}, {"maxAcceleration", 1.0}, {"efficiency", 0.8},
                                  {"regeneration", 0.5}, {"holdingPower", 2.0}, {"standbyPower", 0.3}},
                                 ""})
                    .ok());
    EXPECT_TRUE(addMechanism(s, {"latches", "Latches", MechanismKind::Actuator, "switch",
                                 {{"switchTime", 0.05}, {"switchEnergy", 0.2}, {"holdingPower", 0.5}, {"standbyPower", 0.3}}, ""})
                    .ok());
    pg::Component frame;
    frame.id = "frame";
    frame.mass.mass = 5.0;
    EXPECT_TRUE(addComponent(s, frame).ok());
    pg::Component cart;
    cart.id = "cart";
    cart.mass.mass = 2.0;
    EXPECT_TRUE(addComponent(s, cart).ok());
    Joint slide;
    slide.id = "slide";
    slide.kind = JointKind::Prismatic;
    slide.parent = "frame";
    slide.child = "cart";
    slide.axis = Vec3::UnitX();
    slide.upper = 0.1;
    slide.friction = 1.0;
    slide.mechanism = "drive";
    EXPECT_TRUE(addJoint(s, slide).ok());
    Connection latch;
    latch.id = "latch-out";
    latch.a = "cart";
    latch.b = "frame";
    latch.pointB = Vec3(0.1, 0, 0);
    latch.states = {{"open", Engagement::Disconnected, 0, 0, 0, ""}, {"locked", Engagement::Rigid, 0, 0, 0, ""}};
    latch.mechanism = "latches";
    EXPECT_TRUE(addConnection(s, latch).ok());
    ConfigurationState home = s.current, out = s.current, outFree = s.current;
    out.joints["slide"] = 0.1;
    out.connections["latch-out"] = "locked";
    outFree.joints["slide"] = 0.1;
    EXPECT_TRUE(defineConfiguration(s, {"home", "Home", "", home, 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"out", "Out, latched", "", out, 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"out-held", "Out, held by the drive", "", outFree, 0}).ok());
    return s;
}

}  // namespace

TEST(ProgrammableEnergy, ATransitionLedgerBalancesInTheAccountingFramework)
{
    const Structure s = carriage();
    auto plan = planTransition(s, "home", "out");
    ASSERT_TRUE(plan.ok());
    auto r = coupling::simulateTransition(s, plan.value());
    ASSERT_TRUE(r.ok() && r.value().feasible);
    const accounting::Ledger l = coupling::transitionLedger(s, r.value());
    ASSERT_TRUE(l.validate().ok()) << l.validate().message();
    const accounting::Report report = accounting::evaluate(l, accounting::wholeSystem(l), accounting::Tolerances{1e-3, 1e-2, 1e-12});
    ASSERT_FALSE(report.checks.empty());
    const accounting::Check& energy = report.checks.front();
    EXPECT_NE(energy.status, accounting::CheckStatus::Exceeded) << energy.toJson().dump();
    // Inside the boundary the supply's net input equals the losses plus the energy stored:
    // friction F_c d = 0.1 J, the drive's losses, the switch's stated 0.2 J.
    const coupling::TransitionEnergy& e = r.value().energy;
    const double netInput = e.electricalInput - e.recovered + e.switchingEnergy;
    EXPECT_NEAR(netInput, e.driveLoss + e.frictionLoss + e.dampingLoss + e.impactLoss + e.switchingEnergy + e.storedChange() + e.kineticChange,
                std::abs(e.residual) + 1e-12);
    EXPECT_NEAR(e.frictionLoss, 0.1, 0.002);
    EXPECT_NEAR(e.switchingEnergy, 0.2, 1e-12);
    // Stored and dissipated energy are kept apart: nothing is stored by a horizontal move.
    EXPECT_NEAR(e.storedChange(), 0.0, 1e-12);
    EXPECT_GT(e.dissipated(), 0.0);
}

TEST(ProgrammableEnergy, KeepingAConfigurationCostsWhatItsDrivesAndSwitchesDraw)
{
    const Structure s = carriage();
    // Home: only the standby of the two actuators.
    const coupling::HoldingCost home = coupling::holdingCost(s, s.configuration("home")->state);
    EXPECT_NEAR(home.holding, 0.0, 1e-15);
    EXPECT_NEAR(home.standby, 0.6, 1e-15);
    // Out and latched: the latch holds (0.5 W), the drive does not need to.
    const coupling::HoldingCost latched = coupling::holdingCost(s, s.configuration("out")->state);
    EXPECT_NEAR(latched.holding, 0.5, 1e-15);
    // Out, held by the drive alone: its 2 W.
    const coupling::HoldingCost held = coupling::holdingCost(s, s.configuration("out-held")->state);
    EXPECT_NEAR(held.holding, 2.0, 1e-15);
}

TEST(ProgrammableEnergy, AnOperatingLedgerAccountsForEveryWattOfTheWaveguide)
{
    const Structure s = waveguide();
    for (const char* c : {"direct", "attenuate", "redirect"}) {
        auto l = coupling::waveOperatingLedger(s, c, ports(), 700.0, 10.0);
        ASSERT_TRUE(l.ok()) << l.message();
        ASSERT_TRUE(l.value().validate().ok()) << l.value().validate().message();
        const accounting::Report report = accounting::evaluate(l.value(), accounting::wholeSystem(l.value()), accounting::Tolerances{});
        EXPECT_EQ(report.checks.front().status, accounting::CheckStatus::Verified) << c << ": " << report.checks.front().toJson().dump();
    }
    // Attenuating at the resonance: the resonators' viscous loss is part of the account.
    auto b = coupling::waveOperatingLedger(s, "attenuate", ports(), 700.0, 10.0);
    ASSERT_TRUE(b.ok());
    double resonators = 0.0;
    for (const accounting::Exchange& x : b.value().exchanges)
        if (x.id.rfind("absorbed:resonator", 0) == 0)
            resonators += x.amount;
    EXPECT_GT(resonators, 0.0);
}

TEST(ProgrammableEnergy, AReconfigurableHarvesterIsJudgedOnItsNetUsefulEnergy)
{
    // A 0.1 kg mass on a mount switchable between two springs (tuned to 30 Hz and 45 Hz), its
    // harvesting damper standing for the electrical load (60 % conversion), driven by 1 N.
    constexpr double pi = std::numbers::pi, m = 0.1;
    Structure s = makeStructure("harvester", "Reconfigurable harvester");
    ASSERT_TRUE(addMechanism(s, {"selector", "Spring selector", MechanismKind::Actuator, "switch",
                                 {{"switchTime", 0.1}, {"switchEnergy", 0.05}, {"holdingPower", 0.002}}, ""})
                    .ok());
    pg::Component mass;
    mass.id = "mass";
    mass.kind = ComponentKind::PointMass;
    mass.mass.mass = m;
    ASSERT_TRUE(addComponent(s, mass).ok());
    Connection spring;
    spring.id = "spring";
    spring.a = "mass";
    spring.b = kGround;
    spring.states = {{"low", Engagement::Compliant, m * std::pow(2 * pi * 30, 2), 0.05, 0, "the 30 Hz spring"},
                     {"high", Engagement::Compliant, m * std::pow(2 * pi * 45, 2), 0.05, 0, "the 45 Hz spring"}};
    spring.mechanism = "selector";
    ASSERT_TRUE(addConnection(s, spring).ok());
    Connection load;
    load.id = "load";
    load.a = "mass";
    load.b = kGround;
    load.states = {{"connected", Engagement::Compliant, 0.0, 0.4, 0, "the transducer into its load (a dashpot)"}};
    ASSERT_TRUE(addConnection(s, load).ok());
    ConfigurationState low = s.current, high = s.current;
    low.connections["spring"] = "low";
    high.connections["spring"] = "high";
    const coupling::HarvestSpec spec{Vec3::UnitX(), "mass", 1.0, "load", 0.6};
    auto at = [&](const ConfigurationState& st, double f) {
        auto h = coupling::harvestedPower(s, st, spec, f);
        EXPECT_TRUE(h.ok()) << h.message();
        return h.value();
    };
    const coupling::HarvestPoint low30 = at(low, 30.0), low45 = at(low, 45.0), high45 = at(high, 45.0);
    // In steady state the force supplies exactly what the dampers absorb.
    EXPECT_NEAR(low30.supplied, low30.absorbed + low30.mechanicalLoss, 1e-12 * low30.supplied);
    EXPECT_NEAR(low30.useful, 0.6 * low30.absorbed, 1e-15);
    EXPECT_GT(high45.useful, 5 * low45.useful);  // retuned to the excitation
    // The excitation alternates between 30 Hz and 45 Hz: is switching the spring worth it?
    const coupling::HoldingCost hLow = coupling::holdingCost(s, low), hHigh = coupling::holdingCost(s, high);
    EXPECT_NEAR(hHigh.holding - hLow.holding, 0.002, 1e-15);  // the selector holds the high spring
    coupling::EconomicsInput in{low30.useful, low45.useful, high45.useful, hLow.total(), hHigh.total(), 0.05, 0.05, 0.1, 0.1, 10.0, 6};
    const coupling::Economics long10 = coupling::reconfigurationEconomics(in);
    EXPECT_TRUE(long10.pays) << long10.verdict;
    const double gain = high45.useful - low45.useful - 0.002;
    EXPECT_NEAR(long10.breakEvenDwell, (0.1 + high45.useful * 0.2) / gain, 1e-12);
    EXPECT_NEAR(long10.advantageOverCycles, 6 * long10.advantagePerCycle, 1e-12);
    // Visits shorter than the break-even dwell do not pay.
    in.dwell = 0.5 * long10.breakEvenDwell;
    const coupling::Economics brief = coupling::reconfigurationEconomics(in);
    EXPECT_FALSE(brief.pays);
    EXPECT_NE(brief.verdict.find("does not pay"), std::string::npos);
    EXPECT_NE(brief.boundary.find("inside"), std::string::npos);
}
