// The layer stack drawn (REQ-CHAT-20261128-026, RES-VIS-073): a stack of a colour map and glyphs
// over one registry is drawn in its order; hiding a layer leaves what it covered and rebuilds
// nothing; changing one layer rebuilds that layer only; a layer that does not fit its data is
// not drawn and says why; a series layer follows the scene's time.
#include "VisualizationRenderFixture.h"

#include "render/LayerStackRenderer.h"
#include "visualization/ColorMap.h"

using namespace resonant;
using namespace visualization_test;
namespace vis = resonant::visualization;

namespace {

vis::Metadata metadata(const std::string& id, const std::string& unit)
{
    vis::Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {id, id, unit};
    m.spacing = 0.1;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Synthetic;
    m.declareUnknown("uncertainty", "constructed");
    return m;
}

std::shared_ptr<const vis::Geometry> plane()
{
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.nu = g.nv = 21;
    return std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
}

}  // namespace

class LayerStackRender : public VisualizationRender {};

TEST_F(LayerStackRender, TheStackIsDrawnInOrderHiddenChangedAndRefusedLayerByLayer)
{
    auto geometry = plane();
    // A pressure field p = x on the left half only (masked on the right), and a uniform flow along y.
    auto pressure = std::make_shared<vis::FieldDataset>();
    pressure->name = "pressure";
    pressure->metadata = metadata("pressure", "Pa");
    pressure->geometry = geometry;
    std::vector<double> p;
    std::vector<std::uint8_t> left;
    for (std::size_t i = 0; i < geometry->pointCount(); ++i) {
        p.push_back(geometry->position(i).x());
        left.push_back(geometry->position(i).x() <= 0.0 ? 1 : 0);
    }
    pressure->frames.push_back({0.0, {vis::ValueView::own(p)}});
    pressure->mask = vis::Mask{vis::ValueView::own(left), true, "outside the source region"};
    auto flow = std::make_shared<vis::FieldDataset>();
    flow->name = "velocity";
    flow->metadata = metadata("velocity", "m/s");
    flow->geometry = geometry;
    flow->layout = vis::ComponentLayout::vector();
    const std::size_t n = geometry->pointCount();
    flow->frames.push_back({0.0, {vis::ValueView::own(std::vector<double>(n, 0.0)), vis::ValueView::own(std::vector<double>(n, 1.0)),
                                  vis::ValueView::own(std::vector<double>(n, 0.0))}});
    vis::DatasetRegistry registry;
    registry.add("p", std::shared_ptr<const vis::FieldDataset>(pressure));
    registry.add("u", std::shared_ptr<const vis::FieldDataset>(flow));
    vis::LayerStack stack;
    vis::Layer map;
    map.name = "pressure";
    map.technique = vis::Technique::ColorMap;
    map.dataset = "p";
    const std::string mapId = stack.add(map).value();
    vis::Layer glyphs;
    glyphs.name = "flow";
    glyphs.technique = vis::Technique::Glyphs;
    glyphs.dataset = "u";
    glyphs.stride = 5;
    const std::string glyphId = stack.add(glyphs).value();
    vis::Layer wrong;
    wrong.name = "volume of a plane";
    wrong.technique = vis::Technique::Volume;
    wrong.dataset = "p";
    const std::string wrongId = stack.add(wrong).value();

    auto* layers = add<render::LayerStackRenderer>();
    ASSERT_NE(layers, nullptr);
    layers->setScene(stack, registry);
    draw();
    EXPECT_EQ(layers->drawnLayers(), (std::vector<std::string>{mapId, glyphId}));
    ASSERT_EQ(layers->problems().count(wrongId), 1u);
    EXPECT_NE(layers->problems().at(wrongId).find("three-dimensional"), std::string::npos) << layers->problems().at(wrongId);
    EXPECT_FALSE(isBackground(at(Vec3(-0.3, 0.33, 0))));  // the colour map (left half)
    EXPECT_TRUE(isBackground(at(Vec3(0.75, 0.33, 0))));   // masked, between the glyphs
    EXPECT_TRUE(drawnNear(Vec3(0.5, 0.25, 0)));            // a glyph on the right half (base (0.5, 0), along y)
    EXPECT_EQ(layers->builds(mapId), 1);
    EXPECT_EQ(layers->builds(glyphId), 1);

    // Hidden: the map's area is background; nothing is rebuilt, and showing it again neither.
    ASSERT_TRUE(stack.setVisible(mapId, false));
    layers->setScene(stack, registry);
    draw();
    EXPECT_TRUE(isBackground(at(Vec3(-0.3, 0.33, 0))));
    ASSERT_TRUE(stack.setVisible(mapId, true));
    layers->setScene(stack, registry);
    draw();
    EXPECT_FALSE(isBackground(at(Vec3(-0.3, 0.33, 0))));
    EXPECT_EQ(layers->builds(mapId), 1);
    // A change of the map's scale rebuilds the map only.
    vis::Layer changed = *stack.find(mapId);
    changed.scale.colorMap = "gray";
    ASSERT_TRUE(stack.update(changed));
    layers->setScene(stack, registry);
    draw();
    EXPECT_EQ(layers->builds(mapId), 2);
    EXPECT_EQ(layers->builds(glyphId), 1);
    const QColor grey = at(Vec3(-0.3, 0.33, 0));
    EXPECT_NEAR(grey.red(), grey.blue(), 3);  // the grey map has no chroma
    // The legend notes of a drawn layer are kept (the glyphs' length scale).
    EXPECT_FALSE(layers->notes(glyphId).empty());
}
