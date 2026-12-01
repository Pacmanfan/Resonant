// Rendering budgets, level of detail and diagnostics (REQ-CHAT-20261128-028, RES-VIS-078..080):
// decimation keeps every n-th item within a budget and says so, a volume is coarsened by one
// factor on all axes and says so, nothing is left out within the budget, the frame clock gives
// the rate of a steady frame time, the quality levels state what they change, fallbacks are
// stated, and the statistics serialize.
#include "visualization/Performance.h"

#include <gtest/gtest.h>

using namespace resonant::visualization;

TEST(VisualizationPerformance, DecimationKeepsWithinTheBudgetAndSaysSo)
{
    const Decimation none = decimate(1000, 5000, "particle");
    EXPECT_EQ(none.stride, 1u);
    EXPECT_EQ(none.kept, 1000u);
    EXPECT_TRUE(none.notice.empty());
    const Decimation d = decimate(1'000'000, 250'000, "particle");
    EXPECT_EQ(d.stride, 4u);
    EXPECT_EQ(d.kept, 250'000u);
    EXPECT_EQ(d.notice, "every 4th particle drawn: 250 000 of 1 000 000 (budget 250 000)");
    const Decimation odd = decimate(1001, 500, "glyph");
    EXPECT_EQ(odd.stride, 3u);
    EXPECT_EQ(odd.kept, 334u);
    EXPECT_LE(odd.kept, 500u);
    // A volume: one factor on every axis, within the budget, stated.
    const VolumeResolution full = volumeResolution(64, 64, 64, 64u * 64u * 64u);
    EXPECT_EQ(full.factor, 1);
    EXPECT_TRUE(full.notice.empty());
    const VolumeResolution v = volumeResolution(512, 256, 129, 256u * 256u * 256u);
    EXPECT_EQ(v.factor, 2);
    EXPECT_EQ(v.nu, 256);
    EXPECT_EQ(v.nv, 128);
    EXPECT_EQ(v.nw, 65);
    EXPECT_LE(static_cast<std::size_t>(v.nu) * v.nv * v.nw, 256u * 256u * 256u);
    EXPECT_NE(v.notice.find("every 2 voxels"), std::string::npos);
    // Budgets round-trip; a missing entry keeps its default.
    Budget b;
    b.particles = 10;
    const Budget back = budgetFromJson(toJson(b));
    EXPECT_EQ(back.particles, 10u);
    EXPECT_EQ(budgetFromJson(nlohmann::json{{"glyphs", 7}}).voxels, Budget{}.voxels);
}

TEST(VisualizationPerformance, TheFrameClockQualityAndFallbacksAreStated)
{
    FrameClock clock(10);
    for (int i = 0; i < 30; ++i)
        clock.frame(0.02);
    EXPECT_EQ(clock.frames(), 10u);
    EXPECT_NEAR(clock.framesPerSecond(), 50.0, 1e-9);
    clock.frame(-1.0);  // ignored
    EXPECT_EQ(clock.frames(), 10u);
    for (Quality q : {Quality::Draft, Quality::Normal, Quality::High}) {
        EXPECT_EQ(qualityFromString(toString(q)), q);
        EXPECT_FALSE(qualitySettings(q).statement.empty());
    }
    EXPECT_LT(qualitySettings(Quality::Draft).volumeStepsPerVoxel, qualitySettings(Quality::High).volumeStepsPerVoxel);
    EXPECT_FALSE(qualityFromString("ultra"));
    const auto notices = fallbackNotices({{"GPU timer queries", false, "GPU time not shown"}, {"3D textures", true, ""}});
    ASSERT_EQ(notices.size(), 1u);
    EXPECT_EQ(notices[0], "GPU timer queries is not available on this GPU: GPU time not shown");
    FrameStats s;
    s.frameSeconds = 1.0 / 60.0;
    s.framesPerSecond = 60.0;
    s.layerCount = 2;
    s.cpuResidentBytes = 450u * 1024u * 1024u;
    s.layers.push_back({"field", "colour map", "128 x 128 grid", 16384, 3u * 1024u * 1024u, 0.002, {}});
    const std::string text = summary(s);
    EXPECT_NE(text.find("60.0 fps"), std::string::npos);
    EXPECT_NE(text.find("GPU time not measured"), std::string::npos);
    EXPECT_NE(text.find("GPU memory not reported"), std::string::npos);
    EXPECT_NE(text.find("process 450 MB"), std::string::npos);
    s.gpuSeconds = 0.0032;
    s.gpuMemoryTotal = 8ull * 1024 * 1024 * 1024;
    s.gpuMemoryAvailable = 6ull * 1024 * 1024 * 1024;
    EXPECT_NE(summary(s).find("GPU 3.20 ms"), std::string::npos);
    EXPECT_NE(summary(s).find("GPU memory 2.00 GB used of 8.00 GB"), std::string::npos);
    const nlohmann::json j = toJson(s);
    EXPECT_EQ(j["layers"][0]["items"], 16384);
    EXPECT_EQ(j["gpuSeconds"], 0.0032);
    EXPECT_TRUE(toJson(FrameStats{})["gpuSeconds"].is_null());
}
