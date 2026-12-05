// The layer stack drawn (REQ-CHAT-20261128-026, RES-VIS-073): a stack of a colour map and glyphs
// over one registry is drawn in its order; hiding a layer leaves what it covered and rebuilds
// nothing; changing one layer rebuilds that layer only; a layer that does not fit its data is
// not drawn and says why; a series layer follows the scene's time.
#include "VisualizationRenderFixture.h"

#include "coupling/VisualizationAdapters.h"
#include "fdtd/FdtdSetup.h"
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

// REQ-CHAT-20261203-002: isosurface layers of a full-wave run's three-dimensional peak pressure and
// exposure were accepted by the layer check (a demonstration's "layers add" step) and then drew
// nothing, the reason only in the dock's tooltip. Every isosurface or volume layer the check accepts
// is drawn; every one it refuses is not drawn, and the renderer gives the check's reason.
TEST_F(LayerStackRender, AnIsosurfaceOrVolumeTheCheckAcceptsIsDrawnAndOneItRefusesGivesTheCheckReason)
{
    // A run over [-1, 1]^3 whose snapshot, peak and exposure are all r^2 (spheres at every level).
    auto run = std::make_shared<fdtd::FdtdResult>();
    run->name = "run";
    run->metadata.solverId = "acoustic.fdtd";
    acoustics::GridFrame& frame = run->plan.frame;
    frame.origin = Vec3(-1, -1, -1);
    frame.axisU = Vec3(2, 0, 0);
    frame.axisV = Vec3(0, 2, 0);
    frame.axisW = Vec3(0, 0, 2);
    frame.nu = frame.nv = frame.nw = 17;
    run->output.backend = "cpu (double precision)";
    std::vector<float> squared(frame.pointCount());
    for (int k = 0; k < 17; ++k)
        for (int j = 0; j < 17; ++j)
            for (int i = 0; i < 17; ++i)
                squared[frame.index(i, j, k)] = static_cast<float>(frame.point(i, j, k).squaredNorm());
    run->output.snapshotStride = 1;
    run->output.snapshotCells = {17, 17, 17};
    run->output.snapshotTimes = {1e-4};
    run->output.snapshots = {squared};
    run->output.peakMap = squared;
    run->output.exposure = squared;
    vis::DatasetRegistry registry;
    for (const char* statistic : {"peak", "exposure"}) {
        auto d = coupling::fdtdStatisticDataset(run, statistic);
        ASSERT_TRUE(d) << d.message();
        registry.add(statistic, std::make_shared<const vis::FieldDataset>(d.take()));
    }
    auto snapshots = coupling::fdtdSnapshotDataset(run);
    ASSERT_TRUE(snapshots) << snapshots.message();
    registry.add("snapshots", std::make_shared<const vis::FieldDataset>(snapshots.take()));

    auto* layers = add<render::LayerStackRenderer>();
    ASSERT_NE(layers, nullptr);
    const auto shown = [&](vis::Technique technique, const std::string& dataset) {
        vis::LayerStack stack;
        vis::Layer layer;
        layer.name = dataset;
        layer.technique = technique;
        layer.dataset = dataset;
        layer.levels = {0.25};
        const std::string id = stack.add(layer).value();
        const Status check = stack.check(*stack.find(id), registry);
        layers->setScene(stack, registry);
        draw();
        const bool drawn = layers->drawnLayers() == std::vector<std::string>{id};
        EXPECT_EQ(drawn, check.ok()) << dataset << ": the check says '" << check.message() << "'"
                                     << (layers->problems().count(id) ? ", the renderer '" + layers->problems().at(id) + "'" : std::string());
        if (!check) {
            EXPECT_EQ(layers->problems().count(id), 1u) << dataset;
            if (layers->problems().count(id)) {
                EXPECT_EQ(layers->problems().at(id), check.message()) << dataset;
            }
        }
        return check;
    };
    // The snapshot's sphere of radius 1/2 is drawn: seen from above, over its disc and not outside it.
    EXPECT_TRUE(shown(vis::Technique::Isosurface, "snapshots"));
    EXPECT_TRUE(drawnNear(Vec3(0.2, 0.1, 0)));
    EXPECT_TRUE(isBackground(at(Vec3(0.8, 0.8, 0))));
    // The per-cell statistics are refused with the reason (nearest-sample: no level set between the cells) ...
    for (const char* statistic : {"peak", "exposure"}) {
        const Status refused = shown(vis::Technique::Isosurface, statistic);
        ASSERT_FALSE(refused) << statistic;
        EXPECT_NE(refused.message().find("nearest-sample"), std::string::npos) << refused.message();
        EXPECT_TRUE(isBackground(at(Vec3(0.2, 0.1, 0)))) << statistic;
        // ... and shown, as the reason says, as a volume.
        EXPECT_TRUE(shown(vis::Technique::Volume, statistic)) << statistic;
    }
}

// REQ-CHAT-20261203-003: a streamline layer seeded over a whole two-dimensional field had no point
// budget and hung the application (Demo J's test that tried it on an intensity field was killed).
// On 1201 x 1201 samples of a closed circulation the layer as it was seeded 301 x 301 lines, each traced
// to ten times the field's extent both ways - hours of work inside one frame, past the suite's timeout.
// Within the view's budgets it is drawn in bounded work whatever the field's size, and says what it
// left out; a smaller budget of the view's own rebuilds it; a field within the budget is drawn whole.
TEST_F(LayerStackRender, StreamlinesOverAWholeLargeFieldKeepWithinTheBudgetAndSayWhatTheyLeaveOut)
{
    const auto circulation = [](int n) {
        vis::StructuredGrid g;
        g.origin = Vec3(-1, -1, 0);
        g.axisU = Vec3(2, 0, 0);
        g.axisV = Vec3(0, 2, 0);
        g.nu = g.nv = n;
        auto flow = std::make_shared<vis::FieldDataset>();
        flow->name = "intensity";
        flow->metadata = metadata("intensity", "W/m^2");
        flow->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
        flow->layout = vis::ComponentLayout::vector();
        std::vector<double> x, y, z;
        for (std::size_t i = 0; i < flow->geometry->pointCount(); ++i) {
            const Vec3 p = flow->geometry->position(i);
            x.push_back(-p.y());
            y.push_back(p.x());
            z.push_back(0.0);
        }
        flow->frames.push_back({0.0, {vis::ValueView::own(x), vis::ValueView::own(y), vis::ValueView::own(z)}});
        return std::shared_ptr<const vis::FieldDataset>(flow);
    };
    vis::DatasetRegistry registry;
    registry.add("large", circulation(1201));
    registry.add("small", circulation(41));
    vis::LayerStack stack;
    vis::Layer lines;
    lines.name = "flow";
    lines.technique = vis::Technique::Streamlines;
    lines.dataset = "large";
    const std::string id = stack.add(lines).value();
    auto* layers = add<render::LayerStackRenderer>();
    ASSERT_NE(layers, nullptr);
    layers->setScene(stack, registry);
    draw();
    ASSERT_EQ(layers->drawnLayers(), std::vector<std::string>{id}) << (layers->problems().count(id) ? layers->problems().at(id) : "");
    EXPECT_TRUE(drawnNear(Vec3(0.0, 0.5, 0.0)) || drawnNear(Vec3(0.5, 0.0, 0.0)));  // lines on circles about the centre
    // Both budgets are stated: the seeds (fewer lines than every 4th sample) and the points (lines cut at their share).
    ASSERT_EQ(layers->notices().count(id), 1u);
    const std::vector<std::string> notices = layers->notices().at(id);
    ASSERT_EQ(notices.size(), 2u);
    EXPECT_NE(notices[0].find("instead of 90601 (the line budget is 1000)"), std::string::npos) << notices[0];
    EXPECT_NE(notices[1].find("point budget 200000"), std::string::npos) << notices[1];
    const auto notes = layers->notes(id);
    EXPECT_GE(std::count_if(notes.begin(), notes.end(), [](const std::string& n) { return n.find("budget") != std::string::npos; }), 2);

    // A budget of the view's own rebuilds the layer within it, and the statement follows.
    vis::Budget tight;
    tight.streamlines = 25;
    tight.streamlinePoints = 2000;
    layers->setBudget(tight);
    draw();
    EXPECT_EQ(layers->builds(id), 2);
    ASSERT_EQ(layers->notices().count(id), 1u);
    EXPECT_NE(layers->notices().at(id).front().find("the line budget is 25"), std::string::npos) << layers->notices().at(id).front();
    EXPECT_NE(layers->notices().at(id).back().find("point budget 2000"), std::string::npos) << layers->notices().at(id).back();

    // A field within the budget: every 4th sample seeded, every line whole, nothing to say.
    layers->setBudget(vis::Budget{});
    lines = *stack.find(id);
    lines.dataset = "small";
    ASSERT_TRUE(stack.update(lines));
    layers->setScene(stack, registry);
    draw();
    EXPECT_EQ(layers->drawnLayers(), std::vector<std::string>{id});
    EXPECT_EQ(layers->notices().count(id), 0u);
}
