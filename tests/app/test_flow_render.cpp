// Flow lines drawn (REQ-CHAT-20261128-017, RES-VIS-034): a streamline of a rotation drawn as a
// circle of line segments in the speed's colours, nothing elsewhere.
#include "VisualizationRenderFixture.h"

#include "render/FlowLineItems.h"
#include "visualization/FlowLines.h"

using namespace resonant;
using namespace visualization_test;
namespace vis = resonant::visualization;

class FlowRender : public VisualizationRender {};

TEST_F(FlowRender, AStreamlineOfARotationIsDrawnAsItsCircle)
{
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.nu = g.nv = 21;
    vis::FieldDataset d;
    d.name = "rotation";
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {"velocity", "velocity", "m/s"};
    d.metadata.spacing = 0.1;
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = vis::Provenance::Synthetic;
    d.metadata.declareUnknown("uncertainty", "constructed");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    d.layout = vis::ComponentLayout::vector();
    std::vector<double> x, y, z;
    for (std::size_t i = 0; i < g.pointCount(); ++i) {
        const Vec3 p = d.geometry->position(i);
        x.push_back(-p.y());
        y.push_back(p.x());
        z.push_back(0.0);
    }
    d.frames.push_back({0.0, {vis::ValueView::own(x), vis::ValueView::own(y), vis::ValueView::own(z)}});
    vis::FlowOptions o;
    o.direction = vis::FlowDirection::Forward;
    o.maximumLength = 2.0 * 3.14159265358979 * 0.6;
    auto lines = vis::streamlines(d, 0, {Vec3(0.6, 0, 0)}, o);
    ASSERT_TRUE(lines) << lines.message();
    vis::ColorScale s;
    s.automaticRange = false;
    s.minimum = 0.0;
    s.maximum = 1.0;
    renderer_.lines().setLines(render::flowLineItems(lines.value(), s, *vis::findColorMap("viridis")));
    draw();
    int drawn = 0;
    for (int k = 0; k < 24; ++k) {
        const double a = k * 3.14159265358979 / 12.0;
        drawn += drawnNear(Vec3(0.6 * std::cos(a), 0.6 * std::sin(a), 0));
    }
    EXPECT_GE(drawn, 22);
    EXPECT_FALSE(drawnNear(Vec3(0.0, 0.0, 0)));
    EXPECT_FALSE(drawnNear(Vec3(0.3, 0.0, 0)));
}
