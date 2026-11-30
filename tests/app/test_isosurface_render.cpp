// Isosurfaces drawn (REQ-CHAT-20261128-018, RES-VIS-037): a sphere's isosurface covers its disc
// and leaves the outside; a translucent outer shell shows the inner one through it.
#include "VisualizationRenderFixture.h"

#include "render/IsosurfaceMesh.h"
#include "visualization/Isosurfaces.h"

using namespace resonant;
using namespace visualization_test;
namespace vis = resonant::visualization;

class IsosurfaceRender : public VisualizationRender {};

TEST_F(IsosurfaceRender, NestedSpheresAreSeenThroughEachOther)
{
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, -1);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.axisW = Vec3(0, 0, 2);
    g.nu = g.nv = g.nw = 33;
    vis::FieldDataset d;
    d.name = "blob";
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {"energy_density", "energy density", "J/m^3"};
    d.metadata.spacing = 2.0 / 32;
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = vis::Provenance::Synthetic;
    d.metadata.declareUnknown("uncertainty", "constructed");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    std::vector<double> v;
    for (std::size_t i = 0; i < g.pointCount(); ++i)
        v.push_back(1.0 - d.geometry->position(i).squaredNorm());
    d.frames.push_back({0.0, {vis::ValueView::own(v)}});
    auto set = vis::isosurfaces(d, 0, {1.0 - 0.6 * 0.6, 1.0 - 0.3 * 0.3});
    ASSERT_TRUE(set) << set.message();
    vis::ColorScale s;
    s.automaticRange = false;
    s.minimum = 0.0;
    s.maximum = 1.0;
    std::vector<render::DrawItem> items = render::isosurfaceItems(set.value(), s, *vis::findColorMap("viridis"), 1.0f);
    ASSERT_EQ(items.size(), 2u);
    items[0].color.w() = 0.35f;  // the outer shell translucent
    renderer_.meshes().setItems(items);
    draw();
    EXPECT_FALSE(isBackground(at(Vec3(0.0, 0.0, 0.6))));   // inside both discs
    EXPECT_FALSE(isBackground(at(Vec3(0.45, 0.0, 0.3))));  // the outer shell alone
    EXPECT_TRUE(isBackground(at(Vec3(0.8, 0.0, 0.0))));    // outside
    const QColor both = at(Vec3(0.0, 0.0, 0.6)), outer = at(Vec3(0.45, 0.0, 0.3));
    EXPECT_GT(std::abs(both.green() - outer.green()) + std::abs(both.red() - outer.red()), 10);  // the inner sphere shows through
}
