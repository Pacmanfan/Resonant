// Plates of any outline: the discrete Kirchhoff triangle, outline meshing, supports and
// the harmonic power balance (REQ-CHAT-20261129-004 stage 2, RES-VMF; ADR-000293).
// The references are closed forms computed here independently of the solver: Navier
// (simply supported rectangle), Lame's membrane eigenvalues (simply supported
// equilateral triangle), the clamped and free circular plate's Bessel equations.

#include "mechanics/Analyses.h"
#include "mechanics/DisplayMesh.h"
#include "mechanics/HarmonicPower.h"
#include "mechanics/PlateOutline.h"
#include "mechanics/PlateTriangle.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <vector>

using namespace resonant;
using namespace resonant::mechanics;

namespace {

ElasticMaterial plateSteel()
{
    ElasticMaterial m;
    m.name = "steel (plate tests)";
    m.density = 7800.0;
    m.youngsModulus = 200e9;
    m.poissonsRatio = 0.3;
    return m;
}

// Kirchhoff frequency parameter lambda^2 = omega L^2 sqrt(rho h / D).
double lambdaSquared(double frequencyHz, double length, const ElasticMaterial& m, double h)
{
    return 2.0 * std::numbers::pi * frequencyHz * length * length * std::sqrt(m.density * h / m.plateBendingStiffness(h));
}

std::vector<double> elasticLambdas(const PlateModel& plate, int count, double length, double h, int skipBelow = 0)
{
    const SystemMatrices system = assemble(plate.model);
    auto modal = solveModal(plate.model, system, count + skipBelow);
    EXPECT_TRUE(modal) << modal.message();
    std::vector<double> out;
    for (size_t i = static_cast<size_t>(skipBelow); i < modal.value().modes.size(); ++i)
        out.push_back(lambdaSquared(modal.value().modes[i].frequencyHz, length, plate.model.materials[0], h));
    return out;
}

double besselJ(int n, double x) { return std::cyl_bessel_j(static_cast<double>(n), x); }
double besselI(int n, double x) { return std::cyl_bessel_i(static_cast<double>(n), x); }
double besselJp(int n, double x) { return n == 0 ? -besselJ(1, x) : besselJ(n - 1, x) - n / x * besselJ(n, x); }
double besselIp(int n, double x) { return n == 0 ? besselI(1, x) : besselI(n - 1, x) - n / x * besselI(n, x); }

// Roots of f on (lo, hi) by scanning and bisection.
std::vector<double> roots(const std::function<double(double)>& f, double lo, double hi, int samples = 4000)
{
    std::vector<double> out;
    double a = lo, fa = f(a);
    for (int i = 1; i <= samples; ++i) {
        const double b = lo + (hi - lo) * i / samples, fb = f(b);
        if (std::isfinite(fa) && std::isfinite(fb) && ((fa < 0) != (fb < 0))) {
            double x0 = a, x1 = b, f0 = fa;
            for (int k = 0; k < 200; ++k) {
                const double m = 0.5 * (x0 + x1), fm = f(m);
                if ((fm < 0) == (f0 < 0)) {
                    x0 = m;
                    f0 = fm;
                } else
                    x1 = m;
            }
            out.push_back(0.5 * (x0 + x1));
        }
        a = b;
        fa = fb;
    }
    return out;
}

// The circular plate's lambda^2 (radius as length), each n > 0 twice (cos and sin), sorted.
std::vector<double> circleReference(bool clamped, double nu, int count)
{
    std::vector<double> all;
    for (int n = 0; n <= 8; ++n) {
        auto clampedChar = [n](double l) { return besselJ(n, l) * besselIp(n, l) - besselI(n, l) * besselJp(n, l); };
        auto freeChar = [n, nu](double l) {
            const double J = besselJ(n, l), Jp = besselJp(n, l), I = besselI(n, l), Ip = besselIp(n, l);
            const double a1 = l * l * J + (1 - nu) * (l * Jp - n * n * J), a2 = l * l * I - (1 - nu) * (l * Ip - n * n * I);
            const double b1 = l * l * l * Jp + (1 - nu) * n * n * (l * Jp - J), b2 = l * l * l * Ip - (1 - nu) * n * n * (l * Ip - I);
            return a1 * b2 - a2 * b1;
        };
        const std::vector<double> r = clamped ? roots(clampedChar, 0.5, 12.0) : roots(freeChar, 0.3, 12.0);
        for (const double l : r) {
            // the free equation has the rigid modes' trivial root near 0 for n = 0, 1: none is found above 0.3
            all.push_back(l * l);
            if (n > 0)
                all.push_back(l * l);
        }
    }
    std::sort(all.begin(), all.end());
    all.resize(static_cast<size_t>(count));
    return all;
}

void expectClose(const std::vector<double>& computed, const std::vector<double>& reference, double relative, const char* what)
{
    ASSERT_GE(computed.size(), reference.size());
    for (size_t i = 0; i < reference.size(); ++i)
        EXPECT_NEAR(computed[i], reference[i], relative * reference[i]) << what << " mode " << i;
}

}  // namespace

TEST(PlateTriangle, ReproducesConstantCurvatureAndRigidMotions)
{
    const ElasticMaterial m = plateSteel();
    const PlaneTriangle p{Eigen::Vector2d(0.01, -0.02), Eigen::Vector2d(0.13, 0.015), Eigen::Vector2d(0.035, 0.11)};
    ASSERT_GT(triangleSignedArea(p), 0.0);
    // w = a x^2 + b x y + c y^2 + d x + e y + f
    const double a = 0.7, b = -0.4, c = 1.3, d = 0.2, e = -0.5, f = 0.03;
    auto dofs = [&](double qa, double qb, double qc, double qd, double qe, double qf) {
        Eigen::Matrix<double, 9, 1> u;
        for (int i = 0; i < 3; ++i) {
            const double x = p[static_cast<size_t>(i)].x(), y = p[static_cast<size_t>(i)].y();
            u(3 * i) = qa * x * x + qb * x * y + qc * y * y + qd * x + qe * y + qf;
            u(3 * i + 1) = qb * x + 2 * qc * y + qe;       // dw/dy
            u(3 * i + 2) = -(2 * qa * x + qb * y + qd);    // -dw/dx
        }
        return u;
    };
    const Eigen::Matrix<double, 9, 1> u = dofs(a, b, c, d, e, f);
    for (const auto& l : {std::array<double, 2>{0.2, 0.3}, std::array<double, 2>{0.6, 0.1}, std::array<double, 2>{0.05, 0.9}}) {
        const Eigen::Vector3d k = plateTriangleCurvature(p, l[0], l[1]) * u;
        EXPECT_NEAR(k(0), 2 * a, 1e-9);
        EXPECT_NEAR(k(1), 2 * c, 1e-9);
        EXPECT_NEAR(k(2), 2 * b, 1e-9);
    }
    Eigen::MatrixXd K, M;
    plateTriangleMatrices(m, 1e-3, p, K, M);
    EXPECT_LT((K - K.transpose()).norm(), 1e-9 * K.norm());
    for (const auto& rigid : {dofs(0, 0, 0, 0, 0, 1), dofs(0, 0, 0, 1, 0, 0), dofs(0, 0, 0, 0, 1, 0)})
        EXPECT_LT((K * rigid).norm(), 1e-9 * K.norm() * rigid.norm());
    // Constant curvature: the element's strain energy is the exact one.
    const double D = m.plateBendingStiffness(1e-3), nu = m.poissonsRatio, area = triangleSignedArea(p);
    const double exact = 0.5 * D * area * (4 * a * a + 4 * c * c + 2 * nu * 4 * a * c + 0.5 * (1 - nu) * 4 * b * b);
    EXPECT_NEAR(0.5 * u.dot(K * u), exact, 1e-9 * exact);
    // The mass of a unit translation is rho h A; the interpolation reproduces every quadratic.
    const Eigen::Matrix<double, 9, 1> one = dofs(0, 0, 0, 0, 0, 1);
    EXPECT_NEAR(one.dot(M * one), m.density * 1e-3 * area, 1e-12 * m.density * 1e-3 * area);
    const PlateTriangleInterpolation in = plateTriangleInterpolation(p);
    for (const auto& l : {std::array<double, 2>{0.2, 0.3}, std::array<double, 2>{0.45, 0.45}, std::array<double, 2>{0.0, 0.0}}) {
        const Eigen::Vector2d x = (1 - l[0] - l[1]) * p[0] + l[0] * p[1] + l[1] * p[2];
        const double w = a * x.x() * x.x() + b * x.x() * x.y() + c * x.y() * x.y() + d * x.x() + e * x.y() + f;
        EXPECT_NEAR(in.at(x) * u, w, 1e-12);
    }
}

TEST(PlateOutlines, SimplySupportedSquareMatchesNavierAndTheRectangularElement)
{
    PlateSpec spec;
    spec.outline = rectangleOutline(0.3, 0.3);
    spec.material = plateSteel();
    spec.edge = EdgeCondition::SimplySupported;
    spec.divisions = 12;
    auto plate = buildPlate(spec);
    ASSERT_TRUE(plate) << plate.message();
    const std::vector<double> computed = elasticLambdas(plate.value(), 6, 0.3, spec.thickness);
    const double pi2 = std::numbers::pi * std::numbers::pi;
    expectClose(computed, {2 * pi2, 5 * pi2, 5 * pi2, 8 * pi2, 10 * pi2, 10 * pi2}, 0.02, "simply supported square (Navier)");
}

TEST(PlateOutlines, SimplySupportedEquilateralTriangleMatchesLame)
{
    PlateSpec spec;
    spec.outline = equilateralTriangleOutline(0.3);
    spec.material = plateSteel();
    spec.edge = EdgeCondition::SimplySupported;
    spec.divisions = 14;
    auto plate = buildPlate(spec);
    ASSERT_TRUE(plate) << plate.message();
    const std::vector<double> computed = elasticLambdas(plate.value(), 3, 0.3, spec.thickness);
    // Lame: k^2 a^2 = 16 pi^2 / 9 (m^2 + m n + n^2); (1,1) once, (1,2) twice.
    const double base = 16.0 * std::numbers::pi * std::numbers::pi / 9.0;
    expectClose(computed, {3 * base, 7 * base, 7 * base}, 0.02, "simply supported equilateral triangle (Lame)");
}

TEST(PlateOutlines, ClampedCircleMatchesTheBesselRoots)
{
    PlateSpec spec;
    spec.outline = discOutline(0.15);
    spec.material = plateSteel();
    spec.edge = EdgeCondition::Clamped;
    spec.divisions = 12;
    auto plate = buildPlate(spec);
    ASSERT_TRUE(plate) << plate.message();
    const std::vector<double> reference = circleReference(true, 0.3, 6);
    EXPECT_NEAR(reference[0], 10.2158, 1e-3);
    EXPECT_NEAR(reference[1], 21.2604, 1e-3);
    expectClose(elasticLambdas(plate.value(), 6, 0.15, spec.thickness), reference, 0.02, "clamped circle (Bessel)");
}

TEST(PlateOutlines, FreeCircleMatchesTheFreeEdgeEquationAndHasThreeRigidModes)
{
    PlateSpec spec;
    spec.outline = discOutline(0.15);
    spec.material = plateSteel();
    spec.edge = EdgeCondition::Free;
    spec.divisions = 12;
    auto plate = buildPlate(spec);
    ASSERT_TRUE(plate) << plate.message();
    const SystemMatrices system = assemble(plate.value().model);
    auto modal = solveModal(plate.value().model, system, 10);
    ASSERT_TRUE(modal) << modal.message();
    const auto& modes = modal.value().modes;
    for (int i = 0; i < 3; ++i)
        EXPECT_LT(modes[static_cast<size_t>(i)].frequencyHz, 1e-3 * modes[3].frequencyHz) << "rigid mode " << i;
    std::vector<double> computed;
    for (size_t i = 3; i < modes.size(); ++i)
        computed.push_back(lambdaSquared(modes[i].frequencyHz, 0.15, spec.material, spec.thickness));
    const std::vector<double> reference = circleReference(false, 0.3, 7);
    EXPECT_NEAR(reference[0], 5.358, 2e-3);  // n = 2, s = 0 (Leissa, nu = 0.3)
    expectClose(computed, reference, 0.02, "free circle (Bessel, nu = 0.3)");
}

TEST(PlateOutlines, FrequenciesConvergeUnderRefinement)
{
    PlateSpec spec;
    spec.outline = discOutline(0.15);
    spec.material = plateSteel();
    spec.edge = EdgeCondition::Clamped;
    const double exact = circleReference(true, 0.3, 1)[0];
    std::vector<double> error;
    for (const int rings : {3, 6, 12}) {
        spec.divisions = rings;
        auto plate = buildPlate(spec);
        ASSERT_TRUE(plate) << plate.message();
        error.push_back(std::abs(elasticLambdas(plate.value(), 1, 0.15, spec.thickness)[0] - exact) / exact);
    }
    EXPECT_GT(error[0] / error[1], 2.5);
    EXPECT_GT(error[1] / error[2], 2.5);
    EXPECT_LT(error[2], 0.01);
}

TEST(PlateOutlines, ACantileverSquareMatchesTheClassicalCoefficient)
{
    // Clamped along one edge, free on the others (Leissa, nu = 0.3: lambda^2 = 3.492).
    PlateSpec spec;
    spec.outline = rectangleOutline(0.3, 0.3);
    spec.material = plateSteel();
    spec.polygonEdges = {EdgeCondition::Clamped, EdgeCondition::Free, EdgeCondition::Free, EdgeCondition::Free};
    spec.divisions = 12;
    auto plate = buildPlate(spec);
    ASSERT_TRUE(plate) << plate.message();
    EXPECT_NEAR(elasticLambdas(plate.value(), 1, 0.3, spec.thickness)[0], 3.492, 0.03 * 3.492);
}

TEST(PlateOutlines, OutlinesThatCannotBeMeshedAreRefusedWithTheReason)
{
    EXPECT_FALSE(validateOutline(discOutline(0.0)));
    auto clockwise = rectangleOutline(0.2, 0.1);
    std::reverse(clockwise.vertices.begin(), clockwise.vertices.end());
    EXPECT_FALSE(validateOutline(clockwise));
    // A U shape: its centroid does not see every edge.
    const auto u = polygonOutline({{0, 0}, {0.3, 0}, {0.3, 0.3}, {0.25, 0.3}, {0.25, 0.05}, {0.05, 0.05}, {0.05, 0.3}, {0, 0.3}});
    const Status refused = validateOutline(u);
    EXPECT_FALSE(refused);
    EXPECT_NE(refused.message().find("star-shaped"), std::string::npos);
    EXPECT_FALSE(triangulateOutline(rectangleOutline(0.2, 0.2), 0));
    // A custom star-shaped outline (a guitar-like pentagon) is meshed and covers its area.
    const auto custom = polygonOutline({{-0.12, -0.1}, {0.12, -0.1}, {0.16, 0.05}, {0.0, 0.16}, {-0.16, 0.05}});
    auto mesh = triangulateOutline(custom, 8);
    ASSERT_TRUE(mesh) << mesh.message();
    EXPECT_NEAR(mesh.value().meshArea, outlineArea(custom), 1e-12);
}

TEST(PlateOutlines, SupportsHoldTheirNodesAndTheSamplerInterpolatesTheDeflection)
{
    PlateSpec spec;
    spec.outline = rectangleOutline(0.3, 0.2);
    spec.material = plateSteel();
    spec.supports = {{Eigen::Vector2d(0.0, 0.0), true, "centre clamp"}};
    spec.divisions = 8;
    auto plate = buildPlate(spec);
    ASSERT_TRUE(plate) << plate.message();
    const size_t centre = plate.value().supportNodes.at(0);
    for (int d = 0; d < 3; ++d)
        EXPECT_TRUE(plate.value().model.isFixed(centre, d));
    EXPECT_EQ(plate.value().model.fixedDofCount(), 3u);
    const SystemMatrices system = assemble(plate.value().model);
    auto modal = solveModal(plate.value().model, system, 4);
    ASSERT_TRUE(modal) << modal.message();
    const Eigen::VectorXd& shape = modal.value().modes[2].shape;
    const PlateDeflectionSampler sampler(plate.value());
    for (size_t n = 0; n < plate.value().mesh.points.size(); n += 7) {
        double w = 0.0;
        ASSERT_TRUE(sampler.deflection(shape, plate.value().mesh.points[n], w));
        EXPECT_NEAR(w, shape(static_cast<Eigen::Index>(plate.value().model.dof(n, 0))), 1e-9 * shape.cwiseAbs().maxCoeff());
    }
    double w = 0.0;
    EXPECT_FALSE(sampler.deflection(shape, Eigen::Vector2d(0.2, 0.0), w));
    EXPECT_FALSE(sampler.inside(Eigen::Vector2d(0.2, 0.0)));
    EXPECT_TRUE(sampler.inside(Eigen::Vector2d(0.14, 0.09)));
}

TEST(HarmonicPower, TheInputPowerEqualsTheDampingDissipation)
{
    PlateSpec spec;
    spec.outline = rectangleOutline(0.3, 0.3);
    spec.material = plateSteel();
    spec.edge = EdgeCondition::SimplySupported;
    spec.divisions = 8;
    auto plate = buildPlate(spec);
    ASSERT_TRUE(plate) << plate.message();
    const StructuralModel& model = plate.value().model;
    const SystemMatrices system = assemble(model);
    ForceInput force;
    const size_t node = nearestNode(model, Vec3(0.05, 0.03, 0.0));
    force.pattern = forcePattern(model, node, model.normal);
    force.amplitude = 0.5;
    // The simply supported square's fundamental: f = pi / a^2 sqrt(D / (rho h)).
    const double f1 = std::numbers::pi / (0.3 * 0.3) * std::sqrt(model.materials[0].plateBendingStiffness(1e-3) / (7800 * 1e-3));
    for (const DampingKind kind : {DampingKind::LossFactor, DampingKind::Rayleigh})
        for (const double frequency : {f1, 1.7 * f1}) {
            HarmonicSettings settings;
            settings.frequenciesHz = {frequency};
            settings.damping.kind = kind;
            settings.damping.eta = 0.02;
            settings.damping.alpha = 3.0;
            settings.damping.beta = 2e-6;
            auto solution = solveHarmonic(model, system, {force}, {}, settings);
            ASSERT_TRUE(solution) << solution.message();
            const double omega = 2.0 * std::numbers::pi * frequency;
            auto power = harmonicPower(model, system, solution.value().fields.at(0), {force}, omega, settings.damping);
            ASSERT_TRUE(power) << power.message();
            EXPECT_GT(power.value().input, 0.0);
            EXPECT_NEAR(power.value().dissipated, power.value().input, 1e-8 * power.value().input);
            if (kind == DampingKind::LossFactor) {  // P_d = 2 omega eta <V> for a uniform loss factor
                EXPECT_NEAR(power.value().dissipated, 2.0 * omega * 0.02 * power.value().strain, 1e-8 * power.value().dissipated);
            }
        }
    HarmonicSettings modal;
    modal.damping.kind = DampingKind::ModalRatio;
    EXPECT_FALSE(harmonicPower(model, system, Eigen::VectorXcd::Zero(static_cast<Eigen::Index>(model.dofCount())), {force}, 10.0, modal.damping));
}

TEST(PlateOutlines, ATriangularPlateIsDrawnWithBothFacesAndItsOutline)
{
    PlateSpec spec;
    spec.outline = discOutline(0.1);
    spec.material = plateSteel();
    spec.divisions = 4;
    auto plate = buildPlate(spec);
    ASSERT_TRUE(plate) << plate.message();
    const StructuralModel& model = plate.value().model;
    Eigen::VectorXd u = Eigen::VectorXd::Zero(static_cast<Eigen::Index>(model.dofCount()));
    u(static_cast<Eigen::Index>(model.dof(0, 0))) = 1e-3;  // the centre moves along the normal
    const SurfaceMesh mesh = deformedSurface(model, {0, 0, 0}, u, 1.0, {});
    EXPECT_EQ(mesh.indices.size(), 2u * 3u * model.elements.size());
    EXPECT_EQ(mesh.outline.size(), plate.value().mesh.boundary.size());  // the edge, once
    EXPECT_NEAR(mesh.positions[0].z(), 1e-3, 1e-9);
    EXPECT_EQ(std::string(toString(ElementKind::PlateTriangle)), "plate (Kirchhoff, discrete Kirchhoff triangle)");
    EXPECT_TRUE(isPlateKind(ElementKind::PlateTriangle));
    EXPECT_NEAR(model.totalMass(), 7800 * 1e-3 * plate.value().mesh.meshArea, 1e-12);
}
