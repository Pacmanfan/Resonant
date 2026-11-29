// Tuning mechanisms (REQ-CHAT-20261128-128, RES-ADS-021): the preloaded beam against the
// Rayleigh quotient of its mode shape evaluated by quadrature, the capacitive shunt against
// a time integration of the coupled electromechanical equations, and the ranges.
#include "dynamics/Integrators.h"
#include "mechanics/TuningMechanisms.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::mechanics;

namespace {
constexpr double kPi = 3.14159265358979323846;
}

TEST(TuningMechanisms, APreloadedBeamStiffensByOnePlusTensionOverTheEulerLoad)
{
    // A steel strip 100 mm x 10 mm x 0.5 mm, pinned at both ends.
    const double E = 200e9, L = 0.1, b = 0.01, h = 0.5e-3, I = b * h * h * h / 12.0, A = b * h;
    auto built = pinnedBeamPreload(E, I, L, A, 300e6);
    ASSERT_TRUE(built) << built.message();
    const PreloadTuning t = built.value();
    EXPECT_NEAR(t.eulerLoad, kPi * kPi * E * I / (L * L), 1e-9);
    // Independent: the modal stiffness of w = sin(pi x / L) referred to its midspan amplitude,
    // k = integral (E I w''^2 + T w'^2) dx, by the midpoint rule.
    for (double tension : {-0.4 * t.eulerLoad, 0.0, 50.0, 800.0}) {
        double k = 0.0;
        const int n = 20000;
        for (int i = 0; i < n; ++i) {
            const double x = (i + 0.5) * L / n;
            const double w1 = kPi / L * std::cos(kPi * x / L), w2 = -(kPi / L) * (kPi / L) * std::sin(kPi * x / L);
            k += (E * I * w2 * w2 + tension * w1 * w1) * L / n;
        }
        EXPECT_NEAR(t.stiffness(tension) / k, 1.0, 1e-8) << tension;
    }
    // The frequency follows sqrt(1 + T / P_E); the inverse returns the tension.
    EXPECT_NEAR(std::sqrt(t.stiffness(3.0 * t.eulerLoad) / t.baseStiffness), 2.0, 1e-12);
    EXPECT_NEAR(t.tensionFor(t.stiffness(123.0)).value(), 123.0, 1e-9);
    // The range: tension up to the allowable stress, compression to half the buckling load.
    EXPECT_NEAR(t.maximumTension, 300e6 * A, 1e-9);
    EXPECT_NEAR(t.minimumTension, -0.5 * t.eulerLoad, 1e-12);
    EXPECT_NEAR(t.minimumStiffness(), 0.5 * t.baseStiffness, 1e-9);
    EXPECT_FALSE(t.tensionFor(t.maximumStiffness() * 1.01));
    EXPECT_FALSE(t.tensionFor(0.2 * t.baseStiffness));
    // Buckling is not a tuning state.
    PreloadTuning buckled = t;
    buckled.minimumTension = -t.eulerLoad;
    EXPECT_NE(buckled.validate().message().find("buckl"), std::string::npos);
    EXPECT_FALSE(pinnedBeamPreload(E, I, L, A, 300e6, 1.0));
    EXPECT_FALSE(pinnedBeamPreload(E, -I, L, A, 300e6));
}

TEST(TuningMechanisms, ACapacitiveShuntMovesTheModeBetweenShortAndOpenCircuit)
{
    ShuntTuning s;
    s.shortCircuitStiffness = 4000.0;
    s.coupling = 2e-3;       // N/V
    s.capacitance = 20e-9;   // F
    s.minimumShunt = 0.0;
    s.maximumShunt = 400e-9;
    ASSERT_TRUE(s.validate()) << s.validate().message();
    EXPECT_NEAR(s.openCircuitStiffness(), 4000.0 + 4e-6 / 20e-9, 1e-9);  // 4200 N/m
    EXPECT_NEAR(s.frequencyRange(), std::sqrt(4200.0 / 4000.0) - 1.0, 1e-12);
    EXPECT_NEAR(s.maximumStiffness(), 4200.0, 1e-9);
    EXPECT_NEAR(s.minimumStiffness(), 4000.0 + 4e-6 / 420e-9, 1e-9);
    // Independent: m x'' + k_sc x + theta V = 0 with the electrodes on C_s alone, the charge
    // balance (C_p + C_s) V' = theta x'. The frequency of the free motion is sqrt(k(C_s) / m).
    const double mass = 0.01;
    for (double shunt : {0.0, 20e-9, 180e-9}) {
        const dynamics::Rhs rhs = [&](double, const dynamics::Vector& y, dynamics::Vector& dy) {
            dy.resize(3);
            dy[0] = y[1];
            dy[1] = -(s.shortCircuitStiffness * y[0] + s.coupling * y[2]) / mass;
            dy[2] = s.coupling * y[1] / (s.capacitance + shunt);
        };
        const double expected = std::sqrt(s.stiffness(shunt) / mass);
        dynamics::IntegrationOptions o;
        o.step = 2 * kPi / expected / 400.0;
        std::vector<double> times;
        for (int i = 0; i <= 8000; ++i)
            times.push_back(i * o.step);
        auto run = dynamics::integrate(rhs, {1e-4, 0.0, 0.0}, times, o);
        ASSERT_TRUE(run) << run.message();
        double first = -1.0, last = -1.0;
        int crossings = 0;
        for (size_t i = 1; i < times.size(); ++i)
            if (run.value().state[i - 1][0] > 0.0 && run.value().state[i][0] <= 0.0) {
                const double a = run.value().state[i - 1][0], b = run.value().state[i][0];
                const double tc = times[i - 1] + o.step * a / (a - b);
                if (first < 0.0)
                    first = tc;
                last = tc;
                ++crossings;
            }
        ASSERT_GT(crossings, 10);
        EXPECT_NEAR(2 * kPi * (crossings - 1) / (last - first) / expected, 1.0, 1e-6) << shunt;
    }
    EXPECT_NEAR(s.shuntFor(s.stiffness(55e-9)).value(), 55e-9, 1e-15);
    EXPECT_FALSE(s.shuntFor(3999.0));   // below the short-circuit stiffness: no shunt does that
    EXPECT_FALSE(s.shuntFor(4000.5));   // needs more capacitance than the range has
    EXPECT_FALSE(s.shuntFor(4300.0));   // above the open-circuit stiffness
    ShuntTuning bad = s;
    bad.coupling = 0.0;
    EXPECT_FALSE(bad.validate());
}
