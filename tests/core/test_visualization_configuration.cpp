// Visualization configuration (REQ-CHAT-20261128-029, RES-VIS-081..083, ADR-000272): a complete
// configuration saves and reads back to the same document; a version-1 document is migrated
// and says so; a newer version is refused; the datasets a configuration needs are checked
// against what is loaded.
#include "visualization/Configuration.h"

#include <gtest/gtest.h>

using namespace resonant;
using namespace resonant::visualization;

TEST(VisualizationConfiguration, AConfigurationSavesAndReadsBackToTheSameDocument)
{
    VisualizationConfiguration c;
    c.name = "focus study";
    Layer volume;
    volume.technique = Technique::Volume;
    volume.dataset = "pressure";
    volume.quantity.derivation = "magnitude";
    const std::string id = c.layers.add(volume).value();
    ColorScale s;
    s.automaticRange = false;
    s.minimum = 0.0;
    s.maximum = 30.0;
    c.transferFunctions[id] = transferPreset("soft-cloud", s).value();
    c.encodings[id] = {Encoding{Channel::Opacity, "pressure", {"magnitude", "", 0, 0.0, 1.0, false}, s}};
    c.camera = {Vec3(0.1, 0.2, 0.3), 2.5, 0.7, 0.4, 0.6};
    c.probes = {Vec3(0, 0, 0.05)};
    c.slices = {{"mid", Vec3(-0.1, 0, -0.1), Vec3(0.2, 0, 0), Vec3(0, 0, 0.2), 96, 96}};
    c.playback.time = 0.0012;
    c.playback.loop = true;
    c.playback.bookmarks["focus"] = 0.0009;
    c.display["legend"] = "on";
    c.rendering["steps"] = 300;
    c.datasets = {{"pressure", "acoustic.fdtd", "LWE-1 engineered", "acoustic pressure", "Pa"}};
    const nlohmann::json saved = toJson(c);
    auto back = configurationFromJson(saved);
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(toJson(back.value()), saved);
    EXPECT_EQ(back.value().transferFunctions.at(id).preset, "soft-cloud");
    EXPECT_DOUBLE_EQ(back.value().playback.bookmarks.at("focus"), 0.0009);
    EXPECT_TRUE(back.value().migrations.empty());
}

TEST(VisualizationConfiguration, OlderDocumentsAreMigratedAndNewerOnesRefused)
{
    LayerStack stack;
    Layer l;
    l.dataset = "pressure";
    l.quantity.derivation = "magnitude";
    ASSERT_TRUE(stack.add(l));
    const nlohmann::json v1 = {{"format", "resonant.vis-configuration"}, {"version", 1}, {"name", "old"}, {"layers", stack.toJson()}, {"time", 0.25},
                               {"camera", {{"target", {0, 0, 0}}, {"distance", 3.0}, {"yaw", 0.0}, {"pitch", 0.5}}}};
    auto migrated = configurationFromJson(v1);
    ASSERT_TRUE(migrated) << migrated.message();
    EXPECT_DOUBLE_EQ(migrated.value().playback.time, 0.25);
    ASSERT_EQ(migrated.value().migrations.size(), 1u);
    EXPECT_NE(migrated.value().migrations[0].find("version 1 -> 2"), std::string::npos);
    EXPECT_EQ(toJson(migrated.value())["version"], kConfigurationVersion);
    nlohmann::json future = v1;
    future["version"] = kConfigurationVersion + 1;
    EXPECT_FALSE(configurationFromJson(future));
    // What the configuration needs and the registry lacks.
    DatasetRegistry registry;
    VisualizationConfiguration c = migrated.value();
    c.datasets = {{"pressure", "acoustic.fdtd", "run A", "acoustic pressure", "Pa"}};
    EXPECT_EQ(c.missing(registry).size(), 1u);
    // A rerun of the same simulation is shown and said; another solver or quantity is refused.
    auto rerun = std::make_shared<FieldDataset>();
    rerun->metadata.sourceSolver = "acoustic.fdtd";
    rerun->metadata.sourceResult = "run B";
    rerun->metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    registry.add("pressure", std::shared_ptr<const FieldDataset>(rerun));
    EXPECT_TRUE(c.missing(registry).empty());
    ASSERT_EQ(c.differences(registry).size(), 1u);
    EXPECT_NE(c.differences(registry)[0].find("run B"), std::string::npos);
    rerun->metadata.quantity.unit = "kPa";
    EXPECT_EQ(c.missing(registry).size(), 1u);
}
