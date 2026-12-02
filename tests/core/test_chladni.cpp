// Chladni patterns: grains organized by a computed plate vibration (REQ-CHAT-20261129-004
// stage 2, RES-VMF; ADR-000293). The transport model is checked first on analytical
// amplitude fields against its own closed forms (the ballistic hop, the diffusivity, the
// stationary density of Ito diffusion, the absorbing quiet band), then on computed plate
// responses (grains on the computed nodal lines, the energy balance and the one-way
// coupling error, outline dependence, reorganization when the mode changes).

#include "coupling/ChladniPlate.h"
#include "mechanics/Analyses.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;

namespace {

const double kPi = std::numbers::pi;

GrainModel grainModel(double frequencyHz, double e = 1.0, bool rim = true)
{
    GrainModel m;
    m.frequencyHz = frequencyHz;
    m.horizontalRatio = e;
    m.rim = rim;
    return m;
}

// The amplitude giving a peak acceleration ratio gamma at a frequency.
double amplitudeFor(double gamma, double frequencyHz)
{
    const double omega = 2 * kPi * frequencyHz;
    return gamma * 9.80665 / (omega * omega);
}

GrainPopulation uniformGrains(int count, double halfX, double halfY, GrainRandom& random)
{
    GrainPopulation g;
    for (int i = 0; i < count; ++i)
        g.position.emplace_back((2 * random.uniform() - 1) * halfX, (2 * random.uniform() - 1) * halfY);
    g.clock.assign(g.position.size(), 0.0);
    g.state.assign(g.position.size(), GrainState::Hopping);
    return g;
}

mechanics::ElasticMaterial steel()
{
    mechanics::ElasticMaterial m;
    m.name = "steel (Chladni tests)";
    m.density = 7800.0;
    m.youngsModulus = 200e9;
    m.poissonsRatio = 0.3;
    return m;
}

// A simply supported 0.3 m x 0.2 m rectangle: its modes in order are (1,1), (2,1) (nodal line
// x = 0), (1,2) (nodal line y = 0), (3,1); the frequencies are taken from the plate model itself.
ChladniSpec rectangleSpec()
{
    ChladniSpec s;
    s.plate.outline = mechanics::rectangleOutline(0.3, 0.2);
    s.plate.material = steel();
    s.plate.edge = mechanics::EdgeCondition::SimplySupported;
    s.plate.divisions = 10;
    s.grains = grainModel(0.0, 1.0, true);
    s.targetPeakAcceleration = 60.0;
    s.grainCount = 3000;
    s.duration = 20.0;
    s.frames = 20;
    return s;
}

std::vector<double> modeFrequencies(const mechanics::PlateSpec& spec, int count)
{
    auto plate = mechanics::buildPlate(spec);
    EXPECT_TRUE(plate) << plate.message();
    const auto system = mechanics::assemble(plate.value().model);
    auto modal = mechanics::solveModal(plate.value().model, system, count);
    EXPECT_TRUE(modal) << modal.message();
    std::vector<double> f;
    for (const auto& m : modal.value().modes)
        f.push_back(m.frequencyHz);
    return f;
}

}  // namespace

TEST(ChladniGrains, NothingMovesWhereThePlateStaysBelowOneG)
{
    GrainRandom random(7);
    GrainPopulation grains = uniformGrains(500, 0.1, 0.1, random);
    const std::vector<Eigen::Vector2d> before = grains.position;
    const GrainModel model = grainModel(200.0);
    const double a = amplitudeFor(0.8, 200.0);
    const GrainStep step = advanceGrains(grains, 10.0, model, [a](const Eigen::Vector2d&) { return a; },
                                         [](const Eigen::Vector2d& p) { return p.cwiseAbs().maxCoeff() <= 0.1; }, random);
    EXPECT_EQ(step.hops, 0);
    EXPECT_EQ(step.energy, 0.0);
    for (size_t i = 0; i < grains.position.size(); ++i) {
        EXPECT_EQ(grains.position[i], before[i]);
        EXPECT_EQ(grains.state[i], GrainState::AtRest);
    }
}

TEST(ChladniGrains, HopsFollowTheBallisticFormulaeAndDiffuseWithLSquaredOverFourTau)
{
    const double f = 150.0, omega = 2 * kPi * f, g = 9.80665;
    const GrainModel model = grainModel(f, 0.7);
    for (const double gamma : {2.0, 5.0}) {
        const Hop h = hopAt(amplitudeFor(gamma, f), model);
        const double v = g / omega * std::sqrt(gamma * gamma - 1.0);  // omega a sqrt(1 - 1/gamma^2), a = gamma g / omega^2
        EXPECT_NEAR(h.takeOffSpeed, v, 1e-12 * v);
        EXPECT_NEAR(h.flightTime, 2 * v / g, 1e-12);
        EXPECT_NEAR(h.duration, std::max(2 * v / g, 1 / f), 1e-12);
        EXPECT_NEAR(h.length, 2 * 0.7 * v * v / g, 1e-15);
        EXPECT_NEAR(h.energy, 0.5 * model.grainMass() * v * v * (1 + 0.49), 1e-12 * h.energy);
    }
    EXPECT_EQ(hopAt(amplitudeFor(0.999, f), model).duration, 0.0);
    // Free diffusion from the origin in an unbounded uniform field: <r^2> = 4 D t, D = l^2 / (4 tau).
    const double a = amplitudeFor(5.0, f);
    const Hop h = hopAt(a, model);
    GrainRandom random(11);
    GrainPopulation grains;
    grains.position.assign(6000, Eigen::Vector2d::Zero());
    grains.clock.assign(6000, 0.0);
    grains.state.assign(6000, GrainState::Hopping);
    const double t = 400 * h.duration;
    advanceGrains(grains, t, model, [a](const Eigen::Vector2d&) { return a; }, [](const Eigen::Vector2d&) { return true; }, random);
    double msd = 0.0, time = 0.0;
    for (size_t i = 0; i < grains.position.size(); ++i) {
        msd += grains.position[i].squaredNorm();
        time += grains.clock[i];
    }
    msd /= grains.position.size();
    time /= grains.position.size();  // the grains' own clocks end within one hop after t
    EXPECT_NEAR(msd / (4 * time), h.length * h.length / (4 * h.duration), 0.04 * h.length * h.length / (4 * h.duration));
}

TEST(ChladniGrains, TheStationaryDensityIsInverselyProportionalToTheDiffusivity)
{
    // Gamma = 6 for x < -0.01, 9 for x > 0.01, linear between, in a rimmed box: Ito diffusion
    // dn/dt = d2(D n)/dx2 has D n constant at rest, so n_low / n_high = D_high / D_low.
    const double f = 100.0;
    const GrainModel model = grainModel(f, 1.0, true);
    const auto gammaAt = [](double x) { return x < -0.01 ? 6.0 : x > 0.01 ? 9.0 : 7.5 + 150.0 * x; };
    const auto amplitude = [&](const Eigen::Vector2d& p) { return amplitudeFor(gammaAt(p.x()), f); };
    const auto inside = [](const Eigen::Vector2d& p) { return std::abs(p.x()) <= 0.04 && std::abs(p.y()) <= 0.004; };
    GrainRandom random(3);
    GrainPopulation grains = uniformGrains(4000, 0.04, 0.004, random);
    advanceGrains(grains, 300.0, model, amplitude, inside, random);
    double low = 0, high = 0;
    for (int k = 1; k <= 20; ++k) {
        advanceGrains(grains, 300.0 + 5.0 * k, model, amplitude, inside, random);
        for (const Eigen::Vector2d& p : grains.position) {
            low += p.x() > -0.035 && p.x() < -0.015;
            high += p.x() > 0.015 && p.x() < 0.035;
        }
    }
    const auto diffusivity = [&](double gamma) {
        const Hop h = hopAt(amplitudeFor(gamma, f), model);
        return h.length * h.length / (4 * h.duration);
    };
    const double expected = diffusivity(9.0) / diffusivity(6.0);
    EXPECT_GT(expected, 3.0);
    EXPECT_NEAR(low / high, expected, 0.15 * expected);
}

TEST(ChladniGrains, GrainsCollectProgressivelyInTheQuietBandOfAnAnalyticalMode)
{
    // The simply supported square's (1, 2) mode: nodal line y = 0 and the edges.
    const double f = 200.0, half = 0.1, w0 = amplitudeFor(60.0, f), band = 0.1 * w0;
    const auto w = [&](const Eigen::Vector2d& p) {
        return w0 * std::abs(std::sin(kPi * (p.x() + half) / (2 * half)) * std::sin(2 * kPi * (p.y() + half) / (2 * half)));
    };
    const auto inside = [&](const Eigen::Vector2d& p) { return p.cwiseAbs().maxCoeff() <= half; };
    const GrainModel model = grainModel(f, 1.0, true);
    GrainRandom random(5);
    GrainPopulation grains = uniformGrains(3000, half, half, random);
    const auto collected = [&]() {
        int n = 0;
        for (const Eigen::Vector2d& p : grains.position)
            n += w(p) <= band;
        return static_cast<double>(n) / grains.position.size();
    };
    const double start = collected();
    advanceGrains(grains, 1.0, model, w, inside, random);
    const double early = collected();
    advanceGrains(grains, 20.0, model, w, inside, random);
    const double late = collected();
    // The nodal band's share of the area, from the field itself.
    int bandArea = 0;
    for (int i = 0; i < 400; ++i)
        for (int j = 0; j < 400; ++j)
            bandArea += w(Eigen::Vector2d(-half + (i + 0.5) * half / 200, -half + (j + 0.5) * half / 200)) <= band;
    const double areaFraction = bandArea / 160000.0;
    EXPECT_NEAR(start, areaFraction, 0.03);  // a uniform start
    EXPECT_LT(early, 0.6);                   // the pattern emerges, it does not appear
    EXPECT_GT(late, 0.9);
    EXPECT_GT(late / areaFraction, 4.0);
    // Away from the edges, the collected grains are on the nodal line y = 0.
    double sum = 0;
    int count = 0;
    for (const Eigen::Vector2d& p : grains.position)
        if (w(p) <= band && half - p.cwiseAbs().maxCoeff() > 0.01) {
            sum += std::abs(p.y());
            ++count;
        }
    ASSERT_GT(count, 1000);
    EXPECT_LT(sum / count, 0.004);
}

TEST(ChladniGrains, TheSameSeedGivesTheSameGrainsAndFreeEdgesLoseThem)
{
    const double f = 200.0, a = amplitudeFor(4.0, f);
    const auto amplitude = [a](const Eigen::Vector2d&) { return a; };
    const auto inside = [](const Eigen::Vector2d& p) { return p.cwiseAbs().maxCoeff() <= 0.02; };
    const auto run = [&](std::uint64_t seed, bool rim, int& lost) {
        GrainRandom random(seed);
        GrainPopulation g = uniformGrains(400, 0.02, 0.02, random);
        lost = advanceGrains(g, 5.0, grainModel(f, 1.0, rim), amplitude, inside, random).lost;
        return g;
    };
    int lostA = 0, lostB = 0, lostC = 0, lostRim = 0;
    const GrainPopulation a1 = run(9, false, lostA), a2 = run(9, false, lostB), b = run(10, false, lostC), rim = run(9, true, lostRim);
    EXPECT_EQ(a1.position, a2.position);
    EXPECT_EQ(lostA, lostB);
    EXPECT_NE(a1.position, b.position);
    EXPECT_GT(lostA, 0);
    int countedLost = 0;
    for (const GrainState s : a1.state)
        countedLost += s == GrainState::Lost;
    EXPECT_EQ(countedLost, lostA);
    EXPECT_EQ(lostRim, 0);
    for (const Eigen::Vector2d& p : rim.position)
        EXPECT_TRUE(inside(p));
}

TEST(ChladniPlate, GrainsCollectOnTheComputedNodalLine)
{
    ChladniSpec spec = rectangleSpec();
    const std::vector<double> f = modeFrequencies(spec.plate, 3);
    spec.frequencyHz = f[1];                                // (2, 1): nodal line x = 0
    spec.drivePoint = Eigen::Vector2d(0.075, 0.03);
    auto run = runChladni(spec);
    ASSERT_TRUE(run) << run.message();
    const ChladniResult& r = run.value();
    EXPECT_NEAR(r.gammaMax, 60.0, 1e-9);
    // The computed deflection is the (2, 1) mode's shape (correlation with the Navier mode).
    double sxy = 0, sxx = 0, syy = 0;
    for (int j = 0; j < r.grid.ny; ++j)
        for (int i = 0; i < r.grid.nx; ++i) {
            const size_t k = static_cast<size_t>(j * r.grid.nx + i);
            if (!r.grid.inside[k])
                continue;
            const Eigen::Vector2d p = r.grid.lower + r.grid.spacing * Eigen::Vector2d(i, j);
            const double exact = std::abs(std::sin(2 * kPi * (p.x() + 0.15) / 0.3) * std::sin(kPi * (p.y() + 0.1) / 0.2));
            const double computed = std::abs(r.grid.w[k]);
            sxy += exact * computed;
            sxx += exact * exact;
            syy += computed * computed;
        }
    EXPECT_GT(sxy / std::sqrt(sxx * syy), 0.995);
    // The pattern emerges and ends on the nodal line.
    EXPECT_NEAR(r.frames.front().collected, r.bandAreaFraction, 0.03);  // a uniform start
    EXPECT_LT(r.frames[1].collected, 0.7);
    EXPECT_GT(r.frames.back().collected, 0.85);
    EXPECT_GT(r.frames.back().collected / r.bandAreaFraction, 3.0);
    const double band = 0.1 * r.gammaMax * 9.80665 / std::pow(2 * kPi * spec.frequencyHz, 2);
    double sum = 0;
    int count = 0;
    for (size_t i = 0; i < r.finalPositions.size(); ++i) {
        const Eigen::Vector2d& p = r.finalPositions[i];
        if (std::abs(r.grid.at(p)) <= band && std::abs(p.x()) < 0.13 && std::abs(p.y()) < 0.08) {
            sum += std::abs(p.x());
            ++count;
        }
    }
    ASSERT_GT(count, 300);  // the simply supported edges are nodal too and hold the rest
    EXPECT_LT(sum / count, 0.006);
    RecordProperty("collected", std::to_string(r.frames.back().collected));
    RecordProperty("bandArea", std::to_string(r.bandAreaFraction));
    RecordProperty("meanDistance", std::to_string(sum / count));
    RecordProperty("couplingError", std::to_string(r.couplingError));
    EXPECT_EQ(r.lost, 0);  // a rim
}

TEST(ChladniPlate, TheEnergyBalanceClosesAndTheOneWayCouplingErrorIsReported)
{
    ChladniSpec spec = rectangleSpec();
    spec.frequencyHz = modeFrequencies(spec.plate, 2)[1];
    spec.drivePoint = Eigen::Vector2d(0.075, 0.03);
    spec.duration = 10.0;
    spec.frames = 5;
    auto light = runChladni(spec);
    ASSERT_TRUE(light) << light.message();
    const ChladniResult& r = light.value();
    EXPECT_GT(r.power.input, 0.0);
    EXPECT_NEAR(r.power.dissipated, r.power.input, 1e-8 * r.power.input);
    EXPECT_GT(r.grainPowerMax, 0.0);
    EXPECT_NEAR(r.couplingError, r.grainPowerMax / r.power.input, 1e-12);
    EXPECT_TRUE(r.withinValidity);
    EXPECT_TRUE(r.audit.balanced);
    EXPECT_NEAR(r.audit.systemResidual, r.power.input - r.power.dissipated - r.grainPowerMax, 1e-12 * r.power.input);
    // Heavy grains (2 mm) take more than the bound: the result says so and the ledger does not close.
    spec.grains.grainDiameter = 2e-3;
    auto heavy = runChladni(spec);
    ASSERT_TRUE(heavy) << heavy.message();
    EXPECT_GT(heavy.value().couplingError, spec.couplingBound);
    EXPECT_FALSE(heavy.value().withinValidity);
    EXPECT_FALSE(heavy.value().audit.balanced);
    EXPECT_FALSE(heavy.value().validity.empty());
}

TEST(ChladniPlate, TheSameFrequencyGivesDifferentPatternsOnDifferentOutlines)
{
    // A centre-clamped free disc and a centre-clamped free square of the same area, the same
    // frequency and peak acceleration: the quiet regions differ.
    ChladniSpec disc;
    disc.plate.outline = mechanics::discOutline(0.15);
    disc.plate.material = steel();
    disc.plate.supports = {{Eigen::Vector2d::Zero(), true, "centre clamp"}};
    disc.plate.divisions = 12;
    disc.frequencyHz = 700.0;
    disc.drivePoint = Eigen::Vector2d(0.14, 0.0);
    disc.targetPeakAcceleration = 60.0;
    disc.grainCount = 0;
    disc.frames = 1;
    disc.duration = 1.0;
    ChladniSpec square = disc;
    const double side = std::sqrt(kPi) * 0.15;
    square.plate.outline = mechanics::rectangleOutline(side, side);
    square.drivePoint = Eigen::Vector2d(0.49 * side, 0.0);
    auto a = runChladni(disc);
    auto b = runChladni(square);
    ASSERT_TRUE(a) << a.message();
    ASSERT_TRUE(b) << b.message();
    const double omega = 2 * kPi * 700.0, g = 9.80665;
    int both = 0, either = 0;
    for (int i = 0; i < 200; ++i)
        for (int j = 0; j < 200; ++j) {
            const Eigen::Vector2d p(-0.1 + 0.2 * (i + 0.5) / 200, -0.1 + 0.2 * (j + 0.5) / 200);
            if (p.norm() > 0.1)
                continue;
            const bool qa = omega * omega * std::abs(a.value().grid.at(p)) / g <= 1.0;
            const bool qb = omega * omega * std::abs(b.value().grid.at(p)) / g <= 1.0;
            both += qa && qb;
            either += qa || qb;
        }
    ASSERT_GT(either, 0);
    EXPECT_LT(static_cast<double>(both) / either, 0.5);
}

TEST(ChladniPlate, AChangeOfModeReorganizesTheGrains)
{
    ChladniSpec spec = rectangleSpec();
    const std::vector<double> f = modeFrequencies(spec.plate, 4);
    spec.frequencyHz = f[1];  // (2, 1): nodal line x = 0
    spec.drivePoint = Eigen::Vector2d(0.075, 0.05);
    auto first = runChladni(spec);
    ASSERT_TRUE(first) << first.message();
    // (1, 2) of the 0.3 x 0.2 rectangle (nodal line y = 0) is the third mode: (1/a)^2 + (2/b)^2 lies
    // between (2, 1) and (3, 1).
    ChladniSpec next = spec;
    next.frequencyHz = f[2];
    next.drivePoint = Eigen::Vector2d(0.03, 0.05);
    auto second = runChladni(next, &first.value().finalPositions);
    ASSERT_TRUE(second) << second.message();
    const auto meanDistance = [](const ChladniResult& r, int axis) {
        const double band = 0.1 * r.gammaMax * 9.80665 / std::pow(2 * kPi * r.frequencyHz, 2);
        double sum = 0;
        int count = 0;
        for (size_t i = 0; i < r.finalPositions.size(); ++i) {
            const Eigen::Vector2d& p = r.finalPositions[i];
            if (std::abs(r.grid.at(p)) <= band && std::abs(p.x()) < 0.13 && std::abs(p.y()) < 0.08) {
                sum += std::abs(p(axis));
                ++count;
            }
        }
        return count > 0 ? sum / count : 1.0;
    };
    EXPECT_LT(meanDistance(first.value(), 0), 0.006);   // on x = 0
    EXPECT_GT(meanDistance(first.value(), 1), 0.02);
    EXPECT_LT(meanDistance(second.value(), 1), 0.006);  // moved to y = 0
    EXPECT_GT(meanDistance(second.value(), 0), 0.02);
    EXPECT_GT(second.value().frames.back().collected, 0.8);
}

TEST(ChladniPlate, TheGrainsAreAParticleDatasetThatSaysWhatTheyAre)
{
    ChladniSpec spec = rectangleSpec();
    spec.frequencyHz = modeFrequencies(spec.plate, 2)[1];
    spec.drivePoint = Eigen::Vector2d(0.075, 0.03);
    spec.grainCount = 300;
    spec.duration = 4.0;
    spec.frames = 4;
    auto run = runChladni(spec);
    ASSERT_TRUE(run) << run.message();
    auto shared = std::make_shared<const ChladniResult>(std::move(run.value()));
    auto dataset = chladniGrains(shared);
    ASSERT_TRUE(dataset) << dataset.message();
    const visualization::ParticleDataset& d = dataset.value();
    EXPECT_TRUE(d.simulated);
    EXPECT_EQ(d.representation, "grain");
    EXPECT_EQ(d.frames.size(), 5u);
    EXPECT_EQ(d.frames.back().count, 300u);
    ASSERT_NE(d.attribute("grain_state"), nullptr);
    ASSERT_NE(d.attribute("peak_acceleration_ratio"), nullptr);
    EXPECT_NE(d.metadata.assumptions.front().find("Level 2"), std::string::npos);
    // Positions lie on the plate's upper surface.
    EXPECT_NEAR(d.position(2, 17).z(), 0.5 * spec.plate.thickness, 1e-12);
}

TEST(ChladniPlate, WhatCannotBeComputedIsRefused)
{
    ChladniSpec spec = rectangleSpec();
    spec.frequencyHz = 100.0;
    spec.drivePoint = Eigen::Vector2d(0.5, 0.0);
    EXPECT_FALSE(runChladni(spec));  // off the plate
    spec.drivePoint = Eigen::Vector2d(0.0, 0.0);
    spec.frequencyHz = 0.0;
    EXPECT_FALSE(runChladni(spec));
    spec.frequencyHz = 100.0;
    spec.plate.supports = {{Eigen::Vector2d::Zero(), false, "pin"}};
    EXPECT_FALSE(runChladni(spec));  // driven at its own support
}
