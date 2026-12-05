// The full-wave model of a Helmholtz network (REQ-CHAT-20261128-152, RES-PHC-048..050): RAPN-1's
// geometry laid out and written into the FDTD grid, its configurations as plugs and sleeves, a
// short coarse run against the lumped network, the frames, and the grid study. A programmed
// piston path (REQ-CHAT-20261130-008): Demonstration T's resonator, piston and cavity, the piston
// on the solver's mass-spring-damper boundary in both of its material states.
#include "LaboratoryFixture.h"

#include "compute/Compute.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingFullWave.h"
#include "coupling/ComputingRequests.h"
#include "coupling/ComputingViews.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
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

struct Programmed {
    computing::PhysicalComputingDesign design;
    fpcm::Workspace materials;
};

// Demonstration T's piston path: resonator A, piston p (on PZT-5A strips), cavity B given by its volume.
const Programmed& pistonPath()
{
    static const Programmed loaded = [] {
        auto file = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples/computing/programmable-cavities.resonant");
        EXPECT_TRUE(file) << file.message();
        auto d = computing::designFromJson(file.value().project->extensions.at("physical-computing")["designs"].at(0));
        EXPECT_TRUE(d) << d.message();
        auto w = fpcm::workspaceOf(*file.value().project);
        EXPECT_TRUE(w) << w.message();
        return Programmed{d.take(), w.take()};
    }();
    return loaded;
}

json pistonRun(const std::string& configuration)
{
    const Programmed& p = pistonPath();
    auto r = coupling::runComputingRequest(p.design,
                                           {{"kind", "full-wave"}, {"configuration", configuration}, {"cellSize", 2e-3}, {"duration", 0.06},
                                            {"waveform", "ricker"}, {"frequency", 300.0}, {"frames", 6}},
                                           nullptr, &p.materials);
    EXPECT_TRUE(r) << r.message();
    return r ? r.value()["result"] : json();
}

}  // namespace

TEST(ComputingFullWave, ACavityGivenByItsVolumeAndAPistonAreLaidOut)
{
    const auto& d = pistonPath().design;
    auto lay = coupling::layoutHelmholtzNetwork(d, "cavities");
    ASSERT_TRUE(lay) << lay.message();
    const auto& L = lay.value();
    ASSERT_EQ(L.cavities.size(), 2u);
    ASSERT_EQ(L.tubes.size(), 1u);
    const auto* a = L.cavity("A");
    const auto* b = L.cavity("B");
    ASSERT_TRUE(a && b);
    // B is a closed cylinder as deep as A's cavity, holding its declared volume.
    EXPECT_TRUE(b->fromVolume);
    EXPECT_FALSE(b->open);
    EXPECT_NEAR(b->zTop, a->zTop, 1e-12);
    EXPECT_NEAR(b->zBottom, a->zBottom, 1e-12);
    EXPECT_NEAR(3.141592653589793 * b->radius * b->radius * (b->zTop - b->zBottom), 1e-4, 1e-12);
    // The piston sits in a bore of its radius, 6 mm between the side walls (no length given), at the bore's middle.
    const auto& t = L.tubes[0];
    EXPECT_TRUE(t.piston);
    EXPECT_NEAR(t.radius, 0.01, 1e-12);
    EXPECT_NEAR(t.gap, coupling::kPistonBore, 1e-12);
    EXPECT_NEAR((b->x - a->x) * (b->x - a->x) + (b->y - a->y) * (b->y - a->y), std::pow(a->radius + t.gap + b->radius, 2), 1e-12);
    EXPECT_NEAR((t.pistonAt - t.start).norm(), a->radius + 0.5 * t.gap, 1e-12);
    // Cells too coarse for a cell of air on each side of the piston are refused with the reason.
    auto coarse = coupling::runComputingRequest(d, {{"kind", "full-wave"}, {"configuration", "open"}, {"cellSize", 4e-3}, {"duration", 0.001}},
                                                nullptr, &pistonPath().materials);
    ASSERT_FALSE(coarse);
    EXPECT_NE(coarse.message().find("three cells"), std::string::npos) << coarse.message();
}

TEST(ComputingFullWave, AProgrammedPistonPathRunsFullWaveInBothMaterialStates)
{
    std::map<std::string, json> runs;
    for (const std::string state : {"open", "short"})
        runs[state] = pistonRun(state);
    for (const auto& [state, run] : runs) {
        ASSERT_TRUE(run.contains("pistons")) << state;
        ASSERT_EQ(run["pistons"].size(), 1u);
        const json& q = run["pistons"][0];
        // The disk of cells against the piston's area: a circle of five cells' radius, staircased.
        EXPECT_LT(std::abs(q["relative"].get<double>()), 0.1) << q.dump();
        EXPECT_NEAR(q["mass"].get<double>(), 0.1, 1e-12);
        // The piston's own ledger closes: the pressure's work is its kinetic and spring energy and its damper's loss.
        const json& ledger = q["ledger"];
        const double scale = std::abs(ledger["work"].get<double>()) + ledger["dissipated"].get<double>() + ledger["kinetic"].get<double>();
        ASSERT_GT(scale, 0.0);
        EXPECT_LT(std::abs(ledger["residual"].get<double>()), 1e-9 * scale) << ledger.dump();
        EXPECT_GT(ledger["dissipated"].get<double>(), 0.0);
        // Cavity B's pressure against the lumped network over the first 10 ms: the same physics, two models.
        const json* b = row(run["comparison"], "node", "B");
        ASSERT_TRUE(b) << run["comparison"].dump();
        std::printf("[full-wave piston] %s: k %.0f N/m (f0 %.1f Hz), disk %zu cells (area %+.1f %%), B early: correlation %.3f, relative RMS %.3f, peak "
                    "ratio %.3f; grid geometry: correlation %.3f, relative RMS %.3f; ledger residual %.1e of %.3e J\n",
                    state.c_str(), q["stiffness"].get<double>(), q["naturalFrequencyHz"].get<double>(), q["cells"].get<size_t>(),
                    100.0 * q["relative"].get<double>(), (*b)["nominalEarly"]["correlation"].get<double>(),
                    (*b)["nominalEarly"]["relativeRms"].get<double>(), (*b)["nominalEarly"]["peakRatio"].get<double>(),
                    (*b)["gridGeometryEarly"]["correlation"].get<double>(), (*b)["gridGeometryEarly"]["relativeRms"].get<double>(),
                    ledger["residual"].get<double>(), scale);
        // With the grid's own disk and volumes the two models are one network (a few per cent is the lumped end
        // corrections against the field's); against the design's, the staircase adds its part.
        EXPECT_GT((*b)["gridGeometryEarly"]["correlation"].get<double>(), 0.99) << b->dump();
        EXPECT_LT((*b)["gridGeometryEarly"]["relativeRms"].get<double>(), 0.05) << b->dump();
        EXPECT_LT((*b)["nominalEarly"]["relativeRms"].get<double>(), 0.15) << b->dump();
        EXPECT_NE(run["record"]["assumptions"].dump().find("pistons"), std::string::npos);
        // The Studio shows the piston's motion beside the cavities' pressures.
        bool pistonView = false;
        for (const auto& v : coupling::computingViews(run))
            if (v.id == "piston-p") {
                pistonView = true;
                ASSERT_EQ(v.curves.size(), 1u);
                EXPECT_EQ(v.curves[0].x.size(), q["times"].size());
                EXPECT_NE(v.note.find("N/m"), std::string::npos) << v.note;
            }
        EXPECT_TRUE(pistonView);
    }
    // The material state is the piston's stiffness: shorting the strips softens it and lowers its frequency.
    const double open = runs["open"]["pistons"][0]["stiffness"].get<double>(), shorted = runs["short"]["pistons"][0]["stiffness"].get<double>();
    EXPECT_LT(shorted, open);
    EXPECT_LT(runs["short"]["pistons"][0]["naturalFrequencyHz"].get<double>(), runs["open"]["pistons"][0]["naturalFrequencyHz"].get<double>());
    // And the field differs: B's pressure is not the same in the two states.
    EXPECT_NE(row(runs["open"]["probes"], "node", "B")->at("fdtd"), row(runs["short"]["probes"], "node", "B")->at("fdtd"));
}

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

TEST(ComputingFullWave, PapnOneIsDrawnWhereTheFullWaveModelLaysItOut)
{
    // PAPN-1's scene (REQ-CHAT-20261130-008): every cavity, neck and piston bore where the full-wave grid
    // has it, each piston's disk at the bore's middle, and every node and coupling naming its object.
    const std::filesystem::path path = std::filesystem::path(RESONANT_SOURCE_DIR) / "examples/computing/papn-1.resonant";
    std::ifstream in(path);
    const json file = json::parse(in);
    std::map<std::string, json> objects;
    for (const json& o : file["scene"]["objects"])
        objects[o["id"].get<std::string>()] = o;
    auto loaded = loadProjectFile(path);
    ASSERT_TRUE(loaded) << loaded.message();
    auto d = computing::designFromJson(loaded.value().project->extensions.at("physical-computing")["designs"].at(0));
    ASSERT_TRUE(d) << d.message();
    auto lay = coupling::layoutHelmholtzNetwork(d.value(), "papn");
    ASSERT_TRUE(lay) << lay.message();
    const auto at = [](const json& o, int i) { return o["transform"]["position"][i].get<double>(); };
    for (const auto& n : d.value().devices[0].network.nodes) {
        ASSERT_TRUE(objects.count(n.physicalRef)) << n.id << " names '" << n.physicalRef << "'";
        const json& o = objects[n.physicalRef];
        const auto* c = lay.value().cavity(n.id);
        ASSERT_NE(c, nullptr) << n.id;
        EXPECT_NEAR(at(o, 0), c->x, 1e-9) << n.id;
        EXPECT_NEAR(at(o, 1), c->y, 1e-9) << n.id;
        EXPECT_NEAR(at(o, 2), 0.5 * (c->zTop + c->zBottom), 1e-9) << n.id;
        EXPECT_NEAR(o["geometry"]["parameters"]["radius"].get<double>(), c->radius, 1e-12) << n.id;
        EXPECT_NEAR(o["geometry"]["parameters"]["height"].get<double>(), c->zTop - c->zBottom, 1e-12) << n.id;
    }
    int pistons = 0;
    for (const auto& t : lay.value().tubes) {
        std::string ref;
        for (const auto& k : d.value().devices[0].network.couplings)
            if (k.id == t.coupling)
                ref = k.physicalRef;
        ASSERT_TRUE(objects.count(ref)) << t.coupling << " names '" << ref << "'";
        const json& o = objects[ref];
        EXPECT_NEAR(at(o, 2), lay.value().zCouplings, 1e-9) << t.coupling;
        EXPECT_NEAR(o["geometry"]["parameters"]["height"].get<double>(), t.gap, 1e-12) << t.coupling;
        EXPECT_NEAR(o["geometry"]["parameters"]["radius"].get<double>(), t.radius, 1e-12) << t.coupling;
        if (t.piston) {
            ++pistons;
            ASSERT_TRUE(objects.count(ref + "-disk")) << t.coupling;
            const json& disk = objects[ref + "-disk"];
            for (int i = 0; i < 3; ++i)
                EXPECT_NEAR(at(disk, i), t.pistonAt(i), 1e-9) << t.coupling;
            // The bore is centred on the disk: the disk lies at the bore's middle.
            for (int i = 0; i < 3; ++i)
                EXPECT_NEAR(at(o, i), t.pistonAt(i), 1e-9) << t.coupling;
        }
    }
    EXPECT_EQ(pistons, 2);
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
