// Computer-generated holograms (REQ-CHAT-20261206-025, RES-WOPT-010, prompt §8 and §29.4): the
// picture placed on the output grid; Gerchberg-Saxton's convergence; the reconstruction computed
// by an independent forward propagation of the element (never the picture); the phase-only,
// complex and amplitude encodings with their energy; the sensitivities against what the physics
// predicts (the image scales with the wavelength, a wrong depth feeds the undiffracted light);
// the Fresnel geometry; and reproducibility.
#include "compute/ThreadPool.h"
#include "optics/Hologram.h"
#include "optics/TargetDistribution.h"
#include "optics/WaveSources.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>

using namespace resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

// A plane wave over a 6 mm element of N × N cells (633 nm), a 200 mm lens or the Fresnel
// distance z.
WaveDesignProblem lit(std::size_t n, WaveDesignGeometry geometry = WaveDesignGeometry::FourierLens, double distance = 0.2) {
    WaveGrid g;
    g.nx = g.ny = n;
    g.dx = g.dy = 6e-3 / static_cast<double>(n);
    g.wavelength = 633e-9;
    WaveDesignProblem p;
    p.input = planeWave(g, 1.0).take();
    p.geometry = geometry;
    p.distance = distance;
    return p;
}

// The word LUMA drawn by the engine's text target, as a picture.
HologramPicture word() {
    const TargetDistribution t = makeTargetDistribution({{"kind", "text"}, {"text", "LUMA"}, {"weight", "bold"}}, 120, 40, 3.0, 1.0).take();
    HologramPicture p;
    p.width = static_cast<std::size_t>(t.nx);
    p.height = static_cast<std::size_t>(t.ny);
    p.values = t.values;
    return p;
}

// A smooth grayscale picture: a lit disc with a dark crescent and a gradient.
HologramPicture portrait(std::size_t size = 96) {
    HologramPicture p;
    p.width = p.height = size;
    p.values.resize(size * size);
    for (std::size_t j = 0; j < size; ++j)
        for (std::size_t i = 0; i < size; ++i) {
            const double x = (i + 0.5) / size - 0.5, y = (j + 0.5) / size - 0.5;
            const double r = std::hypot(x, y), shade = std::hypot(x - 0.15, y + 0.1);
            p.values[i + size * j] = r < 0.42 ? 0.35 + 0.65 * std::min(1.0, shade / 0.5) : 0.05;
        }
    return p;
}

// The centroid of the light to the right of x = from (clear of the axis and its undiffracted light).
double centroidX(const WaveDesignValidation& v, double from) {
    double s = 0.0, sx = 0.0;
    for (std::size_t j = 0; j < v.grid.ny; ++j)
        for (std::size_t i = 0; i < v.grid.nx; ++i) {
            if (v.grid.x(i) < from) continue;
            s += v.intensity[i + v.grid.nx * j];
            sx += v.intensity[i + v.grid.nx * j] * v.grid.x(i);
        }
    return sx / s;
}

}  // namespace

TEST(WaveHolograms, ThePictureIsPlacedOnTheOutputGrid) {
    const WaveDesignProblem p = lit(64);
    const WaveOutputGrid out = waveOutputGrid(p);
    HologramPicture two;  // dark on the left, bright on the right
    two.width = 2;
    two.height = 1;
    two.values = {0.0, 1.0};
    HologramPlacement place;
    place.width = 20 * out.dx;
    place.height = 10 * out.dy;
    place.centreX = 10 * out.dx;
    const std::vector<double> t = hologramTarget(two, place, out).take();
    // The rectangle spans cells 32..51 in x (centre 42) and 27..36 in y; outside it nothing.
    const auto at = [&](std::size_t i, std::size_t j) { return t[i + 64 * j]; };
    EXPECT_DOUBLE_EQ(at(28, 32), 0.0);
    EXPECT_DOUBLE_EQ(at(56, 32), 0.0);
    EXPECT_DOUBLE_EQ(at(42, 20), 0.0);
    EXPECT_NEAR(at(50, 32), 1.0, 1e-12);  // the bright pixel's half, beyond the bilinear ramp
    EXPECT_NEAR(at(33, 32), 0.0, 1e-12);  // the dark pixel's half
    EXPECT_GT(at(42, 32), 0.3);           // the ramp between the two pixel centres
    EXPECT_LT(at(42, 32), 0.7);
    // Refused: a rectangle beyond the window, a dark picture, values that do not match the size.
    HologramPlacement big = place;
    big.width = 70 * out.dx;
    EXPECT_FALSE(hologramTarget(two, big, out).ok());
    HologramPicture dark = two;
    dark.values = {0.0, 0.0};
    EXPECT_FALSE(hologramTarget(dark, place, out).ok());
    HologramPicture wrong = two;
    wrong.values.push_back(1.0);
    EXPECT_FALSE(hologramTarget(wrong, place, out).ok());
}

// Gerchberg-Saxton from a random phase (the classic diffuse hologram): its own error falls (it never rises by more than its
// rounding between iterations), and the independently propagated reconstruction follows the
// word: correlation above 0.9 with more than 80 % of the light in it. The reconstruction is the
// element's light, computed on its own grid by the engine's lens transform.
TEST(WaveHolograms, GerchbergSaxtonConvergesAndTheWordIsReconstructed) {
    resonant::compute::ThreadPool pool(4);
    WaveDesignProblem p = lit(128);
    const WaveOutputGrid out = waveOutputGrid(p);
    HologramPlacement place;
    place.width = 0.45 * 128 * out.dx;
    place.height = place.width / 3.0;
    p.target = hologramTarget(word(), place, out).take();
    HologramSettings diffuse;
    diffuse.design.initial = "random";
    const HologramResult r = designHologram(p, diffuse, &pool).take();
    EXPECT_EQ(r.algorithm, "gerchberg-saxton");
    const auto& h = r.design.history;
    ASSERT_GE(h.size(), 30u);
    for (std::size_t k = 1; k < h.size(); ++k) EXPECT_LE(h[k].error, h[k - 1].error * (1.0 + 1e-9)) << k;
    EXPECT_LT(h.back().error, 0.5 * h.front().error);
    const WaveDesignValidation& v = r.reconstruction;
    EXPECT_TRUE(v.reliable);
    EXPECT_GT(v.metrics.correlation, 0.9);
    EXPECT_GT(v.metrics.efficiency, 0.8);
    EXPECT_GE(v.gridNx, 128u * 3u * 3u);  // pixels of three samples or more, the window padded three times
    // Every value a phase in [0, 2π) and a transmission of modulus 1.
    for (std::size_t q = 0; q < r.phase.size(); ++q) {
        EXPECT_GE(r.phase[q], 0.0);
        EXPECT_LT(r.phase[q], 2.0 * kPi);
        EXPECT_NEAR(std::abs(r.transmission[q]), 1.0, 1e-12);
    }
}

// The reconstruction comes from the element: propagating the transmission again gives the same
// numbers, a flat element gives no word, and the word's hologram does not make another picture.
TEST(WaveHolograms, TheReconstructionComesFromThePropagatedElement) {
    resonant::compute::ThreadPool pool(4);
    WaveDesignProblem p = lit(96);
    const WaveOutputGrid out = waveOutputGrid(p);
    HologramPlacement place;
    place.width = place.height = 0.45 * 96 * out.dx;
    p.target = hologramTarget(portrait(), place, out).take();
    HologramSettings s;
    s.design.initial = "quadratic";
    const HologramResult r = designHologram(p, s, &pool).take();
    EXPECT_GT(r.reconstruction.metrics.correlation, 0.9);
    const WaveDesignValidation again = reconstructHologram(p, r.transmission, {}, r.reconstruction.upsample, 3, &pool).take();
    ASSERT_EQ(again.intensity.size(), r.reconstruction.intensity.size());
    for (std::size_t q = 0; q < again.intensity.size(); ++q)
        EXPECT_NEAR(again.intensity[q], r.reconstruction.intensity[q], 1e-12 * r.reconstruction.energy.incident);
    const WaveDesignValidation flat = reconstructHologram(p, std::vector<Amplitude>(96 * 96, Amplitude(1.0, 0.0)), {}, 3, 3, &pool).take();
    EXPECT_LT(flat.metrics.correlation, 0.3);  // a focused spot, not the picture
    WaveDesignProblem other = p;
    HologramPlacement elsewhere = place;
    elsewhere.width = elsewhere.height = 0.2 * 96 * out.dx;
    elsewhere.centreX = 0.25 * 96 * out.dx;
    other.target = hologramTarget(portrait(), elsewhere, out).take();
    EXPECT_LT(reconstructHologram(other, r.transmission, {}, 3, 3, &pool).take().metrics.correlation, 0.3);
}

// Phase-only holograms pass all their light; the complex and amplitude ones absorb some and say
// how much: incident = absorbed + window + beyond, to 10⁻⁹. The amplitude hologram shows the
// picture and its twin mirrored through the axis with equal power (a real transmission's
// spectrum is Hermitian), and is refused when the picture would overlap them.
TEST(WaveHolograms, EachEncodingAccountsForItsLight) {
    resonant::compute::ThreadPool pool(4);
    WaveDesignProblem p = lit(128);
    const WaveOutputGrid out = waveOutputGrid(p);
    const double window = 128 * out.dx;
    // One quadrant, clear of the twin and of the halo about the axis (centre > 1.5 × the side);
    // closer to the window's edge, the pixels' own diffraction carries more light than the
    // engine's sampling check accepts.
    HologramPlacement corner;
    corner.width = corner.height = 0.14 * window;
    corner.centreX = corner.centreY = 0.24 * window;
    p.target = hologramTarget(portrait(), corner, out).take();
    for (const HologramEncoding e : {HologramEncoding::Phase, HologramEncoding::Complex, HologramEncoding::AmplitudeOnly}) {
        HologramSettings s;
        s.encoding = e;
        if (e != HologramEncoding::Phase) s.design.algorithm = "direct";
        const auto r = designHologram(p, s, &pool);
        ASSERT_TRUE(r.ok()) << hologramEncodingId(e) << ": " << r.message();
        const WaveDesignValidation& v = r.value().reconstruction;
        const WaveEnergyLedger& l = v.energy;
        EXPECT_NEAR(l.absorbed + l.window + l.outsideWindow, l.incident, 1e-9 * l.incident) << hologramEncodingId(e);
        EXPECT_NEAR(v.metrics.efficiency, l.signal / l.incident, 1e-12);
        for (const Amplitude& t : r.value().transmission) EXPECT_LE(std::abs(t), 1.0 + 1e-12);
        if (e == HologramEncoding::Phase) {
            EXPECT_LT(l.absorbed, 1e-9 * l.incident);
            EXPECT_GT(v.metrics.correlation, 0.9);
        } else if (e == HologramEncoding::Complex) {
            EXPECT_GT(l.absorbed, 0.1 * l.incident);
            EXPECT_GT(v.metrics.correlation, 0.9);
        } else {
            EXPECT_GT(v.metrics.correlation, 0.85);
            for (const Amplitude& t : r.value().transmission) {
                EXPECT_DOUBLE_EQ(t.imag(), 0.0);
                EXPECT_GE(t.real(), 0.0);
            }
            // The twin: the picture's power mirrored through the axis.
            double picture = 0.0, twin = 0.0;
            for (std::size_t j = 1; j < 128; ++j)
                for (std::size_t i = 1; i < 128; ++i)
                    if (p.target[i + 128 * j] > 1e-3) {
                        picture += v.intensity[i + 128 * j];
                        twin += v.intensity[(128 - i) + 128 * (128 - j)];
                    }
            EXPECT_NEAR(twin / picture, 1.0, 0.1);
            EXPECT_LT(v.metrics.efficiency, 1.0 / 16.0);
        }
    }
    WaveDesignProblem centred = p;
    HologramPlacement middle;
    middle.width = middle.height = 0.3 * window;
    centred.target = hologramTarget(portrait(), middle, out).take();
    HologramSettings amplitude;
    amplitude.encoding = HologramEncoding::AmplitudeOnly;
    amplitude.design.algorithm = "direct";
    EXPECT_FALSE(designHologram(centred, amplitude, &pool).ok());
    HologramSettings mismatched;
    mismatched.design.algorithm = "direct";
    EXPECT_FALSE(designHologram(p, mismatched, &pool).ok());  // direct makes no phase-only hologram
}

// The sensitivities follow the physics. At another wavelength the Fourier image is the same
// directions scaled: an off-axis picture's light moves to λ'/λ of its place (within 2 % of the
// offset). A relief scaled by s leaves |⟨t^s⟩|² of the light undiffracted, focused on the axis:
// the light in the 3 × 3 cells about the axis agrees with that prediction from the element's own
// phases (within 15 %: the cells hold about 87 % of the focused spot, and the picture's speckle
// adds a little). The off-axis picture keeps its shape and loses its light: the efficiency is
// highest at the design depth. Light arriving at an angle moves the picture by f sin θ.
TEST(WaveHolograms, TheSensitivitiesFollowThePhysics) {
    resonant::compute::ThreadPool pool(4);
    WaveDesignProblem p = lit(128);
    const WaveOutputGrid out = waveOutputGrid(p);
    const double window = 128 * out.dx;
    HologramPlacement place;
    place.width = place.height = 0.2 * window;
    place.centreX = 0.2 * window;
    p.target = hologramTarget(portrait(), place, out).take();
    const HologramResult r = designHologram(p, HologramSettings{}, &pool).take();
    const double from = 0.05 * window;
    const double x0 = centroidX(r.reconstruction, from);
    double tx = 0.0, ts = 0.0;  // the picture's own centroid (the portrait is brighter on one side)
    for (std::size_t j = 0; j < 128; ++j)
        for (std::size_t i = 0; i < 128; ++i) {
            ts += p.target[i + 128 * j];
            tx += p.target[i + 128 * j] * out.x(i);
        }
    EXPECT_NEAR(x0, tx / ts, 0.02 * place.centreX);
    for (double lambda : {590e-9, 680e-9}) {
        HologramCondition c;
        c.wavelength = lambda;
        c.phaseScale = 1.0;  // the same phase: only the geometry changes
        const WaveDesignValidation v = reconstructHologram(p, r.transmission, c, 3, 3, &pool, true).take();
        EXPECT_NEAR(centroidX(v, from), x0 * lambda / 633e-9, 0.02 * x0) << lambda;
    }
    for (double s : {0.8, 0.9, 1.1}) {
        HologramCondition c;
        c.depthScale = s;
        const WaveDesignValidation v = reconstructHologram(p, r.transmission, c, 3, 3, &pool, true).take();
        Amplitude mean(0.0, 0.0);
        for (double ph : r.phase) mean += std::polar(1.0, s * ph);
        mean /= static_cast<double>(r.phase.size());
        double axis = 0.0;
        for (std::size_t j = 63; j <= 65; ++j)
            for (std::size_t i = 63; i <= 65; ++i) axis += v.intensity[i + 128 * j];
        EXPECT_NEAR(axis / v.energy.incident, std::norm(mean), 0.15 * std::norm(mean)) << s;
    }
    // Tilted light turns the picture with it: in the lens's focal plane by f sin θ (θ in the
    // medium), within 2 % of the offset.
    for (double theta : {-1e-3, 1.5e-3}) {
        HologramCondition c;
        c.incidence = theta;
        const WaveDesignValidation v = reconstructHologram(p, r.transmission, c, 3, 3, &pool, true).take();
        EXPECT_NEAR(centroidX(v, from + 0.2 * std::sin(theta)) - x0, 0.2 * std::sin(theta), 0.02 * x0) << theta;
    }
    const auto sweep = hologramSensitivity(p, r.transmission, "depth", {0.8, 1.0, 1.2}, 3, 3, &pool);
    ASSERT_TRUE(sweep.ok()) << sweep.message();
    EXPECT_GT(sweep.value().points[1].efficiency, sweep.value().points[0].efficiency);
    EXPECT_GT(sweep.value().points[1].efficiency, sweep.value().points[2].efficiency);
    EXPECT_FALSE(hologramSensitivity(p, r.transmission, "temperature", {1.0}).ok());
}

// A Fresnel hologram (no lens, the picture 1 m away) is reconstructed by the engine's Fresnel
// transform, sharpest at its own distance; one too close for the single transform's sampling, or
// for the element's cells to carry an off-axis picture's spatial frequencies, is refused.
TEST(WaveHolograms, AFresnelHologramFocusesItsPictureAtItsDistance) {
    resonant::compute::ThreadPool pool(4);
    WaveDesignProblem p = lit(128, WaveDesignGeometry::Fresnel, 1.0);
    const WaveOutputGrid out = waveOutputGrid(p);
    HologramPlacement place;
    place.width = place.height = 0.45 * 128 * out.dx;
    p.target = hologramTarget(portrait(), place, out).take();
    const HologramResult r = designHologram(p, HologramSettings{}, &pool).take();
    EXPECT_GT(r.reconstruction.metrics.correlation, 0.8);
    EXPECT_NE(r.reconstruction.method.find("Fresnel"), std::string::npos) << r.reconstruction.method;
    const auto sweep = hologramSensitivity(p, r.transmission, "distance", {0.9, 1.0, 1.1}, 0, 3, &pool).take();
    EXPECT_GT(sweep.points[1].correlation, sweep.points[0].correlation + 0.1);
    EXPECT_GT(sweep.points[1].correlation, sweep.points[2].correlation + 0.1);
    WaveDesignProblem near = p;
    near.distance = 0.3;  // N dx²/λ = 0.445 m
    EXPECT_FALSE(designHologram(near, HologramSettings{}, &pool).ok());

    // Off the axis the element must also carry the picture's own spatial frequencies on top of the
    // Fresnel chirp: on 64 cells (N dx²/λ = 0.89 m) a picture reaching 0.3 of the window from the
    // axis needs z ≥ N dx²/λ / (1 − 2 × 0.3) = 2.2 m. At 1.5 m its design would alias and is
    // refused; at 2.5 m it is reconstructed.
    const auto offAxis = [&](double distance) {
        WaveDesignProblem q = lit(64, WaveDesignGeometry::Fresnel, distance);
        const WaveOutputGrid grid = waveOutputGrid(q);
        HologramPlacement up;
        up.width = up.height = 0.2 * 64 * grid.dx;
        up.centreY = 0.2 * 64 * grid.dx;
        q.target = hologramTarget(portrait(), up, grid).take();
        return q;
    };
    const resonant::Status refused = validateWaveDesignProblem(offAxis(1.5));
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("spatial frequencies"), std::string::npos) << refused.message();
    const auto far = designHologram(offAxis(2.5), HologramSettings{}, &pool);
    ASSERT_TRUE(far.ok()) << far.message();
    EXPECT_GT(far.value().reconstruction.metrics.correlation, 0.8);
}

// Numerical reproducibility: the same picture, settings and seed give the same element, bit for
// bit, whatever the threads; another seed another one.
TEST(WaveHolograms, TheSameHologramIsComputedTwice) {
    WaveDesignProblem p = lit(64);
    const WaveOutputGrid out = waveOutputGrid(p);
    HologramPlacement place;
    place.width = 0.45 * 64 * out.dx;
    place.height = place.width / 3.0;
    p.target = hologramTarget(word(), place, out).take();
    HologramSettings s;
    s.design.iterations = 20;
    s.design.initial = "random";
    resonant::compute::ThreadPool one(1), four(4);
    const HologramResult a = designHologram(p, s, &one).take();
    const HologramResult b = designHologram(p, s, &four).take();
    EXPECT_EQ(a.phase, b.phase);
    EXPECT_EQ(a.reconstruction.metrics.correlation, b.reconstruction.metrics.correlation);
    s.design.seed = 7;
    EXPECT_NE(designHologram(p, s, &four).take().phase, a.phase);
}

TEST(WaveHolograms, TheAlgorithmsAreListedWithWhatEachMakes) {
    const auto& list = hologramAlgorithms();
    ASSERT_GE(list.size(), 5u);
    bool gs = false, later = false;
    for (const HologramAlgorithmInfo& a : list) {
        EXPECT_FALSE(a.name.empty());
        EXPECT_FALSE(a.description.empty());
        EXPECT_FALSE(a.encodings.empty());
        if (a.id == "gerchberg-saxton") gs = a.available;
        if (!a.available) {
            later = true;
            EXPECT_FALSE(a.arrives.empty()) << a.id;
        }
    }
    EXPECT_TRUE(gs);
    EXPECT_TRUE(later);
    EXPECT_EQ(hologramEncodingFromId("complex").value(), HologramEncoding::Complex);
    EXPECT_FALSE(hologramEncodingFromId("binary").ok());
}
