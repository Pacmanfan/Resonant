// Tensor visualization (REQ-CHAT-20261128-019, RES-VIS-038..041, ADR-000262) against independent
// values: invariants of a diagonal tensor and their invariance under rotation, glyph axes along
// the eigenvectors with signed principal values, the directional property of a conductivity
// whose extremes are its principal values, and the directional Young's modulus of an isotropic
// solid (constant) and of a cubic crystal (the textbook closed form in the direction cosines).
#include "visualization/DerivedQuantities.h"
#include "visualization/FrameTransform.h"
#include "visualization/TensorGlyphs.h"

#include <gtest/gtest.h>

#include <Eigen/Geometry>

#include <cmath>
#include <random>

using namespace resonant;
using namespace resonant::visualization;

namespace {

FieldDataset tensors(const std::vector<Mat3>& t, const std::string& unit = "Pa")
{
    auto points = std::make_shared<std::vector<Vec3>>();
    std::array<std::vector<double>, 6> c;
    const int ij[6][2] = {{0, 0}, {1, 1}, {2, 2}, {0, 1}, {1, 2}, {2, 0}};
    for (std::size_t k = 0; k < t.size(); ++k) {
        points->push_back(Vec3(static_cast<double>(k), 0, 0));
        for (int q = 0; q < 6; ++q)
            c[static_cast<std::size_t>(q)].push_back(t[k](ij[q][0], ij[q][1]));
    }
    FieldDataset d;
    d.name = "stress";
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {"stress", "stress", unit};
    d.metadata.spacing = 1.0;
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = Provenance::Synthetic;
    d.metadata.interpolation = Interpolation::Nearest;
    d.metadata.declareUnknown("uncertainty", "constructed");
    d.geometry = std::make_shared<const Geometry>(Geometry::ofPoints(points));
    d.layout = ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"});
    FieldFrame f;
    for (auto& v : c)
        f.components.push_back(ValueView::own(v));
    d.frames.push_back(f);
    return d;
}

}  // namespace

TEST(VisualizationTensors, InvariantsOfADiagonalTensorAndTheirInvarianceUnderRotation)
{
    Mat3 t = Mat3::Zero();
    t.diagonal() << 3.0, -2.0, 5.0;
    const FieldDataset d = tensors({t});
    auto i1 = invariant(d, 1), i2 = invariant(d, 2), i3 = invariant(d, 3), dev = deviatorNorm(d);
    ASSERT_TRUE(i1 && i2 && i3 && dev) << i1.message() << i2.message() << i3.message() << dev.message();
    EXPECT_DOUBLE_EQ(i1.value().real(0, 0), 6.0);
    EXPECT_DOUBLE_EQ(i2.value().real(0, 0), 3.0 * -2.0 + -2.0 * 5.0 + 5.0 * 3.0);
    EXPECT_DOUBLE_EQ(i3.value().real(0, 0), -30.0);
    EXPECT_NEAR(dev.value().real(0, 0), std::sqrt(1.0 + 16.0 + 9.0), 1e-12);  // deviator (1, -4, 3)
    EXPECT_EQ(i3.value().metadata.quantity.unit, "Pa^3");
    EXPECT_EQ(i2.value().metadata.quantity.unit, "Pa^2");
    RigidTransform r;
    r.rotation = Eigen::AngleAxisd(1.1, Vec3(0.3, -1, 2).normalized()).toRotationMatrix();
    auto turned = transformDataset(d, r, "turned");
    ASSERT_TRUE(turned);
    for (int k = 1; k <= 3; ++k)
        EXPECT_NEAR(invariant(turned.value(), k).value().real(0, 0), invariant(d, k).value().real(0, 0), 1e-9) << k;
    EXPECT_FALSE(invariant(d, 4));
}

TEST(VisualizationTensors, GlyphAxesFollowTheEigenvectorsAndKeepTheSigns)
{
    // Principal stresses 4 (along (1, 1, 0) / sqrt 2), -2 (along (1, -1, 0) / sqrt 2), 1 (along z).
    const Vec3 a = Vec3(1, 1, 0).normalized(), b = Vec3(1, -1, 0).normalized(), c = Vec3::UnitZ();
    const Mat3 t = 4.0 * a * a.transpose() - 2.0 * b * b.transpose() + 1.0 * c * c.transpose();
    const FieldDataset d = tensors({t, 0.5 * t});
    TensorGlyphOptions o;
    o.scale = 0.1;
    auto set = tensorGlyphs(d, 0, o);
    ASSERT_TRUE(set) << set.message();
    ASSERT_EQ(set.value().glyphs.size(), 2u);
    const TensorGlyph& g = set.value().glyphs.front();
    EXPECT_NEAR(g.values(0), 4.0, 1e-12);
    EXPECT_NEAR(g.values(1), 1.0, 1e-12);
    EXPECT_NEAR(g.values(2), -2.0, 1e-12);  // compression stays negative
    EXPECT_NEAR(std::abs(g.axes.col(0).dot(a)), 1.0, 1e-12);
    EXPECT_NEAR(std::abs(g.axes.col(2).dot(b)), 1.0, 1e-12);
    EXPECT_NEAR(g.axes.determinant(), 1.0, 1e-12);
    EXPECT_NEAR(g.radii(2), 0.2, 1e-12);
    EXPECT_NEAR(set.value().glyphs[1].radii(0), 0.2, 1e-12);
    EXPECT_DOUBLE_EQ(set.value().largest, 4.0);
    // Automatic scale: the largest half-axis is half the spacing (1 m between the points).
    auto automatic = tensorGlyphs(d, 0, {});
    ASSERT_TRUE(automatic);
    EXPECT_NEAR(automatic.value().glyphs[0].radii.maxCoeff(), 0.5, 1e-12);
    // Below the minimum fraction: left out and counted.
    o.minimumFraction = 0.6;
    auto thinned = tensorGlyphs(d, 0, o);
    ASSERT_TRUE(thinned);
    EXPECT_EQ(thinned.value().glyphs.size(), 1u);
    EXPECT_EQ(thinned.value().leftOut, 1u);
}

TEST(VisualizationTensors, TheDirectionalPropertyOfAConductivityPeaksAtItsPrincipalValues)
{
    Mat3 k = Mat3::Zero();
    k.diagonal() << 15.0, 3.0, 0.5;  // W/(m K), a fibre composite
    const Mat3 r = Eigen::AngleAxisd(0.7, Vec3(1, 2, 3).normalized()).toRotationMatrix();
    const Mat3 turned = r * k * r.transpose();
    auto s = directionalSurface(turned, 4);
    ASSERT_TRUE(s) << s.message();
    EXPECT_NEAR(s.value().maximum, 15.0, 0.05);
    EXPECT_NEAR(s.value().minimum, 0.5, 0.01);
    EXPECT_GT(std::abs(s.value().maximumDirection.dot(r.col(0))), 0.99);
    for (std::size_t i = 0; i < s.value().positions.size(); i += 17) {
        const Vec3 n = s.value().positions[i].normalized();
        EXPECT_NEAR(s.value().values[i], n.dot(turned * n), 1e-9);
    }
    Mat3 asymmetric = k;
    asymmetric(0, 1) = 1.0;
    EXPECT_FALSE(directionalSurface(asymmetric));
}

TEST(VisualizationTensors, TheDirectionalYoungsModulusOfIsotropicAndCubicSolids)
{
    const auto isotropic = [](double e, double nu) {
        Eigen::Matrix<double, 6, 6> c = Eigen::Matrix<double, 6, 6>::Zero();
        const double l = e * nu / ((1 + nu) * (1 - 2 * nu)), mu = e / (2 * (1 + nu));
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                c(i, j) = l + (i == j ? 2 * mu : 0.0);
        for (int i = 3; i < 6; ++i)
            c(i, i) = mu;
        return c;
    };
    auto steel = youngsModulusSurface(isotropic(200e9, 0.3), VoigtOrder::XxYyZzYzZxXy, 3);
    ASSERT_TRUE(steel) << steel.message();
    EXPECT_NEAR(steel.value().minimum, 200e9, 1e-3 * 200e9);
    EXPECT_NEAR(steel.value().maximum, 200e9, 1e-3 * 200e9);
    // Copper (C11 168.4, C12 121.4, C44 75.4 GPa): 1 / E(n) = S11 - 2 (S11 - S12 - S44 / 2) (n1^2 n2^2 + n2^2 n3^2 + n3^2 n1^2).
    const double c11 = 168.4e9, c12 = 121.4e9, c44 = 75.4e9;
    Eigen::Matrix<double, 6, 6> c = Eigen::Matrix<double, 6, 6>::Zero();
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            c(i, j) = i == j ? c11 : c12;
    for (int i = 3; i < 6; ++i)
        c(i, i) = c44;
    const double s11 = (c11 + c12) / ((c11 - c12) * (c11 + 2 * c12)), s12 = -c12 / ((c11 - c12) * (c11 + 2 * c12)), s44 = 1.0 / c44;
    for (VoigtOrder order : {VoigtOrder::XxYyZzYzZxXy, VoigtOrder::XxYyZzXyYzZx}) {
        auto cu = youngsModulusSurface(c, order, 3);
        ASSERT_TRUE(cu) << cu.message();
        for (std::size_t i = 0; i < cu.value().positions.size(); i += 11) {
            const Vec3 n = cu.value().positions[i].normalized();
            const double j = n.x() * n.x() * n.y() * n.y() + n.y() * n.y() * n.z() * n.z() + n.z() * n.z() * n.x() * n.x();
            EXPECT_NEAR(cu.value().values[i], 1.0 / (s11 - 2.0 * (s11 - s12 - 0.5 * s44) * j), 1e-6 * 1e11) << i;
        }
        EXPECT_GT(cu.value().maximum, 1.5 * cu.value().minimum);  // copper is strongly anisotropic: E<111> / E<100> about 2.9
    }
    Eigen::Matrix<double, 6, 6> unstable = c;
    unstable(0, 0) = -1.0;
    EXPECT_FALSE(youngsModulusSurface(unstable, VoigtOrder::XxYyZzYzZxXy));
}
