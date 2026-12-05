// Tests for the inverse design of trapping fields (REQ-CHAT-20261130-017, Prompt 40 stage 7; RES-VMF-047..050;
// docs/physics/TRAPPING_INVERSE_DESIGN.md).

#include "coupling/AcousticAssembly.h"
#include "coupling/TrappingOptimization.h"
#include "optimization/Engine.h"
#include "optimization/Problem.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

using namespace resonant;
using namespace resonant::coupling;
using namespace resonant::optimization;
using nlohmann::json;

namespace {

using Bindings = std::map<std::string, double, std::less<>>;

std::shared_ptr<const DesignEvaluator> adapterFor(const json& config)
{
    auto ev = bindTrappingAdapter(json::object(), config);
    EXPECT_TRUE(ev) << ev.message();
    return ev ? ev.value() : nullptr;
}

Bindings both(double amplitude)
{
    return {{"array/0/amplitude", amplitude}, {"array/1/amplitude", amplitude}};
}

const BindingLimit* limitOf(const TrappingFeasibility& f, const std::string& name)
{
    for (const BindingLimit& b : f.limits)
        if (b.limit == name)
            return &b;
    return nullptr;
}

}  // namespace

TEST(TrappingOptimization, TheAdapterDesignsTheDriveAndNeverAssignsAPosition)
{
    const json config = trappingTemplateConfiguration();
    auto ev = adapterFor(config);
    ASSERT_TRUE(ev);
    const Capabilities& caps = ev->capabilities();
    // The variables are what the rig can set: each array's amplitude; no particle or trap position.
    std::set<std::string> bindings;
    for (const DesignVariable& v : caps.variables) {
        bindings.insert(v.binding);
        EXPECT_NE(v.role, VariableRole::Position) << v.binding;
    }
    EXPECT_EQ(bindings, (std::set<std::string>{"array/0/amplitude", "array/1/amplitude"}));
    // At the nominal drive the designed field holds a bead at each target.
    const Evaluation e = ev->evaluate(both(1.5), kTrappingGorkovModel);
    ASSERT_TRUE(e.ok()) << e.message;
    const auto& q = e.quantities;
    std::printf("1.5 Pa: held %.0f; position error %.4f mm, offset %.4f mm, stiffness %.4e N/m, holding %.2f, depth %.3e J, side traps "
                "%.0f, peak %.0f Pa, power %.4e W (%.2f s)\n",
                q.at("trap.held"), q.at("trap.positionError") * 1e3, q.at("trap.offset") * 1e3, q.at("trap.stiffness"),
                q.at("trap.holdingRatio"), q.at("trap.depth"), q.at("trap.sideTraps"), q.at("field.peakPressure"), q.at("power.radiated"),
                e.seconds);
    EXPECT_EQ(q.at("targets.feasible"), 1.0);
    EXPECT_EQ(q.at("trap.held"), 1.0);
    EXPECT_LT(q.at("trap.positionError"), 0.02e-3);
    EXPECT_GT(q.at("trap.stiffness"), 0.0);
    EXPECT_GT(q.at("trap.holdingRatio"), 1.0);
    // The power is the designed drive's, recomputed independently from the drive in the details.
    const TrappingSetup setup = opposedArrays(40e3, airCarrier().medium, 0.06, 6, 0.0105, 1.5);
    std::vector<Complex> drive;
    for (const auto& z : e.details.at("drive"))
        drive.emplace_back(z[0].get<double>(), z[1].get<double>());
    ASSERT_EQ(drive.size(), setup.elementCount());
    for (const Complex& z : drive)
        EXPECT_NEAR(std::abs(z), 1.5, 1e-12);  // phase-only, at the bound amplitude
    EXPECT_NEAR(q.at("power.radiated"), radiatedPower(setup.elementPositions(), drive, 40e3, setup.medium), 1e-12 * q.at("power.radiated"));
    // Twice the amplitude: about four times the power and the stiffness (both go as its square; the phases are redesigned).
    const Evaluation e2 = ev->evaluate(both(3.0), kTrappingGorkovModel);
    ASSERT_TRUE(e2.ok()) << e2.message;
    const double powerRatio = e2.quantities.at("power.radiated") / q.at("power.radiated");
    const double stiffnessRatio = e2.quantities.at("trap.stiffness") / q.at("trap.stiffness");
    std::printf("3 Pa against 1.5 Pa: power x %.3f, stiffness x %.3f\n", powerRatio, stiffnessRatio);
    EXPECT_NEAR(powerRatio, 4.0, 0.4);
    EXPECT_NEAR(stiffnessRatio, 4.0, 1.0);
    // An unknown binding is not a design; the frequency is a variable only where the configuration allows it.
    EXPECT_EQ(ev->evaluate({{"particle/0/x", 0.001}}, kTrappingGorkovModel).status, Evaluation::Status::InvalidDesign);
    EXPECT_EQ(ev->evaluate({{"frequency", 41e3}}, kTrappingGorkovModel).status, Evaluation::Status::InvalidDesign);
    json tunable = config;
    tunable["frequencyRange"] = {38e3, 42e3};
    auto ft = adapterFor(tunable);
    ASSERT_TRUE(ft);
    ASSERT_NE(ft->capabilities().variable("frequency"), nullptr);
    Bindings at42 = both(1.5);
    at42["frequency"] = 42e3;
    const Evaluation e3 = ft->evaluate(at42, kTrappingGorkovModel);
    ASSERT_TRUE(e3.ok()) << e3.message;
    std::printf("42 kHz: held %.0f, stiffness %.4e N/m, power %.4e W\n", e3.quantities.at("trap.held"), e3.quantities.at("trap.stiffness"),
                e3.quantities.at("power.radiated"));
    EXPECT_EQ(e3.quantities.at("trap.held"), 1.0);
    EXPECT_EQ(e3.model.settings.at("frequency"), 42e3);
}

TEST(TrappingOptimization, MultiobjectiveRunsTradeTheDriveAgainstStiffnessAndAssembly)
{
    // The template: NSGA-II over the two arrays' amplitudes, the least radiated power against the stiffest weakest trap.
    const ProblemTemplate* t = AdapterRegistry::instance().findTemplate("acoustic.trapping.amplitudes");
    ASSERT_NE(t, nullptr);
    auto project = Project::createNew("trapping");
    auto created = t->create(*project);
    ASSERT_TRUE(created) << created.message();
    auto problem = problemFromJson(created.value());
    ASSERT_TRUE(problem) << problem.message();
    OptimizationProblem prob = problem.value();
    prob.algorithm.maxEvaluations = 32;
    prob.algorithm.populationSize = 8;
    prob.algorithm.seed = 5;
    auto ev = adapterFor(prob.adapterConfig);
    ASSERT_TRUE(ev);
    ASSERT_TRUE(prob.validateAgainst(ev->capabilities())) << prob.validateAgainst(ev->capabilities()).message();
    auto run = runOptimization(prob, ev);
    ASSERT_TRUE(run) << run.message();
    std::vector<const Candidate*> front;
    for (size_t i : run.value().pareto)
        front.push_back(&run.value().candidates[i]);
    std::sort(front.begin(), front.end(), [](const Candidate* a, const Candidate* b) {
        return a->evaluation.quantities.at("power.radiated") < b->evaluation.quantities.at("power.radiated");
    });
    std::printf("Pareto front of %zu (of %zu candidates):\n", front.size(), run.value().candidates.size());
    for (const Candidate* c : front)
        std::printf("  A = %.3f, %.3f Pa: power %.4e W, stiffness %.4e N/m, holding %.2f\n", c->point.values.at("array/0/amplitude"),
                    c->point.values.at("array/1/amplitude"), c->evaluation.quantities.at("power.radiated"),
                    c->evaluation.quantities.at("trap.stiffness"), c->evaluation.quantities.at("trap.holdingRatio"));
    ASSERT_GE(front.size(), 3u);
    for (size_t i = 0; i < front.size(); ++i) {
        EXPECT_TRUE(front[i]->feasible);
        if (i > 0)  // more power only for a stiffer weakest trap
            EXPECT_GT(front[i]->evaluation.quantities.at("trap.stiffness"), front[i - 1]->evaluation.quantities.at("trap.stiffness"));
    }
    // The front's ends checked by the particle assembly (the problem's validation model): both beads assembled.
    for (const Candidate* c : {front.front(), front.back()}) {
        Bindings b;
        for (const auto& [id, value] : c->point.values)
            b[id] = value;
        const Evaluation a = ev->evaluate(b, kTrappingAssemblyModel);
        ASSERT_TRUE(a.ok()) << a.message;
        std::printf("  assembly at %.3f Pa: placed %.0f, error %.4f mm, time %.1f ms, energy %.4e J, collisions %.0f\n",
                    b.at("array/0/amplitude"), a.quantities.at("assembly.placed"), a.quantities.at("assembly.positionError") * 1e3,
                    a.quantities.at("assembly.time") * 1e3, a.quantities.at("assembly.energy"), a.quantities.at("assembly.collisions"));
        EXPECT_EQ(a.quantities.at("assembly.placed"), 2.0);
        EXPECT_LT(a.quantities.at("assembly.positionError"), 0.5e-3);
    }
    // A run on the assembly itself: the assembly time against the control energy, the particles placed within the
    // tolerance. A stronger drive carries the bead faster and costs more energy.
    json one = trappingTemplateConfiguration();
    one["targets"] = {{0.0, 0.0, 0.0}};
    one["start"] = {{0.004, 0.001, -0.002}};
    one["program"] = {{"captureTime", 0.02}, {"moveTime", 0.05}, {"holdTime", 0.05}};
    auto ea = adapterFor(one);
    ASSERT_TRUE(ea);
    OptimizationProblem assembly;
    assembly.id = "assembly";
    assembly.adapterId = kTrappingAdapterId;
    assembly.adapterConfig = one;
    assembly.modelId = kTrappingAssemblyModel;
    for (const DesignVariable& v : ea->capabilities().variables) {
        DesignVariable x = v;
        x.lower = 0.25 * v.upper;
        assembly.space.variables.push_back(x);
    }
    Objective time;
    time.id = "time";
    time.quantity = "assembly.time";
    time.scale = 0.01;
    Objective energy;
    energy.id = "energy";
    energy.quantity = "assembly.energy";
    energy.scale = 0.1;
    assembly.objectives = {time, energy};
    DesignConstraint placed;
    placed.id = "placed";
    placed.quantity = "assembly.positionError";
    placed.relation = Relation::AtMost;
    placed.limit = 0.5e-3;
    assembly.constraints = {placed};
    assembly.algorithm.algorithm = "nsga2";
    assembly.algorithm.maxEvaluations = 16;
    assembly.algorithm.populationSize = 8;
    assembly.algorithm.seed = 3;
    ASSERT_TRUE(assembly.validateAgainst(ea->capabilities())) << assembly.validateAgainst(ea->capabilities()).message();
    auto arun = runOptimization(assembly, ea);
    ASSERT_TRUE(arun) << arun.message();
    std::vector<const Candidate*> afront;
    for (size_t i : arun.value().pareto)
        afront.push_back(&arun.value().candidates[i]);
    std::sort(afront.begin(), afront.end(), [](const Candidate* a, const Candidate* b) {
        return a->evaluation.quantities.at("assembly.energy") < b->evaluation.quantities.at("assembly.energy");
    });
    std::printf("assembly front of %zu (of %zu candidates):\n", afront.size(), arun.value().candidates.size());
    for (const Candidate* c : afront)
        std::printf("  A = %.3f, %.3f Pa: time %.2f ms, energy %.4e J, error %.4f mm, collisions %.0f, stiffness %.4e N/m\n",
                    c->point.values.at("array/0/amplitude"), c->point.values.at("array/1/amplitude"),
                    c->evaluation.quantities.at("assembly.time") * 1e3, c->evaluation.quantities.at("assembly.energy"),
                    c->evaluation.quantities.at("assembly.positionError") * 1e3, c->evaluation.quantities.at("assembly.collisions"),
                    c->evaluation.quantities.at("assembly.stiffness"));
    ASSERT_GE(afront.size(), 2u);
    for (size_t i = 0; i < afront.size(); ++i) {
        EXPECT_TRUE(afront[i]->feasible);
        if (i > 0)  // more energy only for a faster assembly
            EXPECT_LT(afront[i]->evaluation.quantities.at("assembly.time"), afront[i - 1]->evaluation.quantities.at("assembly.time"));
    }
}

TEST(TrappingOptimization, InfeasibleTargetsAreReportedWithTheirBindingLimit)
{
    const double wavelength = airCarrier().medium.soundSpeed / 40e3;
    // Two targets closer than half a wavelength.
    json close = trappingTemplateConfiguration();
    close["targets"] = {{-0.001, 0.0, 0.0}, {0.001, 0.0, 0.0}};
    auto pc = TrappingDesignProblem::fromConfiguration(close);
    ASSERT_TRUE(pc) << pc.message();
    const TrappingFeasibility fc = trappingFeasibility(pc.value());
    const BindingLimit* resolution = limitOf(fc, "resolution");
    ASSERT_NE(resolution, nullptr);
    std::printf("%s\n", resolution->statement.c_str());
    EXPECT_FALSE(fc.feasible);
    EXPECT_NEAR(resolution->value, 0.002, 1e-12);
    EXPECT_NEAR(resolution->bound, 0.5 * wavelength, 1e-12);
    EXPECT_EQ(resolution->targets, (std::vector<int>{0, 1}));
    // No candidate of infeasible targets is feasible: a run finds none.
    auto ev = adapterFor(close);
    ASSERT_TRUE(ev);
    const Evaluation e = ev->evaluate(both(1.5), kTrappingGorkovModel);
    ASSERT_TRUE(e.ok()) << e.message;
    EXPECT_EQ(e.quantities.at("targets.feasible"), 0.0);
    OptimizationProblem prob;
    prob.id = "close";
    prob.adapterId = kTrappingAdapterId;
    prob.adapterConfig = close;
    prob.modelId = kTrappingGorkovModel;
    prob.space.variables = ev->capabilities().variables;
    Objective power;
    power.id = "power";
    power.quantity = "power.radiated";
    power.scale = 0.01;
    prob.objectives = {power};
    prob.algorithm.algorithm = "sweep";
    prob.algorithm.pointsPerVariable = 2;
    auto run = runOptimization(prob, ev);
    ASSERT_TRUE(run) << run.message();
    EXPECT_FALSE(run.value().best.has_value());
    for (const Candidate& c : run.value().candidates)
        EXPECT_FALSE(c.feasible);
    // A silica bead of 1 mm in air is heavier than a trap of the levitator holds at 1.5 Pa; at 3 Pa it is held.
    json heavy = trappingTemplateConfiguration();
    heavy["particle"] = {{"material", "silica"}, {"radius", 0.5e-3}};
    heavy["targets"] = {{0.0, 0.0, 0.0}};
    heavy["arrays"]["maxAmplitude"] = 1.5;
    auto ph = TrappingDesignProblem::fromConfiguration(heavy);
    ASSERT_TRUE(ph) << ph.message();
    const TrappingFeasibility fh = trappingFeasibility(ph.value());
    const BindingLimit* force = limitOf(fh, "trap force");
    ASSERT_NE(force, nullptr);
    std::printf("%s\n", force->statement.c_str());
    const double weight = (silicaParticle(0.5e-3).mass() - airCarrier().medium.density * silicaParticle(0.5e-3).volume()) * 9.81;
    EXPECT_NEAR(force->value, weight, 1e-12 * weight);
    EXPECT_LT(force->bound, force->value);
    heavy["arrays"]["maxAmplitude"] = 3.0;
    const TrappingFeasibility fh3 = trappingFeasibility(TrappingDesignProblem::fromConfiguration(heavy).value());
    EXPECT_TRUE(fh3.feasible) << (fh3.limits.empty() ? "" : fh3.limits.front().statement);
    // A target in front of an array by less than half a wavelength.
    json edge = trappingTemplateConfiguration();
    edge["targets"] = {{0.0, 0.0, 0.028}};
    const TrappingFeasibility fe = trappingFeasibility(TrappingDesignProblem::fromConfiguration(edge).value());
    const BindingLimit* region = limitOf(fe, "region");
    ASSERT_NE(region, nullptr);
    std::printf("%s\n", region->statement.c_str());
    EXPECT_NEAR(region->value, 0.002, 1e-9);
    // A bead too large for Gor'kov's small-sphere force at 40 kHz (k a above 0.4).
    json large = trappingTemplateConfiguration();
    large["particle"] = {{"material", "expanded polystyrene"}, {"radius", 2e-3}};
    const TrappingFeasibility fl = trappingFeasibility(TrappingDesignProblem::fromConfiguration(large).value());
    const BindingLimit* validity = limitOf(fl, "validity");
    ASSERT_NE(validity, nullptr);
    std::printf("%s\n", validity->statement.c_str());
    // What cannot be stated is refused.
    json bad = trappingTemplateConfiguration();
    bad["medium"] = "oil";
    EXPECT_FALSE(TrappingDesignProblem::fromConfiguration(bad));
    bad = trappingTemplateConfiguration();
    bad["targets"] = json::array();
    EXPECT_FALSE(TrappingDesignProblem::fromConfiguration(bad));
    bad = trappingTemplateConfiguration();
    bad["arrays"]["maxAmplitude"] = 1.0;  // below the nominal 1.5 Pa
    EXPECT_FALSE(TrappingDesignProblem::fromConfiguration(bad));
    bad = trappingTemplateConfiguration();
    bad["frequencyRange"] = {41e3, 42e3};  // without the nominal frequency
    EXPECT_FALSE(TrappingDesignProblem::fromConfiguration(bad));
}
