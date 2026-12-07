// One element, several conditions (REQ-CHAT-20261206-026, RES-WOPT-011 for several conditions,
// prompt §15 and §29.7): the same element propagated independently under each condition shows
// that condition's picture; the joint gradient is exact; two wavelengths need a deep relief;
// conflicting conditions are refused; what sharing costs is measured against lone designs; the
// physics of each kind of condition is stated before designing.
#include "optics/WaveConditions.h"
#include "optics/WaveSources.h"

#include <gtest/gtest.h>

#include <cmath>
#include <random>

using namespace resonant::optics;
using resonant::Result;
using resonant::Status;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

// A plane wave over N × N cells of 8 µm at λ, a 200 mm lens (or a Fresnel plane at z).
WaveDesignProblem lit(std::size_t n, double lambda = 633e-9, WaveDesignGeometry geometry = WaveDesignGeometry::FourierLens,
                      double distance = 0.2) {
    WaveGrid g;
    g.nx = g.ny = n;
    g.dx = g.dy = 8e-6;
    g.wavelength = lambda;
    WaveDesignProblem p;
    p.input = planeWave(g, 1.0).take();
    p.geometry = geometry;
    p.distance = distance;
    return p;
}

WaveCondition condition(const std::string& name, const WaveDesignProblem& p, const BeamShape& shape, double incidence = 0.0,
                        double scale = 1.0) {
    WaveCondition c;
    c.name = name;
    c.problem = p;
    c.problem.target = beamShapeTarget(shape, waveOutputGrid(p)).take();
    c.incidence = incidence;
    c.phaseScale = scale;
    return c;
}

BeamShape ring() {
    BeamShape s;
    s.kind = "ring";
    s.radius = 1.4e-3;
    s.thickness = 0.5e-3;
    return s;
}

BeamShape bar() {
    BeamShape s;
    s.kind = "line";
    s.length = 3.6e-3;
    s.thickness = 0.6e-3;
    s.angle = 0.0;
    return s;
}

// Two angles ±θ that move the far field by ±3N/8 cells: the pictures (a quarter of the window)
// sit apart in the element's own far field.
WaveConditionsProblem twoAngles(std::size_t n = 64) {
    const WaveDesignProblem p = lit(n);
    const double s = (3.0 * static_cast<double>(n) / 8.0) * 633e-9 / (static_cast<double>(n) * 8e-6);
    WaveConditionsProblem q;
    q.conditions = {condition("left", p, ring(), -std::asin(s)), condition("right", p, bar(), std::asin(s))};
    return q;
}

}  // namespace

TEST(WaveConditions, OneElementShowsEachConditionsPictureUnderItsAngle) {
    const WaveConditionsProblem p = twoAngles();
    ASSERT_TRUE(validateWaveConditions(p)) << validateWaveConditions(p).message();
    WaveConditionsSettings s;
    s.iterations = 150;
    auto r = designWaveConditions(p, s);
    ASSERT_TRUE(r) << r.message();
    const WaveConditionsResult& d = r.value();
    ASSERT_EQ(d.outcomes.size(), 2u);
    for (std::size_t k = 0; k < 2; ++k) {
        const WaveConditionOutcome& o = d.outcomes[k];
        EXPECT_TRUE(o.validation.reliable) << o.name;
        EXPECT_GT(o.validation.metrics.correlation, 0.9) << o.name;
        // It shows its own picture, not the other's.
        EXPECT_GT(o.pictureCorrelation[k], o.pictureCorrelation[1 - k] + 0.4) << o.name;
        EXPECT_GT(o.validation.metrics.efficiency, 0.15) << o.name;
    }
    // One common scale: neither picture is sacrificed for the other.
    const double a = d.outcomes[0].validation.metrics.efficiency, b = d.outcomes[1].validation.metrics.efficiency;
    EXPECT_LT(std::max(a, b) / std::min(a, b), 1.5);
    // The same element: propagated again under each condition it gives the same light, and lit at
    // the other condition's angle it shows the other picture.
    auto again = evaluateWaveCondition(p.conditions[0], d.phase);
    ASSERT_TRUE(again) << again.message();
    EXPECT_NEAR(again.value().metrics.correlation, d.outcomes[0].validation.metrics.correlation, 1e-9);
    WaveCondition swapped = p.conditions[0];
    swapped.incidence = p.conditions[1].incidence;
    swapped.problem.target = p.conditions[1].problem.target;
    auto other = evaluateWaveCondition(swapped, d.phase);
    ASSERT_TRUE(other) << other.message();
    EXPECT_NEAR(other.value().metrics.correlation, d.outcomes[1].validation.metrics.correlation, 1e-9);
    // The physics stated before designing: the shift and that the pictures do not overlap.
    ASSERT_FALSE(d.analysis.empty());
    EXPECT_NE(d.analysis.front().find("48.0 cells"), std::string::npos) << d.analysis.front();
    EXPECT_NE(d.analysis.front().find("do not overlap"), std::string::npos) << d.analysis.front();
    EXPECT_DOUBLE_EQ(conditionShiftCells(p.conditions[0], p.conditions[1]), 48.0);
    EXPECT_EQ(conditionOverlap(p.conditions[0], p.conditions[1]), 0.0);
    // What sharing costs: each condition designed alone does at least as well.
    for (const WaveConditionOutcome& o : d.outcomes) {
        ASSERT_TRUE(o.aloneValidated) << o.name;
        EXPECT_GT(o.alone.metrics.efficiency, o.validation.metrics.efficiency) << o.name;
    }
    EXPECT_FALSE(d.compromises.empty());
    EXPECT_NE(d.compromises.front().find("designed for it alone"), std::string::npos);
}

TEST(WaveConditions, TheJointGradientMatchesFiniteDifferences) {
    // Two conditions that see different phases (a deep relief's two wavelengths) and a tilt.
    WaveConditionsProblem p;
    const WaveDesignProblem red = lit(16, 633e-9), green = lit(16, 532e-9);
    BeamShape spot;
    spot.kind = "top-hat";
    spot.radius = 3e-3;
    BeamShape box;
    box.kind = "rectangle";
    box.width = 4e-3;
    box.height = 2e-3;
    p.conditions = {condition("red", red, spot, 0.004), condition("green", green, box, 0.0, 1.21)};
    p.depth = 4.0 * 2.0 * kPi;
    std::mt19937 gen(3);
    std::uniform_real_distribution<double> u(0.0, 6.0);
    std::vector<double> phase(16 * 16);
    for (double& v : phase) v = u(gen);
    std::vector<double> g;
    auto f = waveConditionsError(p, phase, 0.5, &g);
    ASSERT_TRUE(f) << f.message();
    for (std::size_t q : {0u, 37u, 120u, 255u}) {
        std::vector<double> plus = phase, minus = phase;
        const double h = 1e-5;
        plus[q] += h;
        minus[q] -= h;
        const double numeric = (waveConditionsError(p, plus, 0.5).value() - waveConditionsError(p, minus, 0.5).value()) / (2.0 * h);
        EXPECT_NEAR(g[q], numeric, 1e-5 * std::max(1.0, std::abs(numeric)) + 1e-9) << "cell " << q;
    }
}

TEST(WaveConditions, TwoWavelengthsAreToldApartOnlyByADeepRelief) {
    const WaveDesignProblem red = lit(64, 633e-9), green = lit(64, 532e-9);
    WaveConditionsProblem p;
    p.conditions = {condition("red", red, ring()), condition("green", green, bar(), 0.0, 1.203)};
    WaveConditionsSettings s;
    s.iterations = 100;
    s.compareAlone = false;
    p.depth = 2.0 * kPi;
    const std::vector<std::string> shallowAnalysis = waveConditionsAnalysis(p);
    EXPECT_NE(shallowAnalysis.front().find("cannot be told apart"), std::string::npos) << shallowAnalysis.front();
    auto shallow = designWaveConditions(p, s);
    ASSERT_TRUE(shallow) << shallow.message();
    p.depth = 4.0 * 2.0 * kPi;
    auto deep = designWaveConditions(p, s);
    ASSERT_TRUE(deep) << deep.message();
    auto worst = [](const WaveConditionsResult& r) {
        return std::min(r.outcomes[0].validation.metrics.correlation, r.outcomes[1].validation.metrics.correlation);
    };
    EXPECT_GT(worst(deep.value()), 0.9);
    EXPECT_GT(worst(deep.value()), worst(shallow.value()) + 0.1);
    // The deep relief stays within its depth, and the phase it imposes at each wavelength is its own.
    for (double v : deep.value().phase) {
        EXPECT_GE(v, 0.0);
        EXPECT_LE(v, p.depth + 1e-9);
    }
    EXPECT_GT(*std::max_element(deep.value().phase.begin(), deep.value().phase.end()), 2.0 * kPi);
    for (const WaveConditionOutcome& o : deep.value().outcomes) EXPECT_TRUE(o.validation.reliable) << o.name;
}

TEST(WaveConditions, ConflictsAndUnreachableTiltsAreRefused) {
    const WaveDesignProblem p = lit(32);
    WaveConditionsProblem same;
    same.conditions = {condition("A", p, ring()), condition("B", p, bar())};
    Status s = validateWaveConditions(same);
    EXPECT_FALSE(s);
    EXPECT_NE(s.message().find("same light"), std::string::npos) << s.message();
    // The same light asking for the same picture is no conflict.
    same.conditions[1] = condition("B", p, ring());
    EXPECT_TRUE(validateWaveConditions(same)) << validateWaveConditions(same).message();
    // A tilt that would need light from beyond the cells' band.
    WaveConditionsProblem far;
    far.conditions = {condition("A", p, ring()), condition("B", p, bar(), 0.05)};
    s = validateWaveConditions(far);
    EXPECT_FALSE(s);
    EXPECT_NE(s.message().find("beyond the angles the cells can address"), std::string::npos) << s.message();
    // Different cells, one condition, five conditions.
    WaveConditionsProblem mixed;
    mixed.conditions = {condition("A", p, ring()), condition("B", lit(48), ring(), 0.002)};
    EXPECT_FALSE(validateWaveConditions(mixed));
    WaveConditionsProblem one;
    one.conditions = {condition("A", p, ring())};
    EXPECT_FALSE(validateWaveConditions(one));
    WaveConditionsProblem five;
    for (int k = 0; k < 5; ++k) five.conditions.push_back(condition("c", p, ring(), 0.001 * k));
    EXPECT_FALSE(validateWaveConditions(five));
}

TEST(WaveConditions, TwoPlanesAreStatedWithTheElementsDepthOfFocus) {
    const WaveDesignProblem near = lit(64, 633e-9, WaveDesignGeometry::Fresnel, 0.5);
    const WaveDesignProblem far = lit(64, 633e-9, WaveDesignGeometry::Fresnel, 0.8);
    BeamShape big = ring();
    big.radius = 3e-3;
    big.thickness = 1.2e-3;
    BeamShape line = bar();
    line.length = 12e-3;
    line.thickness = 2e-3;
    WaveConditionsProblem p;
    p.conditions = {condition("near", near, big), condition("far", far, line)};
    const std::vector<std::string> a = waveConditionsAnalysis(p);
    ASSERT_GE(a.size(), 2u);
    // 0.5 mm of light at 0.5 m: a depth of focus of λ(2z/D)² ≈ 2.4 m, longer than 0.3 m.
    EXPECT_NE(a.front().find("depth of focus"), std::string::npos) << a.front();
    EXPECT_NE(a.front().find("longer than the planes' separation"), std::string::npos) << a.front();
    EXPECT_NE(a.back().find("polarization"), std::string::npos);
}

TEST(WaveConditions, LevelsAndReproducibility) {
    WaveConditionsProblem p = twoAngles(48);
    p.levels = 8;
    WaveConditionsSettings s;
    s.iterations = 60;
    s.compareAlone = false;
    s.levelIterations = 2;
    auto a = designWaveConditions(p, s);
    ASSERT_TRUE(a) << a.message();
    auto b = designWaveConditions(p, s);
    ASSERT_TRUE(b) << b.message();
    EXPECT_EQ(a.value().phase, b.value().phase);
    for (double v : a.value().phase) {
        const double steps = v / (2.0 * kPi / 8.0);
        EXPECT_NEAR(steps, std::round(steps), 1e-9);
        EXPECT_LT(v, 2.0 * kPi);
    }
    EXPECT_GT(std::min(a.value().outcomes[0].validation.metrics.correlation, a.value().outcomes[1].validation.metrics.correlation), 0.75);
    // A random start is reproducible by its seed.
    s.initial = "random";
    s.seed = 7;
    auto c = designWaveConditions(p, s);
    auto e = designWaveConditions(p, s);
    ASSERT_TRUE(c && e);
    EXPECT_EQ(c.value().phase, e.value().phase);
    s.initial = "conical";
    EXPECT_FALSE(designWaveConditions(p, s));
}
