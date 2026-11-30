// Joint physical and control optimization of adaptive systems (REQ-CHAT-20261128-130,
// RES-ADS-026, RES-ADS-027): the adapter evaluates the complete closed-loop study, physical
// and control variables are optimized together under a constraint on a model output, and
// scenario sets give mean and worst-case quantities that are named as what they are.
#include "coupling/AdaptiveOptimization.h"
#include "coupling/AdaptiveStudies.h"
#include "optimization/Engine.h"
#include "optimization/Problem.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::optimization;
using nlohmann::json;

namespace {
constexpr double kTwoPi = 6.28318530717958647692;

// A weakly coupled harvester at 60 Hz with a tuning spring, under an excitation that drifts
// from 60 Hz to `toHz`.
json study(double toHz)
{
    const double m = 0.005, k = m * std::pow(kTwoPi * 60.0, 2), c = 2 * 0.01 * std::sqrt(k * m), theta = 3e-4, cap = 30e-9;
    return {{"kind", "adaptive-resonator"},
            {"plant", {{"units", {{{"name", "harvester"}, {"mass", m}, {"damping", c}, {"stiffness", k}, {"coupling", theta}, {"capacitance", cap},
                                   {"load", 1.0 / (kTwoPi * 60.0 * cap)}, {"tuning", {{"minimum", 0.0}, {"maximum", 0.25 * k}}}}}}}},
            {"loop",
             {{"sensor", {{"sampleRateHz", 2000.0}, {"noiseRms", 0.01}, {"seed", 2}}},
              {"tracker", {{"windowSeconds", 0.4}, {"updateSeconds", 0.2}, {"minHz", 30.0}, {"maxHz", 120.0}}},
              {"actuator", {{"minimum", 0.0}, {"maximum", 0.25 * k}, {"timeConstant", 0.05}, {"rateLimit", 0.1 * k}, {"holdingPower", 2e-7}}},
              {"controlPeriod", 0.2},
              {"target", "mid"},
              {"deadbandHz", 1.5},
              {"verifySeconds", 1.0},
              {"sensorPower", 5e-7},
              {"electronicsPower", 5e-7}}},
            {"environment", {{"baseAcceleration", {{"frequencyHz", {{1.0, 60.0}, {7.0, toHz}}}, {"amplitude", 2.0}}}}},
            {"duration", 9.0},
            {"samples", 50}};
}

std::shared_ptr<const DesignEvaluator> adapter(const json& configuration)
{
    auto bound = coupling::bindAdaptiveAdapter(json::object(), configuration);
    EXPECT_TRUE(bound.ok()) << bound.message();
    return bound.ok() ? bound.take() : nullptr;
}
}  // namespace

TEST(AdaptiveOptimization, TheAdapterEvaluatesTheCompleteStudy)
{
    // The adapter is one of the framework's registered adapters.
    EXPECT_TRUE(optimization::AdapterRegistry::instance().bind("adaptive", json::object(), json::object()).message().find("no optimization adapter") == std::string::npos);
    auto ev = adapter({{"study", study(63.0)}});
    ASSERT_NE(ev, nullptr);
    const Capabilities& c = ev->capabilities();
    // Physical and control variables of this study, and no others.
    for (const char* key : {"/plant/units/0/mass", "/plant/units/0/stiffness", "/plant/units/0/damping", "/plant/units/0/load", "/plant/units/0/tuning/maximum",
                            "/loop/controlPeriod", "/loop/deadbandHz", "/loop/tracker/windowSeconds", "/loop/actuator/rateLimit"})
        EXPECT_NE(c.variable(key), nullptr) << key;
    EXPECT_EQ(c.variable("/plant/units/0/cubic"), nullptr);  // the study has no cubic stiffness: not offered
    EXPECT_EQ(c.variable("/plant/units/1/mass"), nullptr);
    EXPECT_NE(c.quantity("netEnergy"), nullptr);
    EXPECT_NE(c.quantity("controlEnergy"), nullptr);
    EXPECT_EQ(c.quantity("netEnergy.worst"), nullptr);  // no scenarios
    bool full = false;
    for (const std::string& l : c.limitations)
        full = full || l.find("complete closed-loop study") != std::string::npos;
    EXPECT_TRUE(full);
    // The quantities are the study's own results, not a surrogate's.
    const Evaluation e = ev->evaluate({}, "");
    ASSERT_TRUE(e.ok()) << e.message;
    auto direct = coupling::runAdaptiveStudy(study(63.0));
    ASSERT_TRUE(direct) << direct.message();
    EXPECT_DOUBLE_EQ(e.quantities.at("netEnergy"), direct.value().at("metrics").at("netEnergy").get<double>());
    EXPECT_DOUBLE_EQ(e.quantities.at("controlEnergy"), direct.value().at("metrics").at("controlEnergy").get<double>());
    EXPECT_EQ(e.model.fidelity, Fidelity::Reduced);
    // A binding changes the study's number and nothing else.
    json other = study(63.0);
    other["plant"]["units"][0]["load"] = 60e3;
    const Evaluation changed = ev->evaluate({{"/plant/units/0/load", 60e3}}, "adaptive.closed-loop");
    ASSERT_TRUE(changed.ok()) << changed.message;
    EXPECT_DOUBLE_EQ(changed.quantities.at("grossEnergy"), coupling::runAdaptiveStudy(other).value().at("metrics").at("grossEnergy").get<double>());
    EXPECT_NE(changed.quantities.at("grossEnergy"), e.quantities.at("grossEnergy"));
    // What the model refuses is an invalid design, with the model's reason.
    const Evaluation invalid = ev->evaluate({{"/plant/units/0/tuning/maximum", 1.0}}, "");
    EXPECT_EQ(invalid.status, Evaluation::Status::InvalidDesign);
    EXPECT_NE(invalid.message.find("outside its range"), std::string::npos);
    EXPECT_EQ(ev->evaluate({{"/loop/target", 1.0}}, "").status, Evaluation::Status::InvalidDesign);  // not a variable
    EXPECT_EQ(ev->evaluate({}, "other.model").status, Evaluation::Status::Refused);
    // Refusals at binding.
    EXPECT_FALSE(coupling::bindAdaptiveAdapter(json::object(), json::object()).ok());
    EXPECT_FALSE(coupling::bindAdaptiveAdapter(json::object(), {{"study", {{"kind", "nonlinear-transient"}}}}).ok());
    EXPECT_FALSE(coupling::bindAdaptiveAdapter(json::object(), {{"study", study(63.0)}, {"scenarios", {{{"environment", json::object()}}}}}).ok());  // no name
}

TEST(AdaptiveOptimization, APhysicalAndAControlVariableAreOptimizedTogetherUnderAConstraint)
{
    // The retuning dead band (control) and the load resistance (physical) for the largest net
    // energy, with the tip displacement limited.
    auto ev = adapter({{"study", study(63.0)}});
    ASSERT_NE(ev, nullptr);
    OptimizationProblem p;
    p.id = "adaptive-joint";
    p.name = "Dead band and load for net energy";
    p.adapterId = "adaptive";
    p.adapterConfig = {{"study", study(63.0)}};
    p.modelId = "adaptive.closed-loop";
    DesignVariable deadband = *ev->capabilities().variable("/loop/deadbandHz");
    deadband.lower = 0.1;
    deadband.upper = 2.9;
    DesignVariable load = *ev->capabilities().variable("/plant/units/0/load");
    load.lower = 0.5 * load.initial;
    load.upper = 1.5 * load.initial;
    p.space.variables = {deadband, load};
    Objective net;
    net.id = "net";
    net.quantity = "netEnergy";
    net.sense = Sense::Maximize;
    net.scale = 1e-4;
    p.objectives = {net};
    const Evaluation start = ev->evaluate({}, "");
    ASSERT_TRUE(start.ok()) << start.message;
    DesignConstraint stroke;
    stroke.id = "displacement";
    stroke.quantity = "peakDisplacement";
    stroke.relation = Relation::AtMost;
    stroke.limit = 10.0 * start.quantities.at("peakDisplacement");  // not active: a second run tightens it
    p.constraints = {stroke};
    p.algorithm.algorithm = "sweep";
    p.algorithm.pointsPerVariable = 3;
    p.algorithm.maxEvaluations = 9;
    p.algorithm.parallel = 1;
    ASSERT_TRUE(p.validate()) << p.validate().message();
    std::vector<std::string> warnings;
    ASSERT_TRUE(p.validateAgainst(ev->capabilities(), &warnings)) << p.validateAgainst(ev->capabilities(), &warnings).message();
    auto run = runOptimization(p, ev);
    ASSERT_TRUE(run.ok()) << run.message();
    ASSERT_TRUE(run.value().best.has_value());
    const Candidate& best = run.value().candidates[*run.value().best];
    EXPECT_TRUE(best.feasible);
    // A dead band of 1.5 Hz lets the resonance lag a drifting excitation by more than its
    // half-power width (0.6 Hz): the smallest dead band of the grid does better.
    EXPECT_NEAR(best.point.values.at("/loop/deadbandHz"), 0.1, 1e-9);
    EXPECT_GT(best.objectiveValues[0], 1.2 * start.quantities.at("netEnergy"));
    int evaluated = 0;
    for (const Candidate& c : run.value().candidates)
        evaluated += c.evaluated();
    EXPECT_EQ(evaluated, 9);
    // The constraint is checked on the model's output: with a limit below what any candidate
    // reaches, none is feasible, and the optimizer says so instead of returning a winner.
    p.constraints[0].limit = 0.1 * start.quantities.at("peakDisplacement");
    auto none = runOptimization(p, ev);
    ASSERT_TRUE(none.ok()) << none.message();
    for (const Candidate& c : none.value().candidates)
        EXPECT_FALSE(c.feasible);
}

TEST(AdaptiveOptimization, ScenariosGiveMeanAndWorstCaseAndAreNotCalledProbabilities)
{
    // Three stated environments: no drift, a drift to 63 Hz, and the drift with a damping twice as large.
    const json base = study(63.0);
    json steady = base.at("environment"), heavier = json::object();
    steady["baseAcceleration"]["frequencyHz"] = 60.0;
    heavier["units"] = base.at("plant").at("units");
    heavier["units"][0]["damping"] = 2.0 * base.at("plant").at("units")[0].at("damping").get<double>();
    const json scenarios = {{{"name", "steady"}, {"environment", steady}},
                            {{"name", "drift"}, {"environment", base.at("environment")}},
                            {{"name", "drift, damped"}, {"environment", base.at("environment")}, {"plant", heavier}}};
    auto ev = adapter({{"study", base}, {"scenarios", scenarios}});
    ASSERT_NE(ev, nullptr);
    const Evaluation e = ev->evaluate({}, "");
    ASSERT_TRUE(e.ok()) << e.message;
    const double a = e.quantities.at("netEnergy@steady"), b = e.quantities.at("netEnergy@drift"), c = e.quantities.at("netEnergy@drift, damped");
    EXPECT_NEAR(e.quantities.at("netEnergy"), (a + b + c) / 3.0, 1e-15);
    EXPECT_DOUBLE_EQ(e.quantities.at("netEnergy.worst"), std::min({a, b, c}));
    EXPECT_LT(c, b);  // more damping, less energy
    // For a quantity that is bad when large the worst case is the largest.
    EXPECT_DOUBLE_EQ(e.quantities.at("controlEnergy.worst"),
                     std::max({e.quantities.at("controlEnergy@steady"), e.quantities.at("controlEnergy@drift"), e.quantities.at("controlEnergy@drift, damped")}));
    // The drift scenario alone is the plain study.
    auto single = adapter({{"study", base}});
    EXPECT_DOUBLE_EQ(single->evaluate({}, "").quantities.at("netEnergy"), b);
    // The descriptions say mean and worst over stated scenarios, and the limitations that these are not probabilities.
    EXPECT_NE(ev->capabilities().quantity("netEnergy")->definition.find("mean over the scenarios"), std::string::npos);
    EXPECT_NE(ev->capabilities().quantity("netEnergy.worst")->definition.find("smallest value over the stated scenarios"), std::string::npos);
    bool stated = false;
    for (const std::string& l : ev->capabilities().limitations)
        stated = stated || l.find("not probabilities") != std::string::npos;
    EXPECT_TRUE(stated);
    // A scenario the model refuses is refused when the adapter is bound.
    json broken = scenarios;
    broken[0]["environment"] = {{"baseAcceleration", json::object()}};
    EXPECT_FALSE(coupling::bindAdaptiveAdapter(json::object(), {{"study", base}, {"scenarios", broken}}).ok());
}
