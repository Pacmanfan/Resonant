// Visualization choreography (RES-DEMO-026, REQ-CHAT-20261128-038): a layer's display moved over
// time and never its data, a spotlight that keeps one phenomenon and dims the rest, the views
// checked to show one simulation time from one data source, and the `layers` operations checked
// before a run. Pure functions: every expectation is computed from the case.
#include "demo/Demo.h"
#include "demo/VisualizationChoreography.h"

#include <gtest/gtest.h>

#include <cmath>
#include <memory>

using namespace resonant;
using namespace resonant::demo;
namespace vis = resonant::visualization;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

vis::Layer pressure()
{
    vis::Layer l;
    l.id = "p";
    l.name = "pressure";
    l.dataset = "acoustics/pressure";
    l.technique = vis::Technique::ColorMap;
    l.quantity.derivation = "instantaneous";
    l.quantity.phase = 0.0;
    l.opacity = 1.0;
    l.scale.automaticRange = false;
    l.scale.minimum = 0.0;
    l.scale.maximum = 10.0;
    l.scale.below = 1.0;
    l.stride = 4;
    l.glyphScale = 0.1;
    l.levels = {1.0, 2.0};
    return l;
}

std::shared_ptr<vis::FieldDataset> series(const std::string& source, std::vector<double> times)
{
    auto d = std::make_shared<vis::FieldDataset>();
    d->metadata.sourceResult = source;
    d->metadata.time.kind = vis::TimeKind::Series;
    for (double t : times)
        d->frames.push_back({t, {}});
    return d;
}

vis::Layer layerOf(const std::string& id, const std::string& dataset)
{
    vis::Layer l;
    l.id = id;
    l.dataset = dataset;
    return l;
}

}  // namespace

TEST(VisualizationChoreography, ALayerTransitionMovesItsDisplayNeverItsData)
{
    const vis::Layer a = pressure();
    vis::Layer b = a;
    b.opacity = 0.2;
    b.scale.maximum = 5.0;
    b.scale.below = 2.0;
    b.stride = 1;
    b.glyphScale = 0.4;
    b.levels = {2.0, 4.0};
    b.quantity.phase = kPi;
    b.scale.colorMap = "inferno";
    b.technique = vis::Technique::Contours;
    auto planned = planLayerTween(a, b, 4.0, Easing::Linear);
    ASSERT_TRUE(planned.ok()) << planned.message();
    const LayerTween& t = planned.value();
    for (const char* f : {"opacity", "range", "below", "density", "glyphScale", "levels", "phase"})
        EXPECT_NE(std::find(t.interpolated.begin(), t.interpolated.end(), f), t.interpolated.end()) << f;
    for (const char* f : {"colorMap", "technique"})
        EXPECT_NE(std::find(t.switched.begin(), t.switched.end(), f), t.switched.end()) << f;
    // Halfway (linear): each continuous setting halfway, a size geometrically, the density a whole stride.
    const vis::Layer m = t.at(2.0);
    EXPECT_DOUBLE_EQ(m.opacity, 0.6);
    EXPECT_DOUBLE_EQ(m.scale.maximum, 7.5);
    EXPECT_DOUBLE_EQ(*m.scale.below, 1.5);
    EXPECT_EQ(m.stride, 2);  // 4 (1/4)^(1/2)
    EXPECT_NEAR(m.glyphScale, 0.2, 1e-12);
    EXPECT_EQ(m.levels, (std::vector<double>{1.5, 3.0}));
    EXPECT_NEAR(m.quantity.phase, kPi / 2.0, 1e-12);
    // What cannot be interpolated stays until the end, and the data never changes.
    EXPECT_EQ(m.scale.colorMap, a.scale.colorMap);
    EXPECT_EQ(m.technique, vis::Technique::ColorMap);
    for (double s : {0.0, 1.0, 2.5, 4.0}) {
        EXPECT_EQ(t.at(s).dataset, a.dataset);
        EXPECT_EQ(t.at(s).quantity.derivation, a.quantity.derivation);
    }
    EXPECT_EQ(vis::toJson(t.at(4.0)), vis::toJson(b));
    EXPECT_EQ(vis::toJson(t.at(0.0)), vis::toJson(a));
    // The default smooth easing rests at both ends.
    const LayerTween smooth = planLayerTween(a, b, 4.0).take();
    EXPECT_NEAR(smooth.at(0.01).opacity, 1.0, 1e-6);
    EXPECT_NEAR(smooth.at(2.0).opacity, 0.6, 1e-12);
    // Hidden: faded out, hidden at the end; shown: at once, transparent, then faded in.
    vis::Layer hidden = a;
    hidden.visible = false;
    vis::Layer from = a;
    from.opacity = 0.8;
    const LayerTween out = planLayerTween(from, hidden, 2.0, Easing::Linear).take();
    EXPECT_TRUE(out.at(1.0).visible);
    EXPECT_DOUBLE_EQ(out.at(1.0).opacity, 0.4);
    EXPECT_FALSE(out.at(2.0).visible);
    const LayerTween in = planLayerTween(hidden, a, 2.0, Easing::Linear).take();
    EXPECT_TRUE(in.at(0.0).visible);
    EXPECT_DOUBLE_EQ(in.at(0.0).opacity, 0.0);
    EXPECT_DOUBLE_EQ(in.at(1.0).opacity, 0.5);
    // Another dataset or another quantity is another layer: refused, with what to do instead.
    vis::Layer other = a;
    other.dataset = "acoustics/intensity";
    const auto refused = planLayerTween(a, other, 1.0);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("never changes the data"), std::string::npos);
    other = a;
    other.quantity.derivation = "magnitude";
    EXPECT_FALSE(planLayerTween(a, other, 1.0).ok());
    other = a;
    other.id = "q";
    EXPECT_FALSE(planLayerTween(a, other, 1.0).ok());
    // A range that becomes automatic switches at the end (it is found from the data then).
    vis::Layer automatic = a;
    automatic.scale.automaticRange = true;
    const LayerTween found = planLayerTween(a, automatic, 1.0).take();
    EXPECT_NE(std::find(found.switched.begin(), found.switched.end(), "range"), found.switched.end());
    EXPECT_FALSE(found.at(0.5).scale.automaticRange);
}

TEST(VisualizationChoreography, ASpotlightKeepsThePhenomenonAndDimsTheRest)
{
    std::vector<vis::Layer> layers = {layerOf("E", "em/E"), layerOf("H", "em/H"), layerOf("geometry", "scene"), layerOf("off", "em/S")};
    layers[1].opacity = 0.5;
    layers[3].visible = false;
    auto dimmed = spotlightTargets(layers, {"E"}, 0.2);
    ASSERT_TRUE(dimmed.ok()) << dimmed.message();
    const auto& d = dimmed.value();
    EXPECT_TRUE(d[0].visible);
    EXPECT_DOUBLE_EQ(d[0].opacity, 1.0);
    EXPECT_DOUBLE_EQ(d[1].opacity, 0.1);
    EXPECT_DOUBLE_EQ(d[2].opacity, 0.2);
    EXPECT_FALSE(d[3].visible) << "a hidden layer stays hidden";
    // Dimmed to nothing: the others are hidden. Revealing a hidden field: the spotlight shows it.
    auto isolated = spotlightTargets(layers, {"off"}, 0.0).take();
    EXPECT_TRUE(isolated[3].visible);
    EXPECT_FALSE(isolated[0].visible);
    EXPECT_FALSE(isolated[1].visible);
    EXPECT_FALSE(isolated[2].visible);
    // Played as transitions of each layer, the dimming never touches the data.
    for (size_t k = 0; k < layers.size(); ++k) {
        auto t = planLayerTween(layers[k], d[k], 1.5);
        ASSERT_TRUE(t.ok()) << t.message();
    }
    EXPECT_FALSE(spotlightTargets(layers, {"nothing"}, 0.2).ok());
    EXPECT_FALSE(spotlightTargets(layers, {}, 0.2).ok());
    EXPECT_FALSE(spotlightTargets(layers, {"E"}, 1.0).ok());
}

TEST(VisualizationChoreography, TheViewsAreCheckedToShowOneTimeFromOneSource)
{
    vis::DatasetRegistry registry;
    registry.add("run1/pressure", std::shared_ptr<const vis::FieldDataset>(series("run 1", {0.0, 1.0, 2.0})));
    registry.add("run1/energy", std::shared_ptr<const vis::FieldDataset>(series("run 1", {0.0, 0.5, 1.0, 1.5, 2.0})));
    auto still = std::make_shared<vis::FieldDataset>();
    still->metadata.sourceResult = "run 2";
    registry.add("run2/material", std::shared_ptr<const vis::FieldDataset>(still));
    vis::LayerStack stack;
    ASSERT_TRUE(stack.add(layerOf("pressure", "run1/pressure")).ok());
    ASSERT_TRUE(stack.add(layerOf("energy", "run1/energy")).ok());
    // Both series, one time: the frame at or before it.
    SyncReport r = synchronize(stack, registry, 1.2);
    ASSERT_TRUE(r.ok()) << r.problems.front();
    ASSERT_EQ(r.views.size(), 2u);
    EXPECT_EQ(r.views[0].frame, 1u);
    EXPECT_DOUBLE_EQ(r.views[0].frameTime, 1.0);
    EXPECT_EQ(r.views[1].frame, 2u);
    EXPECT_DOUBLE_EQ(r.views[1].frameTime, 1.0);
    EXPECT_EQ(r.views[0].sourceResult, "run 1");
    EXPECT_TRUE(synchronize(stack, registry, 1.2, "run 1").ok());
    // A time outside the series: no view may show an older frame as if it were that time.
    const SyncReport late = synchronize(stack, registry, 3.0);
    ASSERT_FALSE(late.ok());
    EXPECT_NE(late.problems.front().find("has no frame"), std::string::npos);
    // A view of another result: refused, whether a source is named or not.
    ASSERT_TRUE(stack.add(layerOf("material", "run2/material")).ok());
    const SyncReport mixed = synchronize(stack, registry, 1.0);
    ASSERT_FALSE(mixed.ok());
    EXPECT_NE(mixed.problems.front().find("'run 2' while another view shows 'run 1'"), std::string::npos) << mixed.problems.front();
    EXPECT_FALSE(synchronize(stack, registry, 1.0, "run 1").ok());
    ASSERT_TRUE(stack.setVisible("material", false).ok());
    EXPECT_TRUE(synchronize(stack, registry, 1.0).ok()) << "hidden views are not shown";
    // A layer fixed at its own time is reported; it is a problem only when every view must follow the scene.
    vis::Layer fixed = layerOf("then", "run1/pressure");
    fixed.timeSource = "fixed";
    fixed.fixedTime = 0.0;
    ASSERT_TRUE(stack.add(fixed).ok());
    EXPECT_TRUE(synchronize(stack, registry, 1.0).ok());
    EXPECT_FALSE(synchronize(stack, registry, 1.0, "", true).ok());
    EXPECT_EQ(synchronize(stack, registry, 1.0).toJson()["views"].size(), 3u);
}

TEST(VisualizationChoreography, TheOperationsAreCheckedBeforeARun)
{
    const auto refused = [](const json& p, const std::string& why) {
        const Status s = validateChoreography(p);
        EXPECT_FALSE(s.ok()) << p.dump();
        EXPECT_NE(s.message().find(why), std::string::npos) << p.dump() << ": " << s.message();
    };
    EXPECT_TRUE(validateChoreography({{"op", "animate"}, {"layer", "p"}, {"set", {{"opacity", 0.3}}}, {"seconds", 2}}).ok());
    refused({{"op", "animate"}, {"layer", "p"}, {"set", {{"opacity", 0.3}}}}, "takes time");
    refused({{"op", "animate"}, {"layer", "p"}, {"set", {{"dataset", "other"}}}, {"seconds", 2}}, "never the data");
    refused({{"op", "animate"}, {"layer", "p"}, {"seconds", 2}}, "what it sets");
    refused({{"op", "animate"}, {"layer", "p"}, {"set", {{"opacity", 0.3}}}, {"seconds", 2}, {"easing", "bouncy"}}, "easing");
    EXPECT_TRUE(validateChoreography({{"op", "spotlight"}, {"layers", {"E"}}, {"dim", 0.1}, {"seconds", 1.5}}).ok());
    EXPECT_TRUE(validateChoreography({{"op", "spotlight"}, {"off", true}, {"seconds", 1}}).ok());
    refused({{"op", "spotlight"}, {"dim", 0.1}}, "names the layers");
    refused({{"op", "spotlight"}, {"layers", {"E"}}, {"dim", 1.5}}, "fraction");
    EXPECT_TRUE(validateChoreography({{"op", "sync"}, {"time", 0.002}, {"source", "run 1"}, {"readouts", {{0.0, 0.0, 0.05}}}}).ok());
    refused({{"op", "sync"}}, "one simulation time");
    refused({{"op", "sync"}, {"time", 1}, {"readouts", {{0, 0}}}}, "points");
    EXPECT_TRUE(validateChoreography({{"op", "compare"}, {"from", "uniform"}, {"to", "focused"}, {"mode", "wipe"}, {"seconds", 3}, {"labels", {"Uniform", "Focused"}}}).ok());
    refused({{"op", "compare"}, {"from", "a"}, {"to", "b"}, {"mode", "spin"}, {"seconds", 1}}, "dissolve, a wipe or a cut");
    refused({{"op", "compare"}, {"from", "a"}, {"to", "b"}, {"labels", {"only one"}}, {"seconds", 1}}, "two texts");
    refused({{"op", "compare"}, {"from", "a"}}, "from one saved state to another");
    refused({{"op", "ensemble"}, {"layers", json::array({{{"id", "a"}, {"dataset", "d"}}})}}, "at least two layers");
    refused({{"op", "animate"}, {"layer", "p"}, {"set", {{"opacity", 0.3}}}, {"seconds", 1}, {"colour", "red"}}, "no parameter 'colour'");
    // Through a sequence: a broken choreography is refused when the sequence is loaded, with the step named.
    auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "s"},
                               {"steps", {{{"id", "fade"}, {"action", "layers"}, {"params", {{"op", "animate"}, {"layer", "p"}, {"set", {{"opacity", 0}}}}}}}}});
    ASSERT_FALSE(s.ok());
    EXPECT_NE(s.message().find("s/fade"), std::string::npos) << s.message();
    // And it waits, as a step that takes time does.
    auto ok = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "s"},
                                {"steps", {{{"id", "fade"}, {"action", "layers"}, {"params", {{"op", "animate"}, {"layer", "p"}, {"set", {{"opacity", 0}}}, {"seconds", 2}}}}}}});
    ASSERT_TRUE(ok.ok()) << ok.message();
}
