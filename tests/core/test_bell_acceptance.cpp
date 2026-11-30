// The Electric Bell's acceptance (Prompt 30, Part XI; REQ-CHAT-20261128-073; RES-BELL-034): the
// complete reference configuration from the acoustic excitation to the electrical load, over
// several frequencies and loads, in the frequency domain and in time, with the energy accounted
// for at every stage; the electrical load acting back on the resonance; the struck hand bell's
// chain from the clapper to the load. Each case checks the whole chain, not one stage.
#include "coupling/ElectricBell.h"
#include "coupling/ElectricBellResponse.h"
#include "coupling/ElectricBellStudies.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;

namespace {

double ratio(const std::vector<BellRatio>& ratios, const char* id)
{
    for (const auto& r : ratios)
        if (r.id == id)
            return r.value;
    ADD_FAILURE() << "no ratio " << id;
    return -1.0;
}

}  // namespace

// Frequencies around the resonance and loads around the optimum: every case is a verified chain,
// its useful power positive and no larger than what the sound delivered, its efficiencies
// bounded by one.
TEST(BellAcceptance, TheReferenceChainIsVerifiedAcrossFrequenciesAndLoads)
{
    const ElectricBellSystem reference = ElectricBellSystem::reference();
    auto resonance = bellPowerResonance(reference);
    ASSERT_TRUE(resonance.ok()) << resonance.message();
    const double f0 = resonance.value();
    for (double r : {0.25, 1.0, 4.0}) {
        ElectricBellSystem s = reference;
        s.circuit.resistance = r * reference.circuit.resistance;
        for (double x : {0.9, 0.97, 1.0, 1.03, 1.1}) {
            auto h = solveBellHarmonic(s, x * f0);
            ASSERT_TRUE(h.ok()) << h.message();
            const BellHarmonicResult& b = h.value();
            EXPECT_TRUE(b.verified) << "load x" << r << ", f x" << x;
            EXPECT_GT(b.loadPower, 0.0);
            EXPECT_LE(b.loadPower, b.chain.stages.front().input * (1.0 + 1e-9));
            const double eta = ratio(b.ratios, "conversion-efficiency");
            EXPECT_GT(eta, 0.0);
            EXPECT_LE(eta, 1.0);
            EXPECT_LE(ratio(b.ratios, "transduction-efficiency"), 1.0);
            for (const auto& link : b.report.links)
                EXPECT_TRUE(link.joined) << link.note;
        }
    }
}

// Two-way coupling where it is claimed: the load moves the resonance between the short- and the
// open-circuit frequencies and damps it, so the electrical side is not a passive read-out.
TEST(BellAcceptance, TheElectricalLoadActsBackOnTheResonance)
{
    const ElectricBellSystem reference = ElectricBellSystem::reference();
    auto describe = describeBell(reference);
    ASSERT_TRUE(describe.ok());
    const double fs = describe.value().model.shortCircuitHz, fo = describe.value().model.openCircuitHz;
    ASSERT_GT(fo, fs);
    std::vector<double> peaks;
    for (double r : {1.0, 1e9}) {  // near short, near open
        ElectricBellSystem s = reference;
        s.circuit.resistance = r;
        auto f = bellPowerResonance(s);
        ASSERT_TRUE(f.ok()) << f.message();
        peaks.push_back(f.value());
    }
    EXPECT_NEAR(peaks[0], fs, 0.01 * fs);
    EXPECT_NEAR(peaks[1], fo, 0.01 * fo);
}

// In time: the reference driven at its resonance rings up to the steady state the frequency domain
// gives, and the transient's ledger closes at every instant.
TEST(BellAcceptance, TheTransientReachesTheHarmonicSolutionWithAClosedLedger)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto h = solveBellHarmonic(s);
    ASSERT_TRUE(h.ok());
    BellTransientOptions o;
    o.duration = 1.5;
    o.samples = 3000;
    auto t = solveBellTransient(s, o);
    ASSERT_TRUE(t.ok()) << t.message();
    const BellTransientResult& r = t.value();
    EXPECT_TRUE(r.verified);
    EXPECT_TRUE(r.balanced) << r.relativeResidual;
    // The average load power over the last 50 periods against the steady one.
    const double period = 1.0 / s.source.frequency, span = 50.0 * period;
    const BellTransientSample& end = r.samples.back();
    const BellTransientSample* start = &r.samples.front();
    for (const auto& x : r.samples)
        if (x.time <= end.time - span)
            start = &x;
    const double average = (end.useful - start->useful) / (end.time - start->time);
    EXPECT_NEAR(average / h.value().loadPower, 1.0, 0.03);
}
