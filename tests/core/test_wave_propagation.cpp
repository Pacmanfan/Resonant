// Scalar wave propagation against analytical solutions (REQ-CHAT-20261206-022, RES-WOPT-002,
// -004, -005, -014; prompt section 29.3): a Gaussian beam's width, Gouy phase and power; the
// Airy pattern in a lens's focal plane; a slit's Fresnel pattern against the Fresnel integrals;
// a rectangle's far-field zeros; the method recommendation; and the refusal of an undersampled
// request.
#include "compute/ThreadPool.h"
#include "optics/WavePropagation.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

// A Gaussian beam's waist in the plane z = 0: U = √(2P/(πw₀²)) exp(−r²/w₀²), power P.
WaveField gaussianWaist(std::size_t n, double dx, double wavelength, double w0, double power = 1e-3) {
    WaveField f = WaveField::zeros(n, n, dx, dx, wavelength).take();
    const double amplitude = std::sqrt(2.0 * power / (kPi * w0 * w0));
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double r2 = f.x(i) * f.x(i) + f.y(j) * f.y(j);
            f.at(i, j) = amplitude * std::exp(-r2 / (w0 * w0));
        }
    return f;
}

// The 1/e² radius from the second moment: w = 2√⟨x²⟩.
double secondMomentRadius(const WaveField& f) {
    double sum = 0.0, moment = 0.0;
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double p = std::norm(f.at(i, j));
            sum += p;
            moment += p * f.x(i) * f.x(i);
        }
    return 2.0 * std::sqrt(moment / sum);
}

// The fraction of a pixel inside a disc of radius R centred on the axis (4 × 4 supersampling),
// so that the aperture's edge is not a staircase.
double discCoverage(double x, double y, double pitch, double radius) {
    int inside = 0;
    for (int a = 0; a < 4; ++a)
        for (int b = 0; b < 4; ++b) {
            const double px = x + (a - 1.5) * pitch / 4.0, py = y + (b - 1.5) * pitch / 4.0;
            if (px * px + py * py <= radius * radius) ++inside;
        }
    return inside / 16.0;
}

// The Fresnel integrals C(u) = ∫₀ᵘ cos(πt²/2) dt and S(u) by Simpson's rule (fine enough for
// 1e-9 over |u| < 20).
void fresnelIntegrals(double u, double& c, double& s) {
    const int steps = 20000;
    const double h = u / steps;
    c = s = 0.0;
    for (int k = 0; k <= steps; ++k) {
        const double t = k * h;
        const double w = (k == 0 || k == steps) ? 1.0 : (k % 2 ? 4.0 : 2.0);
        c += w * std::cos(kPi * t * t / 2.0);
        s += w * std::sin(kPi * t * t / 2.0);
    }
    c *= h / 3.0;
    s *= h / 3.0;
}

}  // namespace

// A Gaussian beam (w₀ = 100 µm, λ = 633 nm, Rayleigh range 49.6 mm) propagated 100 mm by the
// recommended method: the angular spectrum. Its width follows w(z) = w₀√(1+(z/z_R)²) within
// 0.5 %, its axial phase is kz − arctan(z/z_R) (the Gouy phase) within 0.01 rad, and the power is
// kept to 1e-9 (nothing reaches the window's edge).
TEST(WavePropagation, AGaussianBeamSpreadsAndGainsItsGouyPhaseAsTheoryPredicts) {
    const double lambda = 633e-9, w0 = 100e-6, z = 0.1;
    const WaveField waist = gaussianWaist(512, 4e-6, lambda, w0);
    PropagationRequest request;
    request.distance = z;
    resonant::compute::ThreadPool pool(4);
    request.pool = &pool;
    const auto result = propagate(waist, request);
    ASSERT_TRUE(result.ok()) << result.message();
    const PropagationResult& r = result.value();
    EXPECT_EQ(r.method, PropagationMethod::AngularSpectrum);
    EXPECT_FALSE(r.choice.empty());
    EXPECT_TRUE(r.diagnostics.reliable);
    const double zR = kPi * w0 * w0 / lambda;
    const double expected = w0 * std::sqrt(1.0 + (z / zR) * (z / zR));
    EXPECT_NEAR(secondMomentRadius(r.field), expected, 0.005 * expected);
    const double k = 2.0 * kPi / lambda;
    const double phase = std::arg(r.field.at(256, 256));
    const double theory = std::remainder(k * z - std::atan(z / zR), 2.0 * kPi);
    EXPECT_NEAR(std::remainder(phase - theory, 2.0 * kPi), 0.0, 0.01);
    EXPECT_NEAR(r.diagnostics.outputPower, r.diagnostics.inputPower, 1e-9 * r.diagnostics.inputPower);
    EXPECT_DOUBLE_EQ(r.field.z, z);
}

// The same beam 1 m away (20 Rayleigh ranges): an angular-spectrum grid would have to hold a
// 4 mm beam at 4 µm pitch, more than the memory allowed here, so the Fresnel single transform is
// recommended; its scaled output (pitch λz/(N dx)) has the theoretical width within 1 %, and the
// Fresnel transfer function, asked for at 10 mm where it is adequately sampled (λz/L = 3.1 µm), agrees with
// the angular spectrum to 1e-4 of the peak.
TEST(WavePropagation, FarAwayTheSingleTransformIsChosenAndAgreesWithTheory) {
    const double lambda = 633e-9, w0 = 100e-6;
    const WaveField waist = gaussianWaist(512, 4e-6, lambda, w0);
    const auto recommendation = recommendPropagation(waist, 1.0, std::size_t(1) << 20);
    EXPECT_EQ(recommendation.method, PropagationMethod::FresnelSingleTransform) << recommendation.reason;
    PropagationRequest request;
    request.distance = 1.0;
    request.maxSamples = std::size_t(1) << 20;
    const auto far = propagate(waist, request);
    ASSERT_TRUE(far.ok()) << far.message();
    EXPECT_EQ(far.value().method, PropagationMethod::FresnelSingleTransform);
    EXPECT_NEAR(far.value().field.dx, lambda * 1.0 / (512 * 4e-6), 1e-12);
    const double zR = kPi * w0 * w0 / lambda;
    const double expected = w0 * std::sqrt(1.0 + (1.0 / zR) * (1.0 / zR));
    EXPECT_NEAR(secondMomentRadius(far.value().field), expected, 0.01 * expected);
    EXPECT_NEAR(far.value().diagnostics.outputPower, far.value().diagnostics.inputPower, 1e-6 * far.value().diagnostics.inputPower);

    PropagationRequest exact, paraxial;
    exact.distance = paraxial.distance = 0.01;
    exact.method = PropagationMethod::AngularSpectrum;
    exact.padding = paraxial.padding = 1;
    paraxial.method = PropagationMethod::FresnelTransferFunction;
    const auto a = propagate(waist, exact), b = propagate(waist, paraxial);
    ASSERT_TRUE(a.ok()) << a.message();
    ASSERT_TRUE(b.ok()) << b.message();
    const double peak = std::sqrt(a.value().field.peakIrradiance());
    double worst = 0.0;
    for (std::size_t k = 0; k < a.value().field.u.size(); ++k)
        worst = std::max(worst, std::abs(a.value().field.u[k] - b.value().field.u[k]));
    EXPECT_LT(worst, 1e-4 * peak);
}

// A uniformly lit disc (D = 1 mm, λ = 500 nm) in the back focal plane of a lens (f = 100 mm):
// the Airy pattern I(r) = I₀ [2J₁(v)/v]², v = πDr/(λf), first zero at 1.22 λf/D = 61 µm. The
// computed profile agrees with it to 1 % of the peak along the axis out past the second ring.
TEST(WavePropagation, ALensMakesTheAiryPatternOfACircularAperture) {
    const double lambda = 500e-9, D = 1e-3, f = 0.1, dx = 4e-6;
    const std::size_t n = 2048;
    WaveField aperture = WaveField::zeros(n, n, dx, dx, lambda).take();
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) aperture.at(i, j) = discCoverage(aperture.x(i), aperture.y(j), dx, D / 2.0);
    resonant::compute::ThreadPool pool(4);
    const auto focal = lensFourierTransform(aperture, f, &pool);
    ASSERT_TRUE(focal.ok()) << focal.message();
    const WaveField& out = focal.value().field;
    EXPECT_NEAR(out.dx, lambda * f / (n * dx), 1e-15);
    const double peak = std::norm(out.at(n / 2, n / 2));
    double worst = 0.0;
    for (std::size_t i = n / 2 + 1; i < n / 2 + 40; ++i) {
        const double r = out.x(i);
        const double v = kPi * D * r / (lambda * f);
        const double airy = std::pow(2.0 * std::cyl_bessel_j(1.0, v) / v, 2.0);
        worst = std::max(worst, std::abs(std::norm(out.at(i, n / 2)) / peak - airy));
    }
    EXPECT_LT(worst, 0.01);
    EXPECT_NEAR(focal.value().diagnostics.outputPower, focal.value().diagnostics.inputPower,
                1e-9 * focal.value().diagnostics.inputPower);
}

// A slit 1 mm wide (uniform along y, so the periodic window makes it infinitely long) seen 0.5 m
// away at λ = 600 nm (Fresnel number 0.42): the angular spectrum's x profile matches the Fresnel
// integrals' I/I₀ = ½{[C(α₂) − C(α₁)]² + [S(α₂) − S(α₁)]²} to 1 % of the incident irradiance.
TEST(WavePropagation, ASlitsFresnelPatternMatchesTheFresnelIntegrals) {
    const double lambda = 600e-9, a = 1e-3, z = 0.5, dx = 2e-6;
    const std::size_t nx = 8192, ny = 8;
    WaveField slit = WaveField::zeros(nx, ny, dx, dx, lambda).take();
    for (std::size_t j = 0; j < ny; ++j)
        for (std::size_t i = 0; i < nx; ++i) {
            const double x = slit.x(i);
            const double lo = std::max(x - dx / 2, -a / 2), hi = std::min(x + dx / 2, a / 2);
            slit.at(i, j) = std::max(0.0, hi - lo) / dx;  // the pixel's share of the opening
        }
    PropagationRequest request;
    request.distance = z;
    request.method = PropagationMethod::AngularSpectrum;
    const auto result = propagate(slit, request);
    ASSERT_TRUE(result.ok()) << result.message();
    const double scale = std::sqrt(2.0 / (lambda * z));
    double worst = 0.0;
    for (std::size_t i = nx / 2 - 600; i <= nx / 2 + 600; i += 7) {
        const double x = result.value().field.x(i);
        double c1, s1, c2, s2;
        fresnelIntegrals(scale * (-a / 2 - x), c1, s1);
        fresnelIntegrals(scale * (a / 2 - x), c2, s2);
        const double theory = 0.5 * ((c2 - c1) * (c2 - c1) + (s2 - s1) * (s2 - s1));
        worst = std::max(worst, std::abs(std::norm(result.value().field.at(i, 0)) - theory));
    }
    EXPECT_LT(worst, 0.01);
}

// A rectangle 0.4 × 0.2 mm (160 × 80 samples), 20 m away at 500 nm (Fresnel numbers 0.004 and 0.001): Fraunhofer is
// recommended when the angular spectrum would need too large a grid, and the first zeros lie at
// λz/a = 25 mm and 50 mm within one output sample.
TEST(WavePropagation, ARectanglesFarFieldHasItsZerosWhereTheorySaysAndFraunhoferIsChosen) {
    const double lambda = 500e-9, ax = 0.4e-3, ay = 0.2e-3, z = 20.0, dx = 2.5e-6;
    const std::size_t n = 1024;
    WaveField rectangle = WaveField::zeros(n, n, dx, dx, lambda).take();
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i)
            if (std::abs(rectangle.x(i)) < ax / 2 && std::abs(rectangle.y(j)) < ay / 2) rectangle.at(i, j) = 1.0;
    PropagationRequest request;
    request.distance = z;
    request.maxSamples = std::size_t(1) << 22;
    const auto result = propagate(rectangle, request);
    ASSERT_TRUE(result.ok()) << result.message();
    EXPECT_EQ(result.value().method, PropagationMethod::Fraunhofer) << result.value().choice;
    const WaveField& out = result.value().field;
    // The first minimum along x beyond the centre.
    std::size_t i = n / 2 + 1;
    while (i + 1 < n && std::norm(out.at(i + 1, n / 2)) < std::norm(out.at(i, n / 2))) ++i;
    EXPECT_NEAR(out.x(i), lambda * z / ax, out.dx);
    std::size_t j = n / 2 + 1;
    while (j + 1 < n && std::norm(out.at(n / 2, j + 1)) < std::norm(out.at(n / 2, j))) ++j;
    EXPECT_NEAR(out.y(j), lambda * z / ay, out.dy);
}

// A plane wave tilted so steeply that its phase advances 0.95π per sample is undersampled: the
// request is refused with the reason and the change that fixes it; accepted as unreliable it is
// computed and marked so.
TEST(WavePropagation, AnUndersampledFieldIsRefusedOrMarkedUnreliable) {
    const double lambda = 500e-9, dx = 1e-6;
    WaveField tilted = WaveField::zeros(256, 256, dx, dx, lambda).take();
    for (std::size_t j = 0; j < 256; ++j)
        for (std::size_t i = 0; i < 256; ++i) tilted.at(i, j) = std::polar(1.0, 0.95 * kPi * static_cast<double>(i));
    PropagationRequest request;
    request.distance = 1e-3;
    request.method = PropagationMethod::AngularSpectrum;
    const auto refused = propagate(tilted, request);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("undersampled"), std::string::npos) << refused.message();
    request.acceptUnreliable = true;
    const auto marked = propagate(tilted, request);
    ASSERT_TRUE(marked.ok()) << marked.message();
    EXPECT_FALSE(marked.value().diagnostics.reliable);
    EXPECT_EQ(marked.value().model.validity.rfind("UNRELIABLE", 0), 0u);
}

// A Fresnel transfer function asked for at a distance where its kernel is undersampled
// (pitch finer than λz/L) fails its sampling check rather than returning a plausible picture.
TEST(WavePropagation, TheFresnelTransferFunctionRefusesALongDistance) {
    const WaveField waist = gaussianWaist(256, 2e-6, 633e-9, 50e-6);
    PropagationRequest request;
    request.distance = 0.5;  // λz/L = 633e-9 · 0.5 / 512e-6 = 0.62 mm ≫ 2 µm
    request.method = PropagationMethod::FresnelTransferFunction;
    request.padding = 1;
    const auto result = propagate(waist, request);
    ASSERT_FALSE(result.ok());
    EXPECT_NE(result.message().find("λz/L"), std::string::npos) << result.message();
}

// The axial scan and the cross-section sum the angular spectrum plane by plane; the full
// propagation transforms the whole plane. A converging beam computed both ways agrees.
TEST(WavePropagation, TheScansAgreeWithTheFullPropagationPlaneByPlane) {
    // A Gaussian beam converging to a focus 40 mm away (a thin lens's phase on it).
    const double lambda = 633e-9, focal = 0.04;
    WaveField f = gaussianWaist(192, 4e-6, lambda, 0.15e-3);
    const double k = 2.0 * kPi / lambda;
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i)
            f.at(i, j) *= std::polar(1.0, -k * (f.x(i) * f.x(i) + f.y(j) * f.y(j)) / (2.0 * focal));
    resonant::compute::ThreadPool pool(3);
    const auto scan = axialScan(f, 0.01, 0.06, 26, 2, &pool);
    ASSERT_TRUE(scan) << scan.message();
    const auto section = crossSection(f, 0.01, 0.06, 26, 2, &pool);
    ASSERT_TRUE(section) << section.message();
    for (std::size_t q : {std::size_t(0), std::size_t(12), std::size_t(25)}) {
        PropagationRequest request;
        request.distance = scan.value().z[q];
        request.method = PropagationMethod::AngularSpectrum;
        request.padding = 2;
        request.acceptUnreliable = true;  // the same grid as the scans, whatever the checks say
        const auto full = propagate(f, request);
        ASSERT_TRUE(full) << full.message();
        const WaveField& plane = full.value().field;
        const double peak = plane.peakIrradiance();
        EXPECT_NEAR(scan.value().irradiance[q], std::norm(plane.at(plane.nx / 2, plane.ny / 2)), 1e-9 * peak);
        for (std::size_t i = 0; i < plane.nx; i += 7)
            EXPECT_NEAR(section.value().irradiance[q * section.value().nx + i], std::norm(plane.at(i, plane.ny / 2)), 1e-9 * peak);
    }
    // The beam's focus: a Gaussian focused by a lens has its waist slightly before f, at
    // f / (1 + (f/z_R)²) with z_R its Rayleigh range at the lens.
    const double zR = kPi * 0.15e-3 * 0.15e-3 / lambda;
    const double expected = focal / (1.0 + (focal / zR) * (focal / zR));
    EXPECT_NEAR(scan.value().peakDistance, expected, 0.01 * expected);
}
