// Bending modes of the resonator (Prompt 30, Part II.3; REQ-CHAT-20261128-059, RES-BELL-007, -008,
// ADR-000242), against the Euler-Bernoulli closed forms computed here.

#include "mechanics/BeamModes.h"
#include "mechanics/Laminate.h"
#include "mechanics/ModalHarvester.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::mechanics;

namespace {

constexpr double kPi = std::numbers::pi;

// A root of f by bisection.
template <typename F>
double root(F f, double lo, double hi)
{
    double flo = f(lo);
    for (int i = 0; i < 200; ++i) {
        const double mid = 0.5 * (lo + hi), fm = f(mid);
        if ((fm < 0.0) == (flo < 0.0)) {
            lo = mid;
            flo = fm;
        } else {
            hi = mid;
        }
    }
    return 0.5 * (lo + hi);
}

BeamModalSpec steelStrip(int modes)
{
    BeamModalSpec s;
    s.length = 0.05;
    const double b = 0.01, h = 0.5e-3;
    s.bendingStiffness = 200e9 * b * h * h * h / 12;
    s.massPerLength = 7850.0 * b * h;
    s.modes = modes;
    return s;
}

// The clamped-free mode shape cosh - cos - sigma (sinh - sin), scaled to unit tip deflection.
double exactShape(double betaL, double s)
{
    const double sigma = (std::cosh(betaL) + std::cos(betaL)) / (std::sinh(betaL) + std::sin(betaL));
    auto w = [&](double x) { return std::cosh(betaL * x) - std::cos(betaL * x) - sigma * (std::sinh(betaL * x) - std::sin(betaL * x)); };
    return w(s) / w(1.0);
}

HarvesterSpec unimorph()
{
    HarvesterSpec s;
    s.plies = {Ply::isotropic("brass", 0.2e-3, 100e9, 0.33, 8500.0, 0.0, 0.002), Ply::isotropic("PZT-5A", 0.2e-3, 61e9, 0.35, 7750.0, 0.0, 0.01)};
    s.width = 0.01;
    s.length = 0.03;
    PiezoLayer p;
    p.ply = 1;
    p.d31 = -171e-12;
    p.eps33T = 1700.0;
    s.piezo = {p};
    s.dampingRatio = 0.01;
    return s;
}

}  // namespace

// 1 + cos(x) cosh(x) = 0: 1.875104, 4.694091, 7.854757, 10.995541, found here by bisection.
TEST(BeamModes, AClampedFreeBeamHasTheEulerBernoulliFrequenciesAndShapes)
{
    const BeamModalSpec spec = steelStrip(4);
    auto modes = beamModes(spec);
    ASSERT_TRUE(modes.ok()) << modes.message();
    ASSERT_EQ(modes.value().modes.size(), 4u);
    const double brackets[4][2] = {{1.5, 2.5}, {4.0, 5.0}, {7.0, 8.5}, {10.5, 11.5}};
    for (int n = 0; n < 4; ++n) {
        const double betaL = root([](double x) { return 1.0 + std::cos(x) * std::cosh(x); }, brackets[n][0], brackets[n][1]);
        const double f = betaL * betaL / (2 * kPi * spec.length * spec.length) * std::sqrt(spec.bendingStiffness / spec.massPerLength);
        const BeamMode& m = modes.value().modes[size_t(n)];
        EXPECT_NEAR(m.frequency, f, 1e-6 * f) << "mode " << n + 1;
        EXPECT_GE(m.frequency, f * (1 - 1e-9));  // Rayleigh-Ritz: from above (to the bisection's rounding)
        for (double s : {0.2, 0.5, 0.8, 1.0})
            EXPECT_NEAR(m.value(s), exactShape(betaL, s), 1e-4) << "mode " << n + 1 << " at " << s;
        // Clamped: no deflection and no slope at the root; unit tip deflection.
        EXPECT_NEAR(m.value(0.0), 0.0, 1e-12);
        EXPECT_NEAR(m.slope(0.0), 0.0, 1e-9);
        EXPECT_NEAR(m.value(1.0), 1.0, 1e-12);
        // With unit tip deflection every clamped-free mode has the modal mass m' L / 4.
        EXPECT_NEAR(m.modalMass, 0.25 * spec.massPerLength * spec.length, 1e-6 * m.modalMass);
        EXPECT_NEAR(m.stiffness, std::pow(2 * kPi * m.frequency, 2) * m.modalMass, 1e-9 * m.stiffness);
    }
    // Refused: no stiffness, too many modes, a basis too small.
    BeamModalSpec bad = spec;
    bad.bendingStiffness = 0.0;
    EXPECT_FALSE(beamModes(bad).ok());
    bad = spec;
    bad.modes = 40;
    EXPECT_FALSE(beamModes(bad).ok());
    bad = spec;
    bad.basis = 4;
    EXPECT_FALSE(beamModes(bad).ok());
}

// The basis converges from above; and the modes' static compliances sum to the tip compliance
// L^3 / (3 EI) - the measure of what a truncated modal model leaves out.
TEST(BeamModes, TheBasisAndTheModalSumConverge)
{
    BeamModalSpec spec = steelStrip(3);
    double previous = 1e300;
    for (int basis : {5, 7, 10, 14}) {
        spec.basis = basis;
        const double f3 = beamModes(spec).value().modes[2].frequency;
        EXPECT_LE(f3, previous * (1 + 1e-12)) << basis;
        previous = f3;
    }
    const double exact = spec.length * spec.length * spec.length / (3 * spec.bendingStiffness);
    double last = 1.0;
    for (int count : {1, 2, 4, 8}) {
        BeamModalSpec s = steelStrip(count);
        double sum = 0.0;
        for (const auto& m : beamModes(s).value().modes)
            sum += 1.0 / m.stiffness;
        const double missing = 1.0 - sum / exact;
        EXPECT_GT(missing, 0.0);
        EXPECT_LT(missing, last);
        last = missing;
        if (count == 1)
            EXPECT_NEAR(missing, 0.029, 0.002);  // one mode carries 97.1 % of the static tip compliance
    }
    EXPECT_LT(last, 2e-4);
}

// A tip mass M: 1 + cos cosh + (M / m' L) x (cos sinh - sin cosh) = 0. A root spring k_r:
// (k_r L / EI) (1 + cos cosh) + x (cos sinh - sin cosh) = 0 ... both solved here by bisection.
TEST(BeamModes, ATipMassAndASoftSupportLowerTheFrequencyByTheClosedForms)
{
    BeamModalSpec spec = steelStrip(1);
    const double scale = std::sqrt(spec.bendingStiffness / spec.massPerLength) / (2 * kPi * spec.length * spec.length);
    for (double ratio : {0.1, 1.0, 5.0}) {
        spec.tipMass = ratio * spec.massPerLength * spec.length;
        const double x = root([&](double b) { return 1.0 + std::cos(b) * std::cosh(b) + ratio * b * (std::cos(b) * std::sinh(b) - std::sin(b) * std::cosh(b)); },
                              0.3, 1.875);
        auto modes = beamModes(spec);
        ASSERT_TRUE(modes.ok());
        EXPECT_NEAR(modes.value().modes[0].frequency, x * x * scale, 1e-6 * x * x * scale) << ratio;
    }
    spec.tipMass = 0.0;
    double previous = 0.0;
    for (double stiffnessRatio : {1.0, 10.0, 1000.0}) {  // k_r L / EI
        spec.rootStiffness = stiffnessRatio * spec.bendingStiffness / spec.length;
        // Pinned root with a rotational spring, free tip: kappa (1 + cos cosh) = x (sin cosh - cos sinh).
        const double x = root([&](double b) { return stiffnessRatio * (1.0 + std::cos(b) * std::cosh(b)) - b * (std::sin(b) * std::cosh(b) - std::cos(b) * std::sinh(b)); },
                              0.2, 1.8751);
        auto modes = beamModes(spec);
        ASSERT_TRUE(modes.ok()) << modes.message();
        EXPECT_NEAR(modes.value().modes[0].frequency, x * x * scale, 1e-5 * x * x * scale) << stiffnessRatio;
        EXPECT_GT(modes.value().modes[0].frequency, previous);  // a stiffer support rings higher
        EXPECT_GT(modes.value().modes[0].rootSlope, 0.0);       // the root turns
        previous = modes.value().modes[0].frequency;
    }
    EXPECT_LT(previous, 1.875104 * 1.875104 * scale);  // and stays below the clamped frequency
    EXPECT_GT(previous, 0.995 * 1.875104 * 1.875104 * scale);
}

// The modal harvester against the lumped one: the first mode's frequency is the exact one (the
// lumped estimate is 1.5 % above it), and the capacitance is the same.
TEST(ModalHarvester, TheFirstModeCorrectsTheLumpedModelAndHigherModesAppear)
{
    const HarvesterSpec spec = unimorph();
    auto lumped = harvesterModel(spec);
    auto modal = modalHarvester(spec, 3);
    ASSERT_TRUE(lumped.ok() && modal.ok()) << modal.message();
    const ModalHarvesterModel& m = modal.value();
    EXPECT_NEAR(m.shortCircuitHz[0], lumped.value().eulerBernoulliHz, 1e-6 * m.shortCircuitHz[0]);
    EXPECT_NEAR(lumped.value().shortCircuitHz / m.shortCircuitHz[0], 1.0147, 5e-4);
    EXPECT_EQ(m.capacitance, lumped.value().capacitance);
    // The frequency ratios of a uniform cantilever: 6.267 and 17.547.
    EXPECT_NEAR(m.shortCircuitHz[1] / m.shortCircuitHz[0], 6.2669, 1e-3);
    EXPECT_NEAR(m.shortCircuitHz[2] / m.shortCircuitHz[0], 17.5475, 1e-3);
    // theta_1 from its definition with the exact mode: e31 b (z - z_n) phi'(L) / L, phi'(1) = 1.3765 for the first mode.
    const BeamSection section = beamSection(spec.plies);
    const double e31 = spec.piezo[0].d31 * section.axialModulus[1];
    const double expected = e31 * spec.width * (section.centroid[1] - section.neutralAxis) * 1.376497 / spec.length;
    EXPECT_NEAR(m.theta[0], expected, 1e-5 * std::abs(expected));
    // Close to the lumped theta (static shape: phi'(1) = 1.5): the ratio is 1.3765 / 1.5.
    EXPECT_NEAR(m.theta[0] / lumped.value().theta, 1.376497 / 1.5, 1e-4);
    EXPECT_NEAR(m.damping[0], 2 * 0.01 * std::sqrt(m.stiffness[0] * m.mass[0]), 1e-15);
}

// Electrode placement: the second mode's curvature changes sign at s = 0.2165 (its strain node).
// A full-length electrode collects charges of both signs; an electrode ending at the node
// collects only one and couples more strongly to that mode. The first mode has no node: a
// shorter electrode always couples less.
TEST(ModalHarvester, AnElectrodeAcrossAStrainNodeLosesChargeToCancellation)
{
    HarvesterSpec full = unimorph(), segment = unimorph();
    auto modes = modalHarvester(full, 2);
    ASSERT_TRUE(modes.ok());
    // The strain node of mode 2: the zero of its curvature, located here on the computed shape.
    const BeamMode& second = modes.value().shapes[1];
    const double node = root([&](double s) { return second.curvature(s); }, 0.1, 0.4);
    EXPECT_NEAR(node, 0.2165, 2e-3);
    segment.piezo[0].start = node;
    segment.piezo[0].end = 1.0;
    auto cut = modalHarvester(segment, 2);
    ASSERT_TRUE(cut.ok());
    EXPECT_GT(std::abs(cut.value().theta[1]), 1.2 * std::abs(modes.value().theta[1]));
    EXPECT_LT(std::abs(cut.value().theta[0]), std::abs(modes.value().theta[0]));
    // The capacitance follows the electrode's area.
    EXPECT_NEAR(cut.value().capacitance, (1.0 - node) * modes.value().capacitance, 1e-18);
    // Reversed poling reverses every mode's coupling.
    HarvesterSpec reversed = unimorph();
    reversed.piezo[0].poling = -1;
    auto r = modalHarvester(reversed, 2);
    ASSERT_TRUE(r.ok());
    EXPECT_NEAR(r.value().theta[0], -modes.value().theta[0], 1e-18);
    EXPECT_NEAR(r.value().theta[1], -modes.value().theta[1], 1e-18);
}
