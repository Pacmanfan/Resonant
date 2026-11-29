// The acoustic excitation and the load it puts on a structure's face (Prompt 30, Parts II.1,
// II.2 and III.1; REQ-CHAT-20261128-058, RES-BELL-004..006, ADR-000242). Every expectation is
// calculated here independently: closed forms, a numerical integral over a sphere, a finite
// difference, a fine trapezoid sum, and the largest absorption cross-section of a simple source.

#include "acoustics/SourceExcitation.h"
#include "coupling/AcousticLoading.h"
#include "coupling/CouplingModels.h"
#include "coupling/ElectricBell.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::coupling;

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

Medium air()
{
    Medium m;
    m.density = 1.204;
    m.soundSpeed = 343.2;
    return m;
}

Excitation source(Excitation::Model model, double f = 500.0)
{
    Excitation e;
    e.model = model;
    e.frequency = f;
    e.amplitude = 2.0;
    e.phase = 0.3;
    e.position = Vec3(0.1, -0.2, 0.3);
    e.direction = Vec3(0.2, 0.1, 1.0);
    return e;
}

// The power through a sphere of radius r about the source: the radial intensity integrated
// with a Gauss-Legendre rule in cos(theta) and a uniform rule in azimuth.
double powerThroughSphere(const Excitation& e, const Medium& m, double r)
{
    std::vector<double> x, w;
    gaussLegendre01(24, x, w);
    const int nPhi = 48;
    double power = 0.0;
    for (size_t i = 0; i < x.size(); ++i) {
        const double mu = 2.0 * x[i] - 1.0, sinT = std::sqrt(1.0 - mu * mu);
        for (int j = 0; j < nPhi; ++j) {
            const double phi = 2.0 * kPi * (j + 0.5) / nPhi;
            const Vec3 n(sinT * std::cos(phi), sinT * std::sin(phi), mu);
            power += excitationIntensity(e, m, e.frequency, e.position + r * n).dot(n) * (2.0 * w[i]) * (2.0 * kPi / nPhi) * r * r;
        }
    }
    return power;
}

// The static tip-load shape of a cantilever, (3 s^2 - s^3) / 2.
double staticShape(double s)
{
    return 0.5 * (3.0 * s * s - s * s * s);
}

ExposedFace face(const char* mounting = "baffle")
{
    ExposedFace f;
    f.origin = Vec3(0, 0, 0);
    f.axis = Vec3(1, 0, 0);
    f.normal = Vec3(0, 0, 1);
    f.length = 0.03;
    f.width = 0.01;
    f.mounting = mounting;
    return f;
}

}  // namespace

TEST(AcousticExcitation, AMonopoleSpreadsSphericallyAndCarriesItsPower)
{
    const Medium m = air();
    const Excitation e = source(Excitation::Model::Monopole);
    const double k = 2 * kPi * e.frequency / m.soundSpeed;
    for (double r : {0.05, 0.5, 3.0}) {
        const Vec3 x = e.position + r * Vec3(1, 2, -2).normalized();
        const Complex p = excitationPressure(e, m, e.frequency, x);
        // P = A e^{j phi} e^{-j k r} / r.
        EXPECT_NEAR(std::abs(p), e.amplitude / r, 1e-12 * e.amplitude / r);
        EXPECT_NEAR(std::arg(p * std::exp(kJ * (k * r - e.phase))), 0.0, 1e-9);
        // The far-field intensity |P|^2 / (2 rho c) holds at every distance for a monopole.
        EXPECT_NEAR(excitationIntensity(e, m, e.frequency, x).norm(), std::norm(p) / (2 * m.impedance()), 1e-9 * std::norm(p));
        // Its power through any sphere is 2 pi A^2 / (rho c).
        EXPECT_NEAR(powerThroughSphere(e, m, r), 2 * kPi * e.amplitude * e.amplitude / m.impedance(), 1e-9);
    }
    EXPECT_NEAR(excitationPower(e, m), 2 * kPi * 4.0 / (1.204 * 343.2), 1e-12);
}

TEST(AcousticExcitation, ADipoleRadiatesAThirdOfTheMonopolesPowerThroughEverySphere)
{
    const Medium m = air();
    const Excitation e = source(Excitation::Model::Dipole);
    const double third = 2 * kPi * e.amplitude * e.amplitude / (3 * m.impedance());
    EXPECT_NEAR(excitationPower(e, m), third, 1e-12);
    // The active power is the same in the near field (k r = 0.2) and far away (k r = 45): the
    // near-field term stores energy and carries none. The velocity is the exact gradient.
    for (double r : {0.02, 0.3, 5.0})
        EXPECT_NEAR(powerThroughSphere(e, m, r), third, 2e-6 * third) << r;
    // On the axis far away the pressure is A / r; across the axis it vanishes.
    const Vec3 d = e.direction.normalized();
    EXPECT_NEAR(std::abs(excitationPressure(e, m, e.frequency, e.position + 50.0 * d)), e.amplitude / 50.0, 1e-4 * e.amplitude / 50.0);
    const Vec3 across = d.cross(Vec3(1, 0, 0)).normalized();
    EXPECT_NEAR(std::abs(excitationPressure(e, m, e.frequency, e.position + 0.7 * across)), 0.0, 1e-12);
    // Behind, the sign is reversed.
    const Complex front = excitationPressure(e, m, e.frequency, e.position + 0.4 * d), back = excitationPressure(e, m, e.frequency, e.position - 0.4 * d);
    EXPECT_NEAR(std::abs(front + back), 0.0, 1e-12);
}

TEST(AcousticExcitation, TheParticleVelocityIsTheGradientOfThePressure)
{
    Medium m = air();
    m.attenuation = 0.4;  // the complex wavenumber is used throughout
    for (auto model : {Excitation::Model::Monopole, Excitation::Model::Dipole, Excitation::Model::PlaneWave}) {
        const Excitation e = source(model);
        const Vec3 x = e.position + Vec3(0.11, 0.07, 0.23);
        const Eigen::Vector3cd v = excitationVelocity(e, m, e.frequency, x);
        const double h = 1e-6, omega = 2 * kPi * e.frequency;
        for (int a = 0; a < 3; ++a) {
            Vec3 dx = Vec3::Zero();
            dx[a] = h;
            const Complex dp = (excitationPressure(e, m, e.frequency, x + dx) - excitationPressure(e, m, e.frequency, x - dx)) / (2 * h);
            const Complex expected = -dp / (kJ * omega * m.density);
            EXPECT_NEAR(std::abs(v[a] - expected), 0.0, 1e-6 * v.norm()) << toString(model) << " axis " << a;
        }
    }
    // A plane wave: p / v = rho c along its direction, and it decays as e^{-alpha d}.
    const Excitation w = source(Excitation::Model::PlaneWave);
    const Medium lossless = air();
    const Vec3 n = w.direction.normalized();
    const Vec3 x = w.position + Vec3(0.3, 0.1, 0.2);
    const Complex p = excitationPressure(w, lossless, w.frequency, x);
    const Eigen::Vector3cd v = excitationVelocity(w, lossless, w.frequency, x);
    EXPECT_NEAR(std::abs(p / n.cast<Complex>().dot(v) - lossless.impedance()), 0.0, 1e-9 * lossless.impedance());
    EXPECT_NEAR(std::abs(excitationPressure(w, m, w.frequency, w.position + 2.0 * n)), w.amplitude * std::exp(-0.8), 1e-12);
    EXPECT_EQ(excitationPower(w, lossless), 0.0);
}

TEST(AcousticExcitation, WaveformsAreHarmonicBurstsAndSweeps)
{
    Excitation e = source(Excitation::Model::Monopole, 200.0);
    e.phase = -kPi / 2;  // a sine: starts at zero
    // Harmonic: switched on at t = 0 and left on.
    EXPECT_EQ(waveformValue(e, -1e-3), 0.0);
    EXPECT_NEAR(waveformValue(e, 1.25e-3), 1.0, 1e-12);  // a quarter period
    EXPECT_TRUE(std::isinf(waveformEnd(e)));
    EXPECT_EQ(waveformFrequency(e, 10.0), 200.0);
    // Tone burst: the same, switched off at its duration.
    Excitation burst = e;
    burst.waveform = Excitation::Waveform::ToneBurst;
    burst.duration = 0.02;  // four periods
    ASSERT_TRUE(burst.validate().ok());
    EXPECT_NEAR(waveformValue(burst, 1.25e-3), 1.0, 1e-12);
    EXPECT_EQ(waveformValue(burst, 0.0201), 0.0);
    EXPECT_EQ(waveformEnd(burst), 0.02);
    // Sweep: the instantaneous frequency runs linearly from the start to the end, and the phase is
    // its integral: f(t) = (phase(t + h) - phase(t - h)) / (4 pi h), read from zero crossings here
    // by counting them: 200 -> 600 Hz over 1 s holds 400 periods.
    Excitation sweep = e;
    sweep.waveform = Excitation::Waveform::Sweep;
    sweep.duration = 1.0;
    sweep.endFrequency = 600.0;
    ASSERT_TRUE(sweep.validate().ok());
    EXPECT_EQ(waveformFrequency(sweep, 0.0), 200.0);
    EXPECT_NEAR(waveformFrequency(sweep, 0.25), 300.0, 1e-12);
    EXPECT_EQ(waveformFrequency(sweep, 1.0), 600.0);
    int crossings = 0;
    double previous = waveformValue(sweep, 1e-9);
    for (int i = 1; i <= 200000; ++i) {
        const double v = waveformValue(sweep, i * 5e-6 - 1e-9);
        crossings += (previous < 0.0) != (v < 0.0);
        previous = v;
    }
    EXPECT_NEAR(crossings, 800, 1);  // two per period, 400 periods
    // What is not a waveform is refused.
    Excitation bad = burst;
    bad.duration = 0.0;
    EXPECT_FALSE(bad.validate().ok());
    bad = sweep;
    bad.endFrequency = bad.frequency;
    EXPECT_FALSE(bad.validate().ok());
    bad = e;
    bad.duration = 1.0;
    EXPECT_FALSE(bad.validate().ok());
}

TEST(AcousticExcitation, ATransientArrivesAfterItsTravelTimeAndSettlesToTheHarmonicField)
{
    const Medium m = air();
    for (auto model : {Excitation::Model::Monopole, Excitation::Model::Dipole, Excitation::Model::PlaneWave}) {
        Excitation e = source(model, 400.0);
        e.phase = 0.0;
        auto signal = ExcitationSignal::create(e, m);
        ASSERT_TRUE(signal.ok()) << signal.message();
        const Vec3 x = e.position + Vec3(0.2, 0.1, 0.6);
        const double delay = signal.value().delay(x);
        if (model != Excitation::Model::PlaneWave)
            EXPECT_NEAR(delay, (x - e.position).norm() / m.soundSpeed, 1e-15);
        else
            EXPECT_NEAR(delay, (x - e.position).dot(e.direction.normalized()) / m.soundSpeed, 1e-15);
        // Nothing before the sound arrives.
        EXPECT_EQ(signal.value().pressure(x, 0.999 * delay), 0.0) << toString(model);
        // After it, the harmonic field Re{P e^{j omega t}} (with phase 0 the dipole's near-field
        // integral has no constant of integration).
        const Complex p = excitationPressure(e, m, e.frequency, x);
        for (double t : {delay + 1.3e-3, delay + 0.0107, delay + 0.2503}) {
            const double harmonic = std::real(p * std::exp(kJ * 2.0 * kPi * e.frequency * t));
            EXPECT_NEAR(signal.value().pressure(x, t), harmonic, 2e-6 * std::abs(p)) << toString(model) << " t " << t;
        }
    }
    // A tone burst passes and leaves silence; a dipole's burst of whole periods leaves none of its near field either.
    Excitation burst = source(Excitation::Model::Dipole, 400.0);
    burst.phase = 0.0;
    burst.waveform = Excitation::Waveform::ToneBurst;
    burst.duration = 0.01;  // four periods
    auto signal = ExcitationSignal::create(burst, m);
    ASSERT_TRUE(signal.ok());
    const Vec3 x = burst.position + 0.5 * burst.direction.normalized();
    EXPECT_GT(std::abs(signal.value().pressure(x, signal.value().delay(x) + 0.004)), 0.1);
    EXPECT_NEAR(signal.value().pressure(x, signal.value().delay(x) + 0.0101), 0.0, 1e-6);
    // An attenuating medium has no single delay: refused, with the reason.
    Medium lossy = m;
    lossy.attenuation = 0.1;
    auto refused = ExcitationSignal::create(burst, lossy);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("lossless"), std::string::npos);
}

// A plane wave at normal incidence: every point of the face meets the same pressure, so
// F = -gamma P b L integral phi ds with integral (3 s^2 - s^3) / 2 ds = 3/8, exactly.
TEST(AcousticLoading, AUniformPressureGivesTheClosedFormGeneralizedForce)
{
    const Medium m = air();
    Excitation e = source(Excitation::Model::PlaneWave);
    e.position = Vec3(0, 0, 0);
    e.direction = Vec3(0, 0, -1);
    for (const char* mounting : {"baffle", "housing"}) {
        const ExposedFace f = face(mounting);
        auto load = faceLoad(e, m, e.frequency, f, staticShape);
        ASSERT_TRUE(load.ok()) << load.message();
        const double gamma = std::string(mounting) == "baffle" ? 2.0 : 1.0;
        const Complex p = std::polar(e.amplitude, e.phase);
        EXPECT_NEAR(load.value().shapeArea, 0.375 * 0.03 * 0.01, 1e-18);
        EXPECT_NEAR(std::abs(load.value().generalizedForce + gamma * p * 0.375 * 0.03 * 0.01), 0.0, 1e-16);
        EXPECT_NEAR(std::abs(load.value().netForce + gamma * p * 0.03 * 0.01), 0.0, 1e-16);
        EXPECT_NEAR(std::abs(load.value().uniformGeneralizedForce - load.value().generalizedForce), 0.0, 1e-16);
        EXPECT_NEAR(load.value().nonUniformity, 0.0, 1e-14);
        EXPECT_NEAR(std::abs(load.value().blockedPressure - gamma * p), 0.0, 1e-14);
        // The incident intensity |P|^2 / (2 rho c), all of it into the face.
        EXPECT_NEAR(load.value().incidentIntensity, e.amplitude * e.amplitude / (2 * m.impedance()), 1e-12);
        EXPECT_NEAR(load.value().incidentPower, load.value().incidentIntensity * 3e-4, 1e-18);
    }
}

// A plane wave at 60 degrees from the normal and a high frequency: the phase runs along the face,
// and the force is -gamma A b L integral phi(s) e^{-j k sin(theta) L s} ds - here by a fine
// trapezoid sum. The uniform-pressure value is visibly different, and the result says so.
TEST(AcousticLoading, AnObliqueWaveIsIntegratedWithItsPhaseAlongTheFace)
{
    const Medium m = air();
    Excitation e = source(Excitation::Model::PlaneWave, 8000.0);
    e.phase = 0.0;
    const double theta = kPi / 3;
    e.position = Vec3(0, 0, 0);
    e.direction = Vec3(std::sin(theta), 0, -std::cos(theta));
    const ExposedFace f = face();
    const double k = 2 * kPi * e.frequency / m.soundSpeed;
    Complex integral = 0.0;
    const int n = 200000;
    for (int i = 0; i <= n; ++i) {
        const double s = double(i) / n;
        integral += (i == 0 || i == n ? 0.5 : 1.0) * staticShape(s) * std::exp(-kJ * k * std::sin(theta) * f.length * s) / double(n);
    }
    const Complex expected = -2.0 * e.amplitude * f.width * f.length * integral;
    auto coarse = faceLoad(e, m, e.frequency, f, staticShape, 4, 1), fine = faceLoad(e, m, e.frequency, f, staticShape, 16, 2);
    ASSERT_TRUE(coarse.ok() && fine.ok());
    EXPECT_NEAR(std::abs(fine.value().generalizedForce - expected), 0.0, 1e-9 * std::abs(expected));
    // The quadrature converges: four points along are already within a percent, sixteen at rounding.
    EXPECT_LT(std::abs(coarse.value().generalizedForce - expected), 1e-2 * std::abs(expected));
    EXPECT_GT(std::abs(coarse.value().generalizedForce - expected), std::abs(fine.value().generalizedForce - expected));
    // The declared approximation is off by tens of percent here, and the non-uniformity is of order one.
    EXPECT_GT(std::abs(fine.value().uniformGeneralizedForce - expected), 0.1 * std::abs(expected));
    EXPECT_GT(fine.value().nonUniformity, 0.5);
    // Only the normal component of the intensity enters the face.
    EXPECT_NEAR(fine.value().incidentIntensity, e.amplitude * e.amplitude / (2 * m.impedance()) * std::cos(theta), 1e-12);
}

TEST(AcousticLoading, APointSourceLoadsTheFaceUnevenlyWhenNearAndLikeAPlaneWaveWhenFar)
{
    const Medium m = air();
    const ExposedFace f = face();
    Excitation e = source(Excitation::Model::Monopole, 224.0);
    e.phase = 0.0;
    // Far: 20 m above the middle. The pressure there is A / r, uniform to 1e-4 (the phase across the face).
    e.position = f.centre() + Vec3(0, 0, 20.0);
    auto far = faceLoad(e, m, e.frequency, f, staticShape);
    ASSERT_TRUE(far.ok());
    EXPECT_NEAR(std::abs(far.value().generalizedForce), 2.0 * (e.amplitude / 20.0) * 0.375 * 3e-4, 1e-6 * std::abs(far.value().generalizedForce));
    EXPECT_LT(far.value().nonUniformity, 1e-4);
    // Near: 4 cm above the root. The tip, where the shape is largest, is farther from the source than
    // the middle is, so the true force is smaller than the uniform-pressure value; both are reported.
    e.position = Vec3(0.0, 0, 0.04);
    auto near = faceLoad(e, m, e.frequency, f, staticShape);
    ASSERT_TRUE(near.ok());
    EXPECT_GT(near.value().nonUniformity, 0.05);
    EXPECT_LT(std::abs(near.value().generalizedForce), 0.97 * std::abs(near.value().uniformGeneralizedForce));
    // The force by a fine midpoint sum over the face, written out here.
    Complex sum = 0.0;
    const int na = 400, nb = 40;
    for (int i = 0; i < na; ++i)
        for (int j = 0; j < nb; ++j) {
            const double s = (i + 0.5) / na, t = (j + 0.5) / nb - 0.5;
            const Vec3 x(s * f.length, t * f.width, 0.0);
            const double r = (x - e.position).norm();
            sum += -2.0 * e.amplitude * std::exp(-kJ * 2.0 * kPi * e.frequency / m.soundSpeed * r) / r * staticShape(s) * f.length * f.width / double(na * nb);
        }
    EXPECT_NEAR(std::abs(near.value().generalizedForce - sum), 0.0, 1e-5 * std::abs(sum));
    // Refused: a source behind the face, a wave travelling away from it, a face open on both sides.
    e.position = Vec3(0.015, 0, -0.5);
    EXPECT_FALSE(faceLoad(e, m, e.frequency, f, staticShape).ok());
    Excitation wave = source(Excitation::Model::PlaneWave);
    wave.direction = Vec3(0, 0, 1);
    EXPECT_FALSE(faceLoad(wave, m, wave.frequency, f, staticShape).ok());
    ExposedFace open = f;
    open.mounting = "free";
    e.position = Vec3(0.015, 0, 0.5);
    auto refused = faceLoad(e, m, e.frequency, open, staticShape);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("no net"), std::string::npos);
}

// Reciprocity of load and radiation. A resonator at resonance moves with v = F / (c + R_rad). The
// power it takes from the field into its own damping c, 1/2 c |v|^2, is largest when c = R_rad:
// |F|^2 / (8 R_rad). For a simple source in a baffle that is I lambda^2 / (2 pi), in free space
// I lambda^2 / (4 pi) - the classical largest absorption cross-section, which contains neither the
// face's size nor its shape. Load (pressure doubling, the shape's area) and radiation (rho c k^2
// S^2 / 2 pi) are computed separately here and must agree with it.
TEST(AcousticLoading, AMatchedResonatorAbsorbsTheLargestCrossSectionOfASimpleSource)
{
    const Medium m = air();
    Excitation e = source(Excitation::Model::PlaneWave, 224.0);
    e.position = Vec3(0, 0, 0);
    e.direction = Vec3(0, 0, -1);
    const double intensity = e.amplitude * e.amplitude / (2 * m.impedance());
    const double lambda = m.soundSpeed / e.frequency;
    for (const char* mounting : {"baffle", "housing"}) {
        const ExposedFace f = face(mounting);
        auto load = faceLoad(e, m, e.frequency, f, staticShape);
        ASSERT_TRUE(load.ok());
        auto radiation = faceRadiation(m, e.frequency, f, load.value().shapeArea);
        ASSERT_TRUE(radiation.ok()) << radiation.message();
        const double absorbed = std::norm(load.value().generalizedForce) / (8.0 * radiation.value().resistance);
        const double crossSection = lambda * lambda / ((std::string(mounting) == "baffle" ? 2.0 : 4.0) * kPi);
        EXPECT_NEAR(absorbed, intensity * crossSection, 1e-9 * absorbed) << mounting;
        // Far more than the intensity times the face's own area: a resonant absorber collects from
        // a region of the size of the wavelength. The "incident power" on the face is a reference, not a bound.
        EXPECT_GT(absorbed, 100.0 * load.value().incidentPower);
        // The radiated power of the moving face: 1/2 R |v|^2 = rho c k^2 |U|^2 / (4 pi or 8 pi), U = v S.
        const double v = 1e-3, k = 2 * kPi / lambda, u = v * load.value().shapeArea;
        EXPECT_NEAR(0.5 * radiation.value().resistance * v * v,
                    m.impedance() * k * k * u * u / ((std::string(mounting) == "baffle" ? 4.0 : 8.0) * kPi), 1e-18);
        EXPECT_GT(radiation.value().addedMassEstimate, 0.0);
        EXPECT_NEAR(radiation.value().compactness, k * f.length, 1e-12);
    }
    // A face that is not short against the wavelength has no simple-source resistance: refused.
    auto refused = faceRadiation(m, 20000.0, face(), 1e-4);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("k L"), std::string::npos);
}

TEST(AcousticLoading, TheTransientForceSettlesToTheHarmonicOne)
{
    const Medium m = air();
    const ExposedFace f = face();
    Excitation e = source(Excitation::Model::Monopole, 224.0);
    e.phase = 0.0;
    e.position = Vec3(0.0, 0.0, 0.08);
    auto harmonic = faceLoad(e, m, e.frequency, f, staticShape);
    auto transient = FaceLoadSignal::create(e, m, f, staticShape);
    ASSERT_TRUE(harmonic.ok() && transient.ok()) << transient.message();
    // The sound reaches the root first and the tip last.
    EXPECT_NEAR(transient.value().firstArrival(), 0.08 / m.soundSpeed, 2e-6);
    EXPECT_GT(transient.value().lastArrival(), transient.value().firstArrival());
    EXPECT_LT(transient.value().lastArrival(), std::hypot(0.08, 0.03, 0.005) / m.soundSpeed);
    EXPECT_EQ(transient.value().force(0.5 * transient.value().firstArrival()), 0.0);
    for (double t : {0.003, 0.0101, 0.5}) {
        const double expected = std::real(harmonic.value().generalizedForce * std::exp(kJ * 2.0 * kPi * e.frequency * t));
        EXPECT_NEAR(transient.value().force(t), expected, 1e-12 * std::abs(harmonic.value().generalizedForce) + 1e-18) << t;
        EXPECT_NEAR(transient.value().centrePressure(t), std::real(harmonic.value().centrePressure * std::exp(kJ * 2.0 * kPi * e.frequency * t)), 1e-12);
    }
}

TEST(AcousticLoading, GaussLegendreIntegratesPolynomialsExactly)
{
    std::vector<double> x, w;
    for (int n : {1, 2, 5, 16}) {
        gaussLegendre01(n, x, w);
        double sum = 0.0, high = 0.0;
        for (size_t i = 0; i < x.size(); ++i) {
            sum += w[i];
            high += w[i] * std::pow(x[i], 2 * n - 1);
        }
        EXPECT_NEAR(sum, 1.0, 1e-14);
        EXPECT_NEAR(high, 1.0 / (2 * n), 1e-14) << n;  // integral of s^(2n-1) on 0..1
    }
}
