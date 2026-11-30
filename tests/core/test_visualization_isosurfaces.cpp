// Isosurfaces and cross-sections (REQ-CHAT-20261128-018, RES-VIS-035..037, ADR-000261) against
// closed forms: the level set of a linear field is its exact plane with the exact area; the
// sphere of r^2 is found to second order with the area of a sphere, closed (every edge shared by
// two triangles, Euler characteristic 2), oriented and with radial shading normals; nested
// levels; masked cells; cross-sections and values on a surface read exactly for linear data.
#include "visualization/Isosurfaces.h"

#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <set>

using namespace resonant;
using namespace resonant::visualization;

namespace {

constexpr double kPiValue = 3.14159265358979323846;

template <typename F>
FieldDataset boxField(int n, F&& f, const std::string& unit = "Pa")
{
    StructuredGrid g;
    g.origin = Vec3(-1, -1, -1);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.axisW = Vec3(0, 0, 2);
    g.nu = g.nv = g.nw = n;
    FieldDataset d;
    d.name = "box";
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {"pressure", "pressure", unit};
    d.metadata.spacing = 2.0 / (n - 1);
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = Provenance::Synthetic;
    d.metadata.declareUnknown("uncertainty", "constructed");
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    std::vector<double> v;
    for (std::size_t i = 0; i < g.pointCount(); ++i)
        v.push_back(f(d.geometry->position(i)));
    d.frames.push_back({0.0, {ValueView::own(v)}});
    return d;
}

}  // namespace

TEST(VisualizationIsosurfaces, TheLevelSetOfALinearFieldIsItsExactPlane)
{
    const FieldDataset d = boxField(9, [](const Vec3& p) { return 2.0 * p.x() + 1.0; });
    auto set = isosurfaces(d, 0, {1.6});  // x = 0.3
    ASSERT_TRUE(set) << set.message();
    const Isosurface& s = set.value().surfaces.front();
    ASSERT_FALSE(s.triangles.empty());
    for (const Vec3& p : s.positions)
        EXPECT_NEAR(p.x(), 0.3, 1e-12);
    EXPECT_NEAR(s.area, 4.0, 1e-9);  // the 2 m x 2 m cross-section
    // Above the level (x > 0.3) to below: normals along -x, geometric and shading alike.
    for (const auto& t : s.triangles) {
        const Vec3 n = (s.positions[t[1]] - s.positions[t[0]]).cross(s.positions[t[2]] - s.positions[t[0]]);
        EXPECT_LT(n.x(), 0.0);
    }
    for (const Vec3& n : s.normals)
        EXPECT_NEAR((n - Vec3(-1, 0, 0)).norm(), 0.0, 1e-12);
}

TEST(VisualizationIsosurfaces, ASphereIsClosedOrientedAndFoundToSecondOrder)
{
    const int n = 33;
    const double h = 2.0 / (n - 1), radius = 0.6;
    // A blob: high inside, so the normals point outwards.
    const FieldDataset d = boxField(n, [](const Vec3& p) { return -p.squaredNorm(); });
    auto set = isosurfaces(d, 0, {-radius * radius, -0.3 * 0.3});
    ASSERT_TRUE(set) << set.message();
    ASSERT_EQ(set.value().surfaces.size(), 2u);
    const Isosurface& s = set.value().surfaces.front();
    double worst = 0.0;
    for (const Vec3& p : s.positions)
        worst = std::max(worst, std::abs(p.norm() - radius));
    EXPECT_LT(worst, h * h);
    EXPECT_NEAR(s.area, 4.0 * kPiValue * radius * radius, 0.01 * 4.0 * kPiValue * radius * radius);
    // Closed: every edge in exactly two triangles, once in each direction (consistent orientation).
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> directed;
    for (const auto& t : s.triangles)
        for (int e = 0; e < 3; ++e)
            ++directed[{t[static_cast<std::size_t>(e)], t[static_cast<std::size_t>((e + 1) % 3)]}];
    std::set<std::pair<std::uint32_t, std::uint32_t>> edges;
    for (const auto& [e, count] : directed) {
        EXPECT_EQ(count, 1);
        EXPECT_EQ(directed.count({e.second, e.first}), 1u);
        edges.insert(std::minmax(e.first, e.second));
    }
    EXPECT_EQ(static_cast<long>(s.positions.size()) - static_cast<long>(edges.size()) + static_cast<long>(s.triangles.size()), 2);
    // Outward, and the shading normals radial.
    for (const auto& t : s.triangles) {
        const Vec3 c = (s.positions[t[0]] + s.positions[t[1]] + s.positions[t[2]]) / 3.0;
        const Vec3 nn = (s.positions[t[1]] - s.positions[t[0]]).cross(s.positions[t[2]] - s.positions[t[0]]);
        EXPECT_GT(nn.dot(c), 0.0);
    }
    for (std::size_t i = 0; i < s.positions.size(); ++i)
        EXPECT_GT(s.normals[i].dot(s.positions[i].normalized()), 0.99);
    // Nested: the inner sphere's area is in the ratio of the squared radii.
    EXPECT_NEAR(set.value().surfaces[1].area / s.area, 0.09 / 0.36, 0.01);
}

TEST(VisualizationIsosurfaces, MaskedCellsAreLeftOutAndWhatHasNoLevelSetIsRefused)
{
    FieldDataset d = boxField(9, [](const Vec3& p) { return p.x(); });
    std::vector<std::uint8_t> mask(729, 0);
    mask[4 + 9 * (4 + 9 * 4)] = 1;  // the centre sample: its 8 cells
    d.mask = Mask{ValueView::own(mask), false, "inside a source"};
    auto set = isosurfaces(d, 0, {0.1});
    ASSERT_TRUE(set);
    EXPECT_EQ(set.value().surfaces.front().skippedCells, 8u);
    EXPECT_LT(set.value().surfaces.front().area, 4.0);
    FieldDataset nearest = boxField(5, [](const Vec3& p) { return p.x(); });
    nearest.metadata.interpolation = Interpolation::Nearest;
    EXPECT_FALSE(isosurfaces(nearest, 0, {0.0}));
    StructuredGrid plane;
    plane.axisU = Vec3(1, 0, 0);
    plane.axisV = Vec3(0, 1, 0);
    plane.nu = plane.nv = 3;
    FieldDataset flat = boxField(3, [](const Vec3&) { return 0.0; });
    flat.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(plane));
    flat.frames[0].components[0] = ValueView::own(std::vector<double>(9, 0.0));
    auto refused = isosurfaces(flat, 0, {0.0});
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("contour lines"), std::string::npos);
}

TEST(VisualizationIsosurfaces, CrossSectionsAndValuesOnASurfaceReadTheDataByItsInterpolation)
{
    const FieldDataset d = boxField(9, [](const Vec3& p) { return p.x() + 2.0 * p.y() - 3.0 * p.z(); });
    StructuredGrid plane;
    plane.origin = Vec3(-0.8, -0.7, 0.25);
    plane.axisU = Vec3(1.5, 0.3, 0.0);
    plane.axisV = Vec3(0.0, 0.4, 0.7);
    plane.nu = 7;
    plane.nv = 5;
    auto slice = crossSection(d, 0, plane);
    ASSERT_TRUE(slice) << slice.message();
    EXPECT_EQ(slice.value().metadata.provenance, Provenance::Derived);
    EXPECT_FALSE(slice.value().mask);  // the plane lies inside the data
    for (std::size_t i = 0; i < slice.value().tupleCount(); ++i) {
        const Vec3 p = slice.value().geometry->position(i);
        EXPECT_NEAR(slice.value().real(0, i), p.x() + 2.0 * p.y() - 3.0 * p.z(), 1e-12);
    }
    // Part of a plane outside the data is masked, not extrapolated.
    plane.origin = Vec3(0.5, 0.5, 0.0);
    auto outside = crossSection(d, 0, plane);
    ASSERT_TRUE(outside);
    ASSERT_TRUE(outside.value().mask);
    EXPECT_FALSE(outside.value().valid(outside.value().tupleCount() - 1));
    // Another field read on an isosurface: exact for linear data.
    const FieldDataset blob = boxField(17, [](const Vec3& p) { return -p.squaredNorm(); });
    auto surface = isosurfaces(blob, 0, {-0.25});
    ASSERT_TRUE(surface);
    auto on = sampleOnSurface(d, 0, surface.value().surfaces.front());
    ASSERT_TRUE(on) << on.message();
    EXPECT_EQ(on.value().geometry->kind, GeometryKind::Mesh);
    for (std::size_t i = 0; i < on.value().tupleCount(); i += 7) {
        const Vec3 p = on.value().geometry->position(i);
        EXPECT_NEAR(on.value().real(0, i), p.x() + 2.0 * p.y() - 3.0 * p.z(), 1e-12);
    }
}
