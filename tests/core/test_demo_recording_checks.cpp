// Recording checks for the demonstration regression tests (REQ-CHAT-20261128-056, RES-DEMO-019,
// RES-DEMO-020): a recording's frame index is checked for missing, repeated, misplaced and
// off-clock frames; two recordings' differences are classed as scientific, presentation or
// rendering, so an acceptable rendering variation is told apart from a scientific difference.
#include "demo/Recording.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <string>

using namespace resonant::demo;
using json = nlohmann::json;

namespace {

std::string frameName(long long k)
{
    char name[32];
    std::snprintf(name, sizeof name, "frame-%06lld.png", k);
    return name;
}

// n frames at a rate: frame k at k / fps.
json frameIndex(int n, double fps)
{
    json frames = json::array();
    for (int k = 0; k < n; ++k)
        frames.push_back({{"frame", frameName(k)}, {"seconds", k / fps}, {"step", "s"}, {"sha256", std::string(64, 'a')}});
    return {{"fps", fps}, {"frames", frames}};
}

json manifest()
{
    return {{"profile", "demo-x"},
            {"sequence", "demo-x"},
            {"sequenceVersion", "1"},
            {"status", "completed"},
            {"reproduction",
             {{"clock", {{"name", "frames"}}},
              {"configuration", {{"sha256", "c"}}},
              {"application", {{"version", "1"}}},
              {"solvers", json::object()},
              {"datasets", json::array()},
              {"seeds", json::object()},
              {"camera", {{"keys", 2}}},
              {"visualization", {{"acoustics", "decibels"}}}}},
            {"steps", json::array({{{"id", "field"}, {"action", "run"}, {"outcome", "done"}, {"result", {{"maxPa", 12.5}}}}})},
            {"frames", {{"fps", 10.0}, {"count", 5}}}};
}

}  // namespace

TEST(DemoRecordingChecks, AFrameClockIndexHasEveryFrameOnceAtItsTime)
{
    const FrameIndexCheck c = checkFrameIndex(frameIndex(30, 10.0), true);
    EXPECT_TRUE(c.ok()) << (c.problems.empty() ? std::string() : c.problems.front());
    EXPECT_EQ(c.frames, 30);
    // The same frames on the wall clock: only their order is checked.
    json wall = frameIndex(5, 10.0);
    wall["frames"][3]["seconds"] = 0.35;  // a frame taken late, as on the wall clock
    EXPECT_TRUE(checkFrameIndex(wall, false).ok());
    EXPECT_FALSE(checkFrameIndex(wall, true).ok());
}

TEST(DemoRecordingChecks, MissingRepeatedMisplacedAndOffClockFramesAreFound)
{
    json index = frameIndex(10, 10.0);
    json& frames = index["frames"];
    frames.erase(frames.begin() + 4);        // frame 4 missing
    frames.erase(frames.begin() + 6);        // frame 7 missing (it was at position 7, now 6)
    const json again = frames[2];
    frames.push_back(again);                 // frame 2 again, at the end: repeated and out of order
    frames[1]["seconds"] = 0.1 + 1e-3;       // frame 1 a millisecond off the clock
    const FrameIndexCheck c = checkFrameIndex(index, true);
    EXPECT_FALSE(c.ok());
    EXPECT_EQ(c.frames, 9);
    EXPECT_EQ(c.missing, (std::vector<long long>{4, 7}));
    EXPECT_EQ(c.repeated, (std::vector<long long>{2}));
    EXPECT_EQ(c.outOfOrder, 1);
    EXPECT_EQ(c.offClock, 1);
    ASSERT_EQ(c.problems.size(), 4u);
    EXPECT_EQ(c.problems[0], "2 frame(s) missing: 4, 7");
    EXPECT_EQ(c.problems[1], "1 frame(s) listed more than once: 2");
    // A frame that is not named as the recorder names them.
    json odd = frameIndex(2, 10.0);
    odd["frames"][1]["frame"] = "frame-1.png";
    EXPECT_FALSE(checkFrameIndex(odd, true).ok());
    EXPECT_FALSE(checkFrameIndex(json::object(), true).ok());
    EXPECT_TRUE(checkFrameIndex({{"fps", 10.0}, {"frames", json::array()}}, true).ok());
}

TEST(DemoRecordingChecks, PixelsAloneAreAnAcceptableRenderingVariation)
{
    const json a = manifest(), framesA = frameIndex(5, 10.0);
    json framesB = framesA;
    framesB["frames"][2]["sha256"] = std::string(64, 'b');  // another driver drew frame 2 differently
    const RecordingComparison c = compareRecordings(a, framesA, a, framesB);
    EXPECT_FALSE(c.reproduced);
    EXPECT_TRUE(c.scientificallyReproduced);
    EXPECT_TRUE(c.presentationReproduced);
    EXPECT_EQ(c.renderingDifferences, 1);
    EXPECT_EQ(c.scientificDifferences, 0);
    EXPECT_EQ(c.identicalPictures, 4);
    EXPECT_NE(c.verdict().find("acceptable rendering variation"), std::string::npos) << c.verdict();
    const RecordingComparison same = compareRecordings(a, framesA, a, framesA);
    EXPECT_TRUE(same.reproduced);
    EXPECT_EQ(same.verdict().rfind("reproduced", 0), 0u);
}

TEST(DemoRecordingChecks, ACameraOrTimingDifferenceIsPresentationAndAResultDifferenceIsScientific)
{
    const json a = manifest(), frames = frameIndex(5, 10.0);
    json moved = a;
    moved["reproduction"]["camera"]["keys"] = 3;
    json shifted = frames;
    shifted["frames"][1]["camera"] = {{"yaw", 10.0}};
    RecordingComparison c = compareRecordings(a, frames, moved, shifted);
    EXPECT_TRUE(c.scientificallyReproduced);
    EXPECT_FALSE(c.presentationReproduced);
    EXPECT_EQ(c.presentationDifferences, 2);
    EXPECT_NE(c.verdict().find("the presentation differs"), std::string::npos) << c.verdict();

    json computed = a;
    computed["steps"][0]["result"]["maxPa"] = 12.6;  // another number: never an acceptable variation
    json simulated = frames;
    simulated["frames"][4]["simulationSeconds"] = 0.5;
    json withInstant = frames;
    withInstant["frames"][4]["simulationSeconds"] = 0.4;
    c = compareRecordings(a, withInstant, computed, simulated);
    EXPECT_FALSE(c.scientificallyReproduced);
    EXPECT_EQ(c.scientificDifferences, 2);  // the result and the simulated instant the frame shows
    EXPECT_NE(c.verdict().find("not reproduced"), std::string::npos) << c.verdict();
    // A changed configuration or dataset is scientific too; a machine's timing is not compared at all.
    json configured = a;
    configured["reproduction"]["configuration"]["sha256"] = "d";
    configured["steps"][0]["result"]["solverSeconds"] = 3.0;
    c = compareRecordings(a, frames, configured, frames);
    EXPECT_EQ(c.scientificDifferences, 1);
    const json j = c.toJson();
    EXPECT_EQ(j["differencesByClass"]["scientific"], 1);
    EXPECT_FALSE(j["scientificallyReproduced"].get<bool>());
}
