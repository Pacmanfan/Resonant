// Inverse design of phase-only elements (REQ-CHAT-20261206-024, RES-WOPT-011 for one condition,
// prompt §14 and §29.6): the adjoint gradient against finite differences, each algorithm judged
// by an independent forward propagation (never its own estimate), the built-in targets, the
// projection onto phase levels and its reported cost, and the energy accounted for.
#include "compute/ThreadPool.h"
#include "optics/WaveDesign.h"
#include "optics/WaveSources.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

// A 1 mm Gaussian beam on a 6 mm element of N × N cells before a 200 mm lens: the output grid
// has cells of λf/(N dx) (21 µm for N = 128).
WaveDesignProblem beamShaper(std::size_t n, const std::string& kind) {
    WaveGrid g;
    g.nx = g.ny = n;
    g.dx = g.dy = 6e-3 / static_cast<double>(n);
    g.wavelength = 633e-9;
    GaussianBeam beam;
    beam.power = 1e-3;
    beam.waist = 1e-3;
    WaveDesignProblem p;
    p.input = gaussianBeam(g, beam).take();
    p.distance = 0.2;
    const WaveOutputGrid out = waveOutputGrid(p);
    const double window = out.dx * static_cast<double>(n);
    BeamShape s;
    s.kind = kind;
    s.radius = 0.22 * window;
    s.thickness = 0.04 * window;
    s.width = 0.4 * window;
    s.height = 0.25 * window;
    s.length = 0.6 * window;
    s.spacing = 0.2 * window;
    s.count = 9;
    if (kind == "top-hat") s.radius = 0.2 * window;
    p.target = beamShapeTarget(s, out).take();
    return p;
}

}  // namespace

TEST(WaveDesign, TheOutputGridAndTheTargetsFollowTheirDefinitions) {
    const WaveDesignProblem p = beamShaper(128, "ring");
    const WaveOutputGrid out = waveOutputGrid(p);
    EXPECT_NEAR(out.dx, 633e-9 * 0.2 / 6e-3, 1e-15);  // λf/(N dx)
    // Each built-in target is bright where its shape is, dark away from it, its peak 1.
    for (const std::string& kind : beamShapeKinds()) {
        const WaveDesignProblem q = beamShaper(128, kind);
        double peak = 0.0, corner = q.target[0];
        for (double v : q.target) peak = std::max(peak, v);
        EXPECT_DOUBLE_EQ(peak, 1.0) << kind;
        EXPECT_LT(corner, 1e-9) << kind;
    }
    // The ring: bright on its radius, dark at the centre.
    const double r = 0.22 * out.dx * 128.0;
    const std::size_t c = 64, onRing = c + static_cast<std::size_t>(std::lround(r / out.dx));
    EXPECT_GT(p.target[onRing + 128 * c], 0.9);
    EXPECT_LT(p.target[c + 128 * c], 1e-9);
    // Refusals: a shape beyond the window, an unknown one, a Fresnel distance the single transform cannot sample.
    BeamShape big;
    big.kind = "top-hat";
    big.radius = out.dx * 128.0;
    EXPECT_FALSE(beamShapeTarget(big, out).ok());
    BeamShape unknown;
    unknown.kind = "star";
    EXPECT_FALSE(beamShapeTarget(unknown, out).ok());
    WaveDesignProblem near = p;
    near.geometry = WaveDesignGeometry::Fresnel;
    near.distance = 0.01;  // N dx²/λ = 0.45 m
    EXPECT_FALSE(validateWaveDesignProblem(near));
    WaveDesignProblem dark = p;
    std::fill(dark.target.begin(), dark.target.end(), 0.0);
    EXPECT_FALSE(validateWaveDesignProblem(dark));
}

// The analytic gradient of the fast model's error, one forward and one adjoint transform,
// equals central differences to 10⁻⁵ (relative).
TEST(WaveDesign, TheAdjointGradientEqualsFiniteDifferences) {
    const WaveDesignProblem p = beamShaper(64, "ring");
    std::vector<double> phase(64 * 64);
    for (std::size_t q = 0; q < phase.size(); ++q) phase[q] = std::fmod(0.37 * static_cast<double>(q % 64) + 0.011 * static_cast<double>(q / 64 * (q % 7)), 2.0 * kPi);
    for (double outside : {1.0, 0.2}) {
        std::vector<double> gradient;
        const auto e0 = waveDesignError(p, phase, outside, &gradient);
        ASSERT_TRUE(e0.ok()) << e0.message();
        double scale = 0.0;
        for (double g : gradient) scale = std::max(scale, std::abs(g));
        for (std::size_t q : {std::size_t(32 + 64 * 32), std::size_t(10 + 64 * 40), std::size_t(50 + 64 * 21)}) {
            std::vector<double> plus = phase, minus = phase;
            const double h = 1e-5;
            plus[q] += h;
            minus[q] -= h;
            const double numeric = (waveDesignError(p, plus, outside).value() - waveDesignError(p, minus, outside).value()) / (2.0 * h);
            EXPECT_NEAR(gradient[q], numeric, 1e-5 * scale) << q;
        }
    }
}

// Each algorithm, and the two in turn, improves the light where it matters: judged by the
// independent propagation (each cell a flat pixel, the window padded, the engine's lens
// transform), the RMS error falls below half the initial phase's and the correlation with the
// target exceeds 0.99, with more than three quarters of the light in the shape.
TEST(WaveDesign, EachAlgorithmImprovesTheIndependentlyPropagatedResult) {
    resonant::compute::ThreadPool pool(4);
    const WaveDesignProblem p = beamShaper(128, "ring");
    for (const std::string algorithm : {"gerchberg-saxton", "adjoint-gradient", "auto"}) {
        WaveDesignSettings s;
        s.algorithm = algorithm;
        s.initial = "conical";
        const auto r = designPhase(p, s, &pool);
        ASSERT_TRUE(r.ok()) << algorithm << ": " << r.message();
        const WaveDesignResult& d = r.value();
        ASSERT_TRUE(d.initialValidated);
        EXPECT_TRUE(d.validation.reliable) << algorithm;
        EXPECT_LT(d.validation.metrics.rmsError, 0.5 * d.initialValidation.metrics.rmsError) << algorithm;
        EXPECT_GT(d.validation.metrics.correlation, 0.99) << algorithm;
        EXPECT_GT(d.validation.metrics.efficiency, 0.75) << algorithm;
        EXPECT_FALSE(d.history.empty());
        // The validation's own grid, not the optimizer's.
        EXPECT_GE(d.validation.upsample, 3u);
        EXPECT_EQ(d.validation.gridNx, 128 * d.validation.upsample * 3);
    }
    WaveDesignSettings both;
    const WaveDesignResult d = designPhase(p, both, &pool).take();
    EXPECT_LT(d.validation.metrics.rmsError, 0.05);
    EXPECT_GT(d.validation.metrics.uniformity, 0.85);
    // An unknown algorithm or initial phase is refused.
    WaveDesignSettings bad;
    bad.algorithm = "genetic";
    EXPECT_FALSE(designPhase(p, bad, &pool).ok());
    bad.algorithm = "auto";
    bad.initial = "spiral";
    EXPECT_FALSE(designPhase(p, bad, &pool).ok());
}

// The prompt's built-in shapes (ring, rectangle, line, spots, top hat) are each made: the
// independently propagated output correlates with its target above 0.95 and puts more than 60 %
// of the light into it. Every watt is accounted for: in the window, beyond it, and nothing
// unaccounted beyond 10⁻⁹ of the incident power.
TEST(WaveDesign, EveryBuiltInShapeIsMadeAndItsEnergyAccountedFor) {
    resonant::compute::ThreadPool pool(4);
    for (const std::string& kind : beamShapeKinds()) {
        const WaveDesignProblem p = beamShaper(128, kind);
        const auto r = designPhase(p, WaveDesignSettings{}, &pool);
        ASSERT_TRUE(r.ok()) << kind << ": " << r.message();
        const WaveDesignValidation& v = r.value().validation;
        EXPECT_GT(v.metrics.correlation, 0.95) << kind;
        EXPECT_GT(v.metrics.efficiency, 0.6) << kind;
        const WaveEnergyLedger& e = v.energy;
        EXPECT_NEAR(e.incident, 1e-3, 1e-3 * 1e-3) << kind;  // the beam's milliwatt, the window holding it to 10⁻³
        EXPECT_DOUBLE_EQ(e.transmitted, e.incident);
        EXPECT_LT(std::abs(e.unaccounted), 1e-9 * e.incident) << kind;
        EXPECT_NEAR(e.window + e.outsideWindow, e.incident, 1e-9 * e.incident);
        EXPECT_LE(e.signal, e.window);
        EXPECT_NEAR(v.metrics.efficiency, e.signal / e.incident, 1e-12);
    }
}

// On L phase levels the design is projected and refined, and the cost is reported: the
// constrained phase takes only its levels, and its independently propagated efficiency is
// stated beside the continuous phase's (never substituted silently).
TEST(WaveDesign, PhaseLevelsAreAppliedAndTheirCostReported) {
    resonant::compute::ThreadPool pool(4);
    WaveDesignProblem p = beamShaper(128, "ring");
    p.levels = 4;
    const WaveDesignResult d = designPhase(p, WaveDesignSettings{}, &pool).take();
    for (double v : d.phase) {
        const double k = v / (kPi / 2.0);
        EXPECT_NEAR(k, std::round(k), 1e-9);
    }
    EXPECT_NE(d.phase, d.continuousPhase);
    EXPECT_GT(d.continuousValidation.metrics.efficiency, 0.0);
    EXPECT_LT(d.validation.metrics.correlation, d.continuousValidation.metrics.correlation + 1e-9);
    bool stated = false;
    for (const std::string& s : d.statements) stated = stated || s.find("4 levels") != std::string::npos;
    EXPECT_TRUE(stated);
    const auto q = quantizeDesignPhase({0.1, 1.7, 3.3, 6.2, -0.4}, 4);
    EXPECT_NEAR(q[0], 0.0, 1e-12);
    EXPECT_NEAR(q[1], kPi / 2.0, 1e-12);
    EXPECT_NEAR(q[2], kPi, 1e-12);
    EXPECT_NEAR(q[3], 0.0, 1e-12);
    EXPECT_NEAR(q[4], 0.0, 1e-12);
}

// The Fresnel geometry (no lens; the output z away) designs the same ring, validated by the
// engine's Fresnel single transform.
TEST(WaveDesign, TheFresnelGeometryIsDesignedAndValidatedToo) {
    resonant::compute::ThreadPool pool(4);
    WaveDesignProblem p = beamShaper(128, "ring");
    p.geometry = WaveDesignGeometry::Fresnel;
    p.distance = 0.6;  // ≥ N dx²/λ = 0.45 m
    const WaveOutputGrid out = waveOutputGrid(p);
    BeamShape ring;
    ring.radius = 0.22 * out.dx * 128.0;
    ring.thickness = 0.04 * out.dx * 128.0;
    p.target = beamShapeTarget(ring, out).take();
    const auto r = designPhase(p, WaveDesignSettings{}, &pool);
    ASSERT_TRUE(r.ok()) << r.message();
    EXPECT_GT(r.value().validation.metrics.correlation, 0.95);
    EXPECT_NE(r.value().validation.method.find("Fresnel"), std::string::npos) << r.value().validation.method;
}

// Numerical reproducibility: the same problem and settings give the same phase, bit for bit,
// whatever the threads (the random initial phase is seeded; the sums do not depend on the pool).
TEST(WaveDesign, TheSameProblemGivesTheSamePhase) {
    const WaveDesignProblem p = beamShaper(64, "spots");
    WaveDesignSettings s;
    s.initial = "random";
    s.iterations = 30;
    resonant::compute::ThreadPool one(1), four(4);
    const WaveDesignResult a = designPhase(p, s, &one).take();
    const WaveDesignResult b = designPhase(p, s, &four).take();
    const WaveDesignResult c = designPhase(p, s, nullptr).take();
    EXPECT_EQ(a.phase, b.phase);
    EXPECT_EQ(a.phase, c.phase);
    EXPECT_EQ(a.validation.metrics.efficiency, b.validation.metrics.efficiency);
    s.seed = 2;
    EXPECT_NE(designPhase(p, s, &four).take().initialPhase, a.initialPhase);
}
