// Demonstration N, the Resonant Pendulum (REQ-CHAT-20261128-053, RES-ADS-033, RES-ADS-034):
// the apparatus' model from its geometry and the project's materials, the modes against their
// closed forms, the in-phase mode against the exact (elliptic-integral) pendulum period, the
// energies recomputed independently from the states, the transfer against the beat period, the
// damped ledger against quadratures of the dampers' and the drag's power, the resonance peaks
// against the modes and the steady power balance, the interpolation between samples, the
// example project and the report, and the demonstration's step action (RES-ADS-036).
#include "coupling/ResonantPendulum.h"
#include "demo/Demo.h"
#include "demo/RunState.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>

using namespace resonant;
using namespace resonant::coupling;

namespace {

constexpr double kPi = 3.14159265358979323846;

const ResonantPendulumResult& computed()
{
    static const ResonantPendulumResult result = [] {
        auto r = computeResonantPendulum(PendulumApparatus{}, createExampleMaterialLibrary());
        EXPECT_TRUE(r.ok()) << r.message();
        return r.ok() ? r.take() : ResonantPendulumResult{};
    }();
    return result;
}

double property(const MaterialLibrary& lib, const char* id, PhysicsDomain domain, const char* key)
{
    return lib.find(Id(id))->property(domain, key)->value;
}

// The complete elliptic integral of the first kind K(m), m = k^2, by the arithmetic-geometric mean.
double ellipticK(double m)
{
    double a = 1.0, b = std::sqrt(1.0 - m);
    for (int i = 0; i < 40 && std::abs(a - b) > 1e-16 * a; ++i) {
        const double next = 0.5 * (a + b);
        b = std::sqrt(a * b);
        a = next;
    }
    return kPi / (2.0 * a);
}

// The mean period between upward zero crossings of a sampled signal (linear interpolation).
double crossingPeriod(const std::vector<double>& t, const std::vector<double>& x)
{
    std::vector<double> up;
    for (size_t i = 1; i < x.size(); ++i)
        if (x[i - 1] < 0.0 && x[i] >= 0.0)
            up.push_back(t[i - 1] + (t[i] - t[i - 1]) * (-x[i - 1]) / (x[i] - x[i - 1]));
    return up.size() < 2 ? 0.0 : (up.back() - up.front()) / static_cast<double>(up.size() - 1);
}

}  // namespace

TEST(ResonantPendulum, TheModelFollowsFromTheGeometryAndTheMaterials)
{
    const MaterialLibrary lib = createExampleMaterialLibrary();
    const PendulumApparatus a;
    auto m = pendulumModel(a, lib);
    ASSERT_TRUE(m) << m.message();
    const double rho = property(lib, "mat-steel", PhysicsDomain::Mechanical, "density");
    const double E = property(lib, "mat-steel", PhysicsDomain::Mechanical, "youngsModulus");
    const double nu = property(lib, "mat-steel", PhysicsDomain::Mechanical, "poissonsRatio");
    const double air = property(lib, "mat-air", PhysicsDomain::Acoustic, "density");
    EXPECT_NEAR(m.value().mass, rho * 4.0 / 3.0 * kPi * std::pow(a.bobRadius, 3), 1e-12);
    EXPECT_NEAR(m.value().inertia, m.value().mass * a.length * a.length, 1e-12);
    EXPECT_NEAR(m.value().coupling, E / (2.0 * (1.0 + nu)) * kPi * std::pow(a.rodDiameter, 4) / 32.0 / a.spacing, 1e-12);
    EXPECT_NEAR(m.value().drag, 0.5 * air * a.dragCoefficient * kPi * a.bobRadius * a.bobRadius * std::pow(a.length, 3), 1e-15);
    EXPECT_EQ(m.value().sources.size(), 8u);
    // The network: two angles, the rod between them, losses only when asked for.
    const auto lossless = pendulumNetwork(m.value(), a.length, a.gravity, false);
    const auto lossy = pendulumNetwork(m.value(), a.length, a.gravity, true);
    EXPECT_TRUE(lossless.validate());
    EXPECT_TRUE(lossy.validate());
    EXPECT_EQ(lossless.linear.springs.size(), 1u);
    EXPECT_EQ(lossless.linear.springs[0].i, 0);
    EXPECT_EQ(lossless.linear.springs[0].j, 1);
    EXPECT_TRUE(lossless.linear.dampers.empty());
    EXPECT_EQ(lossy.elements.size(), 4u);
    // Refusals: touching bobs, an angle past the horizontal, an unknown field, an unknown material.
    PendulumApparatus touching;
    touching.spacing = 0.04;
    EXPECT_FALSE(touching.validate());
    PendulumApparatus over;
    over.releaseAngle = 2.0;
    EXPECT_FALSE(over.validate());
    EXPECT_FALSE(pendulumApparatusFromJson({{"lenght", 0.5}}));
    PendulumApparatus unknown;
    unknown.rodMaterial = "mat-unobtainium";
    EXPECT_FALSE(pendulumModel(unknown, lib));
    // A round trip keeps every field.
    auto back = pendulumApparatusFromJson(toJson(a));
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(toJson(back.value()), toJson(a));
}

TEST(ResonantPendulum, ModesMatchTheClosedForms)
{
    const ResonantPendulumResult& r = computed();
    const PendulumModel& m = r.model;
    const double g = r.apparatus.gravity, L = r.apparatus.length;
    EXPECT_NEAR(r.inPhaseHz, std::sqrt(g / L) / (2.0 * kPi), 1e-9);
    EXPECT_NEAR(r.antiPhaseHz, std::sqrt(g / L + 2.0 * m.coupling / (m.mass * L * L)) / (2.0 * kPi), 1e-9);
    EXPECT_EQ(r.modes[0].symmetry, "symmetric");
    EXPECT_EQ(r.modes[1].symmetry, "antisymmetric");
    EXPECT_NEAR(r.beatPeriod, 1.0 / (r.antiPhaseHz - r.inPhaseHz), 1e-12);
}

TEST(ResonantPendulum, EachModeOnItsOwnKeepsItsShapeAndTheInPhaseModeIsTheExactPendulum)
{
    const ResonantPendulumResult& r = computed();
    const PendulumRun* in = r.run("in-phase");
    const PendulumRun* anti = r.run("anti-phase");
    ASSERT_TRUE(in && anti);
    for (size_t i = 0; i < in->record.time.size(); ++i) {
        EXPECT_EQ(in->record.displacement[0][i], in->record.displacement[1][i]);
        EXPECT_NEAR(anti->record.displacement[0][i], -anti->record.displacement[1][i], 1e-12);
    }
    EXPECT_LE(*pendulumQuantity(r, "in-phase.rod.maximum"), 1e-12);
    EXPECT_GT(*pendulumQuantity(r, "anti-phase.rod.maximum"), 0.0);
    // Locked together, the rod does nothing: each pendulum is a free pendulum of amplitude theta_a, whose
    // exact period is 4 sqrt(L/g) K(sin^2(theta_a / 2)) - longer than the small-amplitude one.
    const double a = r.apparatus.releaseAngle / 2.0, g = r.apparatus.gravity, L = r.apparatus.length;
    const double exact = 4.0 * std::sqrt(L / g) * ellipticK(std::pow(std::sin(a / 2.0), 2));
    const double period = crossingPeriod(in->record.time, in->record.displacement[0]);
    EXPECT_NEAR(period / exact, 1.0, 2e-5);
    EXPECT_GT(period, 1.0 / r.inPhaseHz);
}

TEST(ResonantPendulum, TheReleaseMovesTheEnergyThroughTheRodAndTheLedgerCloses)
{
    const ResonantPendulumResult& r = computed();
    const PendulumRun* free = r.run("free");
    ASSERT_TRUE(free);
    const PendulumModel& m = r.model;
    const double g = r.apparatus.gravity, L = r.apparatus.length, theta0 = r.apparatus.releaseAngle;
    // The energy at the release: the raised bob and the twisted rod (both pendulums held).
    EXPECT_NEAR(r.initialEnergy, m.mass * g * L * (1.0 - std::cos(theta0)) + 0.5 * m.coupling * theta0 * theta0, 1e-12);
    // Every sample, recomputed from the state: each pendulum's kinetic and gravity energy, the rod's twist.
    double worst = 0.0;
    for (size_t i = 0; i < free->record.time.size(); ++i) {
        double sum = 0.0;
        for (int k = 0; k < 2; ++k) {
            const double x = free->record.displacement[size_t(k)][i], v = free->record.velocity[size_t(k)][i];
            const double own = 0.5 * m.inertia * v * v + m.mass * g * L * (1.0 - std::cos(x));
            EXPECT_NEAR(free->record.energy[size_t(k)][i], own, 1e-12);
            sum += own;
        }
        const double twist = free->record.displacement[0][i] - free->record.displacement[1][i];
        EXPECT_NEAR(free->record.couplingEnergy[i], 0.5 * m.coupling * twist * twist, 1e-12);
        sum += 0.5 * m.coupling * twist * twist;
        worst = std::max(worst, std::abs(sum - r.initialEnergy) / r.initialEnergy);
    }
    EXPECT_LT(worst, 1e-7);
    EXPECT_LT(free->record.residual, 1e-7);
    // Identical pendulums: almost all of it reaches pendulum 2, after about half a beat period.
    EXPECT_GT(r.transfer.maximumTransferFraction, 0.95);
    EXPECT_LT(r.transfer.remainingFraction, 0.02);
    EXPECT_NEAR(r.transfer.transferTime / (0.5 * r.beatPeriod), 1.0, 0.1);
    EXPECT_NEAR(r.transfer.exchangePeriod / r.beatPeriod, 1.0, 0.05);
}

TEST(ResonantPendulum, TheDampedLedgerAccountsForEveryJoule)
{
    const ResonantPendulumResult& r = computed();
    const PendulumRun* damped = r.run("damped");
    ASSERT_TRUE(damped);
    const PendulumModel& m = r.model;
    const auto& rec = damped->record;
    const double initial = *pendulumQuantity(r, "damped.initial");
    EXPECT_NEAR(initial, r.initialEnergy, 1e-12);
    double byMechanism = 0.0;
    for (const auto& [name, value] : rec.dissipatedByMechanism)
        byMechanism += value;
    EXPECT_NEAR(byMechanism, damped->dissipated, 1e-12);
    EXPECT_NEAR((damped->energy1 + damped->energy2 + damped->rodEnergy + damped->dissipated) / initial, 1.0, 1e-6);
    EXPECT_LT(rec.residual, 1e-6);
    EXPECT_LT(*pendulumQuantity(r, "damped.remaining"), 0.05 * initial);
    // Independent quadratures of the dissipated power over the stored samples: c w^2 and c2 |w|^3.
    double dampers = 0.0, drag = 0.0;
    for (size_t i = 1; i < rec.time.size(); ++i) {
        const double h = rec.time[i] - rec.time[i - 1];
        for (int k = 0; k < 2; ++k) {
            const double w0 = rec.velocity[size_t(k)][i - 1], w1 = rec.velocity[size_t(k)][i];
            dampers += 0.5 * h * m.damping * (w0 * w0 + w1 * w1);
            drag += 0.5 * h * m.drag * (std::pow(std::abs(w0), 3) + std::pow(std::abs(w1), 3));
        }
    }
    EXPECT_NEAR(*pendulumQuantity(r, "damped.dissipated.dampers") / dampers, 1.0, 1e-3);
    EXPECT_NEAR(*pendulumQuantity(r, "damped.dissipated.drag") / drag, 1.0, 1e-3);
    EXPECT_GT(drag, 0.0);
    EXPECT_GT(dampers, 10.0 * drag);  // steel spheres: the air's share is small
}

TEST(ResonantPendulum, TheDrivenPairResonatesAtItsModesAndTheSteadyPowerBalances)
{
    const ResonantPendulumResult& r = computed();
    const PendulumResonance& s = r.resonance;
    const double step = s.frequencyHz[1] - s.frequencyHz[0];
    for (bool c : s.converged)
        EXPECT_TRUE(c);
    // Each peak within two sweep steps of its mode (the light damping and the softening shift them a little).
    EXPECT_NEAR(s.peakLowHz, r.inPhaseHz, 2.0 * step);
    EXPECT_NEAR(s.peakHighHz, r.antiPhaseHz, 2.0 * step);
    // At the lower peak the pendulums move together, at the upper one against each other.
    EXPECT_LT(*pendulumQuantity(r, "resonance.low.phase-difference"), kPi / 4.0);
    EXPECT_GT(*pendulumQuantity(r, "resonance.high.phase-difference"), 3.0 * kPi / 4.0);
    // In the steady swing the drive's mean power is what the dampers and the air take.
    EXPECT_LT(*pendulumQuantity(r, "resonance.low.balance"), 1e-3);
    EXPECT_LT(*pendulumQuantity(r, "resonance.high.balance"), 1e-3);
    EXPECT_GT(s.suppliedLow, 0.0);
    // Small swings: the nonlinear sweep stays near the linearized response at the peaks.
    for (size_t i = 0; i < s.frequencyHz.size(); ++i) {
        if (s.frequencyHz[i] == s.peakLowHz || s.frequencyHz[i] == s.peakHighHz) {
            EXPECT_NEAR(s.amplitude1[i] / s.linear1[i], 1.0, 0.1);
        }
    }
    // The build-ups from rest: the ledger closes with the drive's work in it.
    for (const char* id : {"driven-in-phase", "driven-anti-phase"}) {
        const PendulumRun* run = r.run(id);
        ASSERT_TRUE(run);
        EXPECT_GT(run->supplied, 0.0);
        EXPECT_NEAR((run->energy1 + run->energy2 + run->rodEnergy + run->dissipated) / run->supplied, 1.0, 1e-6);
    }
}

TEST(ResonantPendulum, StatesBetweenSamplesFollowTheCubicThroughAnglesAndRates)
{
    const ResonantPendulumResult& r = computed();
    const PendulumRun* free = r.run("free");
    ASSERT_TRUE(free);
    const auto& t = free->record.time;
    for (size_t i : {size_t(0), size_t(17), t.size() / 2, t.size() - 1}) {
        const PendulumState s = pendulumStateAt(*free, t[i]);
        EXPECT_DOUBLE_EQ(s.angle[0], free->record.displacement[0][i]);
        EXPECT_DOUBLE_EQ(s.rate[1], free->record.velocity[1][i]);
    }
    // Half-way between samples, against a run stored ten times as densely.
    PendulumApparatus dense;
    dense.samplesPerSecond = 600;
    dense.freeDuration = 10.0;
    dense.dampedDuration = dense.drivenDuration = 5.0;  // only the free run is compared
    dense.sweepPoints = 11;
    auto fine = computeResonantPendulum(dense, createExampleMaterialLibrary());
    ASSERT_TRUE(fine) << fine.message();
    const PendulumRun* reference = fine.value().run("free");
    for (size_t i = 0; i + 1 < t.size() && t[i + 1] <= 10.0; i += 7) {
        const double mid = 0.5 * (t[i] + t[i + 1]);
        const size_t j = pendulumSampleAt(*reference, mid + 1e-9);
        ASSERT_NEAR(reference->record.time[j], mid, 1e-9);
        EXPECT_NEAR(pendulumStateAt(*free, mid).angle[0], reference->record.displacement[0][j], 2e-6);
    }
    // Clamped to the run.
    EXPECT_DOUBLE_EQ(pendulumStateAt(*free, -1.0).angle[0], r.apparatus.releaseAngle);
    EXPECT_DOUBLE_EQ(pendulumStateAt(*free, 1e9).angle[0], free->record.displacement[0].back());
}

TEST(ResonantPendulum, TheExampleHoldsTheApparatusAndTheReportCarriesEveryQuantity)
{
    auto project = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples/mechanics/i-resonant-pendulum.resonant");
    ASSERT_TRUE(project) << project.message();
    EXPECT_TRUE(project.value().warnings.empty());
    auto a = pendulumApparatusOf(*project.value().project);
    ASSERT_TRUE(a) << a.message();
    EXPECT_EQ(toJson(a.value()), toJson(PendulumApparatus{}));
    EXPECT_FALSE(pendulumApparatusOf(Project{}));
    const nlohmann::json report = pendulumReport(computed());
    EXPECT_EQ(report["format"], kResonantPendulumReportFormat);
    for (const std::string& key : pendulumQuantityKeys())
        EXPECT_TRUE(report["quantities"].contains(key)) << key;
    EXPECT_EQ(report["runs"].size(), 6u);
    EXPECT_EQ(report["sources"].size(), 8u);
    EXPECT_FALSE(pendulumQuantity(computed(), "no.such.quantity"));
    EXPECT_NE(report["provenance"].get<std::string>().find("nothing is measured"), std::string::npos);
}

TEST(ResonantPendulum, TheDemonstrationsStepActionAndCapabilityAreDeclared)
{
    const auto& actions = demo::stepActions();
    EXPECT_NE(std::find(actions.begin(), actions.end(), "pendulum"), actions.end());
    const auto& capabilities = demo::physicsCapabilities();
    EXPECT_NE(std::find(capabilities.begin(), capabilities.end(), "resonant-pendulum"), capabilities.end());
    const auto step = [](const char* op) {
        demo::DemoStep s;
        s.id = op;
        s.action = "pendulum";
        s.params = {{"op", op}};
        return s;
    };
    EXPECT_EQ(demo::primaryKind(step("prepare")), "scientific");
    EXPECT_EQ(demo::primaryKind(step("play")), "visualization");
    EXPECT_EQ(demo::primaryKind(step("show")), "visualization");
    EXPECT_EQ(demo::primaryKind(step("export")), "data");
    EXPECT_EQ(demo::stepOperations(step("play")), (std::vector<std::string>{"visualization", "wait"}));
    EXPECT_EQ(demo::stepOperations(step("show")), (std::vector<std::string>{"visualization"}));
    // A profile that declares capabilities must declare this one for a `pendulum` prepare step.
    demo::DemoProfile profile;
    profile.id = "p";
    profile.capabilities = {"adaptive.study"};
    demo::DemoSequence sequence;
    sequence.steps = {step("prepare")};
    EXPECT_FALSE(demo::checkDefinition(profile, sequence));
    profile.capabilities.push_back("resonant-pendulum");
    EXPECT_TRUE(demo::checkDefinition(profile, sequence));
}
