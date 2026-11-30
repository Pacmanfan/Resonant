// Stress on a structure drawn (REQ-CHAT-20261128-021, RES-VIS-049): element values on the outer
// surface of a solid stay constant over their element (sharp at the element boundary, never
// averaged to the nodes), and the deformed shape is drawn where the displacement puts it.
#include "VisualizationRenderFixture.h"

#include "render/ScalarFieldLayer.h"
#include "visualization/ColorMap.h"
#include "visualization/Structures.h"

using namespace resonant;
using namespace visualization_test;
namespace vis = resonant::visualization;

namespace {

vis::Metadata metadata(const std::string& id, const std::string& unit, vis::Interpolation interpolation)
{
    vis::Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {id, id, unit};
    m.spacing = 0.5;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Synthetic;
    m.interpolation = interpolation;
    m.declareUnknown("uncertainty", "constructed");
    return m;
}

// Two hexahedra side by side along x over [-1, 1] x [-0.5, 0.5] x [-0.5, 0].
std::shared_ptr<const vis::Geometry> twoBricks()
{
    auto points = std::make_shared<std::vector<Vec3>>();
    for (int k = 0; k <= 1; ++k)
        for (int j = 0; j <= 1; ++j)
            for (int i = 0; i <= 2; ++i)
                points->push_back(Vec3(-1.0 + i, -0.5 + j, -0.5 + 0.5 * k));
    vis::CellMesh m;
    m.points = points;
    const auto id = [](int i, int j, int k) { return static_cast<std::uint32_t>(i + 3 * (j + 2 * k)); };
    for (int i = 0; i < 2; ++i) {
        m.addCell(vis::CellType::Hexa, {id(i, 0, 0), id(i + 1, 0, 0), id(i + 1, 1, 0), id(i, 1, 0), id(i, 0, 1), id(i + 1, 0, 1), id(i + 1, 1, 1), id(i, 1, 1)});
        m.cellRegion.push_back(0);
    }
    vis::Geometry g = vis::Geometry::ofMesh(m);
    g.regions = {{"steel", "steel", "steel", "domain"}};
    return std::make_shared<const vis::Geometry>(g);
}

bool near(const QColor& a, const vis::Rgb& b, int tolerance = 6)
{
    return std::abs(a.red() - static_cast<int>(std::lround(b.r * 255))) <= tolerance &&
           std::abs(a.green() - static_cast<int>(std::lround(b.g * 255))) <= tolerance &&
           std::abs(a.blue() - static_cast<int>(std::lround(b.b * 255))) <= tolerance;
}

}  // namespace

class StructureRender : public VisualizationRender {};

TEST_F(StructureRender, ElementStressStaysSharpOnTheSurfaceAndTheDeformedShapeMoves)
{
    auto solid = twoBricks();
    vis::FieldDataset stress;
    stress.name = "von Mises";
    stress.metadata = metadata("von_mises_stress", "Pa", vis::Interpolation::CellConstant);
    stress.geometry = solid;
    stress.association = vis::Association::Cell;
    stress.frames.push_back({0.0, {vis::ValueView::own(std::vector<double>{1.0e6, 3.0e6})}});
    auto surface = vis::outerSurface(*solid);
    ASSERT_TRUE(surface) << surface.message();
    auto onSurface = vis::onSurface(stress, surface.value());
    ASSERT_TRUE(onSurface) << onSurface.message();
    auto* layer = add<render::ScalarFieldLayer>();
    ASSERT_NE(layer, nullptr);
    ASSERT_TRUE(layer->setDataset(std::make_shared<vis::FieldDataset>(onSurface.value())));
    vis::ColorScale s;
    s.automaticRange = false;
    s.minimum = 0.0;
    s.maximum = 4.0e6;
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    ASSERT_TRUE(layer->setScale(s, viridis));
    draw();
    // The top face z = 0 seen from above: each element's own colour up to the boundary at x = 0.
    EXPECT_TRUE(near(at(Vec3(-0.5, 0.0, 0.0)), viridis.at(0.25)));
    EXPECT_TRUE(near(at(Vec3(-0.06, 0.0, 0.0)), viridis.at(0.25)));
    EXPECT_TRUE(near(at(Vec3(0.06, 0.0, 0.0)), viridis.at(0.75)));
    EXPECT_TRUE(near(at(Vec3(0.5, 0.0, 0.0)), viridis.at(0.75)));
    // Moved by a displacement of 0.4 m along y at true scale.
    vis::FieldDataset u;
    u.name = "displacement";
    u.metadata = metadata("displacement", "m", vis::Interpolation::Linear);
    u.geometry = solid;
    u.layout = vis::ComponentLayout::vector();
    const std::size_t n = solid->pointCount();
    u.frames.push_back({0.0, {vis::ValueView::own(std::vector<double>(n, 0.0)), vis::ValueView::own(std::vector<double>(n, 0.4)),
                              vis::ValueView::own(std::vector<double>(n, 0.0))}});
    auto moved = vis::deformed(*solid, u, 0, 1.0);
    ASSERT_TRUE(moved) << moved.message();
    EXPECT_FALSE(moved.value().second.exaggerated);
    vis::FieldDataset movedStress = stress;
    movedStress.geometry = std::make_shared<const vis::Geometry>(moved.value().first);
    auto movedSurface = vis::outerSurface(*movedStress.geometry);
    ASSERT_TRUE(movedSurface);
    auto movedOnSurface = vis::onSurface(movedStress, movedSurface.value());
    ASSERT_TRUE(movedOnSurface) << movedOnSurface.message();
    ASSERT_TRUE(layer->setDataset(std::make_shared<vis::FieldDataset>(movedOnSurface.value())));
    draw();
    EXPECT_TRUE(isBackground(at(Vec3(-0.5, -0.35, 0.0))));  // left behind
    EXPECT_TRUE(near(at(Vec3(-0.5, 0.75, 0.0)), viridis.at(0.25)));
    EXPECT_TRUE(near(at(Vec3(0.5, 0.75, 0.0)), viridis.at(0.75)));
}
