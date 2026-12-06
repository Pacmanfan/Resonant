// The optics domain's physics against closed forms (REQ-CHAT-20261206-002, RES-COPT-003,
// RES-COPT-007): reflection, Snell's law, total internal reflection, Fresnel (dielectric and
// metal), dispersion at the d line, absorption, and the surfaces' intersections against brute
// force.
#include "materials/Material.h"
#include "optics/Interface.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticalMedium.h"
#include "optics/OpticalSurface.h"
#include "optics/Sampling.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>

using namespace resonant;
using namespace resonant::optics;

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kD = 587.56e-9;  // the helium d line

Vec3 inPlane(double angle)  // a unit direction at `angle` from -z, travelling down onto z = 0
{
    return Vec3(std::sin(angle), 0.0, -std::cos(angle));
}
}  // namespace

TEST(OpticsInterface, ReflectionKeepsTheAngleWhicheverWayTheNormalFaces)
{
    const Vec3 d = inPlane(0.6);
    for (const Vec3& n : {Vec3(Vec3::UnitZ()), Vec3(-Vec3::UnitZ())}) {
        const Vec3 r = reflect(d, n);
        EXPECT_NEAR(r.norm(), 1.0, 1e-15);
        EXPECT_NEAR(r.x(), d.x(), 1e-15);
        EXPECT_NEAR(r.z(), -d.z(), 1e-15);
    }
}

TEST(OpticsInterface, RefractionFollowsSnellsLaw)
{
    for (double i : {0.0, 0.2, 0.5, 0.9, 1.3}) {
        const auto t = refract(inPlane(i), Vec3::UnitZ(), 1.0, 1.5);
        ASSERT_TRUE(t.has_value());
        EXPECT_NEAR(t->norm(), 1.0, 1e-14);
        const double sinT = std::hypot(t->x(), t->y());
        EXPECT_NEAR(1.0 * std::sin(i), 1.5 * sinT, 1e-14);
        EXPECT_LT(t->z(), 0.0);              // it goes on into the second medium
        EXPECT_NEAR(t->y(), 0.0, 1e-15);     // in the plane of incidence
        EXPECT_GE(t->x(), 0.0);
    }
}

TEST(OpticsInterface, TotalInternalReflectionBeyondTheCriticalAngle)
{
    const double critical = *criticalAngle(1.5, 1.0);
    EXPECT_NEAR(critical, std::asin(1.0 / 1.5), 1e-15);
    EXPECT_TRUE(refract(inPlane(critical - 1e-3), Vec3::UnitZ(), 1.5, 1.0).has_value());
    EXPECT_FALSE(refract(inPlane(critical + 1e-3), Vec3::UnitZ(), 1.5, 1.0).has_value());
    const FresnelResult f = fresnel(std::cos(critical + 1e-3), 1.5, 1.0);
    EXPECT_TRUE(f.totalInternalReflection);
    EXPECT_DOUBLE_EQ(f.reflectance, 1.0);
    EXPECT_FALSE(criticalAngle(1.0, 1.5).has_value());
}

TEST(OpticsInterface, FresnelAtNormalIncidence)
{
    for (double n2 : {1.33, 1.5, 1.77, 2.4}) {
        const double expected = std::pow((1.0 - n2) / (1.0 + n2), 2);
        const FresnelResult f = fresnel(1.0, 1.0, n2);
        EXPECT_NEAR(f.rs, expected, 1e-15);
        EXPECT_NEAR(f.rp, expected, 1e-15);
        EXPECT_NEAR(f.reflectance, expected, 1e-15);
    }
}

TEST(OpticsInterface, FresnelAtObliqueIncidenceMatchesTheClosedFormsAndConservesEnergy)
{
    const double n1 = 1.0, n2 = 1.5;
    for (double i : {0.3, 0.7, 1.1, 1.4}) {
        const double t = std::asin(n1 * std::sin(i) / n2);
        const double ci = std::cos(i), ct = std::cos(t);
        const double rs = (n1 * ci - n2 * ct) / (n1 * ci + n2 * ct), rp = (n2 * ci - n1 * ct) / (n2 * ci + n1 * ct);
        const double ts = 2 * n1 * ci / (n1 * ci + n2 * ct), tp = 2 * n1 * ci / (n2 * ci + n1 * ct);
        const FresnelResult f = fresnel(ci, n1, n2);
        EXPECT_NEAR(f.rs, rs * rs, 1e-14);
        EXPECT_NEAR(f.rp, rp * rp, 1e-14);
        // Transmittance from the transmission amplitudes: R + T = 1 for each polarization.
        const double Ts = n2 * ct / (n1 * ci) * ts * ts, Tp = n2 * ct / (n1 * ci) * tp * tp;
        EXPECT_NEAR(f.rs + Ts, 1.0, 1e-14);
        EXPECT_NEAR(f.rp + Tp, 1.0, 1e-14);
    }
}

TEST(OpticsInterface, NoPReflectionAtBrewstersAngle)
{
    const double b = brewsterAngle(1.0, 1.5);
    EXPECT_NEAR(b, std::atan(1.5), 1e-15);
    const FresnelResult f = fresnel(std::cos(b), 1.0, 1.5);
    EXPECT_LT(f.rp, 1e-28);
    EXPECT_GT(f.rs, 0.14);
}

TEST(OpticsInterface, MetalReflectanceFromTheComplexIndex)
{
    // Normal incidence: R = ((n - 1)^2 + k^2) / ((n + 1)^2 + k^2).
    for (const char* id : {"aluminium", "gold", "stainless-steel"}) {
        auto m = OpticalMedium::fromReference(id);
        ASSERT_TRUE(m) << m.message();
        for (double lambda : {450e-9, 550e-9, 650e-9}) {
            const std::complex<double> n = m.value().index(lambda);
            const double expected = (std::pow(n.real() - 1, 2) + n.imag() * n.imag()) / (std::pow(n.real() + 1, 2) + n.imag() * n.imag());
            EXPECT_NEAR(fresnel(1.0, 1.0, n).reflectance, expected, 1e-14) << id;
            EXPECT_TRUE(m.value().opaque(lambda)) << id;
        }
    }
    // Aluminium reflects about 92 % of visible light; gold is yellow: far more red than blue.
    const OpticalMedium al = OpticalMedium::fromReference("aluminium").take(), au = OpticalMedium::fromReference("gold").take();
    const double rAl = fresnel(1.0, 1.0, al.index(550e-9)).reflectance;
    EXPECT_GT(rAl, 0.90);
    EXPECT_LT(rAl, 0.94);
    EXPECT_GT(fresnel(1.0, 1.0, au.index(650e-9)).reflectance, 0.9);
    EXPECT_LT(fresnel(1.0, 1.0, au.index(450e-9)).reflectance, 0.45);
    // Obliquely, s reflects more and p less than at normal incidence (p dips near the principal
    // angle); at grazing incidence everything is reflected.
    const FresnelResult oblique = fresnel(std::cos(kPi / 3), 1.0, al.index(550e-9));
    EXPECT_GT(oblique.rs, rAl);
    EXPECT_LT(oblique.rp, rAl);
    EXPECT_GT(fresnel(std::cos(0.4999 * kPi), 1.0, al.index(550e-9)).reflectance, 0.99);
}

TEST(OpticsMaterials, RefractiveIndicesAtTheDLineMatchTheirSources)
{
    const struct {
        const char* id;
        double n, tolerance;
    } expected[] = {
        {"n-bk7", 1.5168, 2e-4},          {"fused-silica", 1.4585, 2e-4}, {"water", 1.3330, 5e-4},
        {"borosilicate", 1.4714, 1e-3},   {"sapphire", 1.7680, 1e-3},     {"pmma", 1.4905, 2e-3},
        {"polycarbonate", 1.5855, 3e-3}, {"air", 1.000277, 3e-6},
    };
    for (const auto& e : expected) {
        auto m = OpticalMedium::fromReference(e.id);
        ASSERT_TRUE(m) << e.id << ": " << m.message();
        EXPECT_NEAR(m.value().index(kD).real(), e.n, e.tolerance) << e.id;
        EXPECT_FALSE(m.value().opaque(kD)) << e.id;
        EXPECT_TRUE(m.value().inRange(kD)) << e.id;
    }
    // Normal dispersion: blue is bent more than red.
    const OpticalMedium bk7 = OpticalMedium::fromReference("n-bk7").take();
    EXPECT_GT(bk7.index(450e-9).real(), bk7.index(650e-9).real());
    // Every catalogue entry names its source.
    for (const ReferenceOpticalMaterial& r : referenceOpticalMaterials()) {
        EXPECT_FALSE(r.source.empty()) << r.id;
        EXPECT_FALSE(r.dataset.empty()) << r.id;
        EXPECT_LT(r.model.minWavelength, r.model.maxWavelength) << r.id;
    }
    EXPECT_FALSE(OpticalMedium::fromReference("unobtainium"));
}

TEST(OpticsMaterials, AbsorptionCoefficientFromTheExtinctionCoefficient)
{
    const OpticalMedium m = OpticalMedium::constant("tinted", 1.5, 1e-6);
    EXPECT_NEAR(m.absorptionCoefficient(500e-9), 4 * kPi * 1e-6 / 500e-9, 1e-9);
    EXPECT_FALSE(m.opaque(500e-9));
    EXPECT_TRUE(OpticalMedium::constant("metal", 1.0, 5.0).opaque(500e-9));
    EXPECT_DOUBLE_EQ(OpticalMedium::vacuum().index(500e-9).real(), 1.0);
}

TEST(OpticsMaterials, ALibraryMaterialCarriesTheCatalogueData)
{
    Material material(Id("glass"), "N-BK7 sheet");
    const ReferenceOpticalMaterial* reference = findReferenceOpticalMaterial("n-bk7");
    ASSERT_NE(reference, nullptr);
    ASSERT_TRUE(applyOpticalProperties(material, *reference));
    EXPECT_TRUE(material.appliesTo(PhysicsDomain::Optical));
    auto medium = OpticalMedium::fromMaterial(material);
    ASSERT_TRUE(medium) << medium.message();
    for (double lambda : {400e-9, 550e-9, 700e-9, 1000e-9})
        EXPECT_NEAR(medium.value().index(lambda).real(), reference->model.index(lambda).real(), 2e-5) << lambda;
    EXPECT_EQ(medium.value().origin(), "library material");
    EXPECT_EQ(toString(PhysicsDomain::Optical), "optical");
    EXPECT_EQ(physicsDomainFromString("optical"), PhysicsDomain::Optical);
}

// --- surfaces ---------------------------------------------------------------------------------

TEST(OpticsSurfaces, APlaneIsHitWhereTheRayMeetsIt)
{
    const OpticalSurface s = OpticalSurface::plane(Vec3(0, 0, 0.2), Vec3(0, 0, 1), Vec3(0, 1, 0), 0.1, 0.05);
    const Vec3 o(0.01, 0.02, 0.5), d = Vec3(0.02, -0.01, -1).normalized();
    const auto h = s.intersect(o, d, 0, 1e9);
    ASSERT_TRUE(h.has_value());
    EXPECT_NEAR(h->point.z(), 0.2, 1e-15);
    EXPECT_NEAR((o + h->t * d - h->point).norm(), 0.0, 1e-15);
    EXPECT_NEAR(h->normal.z(), 1.0, 1e-15);
    EXPECT_FALSE(s.intersect(Vec3(0.2, 0, 0.5), Vec3(0, 0, -1), 0, 1e9).has_value());  // outside the rectangle
    EXPECT_FALSE(s.intersect(o, -d, 0, 1e9).has_value());                              // behind the ray
}

TEST(OpticsSurfaces, SphereAndHeightFieldHitsAgreeWithBruteForce)
{
    // A convex cap (centre of curvature on the -w side) and a freeform field, against a fine
    // march along the ray with bisection on the implicit surface.
    const OpticalSurface cap = OpticalSurface::sphere(Vec3(0, 0, 0), Vec3(0, 0, 1), Vec3(0, 1, 0), -0.08, 0.05, 0.05);
    HeightField f = HeightField::flat(33, 33, 0.06, 0.06);
    for (int j = 0; j < f.ny; ++j)
        for (int i = 0; i < f.nx; ++i)
            f.z[std::size_t(j) * f.nx + i] = 4e-4 * std::sin(0.4 * i) * std::cos(0.3 * j);
    const OpticalSurface field = OpticalSurface::heightField(Vec3(0, 0, 0), Vec3(0, 0, 1), Vec3(0, 1, 0), f);
    auto heightOf = [&](const OpticalSurface& s, double x, double y) {
        if (s.shape() == SurfaceShape::HeightField)
            return s.field().at(x, y);
        const double R = s.radius();
        return R - (R > 0 ? 1 : -1) * std::sqrt(R * R - x * x - y * y);
    };
    for (const OpticalSurface* s : {&cap, &field}) {
        int hits = 0;
        for (std::uint64_t k = 0; k < 400; ++k) {
            const double x0 = (haltonUniform(7, k, 0) - 0.5) * 0.04, y0 = (haltonUniform(7, k, 1) - 0.5) * 0.04;
            const Vec3 o(x0, y0, 0.05);
            const Vec3 d = Vec3((haltonUniform(7, k, 2) - 0.5) * 0.3, (haltonUniform(7, k, 3) - 0.5) * 0.3, -1).normalized();
            auto g = [&](double t) {
                const Vec3 p = o + t * d;
                return p.z() - heightOf(*s, p.x(), p.y());
            };
            double a = 0, b = 0;
            const double step = 1e-5;
            for (double t = step; t < 0.2; t += step)
                if (g(t) <= 0) {
                    a = t - step;
                    b = t;
                    break;
                }
            const auto h = s->intersect(o, d, 0, 1e9);
            if (b == 0) {
                EXPECT_FALSE(h.has_value());
                continue;
            }
            for (int it = 0; it < 80; ++it)
                (g(0.5 * (a + b)) > 0 ? a : b) = 0.5 * (a + b);
            const Vec3 p = o + 0.5 * (a + b) * d;
            if (!s->inside(p.x(), p.y()))
                continue;
            ASSERT_TRUE(h.has_value()) << k;
            EXPECT_NEAR(h->t, 0.5 * (a + b), 1e-10) << k;
            EXPECT_NEAR(h->normal.norm(), 1.0, 1e-12);
            EXPECT_GT(h->normal.z(), 0.0);
            ++hits;
        }
        EXPECT_GT(hits, 300);
    }
}

TEST(OpticsSurfaces, AHeightFieldsSlopeIsItsDerivative)
{
    HeightField f = HeightField::flat(17, 9, 0.08, 0.04);
    for (int j = 0; j < f.ny; ++j)
        for (int i = 0; i < f.nx; ++i)
            f.z[std::size_t(j) * f.nx + i] = 1e-3 * std::cos(0.5 * i + 0.2 * j * j);
    for (const auto& [x, y] : std::vector<std::pair<double, double>>{{0.0011, 0.0023}, {0.013, -0.007}, {-0.031, 0.011}}) {
        double gx, gy;
        f.gradient(x, y, gx, gy);
        const double h = 1e-7;  // off the nodes: Catmull-Rom's second derivative jumps there
        EXPECT_NEAR(gx, (f.at(x + h, y) - f.at(x - h, y)) / (2 * h), 1e-6);
        EXPECT_NEAR(gy, (f.at(x, y + h) - f.at(x, y - h)) / (2 * h), 1e-6);
    }
    // Catmull-Rom interpolation passes through the nodes.
    EXPECT_NEAR(f.at(-0.04 + 5 * 0.005, -0.02 + 3 * 0.005), f.node(5, 3), 1e-15);
}

TEST(OpticsSurfaces, ARayFindsAHeightFieldWhereItRisesAboveItsHighestNode)
{
    // Catmull-Rom overshoots its nodes: beside a step the surface rises above the highest node
    // and dips below the lowest. Intersection must not clip those parts away; inverse-designed
    // fields peak between nodes (REQ-CHAT-20261206-003).
    HeightField f = HeightField::flat(6, 5, 0.1, 0.08);
    for (int j = 0; j < f.ny; ++j)
        for (int i = 0; i < f.nx; ++i)
            f.z[std::size_t(j) * f.nx + i] = i <= 2 ? 4e-4 : 0.0;
    const double dx = 0.1 / 5, xHigh = -0.05 + 1.5 * dx, xLow = -0.05 + 3.5 * dx;  // mid-cell beside the step
    ASSERT_GT(f.at(xHigh, 0.0), f.maxZ() + 2e-5);
    ASSERT_LT(f.at(xLow, 0.0), f.minZ() - 2e-5);
    const OpticalSurface s = OpticalSurface::heightField(Vec3(0, 0, 0), Vec3(0, 0, 1), Vec3(0, 1, 0), f);
    for (double x : {xHigh, xLow}) {
        const auto down = s.intersect(Vec3(x, 0.0, 0.01), Vec3(0, 0, -1), 0, 1);
        ASSERT_TRUE(down.has_value()) << x;
        EXPECT_NEAR(down->point.z(), f.at(x, 0.0), 1e-12);
        const auto up = s.intersect(Vec3(x, 0.0, -0.01), Vec3(0, 0, 1), 0, 1);
        ASSERT_TRUE(up.has_value()) << x;
        EXPECT_NEAR(up->t, 0.01 + f.at(x, 0.0), 1e-12);
    }
    // The bounds hold the interpolated surface of arbitrary fields...
    for (std::uint64_t k = 0; k < 40; ++k) {
        HeightField g = HeightField::flat(5, 4, 0.04, 0.03);
        for (std::size_t n = 0; n < g.z.size(); ++n)
            g.z[n] = 1e-3 * (haltonUniform(11, 40 * n + k, 0) - 0.5);
        for (std::uint64_t q = 0; q < 300; ++q) {
            const double h = g.at((haltonUniform(13, q, 0) - 0.5) * 0.04, (haltonUniform(13, q, 1) - 0.5) * 0.03);
            EXPECT_GE(h, g.lowerBound() - 1e-18);
            EXPECT_LE(h, g.upperBound() + 1e-18);
        }
    }
    // ...and are reached: ones where the weights at a cell's centre are positive, zeros where
    // they are negative.
    HeightField g = HeightField::flat(6, 6, 0.05, 0.05);
    for (int b = 0; b < 4; ++b)
        for (int a = 0; a < 4; ++a)
            g.z[std::size_t(1 + b) * 6 + 1 + a] = ((a == 1 || a == 2) == (b == 1 || b == 2)) ? 1e-3 : 0.0;
    EXPECT_NEAR(g.at(0.0, 0.0), g.upperBound(), 1e-15);
    EXPECT_NEAR(g.upperBound(), 1e-3 * (1 + 9.0 / 32), 1e-15);
}

TEST(OpticsSurfaces, APlanesProfileBoundsItsApertureLikeAPlatesWallMeetsItsFaces)
{
    // A wall 0.1 m long and 0.02 m tall whose glass ends at two curves: a straight one below
    // and a raised one above (Catmull-Rom through 0.002, 0.008, 0.004).
    OpticalSurface wall = OpticalSurface::plane(Vec3(0, 0, 0), Vec3(1, 0, 0), Vec3(0, 0, 1), 0.1, 0.02);
    wall.setProfile({-0.006, -0.006}, {0.002, 0.008, 0.004});
    ASSERT_TRUE(wall.profiled());
    EXPECT_NEAR(wall.profileHigh(0.0), 0.008, 1e-15);  // through its nodes
    EXPECT_NEAR(wall.profileLow(0.03), -0.006, 1e-15);
    EXPECT_TRUE(wall.inside(0.0, 0.0079));
    EXPECT_FALSE(wall.inside(0.0, 0.0081));  // above the face: no wall there
    EXPECT_FALSE(wall.inside(0.049, 0.0045));
    EXPECT_FALSE(wall.inside(0.0, -0.0061));
    EXPECT_FALSE(wall.intersect(Vec3(-1, 0, 0.009), Vec3(1, 0, 0), 0, 10).has_value());  // local (0, 0.009)
    EXPECT_TRUE(wall.intersect(Vec3(-1, 0, 0.007), Vec3(1, 0, 0), 0, 10).has_value());
    // Its area is the integral between the curves (Simpson's rule on the cubic pieces is exact).
    double a = 0;
    const int n = 2000;
    for (int i = 0; i <= n; ++i) {
        const double x = -0.05 + 0.1 * i / n, w = (i == 0 || i == n) ? 1 : (i % 2 ? 4 : 2);
        a += w * (wall.profileHigh(x) - wall.profileLow(x));
    }
    EXPECT_NEAR(wall.area(), a * 0.1 / (3 * n), 1e-9);
    // It is part of the surface's JSON.
    auto back = OpticalSurface::fromJson(wall.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), wall.toJson());
    EXPECT_FALSE(back.value().inside(0.0, 0.0081));
    nlohmann::json bad = wall.toJson();
    bad["profile"][1] = {0.001};
    EXPECT_FALSE(OpticalSurface::fromJson(bad));
}

TEST(OpticsSurfaces, AMeshsHierarchyFindsTheSameNearestHitAsEveryTriangle)
{
    const OpticalSurface cap = OpticalSurface::sphere(Vec3(0, 0, 0), Vec3(0, 0, 1), Vec3(0, 1, 0), -0.05, 0.08, 0.08);
    const TriangleMesh tess = cap.tessellate(40);
    const OpticalSurface mesh = OpticalSurface::mesh(tess, Mat4::Identity());
    ASSERT_EQ(mesh.triangleCount(), tess.triangleCount());
    for (std::uint64_t k = 0; k < 300; ++k) {
        const Vec3 o((haltonUniform(3, k, 0) - 0.5) * 0.1, (haltonUniform(3, k, 1) - 0.5) * 0.1, 0.1);
        const Vec3 d = Vec3((haltonUniform(3, k, 2) - 0.5) * 0.4, (haltonUniform(3, k, 3) - 0.5) * 0.4, -1).normalized();
        double best = 1e9;
        for (std::size_t t = 0; t < tess.triangleCount(); ++t) {
            const Vec3 a = tess.positions[tess.indices[3 * t]].cast<double>(), b = tess.positions[tess.indices[3 * t + 1]].cast<double>(),
                       c = tess.positions[tess.indices[3 * t + 2]].cast<double>();
            // Plane of the triangle, then the barycentric test.
            const Vec3 n = (b - a).cross(c - a);
            const double denom = n.dot(d);
            if (std::abs(denom) < 1e-300)
                continue;
            const double t0 = n.dot(a - o) / denom;
            if (t0 <= 0 || t0 >= best)
                continue;
            const Vec3 p = o + t0 * d;
            const double w0 = (b - p).cross(c - p).dot(n), w1 = (c - p).cross(a - p).dot(n), w2 = (a - p).cross(b - p).dot(n);
            if (w0 >= 0 && w1 >= 0 && w2 >= 0)
                best = t0;
        }
        const auto h = mesh.intersect(o, d, 0, 1e9);
        if (best == 1e9) {
            EXPECT_FALSE(h.has_value()) << k;
        } else {
            ASSERT_TRUE(h.has_value()) << k;
            EXPECT_NEAR(h->t, best, 1e-12) << k;
        }
    }
}

TEST(OpticsSurfaces, SurfacesRoundTripThroughJson)
{
    HeightField f = HeightField::flat(4, 3, 0.02, 0.01);
    f.z = {0, 1e-4, 2e-4, 0, 0, 1e-4, 0, 0, 3e-5, 0, 1e-5, 0};
    for (const OpticalSurface& s : {OpticalSurface::plane(Vec3(1, 2, 3), Vec3(0, 1, 0), Vec3(0, 0, 1), 0.2, 0.1, "disc"),
                                    OpticalSurface::sphere(Vec3(0, 0, 0), Vec3(0, 0, 1), Vec3(0, 1, 0), 0.1, 0.05, 0.05),
                                    OpticalSurface::heightField(Vec3(0, 0, 0.1), Vec3(0, 0, -1), Vec3(1, 0, 0), f)}) {
        auto back = OpticalSurface::fromJson(s.toJson());
        ASSERT_TRUE(back) << back.message();
        EXPECT_EQ(back.value().toJson(), s.toJson());
    }
    EXPECT_FALSE(OpticalSurface::fromJson({{"shape", "sphere"}, {"radius", 0.01}, {"width", 0.05}}));  // wider than its sphere
    EXPECT_FALSE(OpticalSurface::fromJson({{"shape", "height-field"}, {"nx", 3}, {"ny", 3}, {"heights", {1, 2}}}));
    EXPECT_FALSE(OpticalSurface::fromJson({{"shape", "torus"}}));
}
