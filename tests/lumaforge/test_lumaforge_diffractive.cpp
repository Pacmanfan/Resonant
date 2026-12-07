// LumaForge's diffractive designer, the feasibility foundation, the Playground and the project
// format version 2 (REQ-CHAT-20261206-023; RES-LUMA-026, -027, -031, -035, -036; RES-OFAB-004,
// -006; RES-WOPT-006, -007): the goals; the recommended structures and their numbers; the
// simulations against scalar theory; the relief and its inspection; each classification of the
// feasibility with the as-made relief simulated; the Playground's wave and geometric benches; the
// migration of version-1 projects and examples; the service operations and their access.
#include "DemoStudio.h"
#include "DiffractiveDesign.h"
#include "DiffractiveOperations.h"
#include "LumaForgeService.h"
#include "LumaPackage.h"
#include "LumaProject.h"
#include "LumaVersion.h"
#include "Playground.h"
#include "fabrication/ProcessFeasibility.h"
#include "optics/GratingOptics.h"

#include <gtest/gtest.h>

#include <unistd.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>

using namespace lumaforge;
using nlohmann::json;
namespace fs = std::filesystem;
namespace fab = resonant::fabrication;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

struct TempDir {
    fs::path path;
    TempDir() : path(fs::temp_directory_path() / ("lumaforge-diffractive-" + std::to_string(::getpid()) + "-" + std::to_string(std::rand())))
    {
        fs::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

json ok(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump().substr(0, 800);
    return reply.value("result", json());
}

std::string errorMessage(const json& reply) { return reply.value("error", json::object()).value("message", std::string()); }

const DemoView* findView(const std::vector<DemoView>& views, const std::string& id)
{
    for (const DemoView& v : views)
        if (v.id == id)
            return &v;
    return nullptr;
}

const DiffractiveOrder* findOrder(const DiffractiveSimulation& s, int mx, int my = 0)
{
    for (const DiffractiveOrder& o : s.orders)
        if (o.mx == mx && o.my == my)
            return &o;
    return nullptr;
}

double sinc2(double x) { return x == 0.0 ? 1.0 : std::pow(std::sin(kPi * x) / (kPi * x), 2.0); }

}  // namespace

TEST(LumaDiffractive, TheGoalsOfThisPhaseAreAvailableAndTheLaterOnesSayWhen)
{
    std::set<std::string> available;
    for (const DiffractiveGoal& g : diffractiveGoals()) {
        EXPECT_FALSE(g.label.empty());
        EXPECT_FALSE(g.explanation.empty());
        if (g.available)
            available.insert(g.id);
        else
            EXPECT_GT(g.phase, 2) << g.id;
    }
    EXPECT_EQ(available, (std::set<std::string>{"grating", "focus", "split", "custom", "vortex", "beam-shape"}));
    DiffractiveDesign d;
    d.goal = "hologram";
    const auto refused = validateDiffractiveDesign(d);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("phase 4"), std::string::npos) << refused.message();
}

// A 10° deflection at 633 nm: the period from the grating equation, a staircase of 8 levels of a
// blazed relief, sinc²(1/8) in the first order; computed within the sampling of scalar theory.
TEST(LumaDiffractive, AGratingIsRecommendedAndSimulatedAgainstScalarTheory)
{
    DiffractiveDesign d;
    d.goal = "grating";
    d.deflection = 10.0 * kPi / 180.0;
    d.levels = 8;
    auto rec = recommendStructure(d);
    ASSERT_TRUE(rec) << rec.message();
    const double period = 633e-9 / std::sin(d.deflection);
    EXPECT_EQ(rec.value().structure.primitive, "multilevel-relief");
    ASSERT_EQ(rec.value().structure.children.size(), 1u);
    EXPECT_NEAR(rec.value().structure.children[0].period, period, 1e-15);
    EXPECT_NEAR(rec.value().expectedEfficiency, sinc2(1.0 / 8.0), 1e-12);
    EXPECT_NE(rec.value().reason.find("95.0 %"), std::string::npos) << rec.value().reason;

    auto sim = simulateDiffractive(d);
    ASSERT_TRUE(sim) << sim.message();
    const DiffractiveSimulation& s = sim.value();
    EXPECT_EQ(s.layout, "periodic");
    EXPECT_NEAR(s.figureReference, sinc2(1.0 / 8.0), 1e-12);
    // The sampled staircase exactly (4 samples a step, 32 a period): (L/N)² sin²(π/L)/sin²(π/N),
    // within the sampling's O((π/N)²) of the continuous sinc²(1/L).
    EXPECT_NEAR(s.figure, std::pow(8.0 / 32.0 * std::sin(kPi / 8.0) / std::sin(kPi / 32.0), 2.0), 1e-9);
    EXPECT_NEAR(s.figure, s.figureReference, 4e-3);
    const DiffractiveOrder* first = findOrder(s, 1);
    ASSERT_NE(first, nullptr);
    EXPECT_NEAR(first->angleX, d.deflection, 1e-9);
    // The staircase's other orders: m = −7 carries sinc²(7/8), the rest nothing (to the sampling).
    EXPECT_NEAR(findOrder(s, 0)->efficiency, 0.0, 1e-12);
    EXPECT_NEAR(findOrder(s, -1)->efficiency, 0.0, 1e-12);
    for (const char* id : {"phase", "relief", "orders", "far-field"})
        EXPECT_NE(findView(s.views, id), nullptr) << id;
    EXPECT_FALSE(s.statements.empty());
    EXPECT_FALSE(s.limitations.empty());

    // Continuous: all the light in the first order (to the sampling).
    d.levels = 0;
    auto continuous = simulateDiffractive(d);
    ASSERT_TRUE(continuous) << continuous.message();
    EXPECT_NEAR(continuous.value().figureReference, 1.0, 1e-12);
    EXPECT_NEAR(continuous.value().figure, 1.0, 3e-3);

    // The preview computes the same physics on a coarser grid.
    d.levels = 4;
    auto preview = simulateDiffractive(d, true);
    ASSERT_TRUE(preview);
    EXPECT_TRUE(preview.value().preview);
    EXPECT_LT(preview.value().nx, 256u);
    EXPECT_NEAR(preview.value().figure, sinc2(0.25), 2e-2);
}

// Two equal beams 5° apart (π binary grating, 8/π² together) and three (2 atan(π/2), equal).
TEST(LumaDiffractive, ABeamSplitsIntoEqualBeams)
{
    DiffractiveDesign d;
    d.goal = "split";
    d.beams = 2;
    d.separation = 5.0 * kPi / 180.0;
    auto two = simulateDiffractive(d);
    ASSERT_TRUE(two) << two.message();
    EXPECT_NEAR(two.value().figureReference, 8.0 / (kPi * kPi), 1e-12);
    EXPECT_NEAR(two.value().figure, 8.0 / (kPi * kPi), 4e-3);
    EXPECT_NEAR(two.value().uniformity, 1.0, 1e-9);
    EXPECT_NEAR(findOrder(two.value(), 1)->angleX - findOrder(two.value(), -1)->angleX, d.separation, 1e-9);
    EXPECT_NEAR(findOrder(two.value(), 0)->efficiency, 0.0, 1e-12);

    d.beams = 3;
    auto three = simulateDiffractive(d);
    ASSERT_TRUE(three) << three.message();
    EXPECT_NEAR(three.value().uniformity, 1.0, 1e-2);
    EXPECT_NEAR(three.value().figure, three.value().figureReference, 6e-3);
    EXPECT_NEAR(findOrder(three.value(), 1)->angleX, d.separation, 1e-9);
}

// A flat lens: the zone plate's focus found at its focal length, its light against scalar theory.
TEST(LumaDiffractive, AZonePlateFocusesWhereItWasDesigned)
{
    DiffractiveDesign d;
    d.goal = "focus";
    d.focalLength = 0.05;
    d.aperture = 1e-3;
    d.levels = 4;
    auto sim = simulateDiffractive(d);
    ASSERT_TRUE(sim) << sim.message();
    const DiffractiveSimulation& s = sim.value();
    EXPECT_EQ(s.layout, "aperture");
    EXPECT_NEAR(s.focalLength, 0.05, 0.05 * 0.02);
    EXPECT_NEAR(s.spotRadius, s.airyRadius, 0.25 * s.airyRadius);
    ASSERT_GE(s.figureReference, 0.0);
    EXPECT_NEAR(s.figure, s.figureReference, 0.08);
    std::printf("zone plate: figure %.4f, scalar theory %.4f, focus %.5f m, spot %.3g m (Airy %.3g m)\n", s.figure, s.figureReference,
                s.focalLength, s.spotRadius, s.airyRadius);
    // A plate of two zones has no closed-form reference (the orders overlap at its focus).
    DiffractiveDesign few = d;
    few.aperture = 0.5e-3;
    auto small = simulateDiffractive(few, true);
    ASSERT_TRUE(small) << small.message();
    EXPECT_LT(small.value().figureReference, 0.0);
    for (const char* id : {"phase", "relief", "axial", "focal-plane"})
        EXPECT_NE(findView(s.views, id), nullptr) << id;
    d.incidence = 0.1;
    EXPECT_FALSE(simulateDiffractive(d));  // the focus is computed at normal incidence
}

// A structure of the user's own: a radial grating over the aperture, its far field computed.
TEST(LumaDiffractive, AStructureOfTheUsersOwnIsSimulatedOverTheAperture)
{
    DiffractiveDesign d;
    d.goal = "custom";
    d.customStructure = true;
    d.aperture = 0.4e-3;
    d.structure.primitive = "radial-grating";
    d.structure.spokes = 60;
    d.structure.region = "disc";
    d.structure.regionWidth = 0.4e-3;
    auto sim = simulateDiffractive(d);
    ASSERT_TRUE(sim) << sim.message();
    EXPECT_EQ(sim.value().layout, "aperture");
    EXPECT_GT(sim.value().figure, 0.3);
    EXPECT_NE(findView(sim.value().views, "far-field"), nullptr);
    auto json1 = diffractiveDesignFromJson(d.toJson());
    ASSERT_TRUE(json1) << json1.message();
    EXPECT_EQ(json1.value().toJson(), d.toJson());
}

// The relief of the 8-level grating: 8 levels, steps an eighth of the period, 7/8 of the 2π depth.
TEST(LumaDiffractive, TheReliefCarriesTheLevelsAndTheirFeatures)
{
    DiffractiveDesign d;
    d.goal = "grating";
    d.deflection = 10.0 * kPi / 180.0;
    d.levels = 8;
    auto relief = diffractiveRelief(d);
    ASSERT_TRUE(relief) << relief.message();
    EXPECT_EQ(relief.value().levels.size(), 8u);
    const fab::ReliefInspection in = fab::inspectRelief(relief.value());
    const double period = 633e-9 / std::sin(d.deflection);
    const double n = diffractiveMaterialIndex(d, 633e-9);
    const double full = optics::depthForPhase(2.0 * kPi, 633e-9, optics::GratingMode::Transmission, n, 1.0);
    EXPECT_NEAR(in.depth, full * 7.0 / 8.0, 1e-10);
    EXPECT_NEAR(in.smallestFeature, period / 8.0, 1e-12);
    EXPECT_TRUE(in.stepped);
}

// Feasibility: 9 µm lines by photolithography are feasible with nothing lost; by a fiber laser
// (30 µm nominal) not supported, the as-made relief losing the grating, alternatives offered.
TEST(LumaDiffractive, TheFeasibilitySimulatesTheReliefAsTheProcessWouldMakeIt)
{
    DiffractiveDesign d;
    d.goal = "grating";
    d.deflection = 2.0 * kPi / 180.0;
    d.levels = 2;
    const auto& library = fab::genericProcessProfiles();
    auto litho = assessFabrication(d, *fab::findProcessProfile(library, "photolithography"), library);
    ASSERT_TRUE(litho) << litho.message();
    EXPECT_EQ(litho.value().assessment.classification, "feasible") << litho.value().assessment.summary;
    EXPECT_NEAR(litho.value().ideal, sinc2(0.5), 3e-3);
    EXPECT_NEAR(litho.value().made, litho.value().ideal, 1e-12);
    EXPECT_TRUE(litho.value().changes.empty());
    EXPECT_NEAR(litho.value().inspection.width, d.aperture, 1e-15);

    auto laser = assessFabrication(d, *fab::findProcessProfile(library, "fiber-laser"), library);
    ASSERT_TRUE(laser) << laser.message();
    const FabricationAssessment& a = laser.value();
    EXPECT_EQ(a.assessment.classification, "not-supported");
    EXPECT_FALSE(a.changes.empty());
    EXPECT_LT(a.made, 0.1 * a.ideal);
    EXPECT_NEAR(a.assessment.opticalLoss, 1.0 - a.made / a.ideal, 1e-12);
    for (const char* id : {"photolithography", "two-photon"})
        EXPECT_NE(std::find(a.assessment.alternatives.begin(), a.assessment.alternatives.end(), id), a.assessment.alternatives.end())
            << id;
    EXPECT_GT(a.assessment.designResolution, 0.0);
    EXPECT_NEAR(a.assessment.processResolution, 30e-6, 1e-15);
    EXPECT_EQ(a.assessment.demonstratedResolution, 0.0);
    const json j = a.toJson();
    EXPECT_TRUE(j.contains("inspection"));
    EXPECT_EQ(j["figure"]["asMade"], a.made);

    // A continuous blaze by greyscale lithography: the spot rounds the flyback; the loss is
    // simulated and decides between feasible and feasible with reduced performance.
    d.levels = 0;
    auto grey = assessFabrication(d, *fab::findProcessProfile(library, "greyscale-lithography"), library);
    ASSERT_TRUE(grey) << grey.message();
    EXPECT_LT(grey.value().made, grey.value().ideal);
    const double loss = 1.0 - grey.value().made / grey.value().ideal;
    EXPECT_EQ(grey.value().assessment.classification, loss > 0.05 ? "feasible-reduced" : "feasible")
        << loss << " " << grey.value().assessment.toJson().dump();
}

// A vortex (REQ-CHAT-20261206-024): the spiral phase plate the goal calls for, its light in the
// lens's focal plane - the charge read off the computed phase, the dark core, the ring against
// the Hankel transform - and its relief assessed as a process would make it.
TEST(LumaDiffractive, AVortexPlateMakesALightThatWindsAroundItsAxis)
{
    DiffractiveDesign d;
    d.goal = "vortex";
    d.charge = 3;
    d.levels = 0;
    d.beam = "gaussian";
    d.beamWaist = 0.4e-3;
    d.aperture = 3.2e-3;
    d.focalLength = 0.1;
    auto rec = recommendStructure(d);
    ASSERT_TRUE(rec) << rec.message();
    EXPECT_EQ(rec.value().structure.primitive, "radial-grating");
    EXPECT_EQ(rec.value().structure.spokes, 3);
    EXPECT_EQ(rec.value().structure.profile, "blazed");
    EXPECT_NEAR(rec.value().structure.phaseDepth, 2.0 * kPi, 1e-12);
    EXPECT_NE(rec.value().reason.find("3 times"), std::string::npos) << rec.value().reason;
    auto sim = simulateDiffractive(d);
    ASSERT_TRUE(sim) << sim.message();
    const DiffractiveSimulation& s = sim.value();
    EXPECT_EQ(s.layout, "vortex");
    EXPECT_EQ(s.metrics.value("measuredCharge", 0), 3);
    EXPECT_NEAR(s.metrics.value("winding", 0.0), 3.0, 0.05);
    EXPECT_LT(s.metrics.value("coreRatio", 1.0), 0.01);
    ASSERT_TRUE(s.metrics["ringRadiusError"].is_number()) << s.metrics.dump();
    EXPECT_LT(s.metrics["ringRadiusError"].get<double>(), 0.03);
    EXPECT_GT(s.figure, 0.97);  // a continuous plate: (nearly) all the light in charge 3
    EXPECT_NEAR(s.figureReference, 1.0, 1e-12);
    EXPECT_FALSE(s.results.empty());
    for (const char* id : {"phase", "relief", "focal-plane", "focal-phase", "radial-profile", "winding", "azimuthal-spectrum"})
        EXPECT_NE(findView(s.views, id), nullptr) << id;
    // The other way round, as a staircase.
    d.charge = -2;
    d.levels = 8;
    auto other = simulateDiffractive(d, true);
    ASSERT_TRUE(other) << other.message();
    EXPECT_EQ(other.value().metrics.value("measuredCharge", 0), -2);
    EXPECT_NEAR(other.value().figureReference, sinc2(1.0 / 8.0), 1e-12);
    // The relief against a process: the ideal and the as-made purity by the same calculation.
    const auto& library = fab::genericProcessProfiles();
    auto laser = assessFabrication(d, *fab::findProcessProfile(library, "fiber-laser"), library, true);
    ASSERT_TRUE(laser) << laser.message();
    EXPECT_GT(laser.value().ideal, 0.9);
    EXPECT_LT(laser.value().made, laser.value().ideal);
    // Refusals: no charge, too many turns.
    d.charge = 0;
    EXPECT_FALSE(validateDiffractiveDesign(d));
    d.charge = 21;
    EXPECT_FALSE(validateDiffractiveDesign(d));
}

// A beam shaper (REQ-CHAT-20261206-024): the phase is computed when the design is calculated,
// judged by an independent propagation, kept with its problem's fingerprint, the same each time,
// and used by the relief and the feasibility without designing again.
TEST(LumaDiffractive, ABeamShaperIsDesignedValidatedAndKept)
{
    DiffractiveDesign d;
    d.goal = "beam-shape";
    d.beam = "gaussian";
    d.beamWaist = 0.5e-3;
    d.aperture = 3e-3;
    d.focalLength = 0.2;
    d.samples = 64;
    d.levels = 0;
    d.shape.kind = "ring";
    d.shape.radius = 0.6e-3;
    d.shape.thickness = 0.12e-3;
    ASSERT_TRUE(validateDiffractiveDesign(d));  // the structure is not used before it is designed
    EXPECT_FALSE(beamShapeDesigned(d));
    auto rec = recommendStructure(d);
    ASSERT_TRUE(rec) << rec.message();
    EXPECT_TRUE(rec.value().pending);
    auto sim = simulateDiffractive(d);
    ASSERT_TRUE(sim) << sim.message();
    const DiffractiveSimulation& s = sim.value();
    EXPECT_EQ(s.layout, "inverse-design");
    EXPECT_GT(s.figure, 0.6);
    EXPECT_GT(s.metrics.value("correlation", 0.0), 0.95);
    EXPECT_GT(s.metrics.value("improvement", 0.0), 2.0);
    EXPECT_LT(s.metrics["energy"].value("unaccountedShare", 1.0), 1e-6);
    for (const char* id : {"input", "phase", "relief", "target", "output", "error", "convergence", "energy"})
        EXPECT_NE(findView(s.views, id), nullptr) << id;
    ASSERT_TRUE(s.designed.has_value());
    const DiffractiveDesign& kept = *s.designed;
    EXPECT_TRUE(beamShapeDesigned(kept));
    EXPECT_EQ(kept.designKey, beamShapeKey(kept));
    EXPECT_EQ(kept.structure.primitive, "phase-map");
    EXPECT_EQ(kept.structure.mapNx, 64u);
    for (double v : kept.structure.phaseMap) {
        EXPECT_GE(v, 0.0);
        EXPECT_LT(v, 2.0 * kPi);
    }
    // The same problem gives the same phase; a recommendation of the kept design keeps it.
    auto again = simulateDiffractive(d);
    ASSERT_TRUE(again);
    EXPECT_EQ(again.value().designed->structure.phaseMap, kept.structure.phaseMap);
    auto same = withRecommendedStructure(kept);
    ASSERT_TRUE(same);
    EXPECT_EQ(same.value().structure.phaseMap, kept.structure.phaseMap);
    // The fingerprint survives a round trip; another shape makes the kept phase stale.
    auto round = diffractiveDesignFromJson(kept.toJson());
    ASSERT_TRUE(round) << round.message();
    EXPECT_TRUE(beamShapeDesigned(round.value()));
    EXPECT_EQ(round.value().shape.radius, d.shape.radius);
    DiffractiveDesign changed = kept;
    changed.shape.kind = "top-hat";
    EXPECT_FALSE(beamShapeDesigned(changed));
    // The relief is the kept phase, each cell a flat pixel of 7 × 7 samples; the feasibility
    // simulates the ideal relief to the efficiency the design reported.
    auto relief = diffractiveRelief(kept);
    ASSERT_TRUE(relief) << relief.message();
    EXPECT_EQ(relief.value().nx, 64u * 7u);
    const auto& library = fab::genericProcessProfiles();
    auto litho = assessFabrication(kept, *fab::findProcessProfile(library, "greyscale-lithography"), library);
    ASSERT_TRUE(litho) << litho.message();
    EXPECT_NEAR(litho.value().ideal, s.figure, 0.03);
    EXPECT_LE(litho.value().made, litho.value().ideal + 0.01);
    // On 4 levels the phase takes only those, and the cost is stated.
    d.levels = 4;
    auto four = simulateDiffractive(d, true);
    ASSERT_TRUE(four) << four.message();
    EXPECT_FALSE(four.value().designed.has_value());  // a preview's phase is never kept
    bool stated = false;
    for (const std::string& r : four.value().results)
        stated = stated || r.find("On 4 levels") != std::string::npos;
    EXPECT_TRUE(stated);
    // Refusals: a shape beyond the output window, an unknown algorithm, odd cells.
    DiffractiveDesign bad = d;
    bad.shape.radius = 5e-3;
    EXPECT_FALSE(validateDiffractiveDesign(bad));
    bad = d;
    bad.algorithm = "annealing";
    EXPECT_FALSE(validateDiffractiveDesign(bad));
    bad = d;
    bad.samples = 63;
    EXPECT_FALSE(validateDiffractiveDesign(bad));
}

// Version 2: the new sections; a version-1 document migrates to a freeform design unchanged; a
// diffractive project round-trips; every shipped example opens.
TEST(LumaDiffractive, ProjectsOfVersionOneMigrateAndDiffractiveOnesRoundTrip)
{
    EXPECT_EQ(kProjectSchemaVersion, 2);
    LumaProject p = LumaProject::create("Grating");
    json document = toDocument(p);
    EXPECT_EQ(document["schemaVersion"], 2);
    EXPECT_EQ(document["kind"], "freeform");
    EXPECT_TRUE(document["experiments"].is_array());
    EXPECT_TRUE(document["calibrations"].is_array());

    json v1 = document;
    v1["schemaVersion"] = 1;
    for (const char* key : {"kind", "diffractive", "experiments", "calibrations"})
        v1.erase(key);
    auto migrated = loadLumaDocument(v1, p.blobs, lumaMigrationSteps(), kProjectSchemaVersion);
    ASSERT_TRUE(migrated) << migrated.message();
    EXPECT_EQ(migrated.value().project.kind, "freeform");
    EXPECT_EQ(toDocument(migrated.value().project), document);
    EXPECT_FALSE(migrated.value().notes.empty());

    p.kind = "diffractive";
    DiffractiveDesign d;
    d.goal = "split";
    d.beams = 3;
    auto designed = withRecommendedStructure(d);
    ASSERT_TRUE(designed);
    p.diffractive = designed.value().toJson();
    TempDir tmp;
    ASSERT_TRUE(saveLumaPackage(p, tmp.path / "grating.lumaforge"));
    auto loaded = loadLumaProject(tmp.path / "grating.lumaforge");
    ASSERT_TRUE(loaded) << loaded.message();
    EXPECT_EQ(loaded.value().project.kind, "diffractive");
    EXPECT_EQ(loaded.value().project.diffractive, p.diffractive);
    EXPECT_EQ(toDocument(loaded.value().project), toDocument(p));
    // A revision keeps the diffractive design.
    EXPECT_EQ(p.designSnapshot()["diffractive"], p.diffractive);

    json bad = toDocument(p);
    bad["diffractive"]["goal"] = "teleport";
    EXPECT_FALSE(loadLumaDocument(bad, p.blobs, lumaMigrationSteps(), kProjectSchemaVersion));
    bad = toDocument(p);
    bad["kind"] = "sculpture";
    EXPECT_FALSE(loadLumaDocument(bad, p.blobs, lumaMigrationSteps(), kProjectSchemaVersion));

    int examples = 0;
    for (const auto& entry : fs::directory_iterator(fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge")) {
        if (!fs::exists(entry.path() / "lumaforge.json"))
            continue;
        std::ifstream in(entry.path() / "lumaforge.json");
        const json stored = json::parse(in);
        EXPECT_EQ(stored.value("schemaVersion", 0), 1) << entry.path();
        auto example = loadLumaProject(entry.path());
        ASSERT_TRUE(example) << entry.path() << ": " << example.message();
        EXPECT_EQ(example.value().project.kind, "freeform");
        // A freeform design's snapshot is version 1's: its revisions and fingerprints are unchanged.
        EXPECT_FALSE(example.value().project.designSnapshot().contains("kind"));
        EXPECT_EQ(example.value().project.designSnapshot()["target"], toJson(targetFromJson(stored["target"]).value())) << entry.path();
        ++examples;
    }
    EXPECT_GE(examples, 3);
}

// The Playground: the splitter preset's centre beam vanishes; a change of wavelength moves the
// first orders by the grating equation; geometric rays land where the grating equation says;
// hybrid optics and partially coherent light say when they arrive.
TEST(LumaPlayground, ControlsRecomputeThroughTheEngine)
{
    const PlaygroundPreset* splitter = nullptr;
    for (const PlaygroundPreset& p : playgroundPresets())
        if (p.id == "splitter")
            splitter = &p;
    ASSERT_NE(splitter, nullptr);
    EXPECT_GE(playgroundPresets().size(), 5u);
    PlaygroundSettings s = splitter->settings;
    auto r = computePlayground(s, true);
    ASSERT_TRUE(r) << r.message();
    EXPECT_TRUE(r.value().preview);
    for (const char* id : {"incident", "screen", "phase", "orders", "far-field"})
        EXPECT_NE(findView(r.value().views, id), nullptr) << id;
    double zero = -1.0, first = -1.0;
    for (const json& o : r.value().values["orders"]) {
        if (o["mx"] == 0)
            zero = o["efficiency"].get<double>();
        if (o["mx"] == 1)
            first = o["angleX"].get<double>();
    }
    EXPECT_NEAR(zero, 0.0, 1e-9);
    EXPECT_NEAR(first, std::asin(633e-9 / s.period), 1e-9);

    s.wavelength = 450e-9;
    auto blue = computePlayground(s);
    ASSERT_TRUE(blue) << blue.message();
    EXPECT_FALSE(blue.value().preview);
    for (const json& o : blue.value().values["orders"]) {
        if (o["mx"] == 1) {
            EXPECT_NEAR(o["angleX"].get<double>(), std::asin(450e-9 / s.period), 1e-9);
        }
        // Away from its design wavelength the π relief no longer cancels the centre beam.
        if (o["mx"] == 0) {
            EXPECT_GT(o["efficiency"].get<double>(), 0.05);
        }
    }
    EXPECT_NE(blue.value().values["phaseScale"].get<double>(), 1.0);

    s.optics = "geometric";
    auto rays = computePlayground(s);
    ASSERT_TRUE(rays) << rays.message();
    EXPECT_NEAR(rays.value().values["firstOrderAngle"].get<double>(), std::asin(450e-9 / s.period), 1e-12);
    EXPECT_NE(rays.value().statements.front().find("no"), std::string::npos);

    s.optics = "hybrid";
    auto hybrid = computePlayground(s);
    ASSERT_FALSE(hybrid);
    EXPECT_NE(hybrid.message().find("phase 5"), std::string::npos);
    EXPECT_FALSE(playgroundSettingsFromJson({{"coherence", "partial"}}));
    EXPECT_FALSE(playgroundSettingsFromJson({{"element", "prism"}}));
}

TEST(LumaDiffractiveService, TheOperationsWorkOnTheOpenDiffractiveProject)
{
    LumaForgeService service;
    const json described = ok(service.call("service.describe"));
    std::set<std::string> names;
    for (const json& o : described["operations"])
        names.insert(o.value("name", std::string()));
    for (const OperationInfo& o : diffractiveOperations())
        EXPECT_TRUE(names.count(o.name)) << o.name;
    EXPECT_TRUE(names.count("diffractive.get"));
    EXPECT_TRUE(names.count("diffractive.set"));
    EXPECT_EQ(operationAccess("diffractive.simulate"), "execute");
    EXPECT_EQ(operationAccess("fabrication.feasibility"), "execute");
    EXPECT_EQ(operationAccess("playground.compute"), "execute");
    EXPECT_EQ(operationAccess("diffractive.set"), "modify");
    EXPECT_EQ(operationAccess("diffractive.recommend"), "read");
    EXPECT_EQ(requiredAccess("diffractive.relief", {{"directory", "out"}}), "files");

    EXPECT_NE(errorMessage(service.call("project.new", {{"kind", "hologram"}})).find("phase 4"), std::string::npos);
    ok(service.call("project.new", {{"name", "Splitter"}, {"kind", "diffractive"}}));
    json got = ok(service.call("diffractive.get"));
    EXPECT_EQ(got["kind"], "diffractive");
    json design = got["design"];
    design["goal"] = "split";
    design["target"]["beams"] = 2;
    ok(service.call("diffractive.set", {{"design", design}}));
    const json rec = ok(service.call("diffractive.recommend"));
    EXPECT_EQ(rec["structure"]["primitive"], "linear-grating");
    ok(service.call("diffractive.set", {{"design", rec["design"]}}));
    const json sim = ok(service.call("diffractive.simulate", {{"preview", true}}));
    EXPECT_EQ(sim["goal"], "split");
    EXPECT_NEAR(sim["figure"]["reference"].get<double>(), 8.0 / (kPi * kPi), 1e-12);
    EXPECT_FALSE(sim["views"].empty());
    EXPECT_FALSE(sim["views"][0].contains("values"));

    const json processes = ok(service.call("fabrication.processes"));
    EXPECT_EQ(processes["processes"].size(), 8u);
    const json feasibility = ok(service.call("fabrication.feasibility", {{"process", "photolithography"}, {"preview", true}}));
    EXPECT_TRUE(feasibility["assessment"].contains("classification"));
    EXPECT_NE(errorMessage(service.call("fabrication.feasibility", {{"process", "no-such"}})).find("fabrication.processes"),
              std::string::npos);

    TempDir tmp;
    const json relief = ok(service.call("diffractive.relief", {{"directory", (tmp.path / "relief").string()},
                                                              {"formats", {"png", "csv", "masks", "stl-binary"}}}));
    for (const json& f : relief["files"])
        EXPECT_TRUE(fs::exists(f.get<std::string>())) << f;
    EXPECT_TRUE(fs::exists(tmp.path / "relief" / "split-relief.png"));
    EXPECT_TRUE(fs::exists(tmp.path / "relief" / "split-relief-level-1.png"));
    EXPECT_TRUE(fs::exists(tmp.path / "relief" / "split-relief.stl"));
    EXPECT_NE(errorMessage(service.call("diffractive.relief", {{"directory", tmp.path.string()}, {"formats", {"gif"}}})).find("unknown"),
              std::string::npos);

    // Saved, the project keeps its design.
    ok(service.call("project.save", {{"path", (tmp.path / "splitter.lumaforge").string()}}));
    auto loaded = loadLumaProject(tmp.path / "splitter.lumaforge");
    ASSERT_TRUE(loaded) << loaded.message();
    EXPECT_EQ(loaded.value().project.kind, "diffractive");
    EXPECT_EQ(loaded.value().project.diffractive["goal"], "split");

    const json presets = ok(service.call("playground.presets"));
    ASSERT_FALSE(presets["presets"].empty());
    const json bench = ok(service.call("playground.compute", {{"settings", presets["presets"][0]["settings"]}, {"preview", true}}));
    EXPECT_FALSE(bench["views"].empty());
    EXPECT_EQ(ok(service.call("diffractive.goals"))["goals"].size(), diffractiveGoals().size());
    EXPECT_EQ(ok(service.call("diffractive.structures"))["primitives"].size(), 14u);

    // The beam shaper through the service: the algorithms, then a design kept in the project.
    const json algorithms = ok(service.call("diffractive.algorithms"));
    EXPECT_EQ(algorithms["algorithms"].size(), 3u);
    EXPECT_EQ(algorithms["shapes"].size(), 5u);
    EXPECT_EQ(operationAccess("diffractive.design"), "modify");
    EXPECT_NE(errorMessage(service.call("diffractive.design")).find("beam-shape"), std::string::npos);
    json shaper = ok(service.call("diffractive.get"))["design"];
    shaper["goal"] = "beam-shape";
    shaper["source"]["beam"] = "gaussian";
    shaper["source"]["beamWaist"] = 0.5e-3;
    shaper["conditions"]["aperture"] = 3e-3;
    shaper["target"]["focalLength"] = 0.2;
    shaper["target"]["samples"] = 64;
    shaper["target"]["shape"] = {{"kind", "top-hat"}, {"radius", 0.5e-3}};
    shaper["levels"] = 0;
    ok(service.call("diffractive.set", {{"design", shaper}}));
    const json designed = ok(service.call("diffractive.design"));
    EXPECT_GT(designed["metrics"].value("efficiency", 0.0), 0.6);
    EXPECT_FALSE(designed["history"].empty());
    const json stored = ok(service.call("diffractive.get"))["design"];
    EXPECT_EQ(stored["designKey"], designed["designKey"]);
    EXPECT_EQ(stored["structure"]["primitive"], "phase-map");
    const json shaped = ok(service.call("diffractive.simulate", {{"preview", true}}));
    EXPECT_EQ(shaped["layout"], "inverse-design");
    EXPECT_TRUE(shaped["metrics"].contains("energy"));
}

// Demonstrations A to C state their feasibility against the process profiles.
TEST(LumaDiffractive, TheDemonstrationsStateTheirFeasibility)
{
    auto demos = loadDemoCatalogue((fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge-demos").string());
    ASSERT_TRUE(demos) << demos.message();
    for (const char* id : {"rainbow-signature", "light-splitter", "flat-lens"}) {
        const DemoInfo* demo = findDemo(demos.value(), id);
        ASSERT_NE(demo, nullptr) << id;
        auto run = runDemo(*demo);
        ASSERT_TRUE(run) << id << ": " << run.message();
        SCOPED_TRACE(run.value().feasibility);
        EXPECT_NE(run.value().feasibility.find("Design resolution"), std::string::npos) << run.value().feasibility;
        EXPECT_NE(run.value().feasibility.find("photolithography"), std::string::npos) << run.value().feasibility;
        ASSERT_TRUE(run.value().fabrication.is_array()) << id;
        EXPECT_EQ(run.value().fabrication.size(), fab::genericProcessProfiles().size()) << id;
    }
}
