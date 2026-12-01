// The full-wave model of a Helmholtz network (REQ-CHAT-20261128-152, RES-PHC-048..050): RAPN-1's
// geometry laid out and written into the FDTD grid, its configurations as plugs and sleeves, a
// short coarse run against the lumped network, the frames, and the grid study.
#include "LaboratoryFixture.h"

#include "compute/Compute.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingFullWave.h"
#include "coupling/ComputingRequests.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>

using namespace resonant;
using nlohmann::json;

namespace {

computing::PhysicalComputingDesign rapn()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples/computing/rapn-1.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    auto d = computing::designFromJson(loaded.value().project->extensions.at("physical-computing")["designs"].at(0));
    EXPECT_TRUE(d) << d.message();
    return d.take();
}

double num(const json& p, const char* k)
{
    const json& v = p.at(k);
    return v.is_object() ? v["value"].get<double>() : v.get<double>();
}

const json* row(const json& rows, const std::string& key, const std::string& value)
{
    for (const json& r : rows)
        if (r.value(key, std::string()) == value)
            return &r;
    return nullptr;
}

}  // namespace

TEST(ComputingFullWave, TheNetworkIsLaidOutWithItsNecksAsTheGapsBetweenCavities)
{
    const auto d = rapn();
    auto lay = coupling::layoutHelmholtzNetwork(d, "rapn");
    ASSERT_TRUE(lay) << lay.message();
    const auto& L = lay.value();
    ASSERT_EQ(L.cavities.size(), 4u);
    ASSERT_EQ(L.tubes.size(), 3u);
    std::map<std::string, json> nodes, necks;
    for (const auto& n : d.devices[0].network.nodes)
        nodes[n.id] = n.parameters;
    for (const auto& c : d.devices[0].network.couplings)
        necks[c.id] = c.parameters;
    // Each coupling neck is the gap between the walls of the cavities it joins, at one depth inside both.
    for (const auto& t : L.tubes) {
        const auto* a = L.cavity(t.from);
        const auto* b = L.cavity(t.to);
        ASSERT_NE(a, nullptr);
        ASSERT_NE(b, nullptr);
        EXPECT_NEAR(std::hypot(a->x - b->x, a->y - b->y) - a->radius - b->radius, num(necks[t.coupling], "length"), 1e-12) << t.coupling;
        for (const auto* c : {a, b}) {
            EXPECT_LE(L.zCouplings + t.radius, c->zTop);
            EXPECT_GE(L.zCouplings - t.radius, c->zBottom);
        }
    }
    // The open resonators' mouths reach the baffle face through their own necks; the closed ones stay below.
    for (const auto& c : L.cavities) {
        EXPECT_NEAR(c.zTop - c.zBottom, num(nodes[c.node], "cavityLength"), 1e-12);
        if (c.open)
            EXPECT_NEAR(c.zTop, -num(nodes[c.node], "neckLength"), 1e-12);
        else
            EXPECT_LT(c.zTop, 0.0);
    }
    // A loop cannot be laid out by this method; neither can a mouth without a baffle.
    auto loop = d;
    loop.devices[0].network.couplings.push_back({"n23", "", "acoustic-neck", "h2", "h3", {{"radius", 0.004}, {"length", 0.03}}, ""});
    auto refused = coupling::layoutHelmholtzNetwork(loop, "rapn");
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("tree"), std::string::npos);
    auto bare = d;
    bare.devices[0].network.nodes[0].parameters["flanged"] = false;
    EXPECT_FALSE(coupling::layoutHelmholtzNetwork(bare, "rapn"));
}

TEST(ComputingFullWave, AShortRunAgreesWithTheLumpedNetworkAndHoldsItsFrames)
{
    const auto d = rapn();
    coupling::FullWaveOptions o;
    o.configuration = "A";
    o.cellSize = 3e-3;   // coarse: the necks are three to five cells across (stated in the staircase)
    o.duration = 0.015;  // the first three periods of the lowest mode
    o.frames = 12;
    o.backend = "fastest";
    auto r = coupling::runHelmholtzFullWave(d, o);
    ASSERT_TRUE(r) << r.message();
    const json& run = r.value();
    EXPECT_EQ(run["label"], "simulated");
    EXPECT_EQ(run["record"]["computation"], "simulated");
    EXPECT_EQ(run["necks"].size(), 3u);
    for (const json& s : run["grid"]["staircase"])
        EXPECT_LT(std::abs(s["relative"].get<double>()), 0.35) << s.dump();  // what the grid holds, near the design
    // Every cavity with a microphone: the full wave and the lumped network early in the run.
    ASSERT_EQ(run["comparison"].size(), 3u);
    for (const json& c : run["comparison"]) {
        EXPECT_GT(c["nominalEarly"]["correlation"].get<double>(), 0.9) << c.dump();
        EXPECT_NEAR(c["nominalEarly"]["peakRatio"].get<double>(), 1.0, 0.3) << c.dump();
    }
    EXPECT_TRUE(run["modes"].contains("note"));  // too short to resolve the modes: said, not guessed
    // The blocked pressure of the source on each mouth: the driven mouth's is much the largest.
    ASSERT_EQ(run["drive"]["blocked"].size(), 2u);
    EXPECT_GT(run["drive"]["blocked"][0]["meanInverseDistance"].get<double>(), 5.0 * run["drive"]["blocked"][1]["meanInverseDistance"].get<double>());
    // The frames decode to the two planes.
    auto planes = coupling::fullWavePlanes(run);
    ASSERT_TRUE(planes) << planes.message();
    ASSERT_EQ(planes.value().size(), 2u);
    for (const auto& p : planes.value()) {
        EXPECT_EQ(p.frames.size(), 12u);
        EXPECT_EQ(p.frames[0].size(), static_cast<size_t>(p.nu * p.nv));
        double peak = 0.0;
        for (float v : p.frames.back())
            peak = std::max(peak, static_cast<double>(std::abs(v)));
        EXPECT_GT(peak, 0.0) << p.id;
    }
    // Through the request: the same result, with its request and the design's key.
    auto q = coupling::runComputingRequest(d, {{"kind", "full-wave"}, {"configuration", "A"}, {"cellSize", 3e-3}, {"duration", 0.015}, {"frames", 12}});
    ASSERT_TRUE(q) << q.message();
    EXPECT_EQ(q.value()["result"]["comparison"], run["comparison"]);
}

TEST(ComputingFullWave, ConfigurationsArePlugsAndSleevesInTheGrid)
{
    const auto d = rapn();
    coupling::FullWaveOptions o;
    o.cellSize = 3e-3;
    o.duration = 0.01;
    o.frames = 0;
    o.backend = "fastest";
    o.configuration = "A";
    auto a = coupling::runHelmholtzFullWave(d, o);
    o.configuration = "B";
    auto b = coupling::runHelmholtzFullWave(d, o);
    o.configuration = "C";
    auto c = coupling::runHelmholtzFullWave(d, o);
    ASSERT_TRUE(a) << a.message();
    ASSERT_TRUE(b) << b.message();
    ASSERT_TRUE(c) << c.message();
    // B: the neck to cavity 3 is plugged, and cavity 3 hears far less.
    EXPECT_EQ((*row(b.value()["necks"], "coupling", "n13"))["state"], "plugged");
    const auto peakOf = [](const json& run, const std::string& node) {
        double top = 0.0;
        for (const json& p : run["probes"])
            if (p["node"] == node)
                for (const json& v : p["fdtd"])
                    top = std::max(top, std::abs(v.get<double>()));
        return top;
    };
    EXPECT_LT(peakOf(b.value(), "h3"), 0.05 * peakOf(a.value(), "h3"));
    // C: neck 1-2's extra length is a sleeve into cavity 2.
    const json* n12 = row(c.value()["necks"], "coupling", "n12");
    ASSERT_NE(n12, nullptr);
    EXPECT_EQ((*n12)["state"], "sleeved");
    EXPECT_NEAR((*n12)["sleeve"]["length"].get<double>(), 0.015, 1e-12);
    EXPECT_GT(c.value()["grid"]["rigidCells"].get<long>(), a.value()["grid"]["rigidCells"].get<long>());
}

TEST(ComputingFullWave, TheGridStudyAndTheFramesEncoding)
{
    // base64 round trip of every byte value.
    std::vector<std::uint8_t> bytes;
    for (int k = 0; k < 256; ++k)
        bytes.push_back(static_cast<std::uint8_t>(k));
    for (size_t cut : {256u, 255u, 254u}) {
        std::vector<std::uint8_t> part(bytes.begin(), bytes.begin() + static_cast<long>(cut));
        auto back = coupling::fromBase64(coupling::toBase64(part));
        ASSERT_TRUE(back);
        EXPECT_EQ(back.value(), part);
    }
    EXPECT_FALSE(coupling::fromBase64("abc"));
    EXPECT_FALSE(coupling::fromBase64("ab!d"));
    // The grid study compares like with like and reports the change of each number between the cell sizes.
    const json coarse = {{"design", "rapn-1"}, {"configuration", "A"}, {"grid", {{"cellSize", 0.002}}},
                         {"comparison", {{{"node", "h1"}, {"nominalEarly", {{"relativeRms", 0.15}}}, {"nominal", {{"peakRatio", 0.94}}}}}},
                         {"modes", {{"matched", {{{"lumpedHz", 200.0}, {"fdtdHz", 196.0}}}}}}};
    json fine = coarse;
    fine["grid"]["cellSize"] = 0.001;
    fine["comparison"][0]["nominalEarly"]["relativeRms"] = 0.10;
    fine["modes"]["matched"][0]["fdtdHz"] = 198.0;
    auto g = coupling::fullWaveGridStudy(coarse, fine);
    ASSERT_TRUE(g) << g.message();
    EXPECT_NEAR(g.value()["comparison"][0]["change"].get<double>(), 0.05, 1e-12);
    EXPECT_NEAR(g.value()["modes"][0]["gridChange"].get<double>(), 0.01, 1e-12);
    json other = fine;
    other["configuration"] = "C";
    EXPECT_FALSE(coupling::fullWaveGridStudy(coarse, other));
}

TEST(ComputingFullWave, TheExampleDrawsTheNetworkWhereTheFullWaveModelLaysItOut)
{
    // The scene of the example is for orientation; it must show the cavities and necks where the
    // full-wave grid has them, so that the field planes in the viewport lie through them.
    std::ifstream in(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples/computing/rapn-1.resonant");
    const json file = json::parse(in);
    std::map<std::string, json> objects;
    for (const json& o : file["scene"]["objects"])
        objects[o["id"].get<std::string>()] = o;
    const auto d = rapn();
    auto lay = coupling::layoutHelmholtzNetwork(d, "rapn");
    ASSERT_TRUE(lay) << lay.message();
    for (const auto& n : d.devices[0].network.nodes) {
        ASSERT_TRUE(objects.count(n.physicalRef)) << n.physicalRef;
        const json& pos = objects[n.physicalRef]["transform"]["position"];
        const auto* c = lay.value().cavity(n.id);
        EXPECT_NEAR(pos[0].get<double>(), c->x, 1e-9) << n.id;
        EXPECT_NEAR(pos[1].get<double>(), c->y, 1e-9) << n.id;
        EXPECT_NEAR(pos[2].get<double>(), 0.5 * (c->zTop + c->zBottom), 1e-9) << n.id;
        EXPECT_NEAR(objects[n.physicalRef]["geometry"]["parameters"]["height"].get<double>(), c->zTop - c->zBottom, 1e-12) << n.id;
    }
    for (const auto& t : lay.value().tubes) {
        std::string ref;
        for (const auto& k : d.devices[0].network.couplings)
            if (k.id == t.coupling)
                ref = k.physicalRef;
        ASSERT_TRUE(objects.count(ref)) << ref;
        EXPECT_NEAR(objects[ref]["transform"]["position"][2].get<double>(), lay.value().zCouplings, 1e-9) << t.coupling;
        EXPECT_NEAR(objects[ref]["geometry"]["parameters"]["height"].get<double>(), t.gap, 1e-12) << t.coupling;
    }
}

TEST(ComputingFullWave, ARecordedRunIsUsedOnlyWhenAskedOrWithoutCuda)
{
    laboratory_test::Fixture f("rapn-1.resonant", "computing");
    const json small = {{"designId", "rapn-1"}, {"kind", "full-wave"}, {"configuration", "A"}, {"cellSize", 3e-3}, {"duration", 0.01}, {"frames", 4}};
    auto live = f.s.computing.run(f.local(), small);
    ASSERT_TRUE(live) << live.error().message;
    EXPECT_EQ(live.value()["result"]["computedIn"], "this run");
    std::filesystem::create_directories(f.dir / "data");
    std::ofstream(f.dir / "data" / "recorded-A.json") << live.value().dump();
    // Asked for: the recorded run, which says what it is and where it came from.
    json asked = small;
    asked["recorded"] = "data/recorded-A.json";
    asked["useRecorded"] = true;
    auto rec = f.s.computing.run(f.local(), asked);
    ASSERT_TRUE(rec) << rec.error().message;
    EXPECT_NE(rec.value()["result"]["computedIn"].get<std::string>().find("a recorded run"), std::string::npos);
    EXPECT_EQ(rec.value()["result"]["recordedFrom"], "data/recorded-A.json");
    EXPECT_EQ(rec.value()["result"]["comparison"], live.value()["result"]["comparison"]);
    // Not asked for: computed where a CUDA device is, recorded where none is.
    json named = small;
    named["recorded"] = "data/recorded-A.json";
    auto either = f.s.computing.run(f.local(), named);
    ASSERT_TRUE(either) << either.error().message;
    const auto caps = compute::detectCompute();
    EXPECT_EQ(either.value()["result"]["computedIn"] == "this run", caps.cudaBuilt && !caps.cudaDevices.empty());
    // Refused: another configuration, another revision of the design, a missing file.
    json other = asked;
    other["configuration"] = "C";
    EXPECT_FALSE(f.s.computing.run(f.local(), other));
    json changed = live.value();
    changed["designKey"] = "0000000000000000";
    std::ofstream(f.dir / "data" / "stale-A.json") << changed.dump();
    json stale = asked;
    stale["recorded"] = "data/stale-A.json";
    auto refused = f.s.computing.run(f.local(), stale);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("another revision"), std::string::npos);
    json missing = asked;
    missing["recorded"] = "data/none.json";
    EXPECT_FALSE(f.s.computing.run(f.local(), missing));
}
