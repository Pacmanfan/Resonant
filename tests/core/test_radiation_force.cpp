// The acoustic radiation force on small spheres (REQ-CHAT-20261130-013, Prompt 40 stage 4a,
// RES-VMF-030..033). Every expected value is written out here, independently of the code under test:
// the textbook second derivatives of a monopole and the Helmholtz identity, finite differences of the
// pressure, the one-dimensional standing wave's closed forms, Bruus's contrast factor of polystyrene in
// water and King's (1934) travelling-wave force on a rigid sphere.
#include "acoustics/FieldEvaluator.h"
#include "acoustics/PlaneWaveField.h"
#include "coupling/AcousticRadiationForce.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>

using namespace resonant;
using namespace resonant::acoustics;
using namespace resonant::coupling;

namespace {

constexpr double kPi = 3.14159265358979323846;
const double kC = 340.0, kRho = 1.2, kF = 34000.0, kLambda = kC / kF;  // wavelength exactly 0.01 m

Medium gas()
{
    Medium m;
    m.name = "Test gas";
    m.soundSpeed = kC;
    m.density = kRho;
    return m;
}

PointSource monopole(const Vec3& position, Complex amplitude, double frequency = kF)
{
    PointSource s;
    s.position = position;
    s.frequencyHz = frequency;
    s.amplitude = amplitude;
    s.radius = 1e-4;
    return s;
}

FieldEvaluator freeField(const std::vector<PointSource>& sources, double frequency, const Medium& medium, bool attenuation = false)
{
    PropagationOptions options;
    options.includeAttenuation = attenuation;
    return FieldEvaluator(sources, frequency, medium, std::make_shared<FreeFieldModel>(options));
}

double maxAbs(const Eigen::Matrix3cd& m)
{
    return m.cwiseAbs().maxCoeff();
}

}  // namespace

// --- RES-VMF-030: second derivatives -------------------------------------------------------------

TEST(FieldDerivatives, TheSecondDerivativesOfAMonopoleAreTheClosedFormAndSatisfyHelmholtz)
{
    const Vec3 origin(0.01, -0.02, 0.005);
    const Complex A = std::polar(3.0, 0.4);
    const FieldEvaluator field = freeField({monopole(origin, A)}, kF, gas());
    ASSERT_TRUE(field.providesSecondDerivatives());
    const double k = 2.0 * kPi / kLambda;
    for (const double r : {0.004, 0.05, 0.7}) {
        const Vec3 n = Vec3(1.0, -2.0, 2.0).normalized();
        const FieldDerivatives d = field.derivatives(origin + r * n);
        // G = A exp(-j k r) / r; grad G = -(j k + 1/r) G n;
        // d2G/dx_i dx_j = [(3 + 3 j k r - k^2 r^2) n_i n_j - (1 + j k r) delta_ij] G / r^2.
        const Complex jk(0.0, k);
        const Complex G = A * std::exp(-jk * r) / r;
        const Eigen::Vector3cd nc = n.cast<Complex>();
        const Eigen::Vector3cd grad = -(jk + 1.0 / r) * G * nc;
        const Eigen::Matrix3cd H = ((3.0 + 3.0 * jk * r - k * k * r * r) * (nc * nc.transpose()) -
                                    (1.0 + jk * r) * Eigen::Matrix3cd::Identity()) * G / (r * r);
        EXPECT_NEAR(std::abs(d.pressure - G), 0.0, 1e-12 * std::abs(G)) << r;
        EXPECT_NEAR((d.gradient - grad).norm(), 0.0, 1e-11 * grad.norm()) << r;
        EXPECT_NEAR(maxAbs(d.hessian - H), 0.0, 1e-10 * maxAbs(H)) << r;
        EXPECT_NEAR(maxAbs(d.hessian - d.hessian.transpose()), 0.0, 1e-12 * maxAbs(H)) << r;
        // Helmholtz: the Laplacian is -k^2 P away from the source.
        EXPECT_NEAR(std::abs(d.hessian.trace() + k * k * d.pressure), 0.0, 1e-10 * k * k * std::abs(G)) << r;
        EXPECT_TRUE(d.exact);
        EXPECT_FALSE(d.nearSource);
    }
    // With attenuation alpha the Laplacian is (alpha + j k)^2 P.
    Medium lossy = gas();
    lossy.attenuation = 2.0;
    const FieldEvaluator damped = freeField({monopole(origin, A)}, kF, lossy, true);
    const FieldDerivatives d = damped.derivatives(origin + Vec3(0.03, 0.01, -0.02));
    const Complex gamma(2.0, k);
    EXPECT_NEAR(std::abs(d.hessian.trace() - gamma * gamma * d.pressure), 0.0, 1e-10 * std::abs(gamma * gamma * d.pressure));
    // Inside the source's radius the point-source model is not valid: no derivatives, flagged.
    const FieldDerivatives inside = field.derivatives(origin + Vec3(5e-5, 0.0, 0.0));
    EXPECT_TRUE(inside.nearSource);
    EXPECT_FALSE(inside.exact);
    EXPECT_EQ(maxAbs(inside.hessian), 0.0);
}

TEST(FieldDerivatives, ASuperpositionMatchesFiniteDifferencesAndDirectionalSourcesAreNotExact)
{
    const FieldEvaluator field = freeField({monopole(Vec3(0.05, 0, 0), std::polar(2.0, 0.3)), monopole(Vec3(-0.04, 0.02, 0.01), std::polar(1.5, -1.1)),
                                            monopole(Vec3(0.0, -0.03, 0.06), std::polar(0.7, 2.0))},
                                           kF, gas());
    const Vec3 x(0.004, 0.007, -0.003);
    const FieldDerivatives d = field.derivatives(x);
    EXPECT_TRUE(d.exact);
    // Central differences of the pressure, step lambda / 200: truncation error about (k h)^2 / 6 = 1.6e-4.
    const double h = kLambda / 200.0;
    Eigen::Vector3cd gradient;
    Eigen::Matrix3cd hessian;
    for (int i = 0; i < 3; ++i) {
        const Vec3 ei = h * Vec3::Unit(i);
        gradient(i) = (field.pressure(x + ei) - field.pressure(x - ei)) / (2.0 * h);
        for (int j = 0; j < 3; ++j) {
            const Vec3 ej = h * Vec3::Unit(j);
            hessian(i, j) = (field.pressure(x + ei + ej) - field.pressure(x + ei - ej) - field.pressure(x - ei + ej) +
                             field.pressure(x - ei - ej)) / (4.0 * h * h);
        }
    }
    EXPECT_NEAR((d.gradient - gradient).norm(), 0.0, 1e-3 * d.gradient.norm());
    EXPECT_NEAR(maxAbs(d.hessian - hessian), 0.0, 1e-3 * maxAbs(d.hessian));
    // The gradient is the one the particle velocity uses.
    const Eigen::Vector3cd v = velocityFromGradient(d.gradient, kF, gas());
    EXPECT_NEAR((v - field.particleVelocity(x)).norm(), 0.0, 1e-12 * v.norm());

    // A directional source: the directivity's angular derivatives are not included, so not exact.
    PointSource cardioid = monopole(Vec3(0.05, 0, 0), 1.0);
    cardioid.directivity.model = DirectivityModel::Cardioid;
    cardioid.forward = -Vec3::UnitX();
    const FieldEvaluator directional = freeField({cardioid}, kF, gas());
    EXPECT_FALSE(directional.derivatives(x).exact);
    EXPECT_FALSE(directional.velocityIsExact());
}

TEST(FieldDerivatives, TwoCounterPropagatingPlaneWavesAreTheStandingWave)
{
    const double P0 = 1000.0, k = 2.0 * kPi / kLambda, omega = 2.0 * kPi * kF;
    const PlaneWaveEvaluator standing = standingPlaneWave(P0, kF, gas());
    ASSERT_TRUE(standing.providesSecondDerivatives());
    for (const double z : {0.0, 0.0011, 0.0025, 0.0047, -0.0063}) {
        const Vec3 x(0.003, -0.002, z);
        const FieldDerivatives d = standing.derivatives(x);
        // P = P0 cos(kz): grad P = -k P0 sin(kz) e_z, d2P/dz2 = -k^2 P0 cos(kz), every other entry zero.
        EXPECT_NEAR(std::abs(d.pressure - P0 * std::cos(k * z)), 0.0, 1e-9 * P0);
        EXPECT_NEAR(std::abs(d.gradient(2) + k * P0 * std::sin(k * z)), 0.0, 1e-9 * k * P0);
        EXPECT_NEAR(std::abs(d.gradient(0)) + std::abs(d.gradient(1)), 0.0, 1e-9 * k * P0);
        Eigen::Matrix3cd H = Eigen::Matrix3cd::Zero();
        H(2, 2) = -k * k * P0 * std::cos(k * z);
        EXPECT_NEAR(maxAbs(d.hessian - H), 0.0, 1e-9 * k * k * P0);
        // |V| = P0 |sin kz| / (rho c), and no net energy flows.
        EXPECT_NEAR(std::abs(standing.particleVelocity(x)(2)), P0 * std::abs(std::sin(k * z)) * k / (omega * kRho), 1e-9 * P0 / (kRho * kC));
        EXPECT_NEAR(standing.activeIntensity(x).norm(), 0.0, 1e-9 * P0 * P0 / (kRho * kC));
    }
    // The standing wave can be placed: P0 cos(k (s - s0)) along any axis.
    const Vec3 axis = Vec3(1.0, 1.0, 0.0).normalized();
    const PlaneWaveEvaluator shifted = standingPlaneWave(P0, kF, gas(), axis, Vec3(0.002, 0.0, 0.0));
    const Vec3 x(0.004, 0.001, 0.05);
    EXPECT_NEAR(std::abs(shifted.pressure(x) - P0 * std::cos(k * (axis.dot(x) - axis.dot(Vec3(0.002, 0.0, 0.0))))), 0.0, 1e-9 * P0);
    // A single travelling wave carries |A|^2 / (2 rho c) along its direction.
    const PlaneWaveEvaluator travelling({{Complex(400.0, 0.0), Vec3::UnitX()}}, kF, gas());
    EXPECT_NEAR(travelling.activeIntensity(x).x(), 400.0 * 400.0 / (2.0 * kRho * kC), 1e-9 * 400.0 * 400.0 / (kRho * kC));
}

// --- RES-VMF-031: contrast factors and the Gor'kov potential -----------------------------------

TEST(RadiationForce, ContrastFactorsFollowTheirDefinitionsAndThePublishedValues)
{
    // Polystyrene in water at 25 degC with the values of Bruus, Lab Chip 12 (2012) 1014, table 1:
    // water rho = 997 kg/m^3, c = 1497 m/s (kappa_0 = 448 TPa^-1); polystyrene rho = 1050 kg/m^3,
    // c_l = 2350 m/s, nu = 0.35 (kappa_p = 249 TPa^-1); his contrast factor Phi = 0.165.
    CarrierFluid water = waterCarrier();
    water.medium.density = 997.0;
    water.medium.soundSpeed = 1497.0;
    const SmallParticle ps = polystyreneParticle(5e-6);
    EXPECT_NEAR(ps.compressibility, 249e-12, 0.5e-12);
    EXPECT_NEAR(water.compressibility(), 448e-12, 0.5e-12);
    const ContrastFactors c = contrastFactors(ps, water);
    const double kappa0 = 1.0 / (997.0 * 1497.0 * 1497.0);
    EXPECT_NEAR(c.f1, 1.0 - ps.compressibility / kappa0, 1e-12);
    EXPECT_NEAR(c.f2, 2.0 * (1050.0 - 997.0) / (2.0 * 1050.0 + 997.0), 1e-12);
    EXPECT_NEAR(c.phi, c.f1 / 3.0 + c.f2 / 2.0, 1e-12);
    EXPECT_NEAR(c.phi, 0.165, 1e-3);

    // An expanded polystyrene bead in air: nearly rigid and much denser than air.
    const CarrierFluid air = airCarrier();
    const ContrastFactors eps = contrastFactors(expandedPolystyreneBead(5e-4), air);
    EXPECT_NEAR(eps.f2, 2.0 * (25.0 - air.medium.density) / (50.0 + air.medium.density), 1e-12);
    EXPECT_GT(eps.f1, 0.9);
    EXPECT_GT(eps.phi, 0.7);
    // Sutherland's law at 20 degC: 1.813e-5 Pa s.
    EXPECT_NEAR(air.dynamicViscosity, 1.813e-5, 0.002e-5);
    // A particle that is the fluid feels nothing; an incompressible one of the fluid's density only f1 = 1.
    SmallParticle same;
    same.radius = 5e-6;
    same.density = water.medium.density;
    same.compressibility = water.compressibility();
    const ContrastFactors none = contrastFactors(same, water);
    EXPECT_NEAR(none.f1, 0.0, 1e-12);
    EXPECT_NEAR(none.f2, 0.0, 1e-12);
    same.compressibility = 0.0;
    EXPECT_NEAR(contrastFactors(same, water).f1, 1.0, 1e-12);
}

namespace {

// A lipid droplet in water (rho = 920 kg/m^3, c = 1445 m/s): denser-than-nothing but softer and lighter
// than water, so its contrast factor is negative.
SmallParticle lipidDroplet(double radius)
{
    SmallParticle p;
    p.name = "Lipid droplet";
    p.radius = radius;
    p.density = 920.0;
    p.compressibility = 1.0 / (920.0 * 1445.0 * 1445.0);
    p.basis = "test values";
    return p;
}

struct StandingWaveCase {
    SmallParticle particle;
    CarrierFluid fluid;
    double frequency = 0.0, P0 = 0.0;
};

void expectStandingWaveClosedForm(const StandingWaveCase& c)
{
    auto created = RadiationForceModel::create(c.particle, c.fluid, c.frequency);
    ASSERT_TRUE(created.ok()) << created.message();
    const RadiationForceModel& model = created.value();
    const PlaneWaveEvaluator field = standingPlaneWave(c.P0, c.frequency, c.fluid.medium);
    ASSERT_TRUE(model.accepts(field).ok());
    const double rho0 = c.fluid.medium.density, c0 = c.fluid.medium.soundSpeed;
    const double a = c.particle.radius, k = 2.0 * kPi * c.frequency / c0, lambda = c0 / c.frequency;
    const double kappa0 = 1.0 / (rho0 * c0 * c0);
    const double f1 = 1.0 - c.particle.compressibility / kappa0;
    const double f2 = 2.0 * (c.particle.density - rho0) / (2.0 * c.particle.density + rho0);
    const double phi = f1 / 3.0 + f2 / 2.0;
    const double E = c.P0 * c.P0 / (4.0 * rho0 * c0 * c0);
    const double Vp = 4.0 / 3.0 * kPi * a * a * a;
    const double Fmax = 4.0 * kPi * a * a * a * std::abs(phi) * k * E;
    std::vector<Vec3> region;
    for (int i = 0; i <= 40; ++i) {
        const double z = (i / 40.0 - 0.5) * lambda;
        const Vec3 x(0.1 * lambda, -0.2 * lambda, z);
        region.push_back(x);
        const RadiationSample s = model.sample(field, x);
        const double U = Vp * E * (f1 * std::cos(k * z) * std::cos(k * z) - 1.5 * f2 * std::sin(k * z) * std::sin(k * z));
        const double Fz = 4.0 * kPi * a * a * a * phi * k * E * std::sin(2.0 * k * z);
        EXPECT_NEAR(s.potential, U, 1e-9 * Vp * E * (std::abs(f1) + std::abs(f2))) << z;
        EXPECT_NEAR(s.force.z(), Fz, 1e-9 * Fmax) << z;
        EXPECT_NEAR(std::hypot(s.force.x(), s.force.y()), 0.0, 1e-9 * Fmax) << z;
        EXPECT_NEAR(s.scatteringEstimate.norm(), 0.0, 1e-12 * Fmax) << z;  // no net energy flow
    }
    EXPECT_TRUE(model.checkRegion(field, region).ok());
    // Where the particle collects comes from the force: just off a pressure node (k z = pi/2) and just off
    // an antinode (z = 0), the force points back for Phi > 0 at the node, for Phi < 0 at the antinode.
    const double nodeZ = lambda / 4.0, dz = lambda / 100.0;
    const double backToNode = model.force(field, Vec3(0, 0, nodeZ + dz)).z() * -1.0 + model.force(field, Vec3(0, 0, nodeZ - dz)).z();
    const double backToAntinode = model.force(field, Vec3(0, 0, dz)).z() * -1.0 + model.force(field, Vec3(0, 0, -dz)).z();
    if (phi > 0.0) {
        EXPECT_GT(backToNode, 0.0);
        EXPECT_LT(backToAntinode, 0.0);
    } else {
        EXPECT_LT(backToNode, 0.0);
        EXPECT_GT(backToAntinode, 0.0);
    }
}

}  // namespace

TEST(RadiationForce, TheOneDimensionalStandingWaveMatchesTheClosedForm)
{
    // Liquid: polystyrene (Phi > 0) and a lipid droplet (Phi < 0) of 5 um radius in water at 2 MHz.
    expectStandingWaveClosedForm({polystyreneParticle(5e-6), waterCarrier(), 2e6, 3e5});
    expectStandingWaveClosedForm({lipidDroplet(5e-6), waterCarrier(), 2e6, 3e5});
    expectStandingWaveClosedForm({silicaParticle(8e-6), waterCarrier(), 1.5e6, 2e5});
    // Air: a 1 mm expanded polystyrene bead at 40 kHz.
    expectStandingWaveClosedForm({expandedPolystyreneBead(5e-4), airCarrier(), 40e3, 1500.0});

    auto model = RadiationForceModel::create(polystyreneParticle(5e-6), waterCarrier(), 2e6);
    ASSERT_TRUE(model.ok());
    EXPECT_NE(model.value().fidelity().find("Level 2 reduced-order"), std::string::npos);
    EXPECT_NE(model.value().fidelity().find("neglected"), std::string::npos);
    EXPECT_EQ(model.value().validity().checks.size(), 3u);
}

TEST(RadiationForce, TheTrapStiffnessIsEightPiACubedPhiKSquaredEac)
{
    const double f = 2e6, P0 = 3e5;
    const CarrierFluid water = waterCarrier();
    const double rho0 = water.medium.density, c0 = water.medium.soundSpeed;
    const double k = 2.0 * kPi * f / c0, lambda = c0 / f, E = P0 * P0 / (4.0 * rho0 * c0 * c0);
    const PlaneWaveEvaluator field = standingPlaneWave(P0, f, water.medium);
    for (const SmallParticle& p : {polystyreneParticle(5e-6), lipidDroplet(6e-6)}) {
        auto created = RadiationForceModel::create(p, water, f);
        ASSERT_TRUE(created.ok()) << created.message();
        const RadiationForceModel& model = created.value();
        const double a = p.radius, phi = model.contrast().phi;
        const double K = 8.0 * kPi * a * a * a * std::abs(phi) * k * k * E;
        const Vec3 stable = phi > 0.0 ? Vec3(0, 0, lambda / 4.0) : Vec3::Zero();
        const Vec3 unstable = phi > 0.0 ? Vec3::Zero() : Vec3(0, 0, lambda / 4.0);
        const Eigen::Matrix3d Ks = model.stiffness(field, stable);
        // Central differences with h = lambda / 2000: relative error (2 k h)^2 / 6 = 6.6e-6.
        EXPECT_NEAR(Ks(2, 2), K, 2e-5 * K) << p.name;
        EXPECT_NEAR(Ks(0, 0), 0.0, 1e-9 * K);  // a plane standing wave does not confine laterally
        EXPECT_NEAR(Ks(1, 1), 0.0, 1e-9 * K);
        EXPECT_NEAR(Ks(0, 2), 0.0, 1e-9 * K);
        EXPECT_NEAR(model.stiffness(field, unstable)(2, 2), -K, 2e-5 * K) << p.name;  // the unstable point
        // The depth between the two: 4 pi a^3 |Phi| E_ac.
        EXPECT_NEAR(std::abs(model.potential(field, unstable) - model.potential(field, stable)), 4.0 * kPi * a * a * a * std::abs(phi) * E,
                    1e-9 * 4.0 * kPi * a * a * a * std::abs(phi) * E);
        EXPECT_GT(model.potential(field, unstable), model.potential(field, stable));
    }
}

TEST(RadiationForce, TwoDistantOpposedMonopolesGiveTheStandingWaveForce)
{
    // Two point sources 20 m away on either side, phased so that each arrives at the origin with P0 / 2:
    // near the origin their field is P0 cos(kz) up to the spreading's asymmetry |z| / L (2e-4 at
    // |z| = lambda / 2) and the near-field term 1 / (k L) (7e-5): the free-field second derivatives give
    // the plane standing wave's force to that order.
    const CarrierFluid air = airCarrier();
    const double f = 40e3, P0 = 1500.0, L = 20.0;
    const double k = air.medium.wavenumber(f), lambda = 2.0 * kPi / k;
    const Complex A = 0.5 * P0 * L * std::polar(1.0, k * L);
    const FieldEvaluator field = freeField({monopole(Vec3(0, 0, L), A, f), monopole(Vec3(0, 0, -L), A, f)}, f, air.medium);
    auto created = RadiationForceModel::create(expandedPolystyreneBead(5e-4), air, f);
    ASSERT_TRUE(created.ok()) << created.message();
    const RadiationForceModel& model = created.value();
    ASSERT_TRUE(model.accepts(field).ok());
    const double rho0 = air.medium.density, c0 = air.medium.soundSpeed, a = 5e-4, phi = model.contrast().phi;
    const double E = P0 * P0 / (4.0 * rho0 * c0 * c0);
    const double Fmax = 4.0 * kPi * a * a * a * phi * k * E;
    std::vector<Vec3> region;
    for (int i = 0; i <= 20; ++i) {
        const double z = (i / 20.0 - 0.5) * lambda;
        const Vec3 x(0.1 * lambda, 0.0, z);
        region.push_back(x);
        EXPECT_NEAR(model.force(field, x).z(), Fmax * std::sin(2.0 * k * z), 1e-3 * Fmax) << z;
    }
    EXPECT_TRUE(model.checkRegion(field, region).ok());
    const double K = 8.0 * kPi * a * a * a * phi * k * k * E;
    EXPECT_NEAR(model.stiffness(field, Vec3(0, 0, lambda / 4.0))(2, 2), K, 1e-3 * K);
}

// --- RES-VMF-032: validity and refusal -------------------------------------------------------------

TEST(RadiationForce, ConfigurationsOutsideTheValidityAreRefusedWithTheReason)
{
    const CarrierFluid water = waterCarrier(), air = airCarrier();
    // Inside: 5 um polystyrene at 2 MHz (k a = 0.042, delta / a = 0.08).
    auto inside = RadiationForceModel::create(polystyreneParticle(5e-6), water, 2e6);
    ASSERT_TRUE(inside.ok()) << inside.message();
    EXPECT_NEAR(inside.value().validity().boundaryLayer, std::sqrt(2.0 * (1.002e-3 / 998.0) / (2.0 * kPi * 2e6)), 1e-15);
    // A 3 um particle at 2 MHz: the boundary layer (0.4 um) is 13 % of the radius.
    auto thin = RadiationForceModel::create(polystyreneParticle(3e-6), water, 2e6);
    ASSERT_FALSE(thin.ok());
    EXPECT_NE(thin.message().find("boundary layer"), std::string::npos) << thin.message();
    // A 60 um particle at 2 MHz: k a = 0.51.
    auto large = RadiationForceModel::create(polystyreneParticle(60e-6), water, 2e6);
    ASSERT_FALSE(large.ok());
    EXPECT_NE(large.message().find("k a"), std::string::npos) << large.message();
    // A 1.2 mm bead at 40 kHz in air: k a = 0.44.
    auto bead = RadiationForceModel::create(expandedPolystyreneBead(6e-4), air, 40e3);
    ASSERT_FALSE(bead.ok());
    EXPECT_NE(bead.message().find("k a"), std::string::npos);
    // Not a sphere.
    SmallParticle rod = polystyreneParticle(10e-6);
    rod.aspectRatio = 1.3;
    auto notSphere = RadiationForceModel::create(rod, water, 2e6);
    ASSERT_FALSE(notSphere.ok());
    EXPECT_NE(notSphere.message().find("not a sphere"), std::string::npos);
    EXPECT_FALSE(RadiationForceModel::create(polystyreneParticle(-1e-6), water, 2e6).ok());
    EXPECT_FALSE(RadiationForceModel::create(polystyreneParticle(5e-6), water, 0.0).ok());

    // Fields the model cannot use.
    const RadiationForceModel& model = inside.value();
    PointSource cardioid = monopole(Vec3(0, 0, 0.01), 1.0, 2e6);
    cardioid.directivity.model = DirectivityModel::Cardioid;
    const Status directional = model.accepts(freeField({cardioid}, 2e6, water.medium));
    ASSERT_FALSE(directional.ok());
    EXPECT_NE(directional.message().find("directional"), std::string::npos);
    const Status otherFrequency = model.accepts(standingPlaneWave(1e5, 1e6, water.medium));
    ASSERT_FALSE(otherFrequency.ok());
    EXPECT_NE(otherFrequency.message().find("Hz"), std::string::npos);
    const Status otherMedium = model.accepts(standingPlaneWave(1e5, 2e6, air.medium));
    ASSERT_FALSE(otherMedium.ok());
    EXPECT_NE(otherMedium.message().find("medium"), std::string::npos);
    const Status leftOut = model.accepts(freeField({monopole(Vec3(0, 0, 0.01), 1.0, 2e6), monopole(Vec3(0, 0, -0.01), 1.0, 3e6)}, 2e6, water.medium));
    ASSERT_FALSE(leftOut.ok());
    EXPECT_NE(leftOut.message().find("other frequencies"), std::string::npos);
    const Status near = model.checkRegion(freeField({monopole(Vec3(0, 0, 0.01), 1.0, 2e6)}, 2e6, water.medium), {Vec3(0, 0, 0.01 + 5e-5)});
    ASSERT_FALSE(near.ok());
    EXPECT_NE(near.message().find("near-source"), std::string::npos);
}

TEST(RadiationForce, ATravellingWaveIsRefusedAndItsForceEstimateIsKingsResult)
{
    // A rigid (incompressible) sphere twice as dense as air in a plane travelling wave. King (1934): the force
    // is pi a^2 E 4 (k a)^4 [1 + (2/9)(1 - lambda)^2] / (2 + lambda)^2 along the wave, lambda = rho_0 / rho_p,
    // E = |A|^2 / (2 rho_0 c_0^2) the mean energy density. Gor'kov's potential is uniform there: no gradient force.
    const CarrierFluid air = airCarrier();
    const double f = 40e3, Amp = 500.0, a = 5e-4;
    SmallParticle rigid;
    rigid.name = "rigid sphere";
    rigid.radius = a;
    rigid.density = 2.0 * air.medium.density;
    rigid.compressibility = 0.0;
    auto created = RadiationForceModel::create(rigid, air, f);
    ASSERT_TRUE(created.ok()) << created.message();
    const RadiationForceModel& model = created.value();
    const double rho0 = air.medium.density, c0 = air.medium.soundSpeed, k = air.medium.wavenumber(f);
    const double lam = 0.5, ka = k * a;
    const double E = Amp * Amp / (2.0 * rho0 * c0 * c0);
    const double king = kPi * a * a * E * 4.0 * std::pow(ka, 4) * (1.0 + 2.0 / 9.0 * (1.0 - lam) * (1.0 - lam)) / ((2.0 + lam) * (2.0 + lam));
    const PlaneWaveEvaluator travelling({{Complex(Amp, 0.0), Vec3::UnitX()}}, f, air.medium);
    std::vector<Vec3> region;
    for (int i = 0; i < 10; ++i) {
        const Vec3 x(i * 1e-3, 0.002, -0.001);
        region.push_back(x);
        const RadiationSample s = model.sample(travelling, x);
        EXPECT_NEAR(s.scatteringEstimate.x(), king, 1e-9 * king);
        EXPECT_NEAR(s.scatteringEstimate.tail<2>().norm(), 0.0, 1e-12 * king);
        EXPECT_NEAR(s.force.norm(), 0.0, 1e-9 * king);
    }
    const Status refused = model.checkRegion(travelling, region);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("travelling wave"), std::string::npos) << refused.message();
    EXPECT_FALSE(model.travellingWave(travelling, region).ok);

    // Mostly standing: waves of 1000 Pa up and 900 Pa down. The net intensity (A^2 - B^2) / (2 rho c) pushes
    // with the same coefficient, and the gradient force of the standing part dominates: accepted.
    const PlaneWaveEvaluator partial({{Complex(1000.0, 0.0), Vec3::UnitZ()}, {Complex(900.0, 0.0), -Vec3::UnitZ()}}, f, air.medium);
    const double net = (1000.0 * 1000.0 - 900.0 * 900.0) / (2.0 * rho0 * c0 * c0);
    const double kingNet = king * net / E;
    std::vector<Vec3> span;
    for (int i = 0; i <= 16; ++i)
        span.push_back(Vec3(0, 0, i * (2.0 * kPi / k) / 16.0));
    for (const Vec3& x : span)
        EXPECT_NEAR(model.sample(partial, x).scatteringEstimate.z(), kingNet, 1e-9 * kingNet);
    const TravellingWaveCheck check = model.travellingWave(partial, span);
    EXPECT_TRUE(check.ok);
    EXPECT_LT(check.ratio, 0.01);
    EXPECT_TRUE(model.checkRegion(partial, span).ok());
}
