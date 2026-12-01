// The visualization layer stack (REQ-CHAT-20261128-026, RES-VIS-071..073, ADR-000269): layers are
// added with unique ids, ordered, hidden, updated and removed; several layers read one dataset
// of the registry without a copy; a layer's quantity is a named derivation; the technique is
// checked against the data; the stack saves and restores bit for bit.
#include "visualization/VisualizationScene.h"

#include <gtest/gtest.h>

using namespace resonant;
using namespace resonant::visualization;

namespace {

std::shared_ptr<const FieldDataset> phasors()
{
    StructuredGrid g;
    g.axisU = Vec3(1, 0, 0);
    g.axisV = Vec3(0, 1, 0);
    g.nu = g.nv = 4;
    auto d = std::make_shared<FieldDataset>();
    d->name = "p";
    d->metadata.sourceSolver = "test.closed-form";
    d->metadata.sourceResult = "test";
    d->metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    d->metadata.time = {TimeKind::Harmonic, 1000.0, "e^{+j omega t}", "peak", "", ""};
    d->metadata.spacing = 1.0 / 3;
    d->metadata.computedPrecision = "double";
    d->metadata.provenance = Provenance::Synthetic;
    d->metadata.declareUnknown("uncertainty", "constructed");
    d->geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    d->complex = true;
    std::vector<std::complex<double>> v;
    for (int i = 0; i < 16; ++i)
        v.push_back(std::polar(1.0 + i, 0.1 * i));
    d->frames.push_back({0.0, {ValueView::own(v)}});
    return d;
}

}  // namespace

TEST(VisualizationScene, LayersAreOrderedHiddenAndResolvedFromOneDataset)
{
    DatasetRegistry registry;
    const auto p = phasors();
    registry.add("pressure", p);
    LayerStack stack;
    Layer magnitude;
    magnitude.technique = Technique::ColorMap;
    magnitude.dataset = "pressure";
    magnitude.quantity.derivation = "magnitude";
    Layer phaseLayer = magnitude;
    phaseLayer.quantity.derivation = "phase";
    phaseLayer.scale.colorMap = "phase-circle";
    Layer contours = magnitude;
    contours.technique = Technique::Contours;
    const std::string a = stack.add(magnitude).value(), b = stack.add(phaseLayer).value(), c = stack.add(contours).value();
    EXPECT_EQ(a, "color-map");
    EXPECT_EQ(b, "color-map-2");
    EXPECT_EQ(stack.layers().size(), 3u);
    for (const Layer& l : stack.layers())
        EXPECT_TRUE(stack.check(l, registry)) << l.id << ": " << stack.check(l, registry).message();
    // Every layer reads the same registered dataset.
    auto shownA = stack.resolve(*stack.find(a), registry), shownB = stack.resolve(*stack.find(b), registry);
    ASSERT_TRUE(shownA && shownB);
    EXPECT_EQ(shownA.value()->geometry.get(), p->geometry.get());
    EXPECT_EQ(shownB.value()->metadata.quantity.unit, "rad");
    EXPECT_NE(shownB.value()->metadata.derivation.back().find("phase"), std::string::npos);
    // Order, visibility, update, remove.
    ASSERT_TRUE(stack.move(c, 0));
    EXPECT_EQ(stack.layers().front().id, c);
    ASSERT_TRUE(stack.setVisible(b, false));
    EXPECT_FALSE(stack.find(b)->visible);
    Layer edited = *stack.find(a);
    edited.opacity = 0.4;
    ASSERT_TRUE(stack.update(edited));
    EXPECT_DOUBLE_EQ(stack.find(a)->opacity, 0.4);
    ASSERT_TRUE(stack.remove(b));
    EXPECT_FALSE(stack.find(b));
    EXPECT_FALSE(stack.move("nothing", 0));
}

TEST(VisualizationScene, TechniquesAreCheckedAgainstTheDataAndTheStackRoundTrips)
{
    DatasetRegistry registry;
    registry.add("pressure", phasors());
    LayerStack stack;
    Layer raw;
    raw.technique = Technique::ColorMap;
    raw.dataset = "pressure";  // complex phasors as they are: a colour map draws phase and magnitude ...
    EXPECT_TRUE(stack.check(raw, registry)) << stack.check(raw, registry).message();
    Layer lines = raw;
    lines.technique = Technique::Contours;  // ... but contours of phasors need a quantity
    auto refused = stack.check(lines, registry);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("choose a"), std::string::npos);
    Layer volume = raw;
    volume.technique = Technique::Volume;
    volume.quantity.derivation = "magnitude";
    EXPECT_FALSE(stack.check(volume, registry));  // a plane is not a volume
    Layer glyphs = raw;
    glyphs.technique = Technique::Glyphs;
    EXPECT_FALSE(stack.check(glyphs, registry));
    Layer missing = raw;
    missing.dataset = "nothing";
    EXPECT_FALSE(stack.check(missing, registry));
    Layer level = raw;
    level.quantity = {"level", "", 0, 0.0, 20e-6, false};
    level.scale.bands = 6;
    level.scale.below = 40.0;
    level.levels = {50.0, 60.0};
    ASSERT_TRUE(stack.check(level, registry)) << stack.check(level, registry).message();
    ASSERT_TRUE(stack.add(level));
    Layer second = level;
    second.quantity = {"instantaneous", "", 0, 0.7, 1.0, false};
    second.timeSource = "fixed";
    second.fixedTime = 0.002;
    ASSERT_TRUE(stack.add(second));
    const nlohmann::json saved = stack.toJson();
    auto back = LayerStack::fromJson(saved);
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), saved);
    EXPECT_DOUBLE_EQ(*back.value().layers()[0].scale.below, 40.0);
    EXPECT_DOUBLE_EQ(back.value().layers()[1].quantity.phase, 0.7);
    nlohmann::json future = saved;
    future["version"] = 2;
    EXPECT_FALSE(LayerStack::fromJson(future));
}
