// ARS-1, the reference study (REQ-CHAT-20261128-132, RES-ADS-030..032): the four cases under
// one environment; every table number is a run's own; the answers follow from the numbers and
// say "no" when the numbers say no; nothing is called validated.
#include "coupling/AdaptiveHarvester.h"
#include "coupling/AdaptiveStudies.h"
#include "coupling/AdaptiveViews.h"

#include <gtest/gtest.h>

#include <cmath>
#include <string>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {
const json& cases()
{
    static const json result = [] {
        auto run = runAdaptiveStudy({{"kind", "ars-1"}, {"depth", "cases"}, {"duration", 24.0}});
        EXPECT_TRUE(run) << run.message();
        return run ? run.take() : json::object();
    }();
    return result;
}
const json& row(const json& result, const char* letter)
{
    for (const json& r : result.at("table"))
        if (r.at("case") == letter)
            return r;
    static const json none;
    return none;
}
}  // namespace

TEST(AdaptiveReferenceStudy, TheFourCasesShareOneEnvironmentAndTheTableIsTheRunsOwn)
{
    const json& r = cases();
    ASSERT_TRUE(r.contains("table"));
    ASSERT_EQ(r.at("table").size(), 4u);
    const char* letters[] = {"A", "B", "C", "D"};
    const char* modes[] = {"fixed", "passive-nonlinear", "active", "adaptive-multi"};
    for (int i = 0; i < 4; ++i) {
        const json& t = row(r, letters[i]);
        ASSERT_TRUE(t.is_object()) << letters[i];
        EXPECT_EQ(t.at("mode"), modes[i]);
        const json& m = r.at("cases").at(letters[i]).at("metrics");
        // The table repeats the case's own metrics, digit for digit.
        EXPECT_EQ(t.at("netEnergy"), m.at("netEnergy"));
        EXPECT_EQ(t.at("usefulEnergy"), m.at("grossEnergy"));
        EXPECT_EQ(t.at("controlEnergy"), m.at("controlEnergy"));
        EXPECT_EQ(t.at("frequencyTrackingErrorRmsHz"), m.at("trackingErrorRmsHz"));
        // Net = gross - control within the stated boundary, and the ledger closes.
        EXPECT_NEAR(t.at("netEnergy").get<double>(), t.at("usefulEnergy").get<double>() - t.at("controlEnergy").get<double>(),
                    1e-9 * std::abs(t.at("usefulEnergy").get<double>()) + 1e-15);
        EXPECT_LT(t.at("ledgerResidual").get<double>(), 1e-3) << letters[i];
        EXPECT_GT(t.at("usefulEnergy").get<double>(), 0.0);
        // Peak stress is not computed and is not given a number.
        EXPECT_TRUE(t.at("peakStress").is_null());
    }
    // The passive cases consume no control energy; the adaptive ones do, and say on what.
    EXPECT_EQ(row(r, "A").at("controlEnergy").get<double>(), 0.0);
    EXPECT_EQ(row(r, "B").at("controlEnergy").get<double>(), 0.0);
    EXPECT_GT(row(r, "C").at("controlEnergy").get<double>(), 0.0);
    EXPECT_GT(row(r, "D").at("controlEnergy").get<double>(), 0.0);
    EXPECT_GT(row(r, "C").at("retunes").get<int>(), 0);
    // Case D is a coupled array and says so.
    EXPECT_TRUE(r.at("cases").at("D").at("mechanicallyCoupled").get<bool>());
    // The baseline is the existing cantilever, and the environment is documented.
    const auto reference = referenceCantilever();
    ASSERT_TRUE(reference);
    const double f0 = reference.value().shortCircuitHz;
    const json& schedule = r.at("environment").at("definition").at("baseAcceleration").at("frequencyHz");
    EXPECT_DOUBLE_EQ(schedule[0][1].get<double>(), f0);
    EXPECT_DOUBLE_EQ(schedule[1][1].get<double>(), 1.05 * f0);
    EXPECT_DOUBLE_EQ(schedule[3][1].get<double>(), 0.98 * f0);
    // The study's views: one net-energy curve per case, taken from the case's own series.
    const std::vector<AdaptiveView> views = adaptiveViews(r);
    const AdaptiveView* net = nullptr;
    for (const AdaptiveView& v : views)
        if (v.id == "net-energy")
            net = &v;
    ASSERT_NE(net, nullptr);
    ASSERT_EQ(net->curves.size(), 4u);
    EXPECT_EQ(net->curves[2].label, "C");
    EXPECT_EQ(net->curves[2].y, r.at("cases").at("C").at("series").at("netEnergy").get<std::vector<double>>());
    EXPECT_NE(r.at("provenance").get<std::string>().find("no measurement"), std::string::npos);
    bool notValidated = false;
    for (const json& l : r.at("limitations"))
        notValidated = notValidated || l.get<std::string>().find("not experimentally validated") != std::string::npos;
    EXPECT_TRUE(notValidated);
}

TEST(AdaptiveReferenceStudy, TheAnswersFollowFromTheNumbers)
{
    const json& r = cases();
    const json& a = r.at("answers");
    const double netA = row(r, "A").at("netEnergy"), netB = row(r, "B").at("netEnergy"), netC = row(r, "C").at("netEnergy"), netD = row(r, "D").at("netEnergy");
    // Each yes/no is the comparison of the table's numbers, whichever way it falls.
    EXPECT_EQ(a.at("1 does nonlinear behaviour improve performance").at("answer").get<bool>(), netB > netA);
    EXPECT_EQ(a.at("2 does active tuning improve performance").at("answer").get<bool>(), netC > netA);
    EXPECT_EQ(a.at("6 is the adaptive design better than the passive baseline").at("activeBetter").get<bool>(), netC > netA);
    EXPECT_EQ(a.at("6 is the adaptive design better than the passive baseline").at("arrayBetter").get<bool>(), netD > netA);
    // Under a drift of 5 % (several bandwidths) the tuned harvester does net more than the fixed one.
    EXPECT_GT(netC, netA);
    // The cost of adaptation is the control energy of case C, term by term.
    const json& cost = a.at("3 what is the energy cost of adaptation");
    EXPECT_EQ(cost.at("controlEnergy"), row(r, "C").at("controlEnergy"));
    double terms = 0.0;
    for (const auto& [name, value] : cost.at("byTerm").items())
        terms += value.get<double>();
    EXPECT_NEAR(terms, cost.at("controlEnergy").get<double>(), 1e-9 * terms);
    // The sensor and the electronics draw their stated power for the whole run.
    EXPECT_NEAR(cost.at("byTerm").at("sensor").get<double>(), 2e-6 * 24.0, 1e-9);
    EXPECT_NEAR(cost.at("byTerm").at("electronics").get<double>(), 3e-6 * 24.0, 1e-9);
    // Stability is an observation of the record, and says so.
    const std::string stability = a.at("4 does the controller remain stable under changing conditions").at("statement");
    EXPECT_NE(stability.find("no stability is claimed beyond the conditions simulated"), std::string::npos);
    // Questions that need the sweeps are not answered without them.
    EXPECT_NE(a.at("5 how quickly can the system follow frequency drift").at("statement").get<std::string>().find("not evaluated"), std::string::npos);
    EXPECT_NE(a.at("7 under what conditions does adaptation cease to be worthwhile").at("statement").get<std::string>().find("not evaluated"), std::string::npos);
    EXPECT_TRUE(r.at("sensitivity").is_null());
}

TEST(AdaptiveReferenceStudy, ACostlyLoopTurnsTheAnswerAndRefusalsAreStated)
{
    // The same study with a loop that draws 50 mW: active tuning generates as much and nets less.
    auto costly = runAdaptiveStudy({{"kind", "ars-1"}, {"duration", 12.0}, {"electronicsPower", 0.05}});
    ASSERT_TRUE(costly) << costly.message();
    const json& r = costly.value();
    EXPECT_LT(row(r, "C").at("netEnergy").get<double>(), row(r, "A").at("netEnergy").get<double>());
    EXPECT_FALSE(r.at("answers").at("2 does active tuning improve performance").at("answer").get<bool>());
    EXPECT_NE(r.at("answers").at("2 does active tuning improve performance").at("statement").get<std::string>().rfind("no", 0), std::string::npos);
    EXPECT_FALSE(r.at("answers").at("6 is the adaptive design better than the passive baseline").at("activeBetter").get<bool>());
    // Refusals.
    EXPECT_FALSE(validateAdaptiveStudy({{"kind", "ars-1"}, {"depth", "everything"}}));
    EXPECT_FALSE(validateAdaptiveStudy({{"kind", "ars-1"}, {"duration", 1.0}}));
    EXPECT_FALSE(validateAdaptiveStudy({{"kind", "ars-1"}, {"driftFraction", 0.5}}));
    EXPECT_FALSE(validateAdaptiveStudy({{"kind", "ars-1"}, {"arrayCoupling", 0.0}}));
    EXPECT_FALSE(validateAdaptiveStudy({{"kind", "ars-1"}, {"stress", 1.0}}));
    EXPECT_TRUE(validateAdaptiveStudy(adaptiveStudyTemplate("ars-1")));
}

TEST(AdaptiveReferenceStudy, TheFullDepthAddsSensitivityDriftRateAndBreakEven)
{
    auto full = runAdaptiveStudy({{"kind", "ars-1"}, {"depth", "full"}, {"duration", 12.0}});
    ASSERT_TRUE(full) << full.message();
    const json& r = full.value();
    // Sensitivity: five stated variations, each with the four cases, and the range includes the nominal.
    ASSERT_EQ(r.at("sensitivity").at("variations").size(), 5u);
    for (const char* letter : {"A", "B", "C", "D"}) {
        const json& range = r.at("sensitivity").at("netEnergyRange").at(letter);
        const double nominal = row(r, letter).at("netEnergy");
        EXPECT_LE(range.at("minimum").get<double>(), nominal);
        EXPECT_GE(range.at("maximum").get<double>(), nominal);
    }
    // A detuned fixed harvester (stiffness off by 2 %) is the case the fixed design is sensitive to.
    EXPECT_GT(r.at("sensitivity").at("netEnergyRange").at("A").at("relativeRange").get<double>(), 0.0);
    // Drift rates: five runs, rates increasing; whether each is followed is the stated criterion applied to the run.
    const json& rates = r.at("driftRate").at("runs");
    ASSERT_EQ(rates.size(), 5u);
    double fastestFollowed = 0.0;
    for (size_t i = 0; i < rates.size(); ++i) {
        if (i > 0) {
            EXPECT_GT(rates[i].at("driftRateHzPerSecond").get<double>(), rates[i - 1].at("driftRateHzPerSecond").get<double>());
        }
        if (rates[i].at("follows").get<bool>())
            fastestFollowed = std::max(fastestFollowed, rates[i].at("driftRateHzPerSecond").get<double>());
    }
    EXPECT_DOUBLE_EQ(r.at("driftRate").at("followsUpToHzPerSecond").get<double>(), fastestFollowed);
    EXPECT_DOUBLE_EQ(r.at("answers").at("5 how quickly can the system follow frequency drift").at("followsUpToHzPerSecond").get<double>(), fastestFollowed);
    // The slowest drift is followed.
    EXPECT_TRUE(rates[0].at("follows").get<bool>());
    // Break-even: with no drift, adaptation does not pay (the loop only costs); the control power limit is the gross gain per second.
    const json& spans = r.at("breakEven").at("driftSpans");
    ASSERT_EQ(spans.size(), 5u);
    EXPECT_EQ(spans[0].at("driftFraction").get<double>(), 0.0);
    EXPECT_FALSE(spans[0].at("worthwhile").get<bool>());
    EXPECT_LT(spans[0].at("netEnergyActive").get<double>(), spans[0].at("netEnergyFixed").get<double>());
    EXPECT_TRUE(spans[4].at("worthwhile").get<bool>());
    const double gain = row(r, "C").at("usefulEnergy").get<double>() - row(r, "A").at("usefulEnergy").get<double>();
    EXPECT_NEAR(r.at("breakEven").at("controlPowerLimit").get<double>(), std::max(0.0, gain) / 12.0, 1e-12);
    const json smallest = r.at("breakEven").at("smallestWorthwhileDriftFraction");
    ASSERT_TRUE(smallest.is_number());
    EXPECT_GT(smallest.get<double>(), 0.0);
}
