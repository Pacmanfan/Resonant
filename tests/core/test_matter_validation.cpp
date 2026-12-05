// Scientific validation of architected matter (Part XV, REQ-CHAT-20261128-113, RES-FAM-020): benchmarks the
// audit of the existing tests found missing or weak, each against an independent reference written here -
// the fourth-order tensor rotation by its definition and the off-axis modulus in closed form; an off-axis
// ply's transformed reduced stiffness (Jones); the two-phase Hashin-Shtrikman bounds on the bulk and shear
// moduli; Levin's exact relation for the thermal expansion of a two-phase composite; Hashin's composite
// cylinders for the lamina's shear modulus; the exact Bloch wave of a layered cell against the quasi-static
// homogenized one (how the error of a homogenized description grows with the cell over the wavelength);
// contact resistances in series through a stack; an interface model without its parameter refused.
// The map of every Part XV item to its test is docs/materials/ARCHITECTED_MATTER_VALIDATION.md.
#include "MatterFixture.h"
#include "acoustics/LayeredAcoustics.h"
#include "coupling/MatterAnalyses.h"
#include "materials/TensorAnalysis.h"
#include "matter/Families.h"
#include "matter/Mixing.h"
#include "matter/ScaleSeparation.h"
#include "mechanics/Laminate.h"

#include <gtest/gtest.h>

#include <Eigen/Dense>

#include <array>
#include <cmath>
#include <numbers>

using namespace resonant;

namespace {

constexpr double kPi = std::numbers::pi;
using Matrix6 = Eigen::Matrix<double, 6, 6>;

// The Voigt order of materials/TensorAnalysis: xx yy zz xy yz zx.
constexpr std::array<std::array<int, 2>, 6> kVoigt = {{{0, 0}, {1, 1}, {2, 2}, {0, 1}, {1, 2}, {2, 0}}};
int voigtIndex(int i, int j)
{
    for (int v = 0; v < 6; ++v)
        if ((kVoigt[v][0] == i && kVoigt[v][1] == j) || (kVoigt[v][0] == j && kVoigt[v][1] == i))
            return v;
    return -1;
}

// A transversely isotropic solid with its axis along x (a unidirectional ply): engineering constants.
struct Transverse {
    double E1 = 140e9, E2 = 10e9, G12 = 5e9, nu12 = 0.3, nu23 = 0.4;
    Matrix6 compliance() const
    {
        Matrix6 s = Matrix6::Zero();
        s(0, 0) = 1.0 / E1;
        s(1, 1) = s(2, 2) = 1.0 / E2;
        s(0, 1) = s(1, 0) = s(0, 2) = s(2, 0) = -nu12 / E1;
        s(1, 2) = s(2, 1) = -nu23 / E2;
        s(3, 3) = 1.0 / G12;                       // xy
        s(4, 4) = 2.0 * (1.0 + nu23) / E2;         // yz: the isotropic plane
        s(5, 5) = 1.0 / G12;                       // zx
        return s;
    }
    Matrix6 stiffness() const { return compliance().inverse(); }
};

// C'_ijkl = q_ip q_jq q_kr q_ls C_pqrs: the definition, the same turning as rotateSymmetric's q T q^T.
Matrix6 rotateByDefinition(const Matrix6& c, const Eigen::Matrix3d& q)
{
    double full[3][3][3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                for (int l = 0; l < 3; ++l)
                    full[i][j][k][l] = c(voigtIndex(i, j), voigtIndex(k, l));
    Matrix6 out = Matrix6::Zero();
    for (int a = 0; a < 6; ++a)
        for (int b = 0; b < 6; ++b) {
            const int i = kVoigt[a][0], j = kVoigt[a][1], k = kVoigt[b][0], l = kVoigt[b][1];
            double sum = 0.0;
            for (int p = 0; p < 3; ++p)
                for (int qq = 0; qq < 3; ++qq)
                    for (int r = 0; r < 3; ++r)
                        for (int s = 0; s < 3; ++s)
                            sum += q(i, p) * q(j, qq) * q(k, r) * q(l, s) * full[p][qq][r][s];
            out(a, b) = sum;
        }
    return out;
}

// C_ijkk: a second-order tensor made from the stiffness, which turns like one.
Eigen::Matrix3d dilatational(const Matrix6& c)
{
    Eigen::Matrix3d d;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            d(i, j) = c(voigtIndex(i, j), 0) + c(voigtIndex(i, j), 1) + c(voigtIndex(i, j), 2);
    return d;
}

// Off-axis Young's modulus of a transversely isotropic solid at theta from its axis (any plane through the axis).
double offAxisModulus(const Transverse& t, double theta)
{
    const double c = std::cos(theta), s = std::sin(theta);
    return 1.0 / (c * c * c * c / t.E1 + (1.0 / t.G12 - 2.0 * t.nu12 / t.E1) * s * s * c * c + s * s * s * s / t.E2);
}

}  // namespace

// 15.2 Tensor rotations: the 6 x 6 stiffness rotation (Bond's matrix) is the fourth-order transformation by its
// definition, agrees with the second-order rotation on a tensor made from it, gives the closed-form off-axis
// modulus, and keeps the rotational invariants.
TEST(MatterValidation, TheStiffnessRotationIsTheFourthOrderTransformationWithItsInvariants)
{
    const Transverse ply;
    const Matrix6 c = ply.stiffness();
    // A general rotation (axis (1, 2, 3), 0.7 rad) and a turn about z.
    const Eigen::Matrix3d general = Eigen::AngleAxisd(0.7, Eigen::Vector3d(1, 2, 3).normalized()).toRotationMatrix();
    for (const Eigen::Matrix3d& q : {general, Eigen::AngleAxisd(kPi / 6.0, Eigen::Vector3d::UnitZ()).toRotationMatrix()}) {
        const Matrix6 turned = materials::rotateStiffness(c, q);
        EXPECT_LT((turned - rotateByDefinition(c, q)).norm(), 1e-12 * c.norm());
        EXPECT_LT((dilatational(turned) - materials::rotateSymmetric(dilatational(c), q)).norm(), 1e-12 * c.norm());
        EXPECT_LT((turned - turned.transpose()).norm(), 1e-12 * c.norm());
        // Rotational invariants: the Voigt averages of the bulk and the shear modulus.
        const auto bulk = [](const Matrix6& m) { return (m(0, 0) + m(1, 1) + m(2, 2) + 2.0 * (m(0, 1) + m(1, 2) + m(0, 2))) / 9.0; };
        const auto shear = [](const Matrix6& m) {
            return (m(0, 0) + m(1, 1) + m(2, 2) - m(0, 1) - m(1, 2) - m(0, 2) + 3.0 * (m(3, 3) + m(4, 4) + m(5, 5))) / 15.0;
        };
        EXPECT_NEAR(bulk(turned), bulk(c), 1e-12 * bulk(c));
        EXPECT_NEAR(shear(turned), shear(c), 1e-12 * shear(c));
    }
    // Off-axis: the axis turned in the xy plane by theta; Ex' = 1 / S'11 is the closed form at theta.
    for (const double theta : {0.0, kPi / 12.0, kPi / 6.0, kPi / 4.0, kPi / 3.0, kPi / 2.0}) {
        const Matrix6 turned = materials::rotateStiffness(c, Eigen::AngleAxisd(theta, Eigen::Vector3d::UnitZ()).toRotationMatrix());
        const Matrix6 s = turned.inverse();
        EXPECT_NEAR(1.0 / s(0, 0), offAxisModulus(ply, theta), 1e-9 * offAxisModulus(ply, theta)) << theta;
        // Turned out of the xy plane the same way, about y, the modulus along x is the same function of the angle.
        const Matrix6 tilted = materials::rotateStiffness(c, Eigen::AngleAxisd(theta, Eigen::Vector3d::UnitY()).toRotationMatrix());
        EXPECT_NEAR(1.0 / tilted.inverse()(0, 0), offAxisModulus(ply, theta), 1e-9 * offAxisModulus(ply, theta)) << theta;
    }
    // The isotropic plane of the ply: any turn about its axis leaves the stiffness as it is.
    EXPECT_LT((materials::rotateStiffness(c, Eigen::AngleAxisd(0.9, Eigen::Vector3d::UnitX()).toRotationMatrix()) - c).norm(), 1e-12 * c.norm());
}

// 15.2 Anisotropy in the laminate: an off-axis ply's transformed reduced stiffness is Jones' closed form (with the
// sign of the coupling terms), a balanced symmetric laminate has none, and its Ex is the off-axis modulus.
TEST(MatterValidation, AnOffAxisPlyHasTheClosedFormTransformedReducedStiffness)
{
    mechanics::Ply p;
    p.name = "T300/5208";
    p.thickness = 0.125e-3;
    p.E1 = 181e9;
    p.E2 = 10.3e9;
    p.G12 = 7.17e9;
    p.nu12 = 0.28;
    p.density = 1600.0;
    const double nu21 = p.nu12 * p.E2 / p.E1, d = 1.0 - p.nu12 * nu21;
    const double Q11 = p.E1 / d, Q22 = p.E2 / d, Q12 = p.nu12 * p.E2 / d, Q66 = p.G12;
    for (const double theta : {kPi / 6.0, kPi / 4.0, -kPi / 3.0}) {
        mechanics::Ply turned = p;
        turned.angle = theta;
        auto l = mechanics::laminate({turned});
        ASSERT_TRUE(l.ok()) << l.message();
        const double c = std::cos(theta), s = std::sin(theta), c2 = c * c, s2 = s * s;
        // Jones, Mechanics of Composite Materials, eq. 2.84 (theta from the laminate x-axis to the fibre).
        Eigen::Matrix3d expected;
        expected(0, 0) = Q11 * c2 * c2 + 2.0 * (Q12 + 2.0 * Q66) * s2 * c2 + Q22 * s2 * s2;
        expected(1, 1) = Q11 * s2 * s2 + 2.0 * (Q12 + 2.0 * Q66) * s2 * c2 + Q22 * c2 * c2;
        expected(0, 1) = expected(1, 0) = (Q11 + Q22 - 4.0 * Q66) * s2 * c2 + Q12 * (s2 * s2 + c2 * c2);
        expected(2, 2) = (Q11 + Q22 - 2.0 * Q12 - 2.0 * Q66) * s2 * c2 + Q66 * (s2 * s2 + c2 * c2);
        expected(0, 2) = expected(2, 0) = (Q11 - Q12 - 2.0 * Q66) * s * c2 * c + (Q12 - Q22 + 2.0 * Q66) * s2 * s * c;
        expected(1, 2) = expected(2, 1) = (Q11 - Q12 - 2.0 * Q66) * s2 * s * c + (Q12 - Q22 + 2.0 * Q66) * s * c2 * c;
        EXPECT_LT((l.value().Qbar(0) - expected).norm(), 1e-9 * expected.norm()) << theta << "\n" << l.value().Qbar(0) << "\n" << expected;
        EXPECT_LT((l.value().A / p.thickness - expected).norm(), 1e-9 * expected.norm()) << theta;
        // A positive angle couples a stretch along x with a positive shear (Q16 > 0 for E1 > E2).
        EXPECT_EQ(l.value().Qbar(0)(0, 2) > 0.0, theta > 0.0) << theta;
        const Transverse t{p.E1, p.E2, p.G12, p.nu12, 0.4};
        EXPECT_NEAR(l.value().Ex, offAxisModulus(t, theta), 1e-9 * offAxisModulus(t, theta)) << theta;
        // Balanced and symmetric, +theta / -theta / -theta / +theta: no extension-shear coupling and no B.
        mechanics::Ply minus = turned;
        minus.angle = -theta;
        auto balanced = mechanics::laminate({turned, minus, minus, turned});
        ASSERT_TRUE(balanced.ok());
        EXPECT_LT(std::abs(balanced.value().A(0, 2)), 1e-9 * balanced.value().A.norm());
        EXPECT_LT(std::abs(balanced.value().A(1, 2)), 1e-9 * balanced.value().A.norm());
        EXPECT_NEAR(balanced.value().A(0, 0), 4.0 * p.thickness * expected(0, 0), 1e-9 * expected(0, 0) * p.thickness);
        EXPECT_TRUE(balanced.value().symmetric);
    }
}

// 15.2 Effective property derivation: the elastic bounds of two well-ordered isotropic phases are the
// Hashin-Shtrikman bounds in their two-phase form (Hashin and Shtrikman 1963), inside Voigt and Reuss.
TEST(MatterValidation, TheElasticBoundsOfTwoWellOrderedPhasesAreHashinShtrikmans)
{
    // Epoxy (soft) and glass (stiff in bulk and shear: well ordered).
    const double K1 = 4.2e9, G1 = 1.6e9, K2 = 43e9, G2 = 30e9;
    const auto youngs = [](double K, double G) { return 9.0 * K * G / (3.0 * K + G); };
    const auto poisson = [](double K, double G) { return (3.0 * K - 2.0 * G) / (2.0 * (3.0 * K + G)); };
    for (const double f2 : {0.1, 0.3, 0.5, 0.7}) {
        const double f1 = 1.0 - f2;
        std::vector<matter::PhaseProperty> phases(2);
        phases[0].id = "epoxy";
        phases[0].fraction = f1;
        phases[0].value = youngs(K1, G1);
        phases[0].poisson = poisson(K1, G1);
        phases[1].id = "glass";
        phases[1].fraction = f2;
        phases[1].value = youngs(K2, G2);
        phases[1].poisson = poisson(K2, G2);
        const auto [lower, upper] = matter::walpoleBounds(phases);
        const double kL = K1 + f2 / (1.0 / (K2 - K1) + 3.0 * f1 / (3.0 * K1 + 4.0 * G1));
        const double kU = K2 + f1 / (1.0 / (K1 - K2) + 3.0 * f2 / (3.0 * K2 + 4.0 * G2));
        const double gL = G1 + f2 / (1.0 / (G2 - G1) + 6.0 * f1 * (K1 + 2.0 * G1) / (5.0 * G1 * (3.0 * K1 + 4.0 * G1)));
        const double gU = G2 + f1 / (1.0 / (G1 - G2) + 6.0 * f2 * (K2 + 2.0 * G2) / (5.0 * G2 * (3.0 * K2 + 4.0 * G2)));
        EXPECT_NEAR(lower.bulk, kL, 1e-9 * kL) << f2;
        EXPECT_NEAR(upper.bulk, kU, 1e-9 * kU) << f2;
        EXPECT_NEAR(lower.shear, gL, 1e-9 * gL) << f2;
        EXPECT_NEAR(upper.shear, gU, 1e-9 * gU) << f2;
        // Inside Voigt and Reuss.
        EXPECT_GT(lower.bulk, 1.0 / (f1 / K1 + f2 / K2));
        EXPECT_LT(upper.bulk, f1 * K1 + f2 * K2);
        EXPECT_GT(lower.shear, 1.0 / (f1 / G1 + f2 / G2));
        EXPECT_LT(upper.shear, f1 * G1 + f2 * G2);
        // The estimate the combination reports lies between them, with its bounds named.
        auto estimate = matter::combine("mechanical.youngsModulus", phases, "hashin-shtrikman-lower");
        ASSERT_TRUE(estimate.ok()) << estimate.message();
        EXPECT_NEAR(estimate.value().value, lower.youngs(), 1e-9 * lower.youngs());
        EXPECT_NEAR(estimate.value().lower, lower.youngs(), 1e-9 * lower.youngs());
        EXPECT_NEAR(estimate.value().upper, upper.youngs(), 1e-9 * upper.youngs());
    }
}

// 15.2 / 15.3 Effective thermal expansion: for two isotropic phases Levin's exact relation ties the expansion
// to the bulk modulus, alpha* = alpha_mean + (a1 - a2) / (1/K1 - 1/K2) (1/K* - <1/K>); every microstructure has
// K* between Reuss and Voigt, so alpha* lies between the volume average (uniform stress) and Turner's estimate
// (uniform strain, K* = Voigt). The estimate is Turner's and its bounds are that exact range.
TEST(MatterValidation, ThermalExpansionLiesInLevinsExactRangeAndTurnersEstimateIsItsUniformStrainEnd)
{
    const double K1 = 4.2e9, a1 = 60e-6, K2 = 160e9, a2 = 12e-6;
    for (const double f2 : {0.2, 0.5, 0.8}) {
        const double f1 = 1.0 - f2;
        std::vector<matter::PhaseProperty> phases(2);
        phases[0].id = "epoxy";
        phases[0].fraction = f1;
        phases[0].value = a1;
        phases[0].bulkModulus = K1;
        phases[1].id = "steel";
        phases[1].fraction = f2;
        phases[1].value = a2;
        phases[1].bulkModulus = K2;
        auto e = matter::combine("thermal.thermalExpansion", phases, "turner");
        ASSERT_TRUE(e.ok()) << e.message();
        const double mean = f1 * a1 + f2 * a2, inverse = f1 / K1 + f2 / K2;
        const auto levin = [&](double K) { return mean + (a1 - a2) / (1.0 / K1 - 1.0 / K2) * (1.0 / K - inverse); };
        const double voigt = f1 * K1 + f2 * K2, reuss = 1.0 / inverse;
        EXPECT_NEAR(e.value().value, levin(voigt), 1e-12 * a1) << f2;
        EXPECT_NEAR(e.value().lower, std::min(levin(voigt), levin(reuss)), 1e-12 * a1) << f2;
        EXPECT_NEAR(e.value().upper, std::max(levin(voigt), levin(reuss)), 1e-12 * a1) << f2;
        EXPECT_NEAR(levin(reuss), mean, 1e-12 * a1);
        EXPECT_NE(e.value().validity.find("uniform strain"), std::string::npos) << e.value().validity;
        EXPECT_NE(e.value().bounds.find("Levin"), std::string::npos) << e.value().bounds;
    }
    // Three phases: no exact relation; the constituents' range.
    std::vector<matter::PhaseProperty> three(3);
    for (int i = 0; i < 3; ++i) {
        three[static_cast<size_t>(i)].id = "p" + std::to_string(i);
        three[static_cast<size_t>(i)].fraction = 1.0 / 3.0;
        three[static_cast<size_t>(i)].value = 10e-6 * (i + 1);
        three[static_cast<size_t>(i)].bulkModulus = 50e9;
    }
    auto e3 = matter::combine("thermal.thermalExpansion", three, "turner");
    ASSERT_TRUE(e3.ok());
    EXPECT_NEAR(e3.value().value, 20e-6, 1e-18);
    EXPECT_NEAR(e3.value().lower, 10e-6, 1e-18);
    EXPECT_NEAR(e3.value().upper, 30e-6, 1e-18);
    EXPECT_EQ(e3.value().bounds, "the constituents' range");
}

// 15.2 Effective property derivation: the lamina's in-plane shear modulus (Halpin-Tsai with xi = 1) is Hashin's
// composite-cylinder assemblage, G12 = Gm (Gm Vm + Gf (1 + Vf)) / (Gm (1 + Vf) + Gf Vm), an exact result for it.
TEST(MatterValidation, TheLaminaShearModulusIsHashinsCompositeCylinders)
{
    for (const double vf : {0.0, 0.3, 0.55, 0.7, 1.0}) {
        matter::FibreComposite c;
        c.fibreModulus = 230e9;
        c.fibrePoisson = 0.2;
        c.matrixModulus = 3.5e9;
        c.matrixPoisson = 0.35;
        c.fibreFraction = vf;
        auto l = matter::unidirectionalLamina(c);
        ASSERT_TRUE(l.ok()) << l.message();
        const double gf = 230e9 / 2.4, gm = 3.5e9 / 2.7, vm = 1.0 - vf;
        const double hashin = gm * (gm * vm + gf * (1.0 + vf)) / (gm * (1.0 + vf) + gf * vm);
        EXPECT_NEAR(l.value().G12, hashin, 1e-12 * hashin) << vf;
        EXPECT_NEAR(l.value().E1, vf * 230e9 + vm * 3.5e9, 1e-3) << vf;  // the rule of mixtures along the fibres
    }
}

// 15.3 Effective acoustic properties and validity limits: the exact Bloch wave of a steel-epoxy layered cell
// (Rytov's relation, acoustics/LayeredAcoustics) against the quasi-static homogenized medium (Wood: averaged
// density and compliance). The phase speed's error grows as (a / lambda)^2, as the scale-separation
// assessment states, and its size at the assessment's thresholds (lambda / a = 10 and 4) is what this cell gives.
TEST(MatterValidation, TheQuasiStaticWaveSpeedOfALayeredCellErrsAsTheSquareOfTheCellOverTheWavelength)
{
    const double a = 1e-3, phi = 0.5;
    const std::vector<acoustics::AcousticLayer> cell{{phi * a, 7850.0, 5900.0, 0.0}, {(1.0 - phi) * a, 1200.0, 2500.0, 0.0}};
    const double rho = phi * 7850.0 + (1.0 - phi) * 1200.0;
    const double compliance = phi / (7850.0 * 5900.0 * 5900.0) + (1.0 - phi) / (1200.0 * 2500.0 * 2500.0);
    const double quasiStatic = 1.0 / std::sqrt(rho * compliance);
    const auto error = [&](double wavelengthOverCell) {
        const double f = quasiStatic / (wavelengthOverCell * a);
        const double exact = 2.0 * kPi * f / acoustics::layeredBlochWavenumber(cell, f).real();
        return (quasiStatic - exact) / exact;
    };
    // The exact wave is slower (dispersion begins below the first gap), and the error falls by four when the
    // wavelength doubles.
    for (const double r : {10.0, 20.0, 40.0, 80.0})
        EXPECT_GT(error(r), 0.0) << r;
    EXPECT_NEAR(error(20.0) / error(40.0), 4.0, 0.05);
    EXPECT_NEAR(error(40.0) / error(80.0), 4.0, 0.02);
    // At the thresholds of the assessment (satisfied from lambda / a = 10, violated below 4) for this cell.
    EXPECT_LT(error(10.0), 0.02);
    EXPECT_GT(error(4.0), 4.0 * error(10.0));
    matter::ScaleInputs in;
    in.cellSize = a;
    in.waveSpeed = quasiStatic;
    for (const auto& [ratio, status] : {std::pair{12.0, "satisfied"}, std::pair{6.0, "marginal"}, std::pair{3.0, "violated"}}) {
        in.frequency = quasiStatic / (ratio * a);
        EXPECT_EQ(matter::assessScaleSeparation(in).criterion("wavelength")->status, status) << ratio;
    }
}

namespace {

matter::SourcedValue sourced(double v)
{
    matter::SourcedValue s;
    s.value = v;
    return s;
}

}  // namespace

// 15.4 Electrical resistance: a contact resistance adds in series to the layers' t / sigma (R = sum t / sigma +
// sum Rc), its voltage drop is J Rc at the current density the voltage drives, and each interface reports its own.
TEST(MatterValidation, ContactResistancesAddInSeriesThroughTheStack)
{
    using namespace matter_test;
    auto p = example("b-energy-converter.resonant");
    ASSERT_TRUE(p);
    const matter::Architecture bare = architecture(*p, "arch-bonded");
    auto without = coupling::analyzeStack(bare, "st-beam", "electrical", {{"voltage", 10.0}}, p->materials);
    ASSERT_TRUE(without.ok()) << without.message();
    const double r0 = without.value()["metrics"]["seriesResistance"].get<double>();
    // Two contacts of the electrodes, 0.3 and 0.2 of the stack's own resistance per area.
    matter::Architecture a = bare;
    matter::Interface* bottom = a.interfaceById("i-electrode-pzt");
    matter::Interface* top = a.interfaceById("i-pzt-electrode");
    ASSERT_NE(bottom, nullptr);
    ASSERT_NE(top, nullptr);
    const double rcBottom = 0.3 * r0, rcTop = 0.2 * r0;
    bottom->models.push_back({"electrical-contact-resistance", {{"resistance", sourced(rcBottom)}}});
    top->models.push_back({"electrical-contact-resistance", {{"resistance", sourced(rcTop)}}});
    auto with = coupling::analyzeStack(a, "st-beam", "electrical", {{"voltage", 10.0}}, p->materials);
    ASSERT_TRUE(with.ok()) << with.message();
    const double r = with.value()["metrics"]["seriesResistance"].get<double>();
    EXPECT_NEAR(r, r0 + rcBottom + rcTop, 1e-12 * r);
    // Layers plus interfaces, each listed: the sum is the series resistance.
    double sum = 0.0;
    for (const json& l : with.value()["result"]["layers"])
        sum += l["resistance"].get<double>();
    for (const json& i : with.value()["result"]["interfaces"]) {
        sum += i["resistance"].get<double>();
        if (i["interface"] == bottom->id)
            EXPECT_EQ(i["resistance"].get<double>(), rcBottom);
    }
    EXPECT_NEAR(sum, r, 1e-12 * r);
    EXPECT_NEAR(with.value()["metrics"]["leakageCurrentDensity"].get<double>(), 10.0 / (r0 + rcBottom + rcTop), 1e-12 * 10.0 / r);
    // The drop across a contact at a current density: J Rc.
    auto drops = coupling::analyzeStack(a, "st-beam", "interfaces", {{"currentDensity", 2.5e-9}}, p->materials);
    ASSERT_TRUE(drops.ok()) << drops.message();
    int found = 0;
    for (const json& i : drops.value()["result"]["interfaces"])
        if (i["interface"] == top->id) {
            EXPECT_NEAR(i["voltageDrop"].get<double>(), 2.5e-9 * rcTop, 1e-12 * 2.5e-9 * rcTop);
            ++found;
        }
    EXPECT_EQ(found, 1);
}

// An interface model that lacks a parameter it declares is refused by every analysis with the reason, never
// read (the analyses used to read the missing value through a null pointer when validation was skipped).
TEST(MatterValidation, AnInterfaceModelWithoutItsParameterIsRefusedNotRead)
{
    using namespace matter_test;
    auto p = example("b-energy-converter.resonant");
    ASSERT_TRUE(p);
    matter::Architecture a = architecture(*p, "arch-bonded");
    matter::Interface* top = a.interfaceById("i-pzt-electrode");
    ASSERT_NE(top, nullptr);
    top->models.push_back({"electrical-contact-resistance", {}});
    ASSERT_EQ(matter::missingInterfaceParameters(*top).size(), 1u);
    for (const char* analysis : {"electrical", "interfaces"}) {
        auto r = coupling::analyzeStack(a, "st-beam", analysis, {{"voltage", 1.0}, {"currentDensity", 1.0}}, p->materials);
        ASSERT_FALSE(r.ok()) << analysis;
        EXPECT_NE(r.message().find("needs 'resistance'"), std::string::npos) << analysis << ": " << r.message();
    }
    matter::Architecture b = architecture(*p, "arch-bonded");
    matter::Interface* bond = b.interfaceById("i-substrate-bond");
    ASSERT_NE(bond, nullptr);
    bond->models = {{"thermal-contact-resistance", {}}, {"perfect", {}}};
    auto thermal = coupling::analyzeStack(b, "st-beam", "thermal", json::object(), p->materials);
    ASSERT_FALSE(thermal.ok());
    EXPECT_NE(thermal.message().find("needs 'resistance'"), std::string::npos) << thermal.message();
}
