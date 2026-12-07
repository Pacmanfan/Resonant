// LumaForge's Demo Studio and its wave optics operations (REQ-CHAT-20261206-022, RES-LUMA-034,
// RES-LUMA-037, RES-WOPT-004..009): the nine demonstrations' catalogue, demonstrations A, B and
// C computed by the shared engine's wave optics with their acceptance criteria met, the refusals,
// the written run, and the service operations wave.*, diffractive.* and demos.*. Each
// demonstration's run is also told through its presentation (REQ-CHAT-20261207-003, RES-LUMA-040).
#include "DemoPresentation.h"
#include "DemoStudio.h"
#include "LumaForgeService.h"
#include "WaveOperations.h"
#include "fabrication/ProcessFeasibility.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <regex>

using namespace lumaforge;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

double sinc2Of(double x) { return std::pow(std::sin(kPi * x) / (kPi * x), 2.0); }

fs::path demosRoot()
{
    return fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge-demos";
}

const std::vector<DemoInfo>& catalogue()
{
    static const std::vector<DemoInfo> demos = [] {
        auto loaded = loadDemoCatalogue(demosRoot().string());
        EXPECT_TRUE(loaded) << loaded.message();
        return loaded ? loaded.take() : std::vector<DemoInfo>{};
    }();
    return demos;
}

DemoRun runOrFail(const std::string& id, const json& parameters = json::object())
{
    const DemoInfo* d = findDemo(catalogue(), id);
    EXPECT_NE(d, nullptr) << id;
    if (!d)
        return {};
    auto run = runDemo(*d, parameters);
    EXPECT_TRUE(run) << run.message();
    return run ? run.take() : DemoRun{};
}

void expectPassed(const DemoRun& run)
{
    EXPECT_TRUE(run.passed) << run.toJson().dump(1).substr(0, 3000);
    EXPECT_FALSE(run.criteria.empty());
    for (const DemoCriterion& c : run.criteria)
        EXPECT_TRUE(c.result.passed) << c.criterion.id << ": " << c.result.message;
}

// REQ-CHAT-20261207-003, RES-LUMA-040: the demonstration's presentation can be told from this run:
// every placeholder filled, every view it shows computed, no number written with an exponent. With
// the settings the video is recorded with (`recorded`), no number has a zero right after the
// decimal point either: a synthesized voice was heard to drop it ("0.07" spoken as "0.7"), so such
// a value is written as a percentage instead.
void expectPresented(const DemoRun& run, bool recorded = false)
{
    const DemoInfo* d = findDemo(catalogue(), run.id);
    ASSERT_NE(d, nullptr) << run.id;
    const auto presentation = loadDemoPresentation(*d);
    ASSERT_TRUE(presentation) << presentation.message();
    const auto lines = narrateAll(presentation.value(), run);
    ASSERT_TRUE(lines) << run.id << ": " << lines.message();
    static const std::regex exponent("[0-9]e[-+][0-9]"), unfilled("[{}]"), zeroAfterThePoint("[0-9]\\.0[0-9]");
    for (const std::string& line : lines.value()) {
        EXPECT_FALSE(std::regex_search(line, exponent)) << run.id << ": " << line;
        if (recorded) {
            EXPECT_FALSE(std::regex_search(line, zeroAfterThePoint)) << run.id << ": " << line;
        }
        EXPECT_FALSE(std::regex_search(line, unfilled)) << run.id << ": " << line;
    }
}

const DemoView* view(const DemoRun& run, const std::string& id)
{
    for (const DemoView& v : run.views)
        if (v.id == id)
            return &v;
    return nullptr;
}

struct TempDir {
    fs::path path;
    TempDir() : path(fs::temp_directory_path() / ("lumaforge-demos-" + std::to_string(::getpid()) + "-" + std::to_string(std::rand())))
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

}  // namespace

TEST(LumaDemoStudio, TheCatalogueListsTheNineDemonstrationsInOrder)
{
    const auto& demos = catalogue();
    ASSERT_EQ(demos.size(), 9u);
    const std::string letters = "ABCDEFGHI";
    for (std::size_t k = 0; k < demos.size(); ++k) {
        const DemoInfo& d = demos[k];
        EXPECT_EQ(d.letter, std::string(1, letters[k])) << d.id;
        EXPECT_FALSE(d.title.empty());
        EXPECT_FALSE(d.objective.empty());
        EXPECT_FALSE(d.explanation.empty());
        EXPECT_FALSE(d.request.empty());
        // All nine run: A, B and C (phase 1), F and H (phase 3), D and E (phase 4), G and I (phase 5).
        EXPECT_TRUE(d.available) << d.id;
        if (d.available) {
            EXPECT_EQ(d.phase, k < 3 ? 1 : (k < 5 ? 4 : (d.letter == "G" || d.letter == "I" ? 5 : 3))) << d.id;
            EXPECT_FALSE(d.parameters.empty()) << d.id;
            EXPECT_GE(d.criteria.size(), 2u) << d.id;
            EXPECT_FALSE(d.limitations.empty()) << d.id;
            for (const auto& c : d.criteria)
                EXPECT_TRUE(c.validate()) << d.id << " " << c.id;
        } else {
            EXPECT_GT(d.phase, 1) << d.id;
        }
    }
    EXPECT_EQ(findDemo(demos, "flat-lens"), &demos[2]);
    EXPECT_EQ(findDemo(demos, "C"), &demos[2]);
    EXPECT_EQ(findDemo(demos, "no-such-demo"), nullptr);
}

TEST(LumaDemoStudio, RainbowSignatureSendsEachColourWhereTheGratingEquationSays)
{
    const DemoRun run = runOrFail("rainbow-signature");
    expectPassed(run);
    expectPresented(run, true);  // the settings its video is recorded with
    EXPECT_GT(run.values.value("ordersChecked", 0.0), 100.0);
    const DemoView* map = view(run, "orders");
    ASSERT_NE(map, nullptr);
    EXPECT_EQ(map->ny, 31u);  // 400..700 nm
    // The first diffracted order at 450 nm and at 650 nm, found in the map: sin θ = sin θi + λ/d.
    const double period = 1.6e-6, incidence = 30.0 * kPi / 180.0;
    for (const double nm : {450.0, 650.0}) {
        const std::size_t row = static_cast<std::size_t>(std::lround((nm - map->y0) / map->dy));
        const double expected = std::sin(incidence) + nm * 1e-9 / period;
        const std::size_t column = static_cast<std::size_t>(std::lround((expected - map->x0) / map->dx));
        double best = 0.0;
        std::size_t at = 0;
        for (std::size_t i = column > 6 ? column - 6 : 0; i <= std::min(map->nx - 1, column + 6); ++i)
            if (map->values[row * map->nx + i] > best) {
                best = map->values[row * map->nx + i];
                at = i;
            }
        EXPECT_GT(best, 0.1) << nm;
        EXPECT_NEAR(map->x0 + static_cast<double>(at) * map->dx, expected, 1.5 * map->dx) << nm;
    }
    const DemoView* colour = view(run, "colour");
    ASSERT_NE(colour, nullptr);
    EXPECT_EQ(colour->rgb.size(), colour->nx);
    EXPECT_FALSE(run.limitations.empty());
    EXPECT_NE(run.manufacturing.find("Simulated only"), std::string::npos);
}

TEST(LumaDemoStudio, LightSplitterMakesTwoThreeAndFourEqualBeams)
{
    for (const auto& [pattern, beams, efficiency] :
         {std::tuple<std::string, double, double>{"two", 2.0, 8.0 / (kPi * kPi)},
          std::tuple<std::string, double, double>{"three", 3.0, 3.0 / (1.0 + kPi * kPi / 4.0)},
          std::tuple<std::string, double, double>{"four", 4.0, 64.0 / std::pow(kPi, 4.0)}}) {
        const DemoRun run = runOrFail("light-splitter", {{"pattern", pattern}});
        expectPassed(run);
        expectPresented(run);
        EXPECT_EQ(run.values.value("beams", 0.0), beams) << pattern;
        // The share in the intended beams: binary scalar theory, less what the sampled edges
        // and the window's border take.
        EXPECT_NEAR(run.values.value("efficiency", 0.0), efficiency, 0.01) << pattern;
        const DemoView* bars = view(run, "orders");
        ASSERT_NE(bars, nullptr);
        EXPECT_EQ(bars->values.size(), bars->reference.size());
    }
}

TEST(LumaDemoStudio, FlatLensFocusesWhereTheDesignPutsIt)
{
    for (const std::string type : {"binary-phase", "kinoform"}) {
        const DemoRun run = runOrFail("flat-lens", {{"type", type}, {"zones", 15}, {"focalLength", 40.0}});
        expectPassed(run);
        expectPresented(run);
        EXPECT_NEAR(run.values.value("focalLength", 0.0), 40.0, 0.4) << type;
        EXPECT_NEAR(run.values.value("spotRadius", 0.0), run.values.value("airyRadius", 1.0), 0.05 * run.values.value("airyRadius", 1.0));
        const DemoView* axial = view(run, "axial");
        ASSERT_NE(axial, nullptr);
        // The binary plate's third-order focus at f/3 shows on the axis; the kinoform has none.
        const std::size_t third = static_cast<std::size_t>(std::lround((40.0 / 3.0 - axial->x0) / axial->dx));
        double localMax = 0.0;
        for (std::size_t i = third - 3; i <= third + 3; ++i)
            localMax = std::max(localMax, axial->values[i]);
        if (type == "binary-phase")
            EXPECT_GT(localMax, 0.05) << "the third-order focus at f/3";
        else
            EXPECT_LT(localMax, 0.05) << "a kinoform has one focus";
        ASSERT_NE(view(run, "focal-region"), nullptr);
    }
}

// F: a Gaussian beam through a spiral phase plate, in the focal plane of a lens: the charge read
// off the computed phase, the dark core, the ring where the Hankel transform puts it; both turning
// directions, a staircase and a continuous plate.
TEST(LumaDemoStudio, VortexBeamWindsTheChargeItWasGiven)
{
    for (const json& p : {json::object(), json{{"charge", -3}, {"levels", 0}}, json{{"charge", 1}, {"levels", 4}}}) {
        const DemoRun run = runOrFail("vortex-beam", p);
        expectPassed(run);
        expectPresented(run);
        const int charge = p.value("charge", 2);
        EXPECT_EQ(run.values.value("measuredCharge", 0), charge) << p.dump();
        EXPECT_NEAR(run.values.value("winding", 0.0), charge, 0.05);
        EXPECT_LT(run.values.value("coreRatio", 1.0), 0.01);
        // The share of the light in the charge: the staircase's sinc²(1/L) at least (its steps
        // softened by the sampling raise it a little), a continuous plate nearly all.
        const int levels = p.value("levels", 8);
        const double reference = run.values.value("purityReference", 0.0);
        EXPECT_NEAR(reference, levels >= 2 ? sinc2Of(1.0 / levels) : 1.0, 1e-12);
        EXPECT_GT(run.values.value("purity", 0.0), reference - 0.01) << p.dump();
        EXPECT_LT(run.values.value("purity", 0.0), levels >= 2 ? reference + 0.05 : 1.0 + 1e-9);
        for (const char* id : {"focal-plane", "focal-phase", "radial-profile", "winding", "azimuthal-spectrum", "phase", "relief"})
            EXPECT_NE(view(run, id), nullptr) << id;
        const DemoView* profile = view(run, "radial-profile");
        ASSERT_NE(profile, nullptr);
        EXPECT_EQ(profile->reference.size(), profile->values.size());
        EXPECT_FALSE(run.fabrication.empty());
    }
    const DemoInfo* f = findDemo(catalogue(), "F");
    ASSERT_NE(f, nullptr);
    const auto none = runDemo(*f, {{"charge", 0}});
    ASSERT_FALSE(none);
    EXPECT_NE(none.message().find("not 0"), std::string::npos) << none.message();
}

// H: inverse design judged by an independent propagation: the shape made, the light in it, the
// improvement over the starting phase, every watt accounted for; levels cost light and say so.
TEST(LumaDemoStudio, SculptedLightMakesTheRequestedShapes)
{
    for (const json& p : {json::object(), json{{"shape", "top-hat"}, {"levels", 8}}, json{{"shape", "spots"}, {"algorithm", "gerchberg-saxton"}}}) {
        const DemoRun run = runOrFail("sculpted-light", p);
        expectPassed(run);
        expectPresented(run);
        EXPECT_GT(run.values.value("efficiency", 0.0), 0.6) << p.dump();
        EXPECT_GT(run.values.value("correlation", 0.0), 0.95) << p.dump();
        EXPECT_LT(run.values.value("energyUnaccounted", 1.0), 1e-6);
        const json& e = run.values["energy"];
        EXPECT_NEAR(e.value("window", 0.0) + e.value("outsideWindow", 0.0), e.value("incident", 1.0), 1e-6 * e.value("incident", 1.0));
        for (const char* id : {"input", "phase", "relief", "target", "output", "error", "convergence", "energy"})
            EXPECT_NE(view(run, id), nullptr) << id;
        const DemoView* error = view(run, "error");
        ASSERT_NE(error, nullptr);
        EXPECT_EQ(error->kind, "difference");
        EXPECT_NEAR(error->minimum, -error->maximum, 1e-12);
        if (p.value("levels", 0) >= 2)
            EXPECT_LE(run.values.value("efficiency", 1.0), run.values.value("continuousEfficiency", 0.0) + 0.02);
        EXPECT_EQ(run.fabrication.size(), resonant::fabrication::genericProcessProfiles().size()) << run.feasibility;
    }
    const DemoInfo* h = findDemo(catalogue(), "H");
    ASSERT_NE(h, nullptr);
    EXPECT_FALSE(runDemo(*h, {{"shape", "star"}}));       // not a choice
    EXPECT_FALSE(runDemo(*h, {{"samples", 127}}));        // not even
}

// D (REQ-CHAT-20261206-025): a phase hologram of the message, reconstructed by an independent
// propagation; at another wavelength the message is scaled by the ratio of the wavelengths, with
// the light tilted it moves by f sin θ; the element's own pattern does not show it.
TEST(LumaDemoStudio, HiddenMessageShowsItsMessageOnlyUnderItsConditions)
{
    for (const json& p : {json::object(), json{{"content", "star"}, {"alternateWavelength", 700.0}, {"alternateAngle", -0.15}}}) {
        const DemoRun run = runOrFail("hidden-message", p);
        expectPassed(run);
        expectPresented(run);
        EXPECT_GT(run.values.value("correlation", 0.0), 0.85) << p.dump();
        EXPECT_NEAR(run.values.value("scale", 0.0), run.values.value("expectedScale", 1.0), 0.02 * run.values.value("expectedScale", 1.0));
        EXPECT_LT(run.values.value("elementCorrelation", 1.0), 0.1);
        EXPECT_LT(run.values.value("alternateEfficiency", 1.0), run.values.value("efficiency", 0.0));  // a wrong phase depth
        for (const char* id : {"target", "phase", "relief", "output", "alternate-wavelength", "alternate-angle", "error", "energy",
                               "sensitivity-wavelength", "sensitivity-distance", "sensitivity-depth"})
            EXPECT_NE(view(run, id), nullptr) << id;
        EXPECT_EQ(run.fabrication.size(), resonant::fabrication::genericProcessProfiles().size()) << run.feasibility;
        EXPECT_FALSE(run.model.empty());
    }
    const DemoInfo* d = findDemo(catalogue(), "D");
    ASSERT_NE(d, nullptr);
    EXPECT_FALSE(runDemo(*d, {{"text", "A MESSAGE FAR TOO LONG"}}));  // more than 12 characters
    EXPECT_FALSE(runDemo(*d, {{"text", 4}}));                         // not text
    EXPECT_FALSE(runDemo(*d, {{"text", "  "}}));                      // no message
    auto noFile = runDemo(*d, {{"content", "image"}});
    ASSERT_FALSE(noFile);
    EXPECT_NE(noFile.message().find("file"), std::string::npos) << noFile.message();
}

// E (REQ-CHAT-20261206-025): Gerchberg-Saxton's phase hologram of a grey picture, reconstructed
// one metre away by an independent Fresnel propagation; an element without the hologram makes
// no picture; the picture is sharpest at its distance; a picture file is read into the design.
TEST(LumaDemoStudio, HolographicPortraitIsReconstructedFromItsPhase)
{
    const DemoRun run = runOrFail("holographic-portrait");
    expectPassed(run);
    expectPresented(run, true);  // the settings its video is recorded with
    EXPECT_GT(run.values.value("correlation", 0.0), 0.85);
    EXPECT_LT(run.values.value("flatCorrelation", 1.0), 0.3);
    EXPECT_DOUBLE_EQ(run.values.value("distance", 0.0), 1.0);
    for (const char* id : {"target", "phase", "relief", "output", "error", "convergence", "energy", "sensitivity-wavelength",
                           "sensitivity-distance", "sensitivity-depth"})
        EXPECT_NE(view(run, id), nullptr) << id;
    // The reconstruction is the propagated light, not the picture: they differ (speckle, the pixels).
    const DemoView* target = view(run, "target");
    const DemoView* output = view(run, "output");
    ASSERT_TRUE(target && output);
    ASSERT_EQ(target->values.size(), output->values.size());
    double differs = 0.0;
    for (std::size_t k = 0; k < target->values.size(); ++k)
        differs = std::max(differs, std::abs(target->values[k] - output->values[k]));
    EXPECT_GT(differs, 0.1);
    EXPECT_EQ(run.fabrication.size(), resonant::fabrication::genericProcessProfiles().size()) << run.feasibility;
    // Its own picture, from a file, in a lens's focal plane.
    const fs::path moon = fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge" / "sources" / "moon.png";
    const DemoRun own = runOrFail("holographic-portrait", {{"picture", "file"}, {"file", moon.string()}, {"plane", "lens"}, {"distance", 300.0}});
    expectPassed(own);
    const DemoInfo* e = findDemo(catalogue(), "E");
    ASSERT_NE(e, nullptr);
    EXPECT_FALSE(runDemo(*e, {{"picture", "file"}}));                          // no file chosen
    EXPECT_FALSE(runDemo(*e, {{"picture", "file"}, {"file", "/no/such/picture.png"}}));
    EXPECT_FALSE(runDemo(*e, {{"distance", 300.0}}));                          // nearer than N dx²/λ for a Fresnel hologram
}

TEST(LumaDemoStudio, TwoImagesOneSurfaceShowsEachPictureUnderItsCondition)
{
    // Demo G (REQ-CHAT-20261206-026): one relief, two angles of the light, two pictures.
    const DemoRun run = runOrFail("two-images-one-surface");
    expectPassed(run);
    expectPresented(run, true);  // the settings its video is recorded with
    EXPECT_GT(run.values.value("correlationA", 0.0), run.values.value("otherA", 1.0) + 0.2);
    EXPECT_GT(run.values.value("correlationB", 0.0), run.values.value("otherB", 1.0) + 0.2);
    // The compromise is measured: designed alone, each picture keeps at least as much of the light.
    EXPECT_GE(run.values.value("aloneEfficiencyA", 0.0), run.values.value("efficiencyA", 1.0) - 0.02);
    EXPECT_GE(run.values.value("aloneEfficiencyB", 0.0), run.values.value("efficiencyB", 1.0) - 0.02);
    for (const char* id : {"output-a", "output-b", "target-a", "target-b", "phase", "relief"})
        EXPECT_NE(view(run, id), nullptr) << id;
    EXPECT_FALSE(run.fabrication.empty());
    EXPECT_FALSE(run.feasibility.empty());
    // Two wavelengths: the relief is several waves deep.
    const DemoRun colours = runOrFail("two-images-one-surface", {{"condition", "wavelength"}, {"levels", 0}});
    EXPECT_TRUE(colours.passed) << colours.toJson().dump(1).substr(0, 3000);
    EXPECT_GT(colours.values.value("depthWaves", 0.0), 1.5);
    // An angle too small to tell the pictures apart is refused with the range.
    const DemoInfo* g = findDemo(catalogue(), "G");
    ASSERT_NE(g, nullptr);
    auto tooSmall = runDemo(*g, {{"angle", 0.1}});
    ASSERT_FALSE(tooSmall);
    EXPECT_NE(tooSmall.message().find("°"), std::string::npos) << tooSmall.message();
}

TEST(LumaDemoStudio, StructuralColorComesFromTheSpectrumAndChangesWithTheAngle)
{
    // Demo I (REQ-CHAT-20261206-026): gratings coloured by the grating equation, not by a palette.
    const DemoRun run = runOrFail("structural-color");
    expectPassed(run);
    expectPresented(run, true);  // the settings its video is recorded with
    for (const char* id : {"surface", "surface-view", "surface-light", "surface-turned", "colour-view", "response", "transmission-view",
                           "film-colour-view"})
        EXPECT_NE(view(run, id), nullptr) << id;
    // A different light changes the colour's spectrum, not its place: the laser line shows one
    // wavelength or nothing.
    const DemoRun laser = runOrFail("structural-color", {{"light", "laser-532"}, {"viewAngle", 3.0}});
    ASSERT_FALSE(laser.criteria.empty());
    const double dominant = laser.values.value("dominantWavelength", 0.0);
    if (dominant > 0.0) EXPECT_NEAR(dominant, 532e-9, 3e-9);
    EXPECT_FALSE(runDemo(*findDemo(catalogue(), "I"), {{"period", 0.1}}));  // outside its range
}

// The demonstrations whose tests above vary the settings, with the settings their videos are
// recorded with (A, E, G and I are run with them above).
TEST(LumaDemoStudio, TheRecordedRunsAreToldWithoutANumberAVoiceMisreads)
{
    for (const char* id : {"light-splitter", "flat-lens", "hidden-message", "vortex-beam", "sculpted-light"}) {
        const DemoRun run = runOrFail(id);
        expectPassed(run);
        expectPresented(run, true);
    }
}

TEST(LumaDemoStudio, LaterDemonstrationsAndBadParametersAreRefused)
{
    // A demonstration not yet delivered names the request that delivers it.
    DemoInfo later = *findDemo(catalogue(), "two-images-one-surface");
    later.available = false;
    auto refused = runDemo(later);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("REQ-CHAT-20261206-026"), std::string::npos) << refused.message();
    const DemoInfo* lens = findDemo(catalogue(), "flat-lens");
    ASSERT_NE(lens, nullptr);
    EXPECT_FALSE(runDemo(*lens, {{"colour", 1.0}}));            // no such parameter
    EXPECT_FALSE(runDemo(*lens, {{"zones", 500}}));             // out of range
    EXPECT_FALSE(runDemo(*lens, {{"type", "photon-sieve"}}));   // not a choice
    EXPECT_FALSE(runDemo(*lens, {{"wavelength", "red"}}));      // not a number
}

TEST(LumaDemoStudio, ARunIsWrittenAsItsManifestViewsAndPictures)
{
    const DemoRun run = runOrFail("light-splitter");
    TempDir dir;
    ASSERT_TRUE(writeDemoRun(run, (dir.path / "run").string()));
    std::ifstream manifestFile(dir.path / "run" / "manifest.json");
    ASSERT_TRUE(manifestFile);
    const json manifest = json::parse(manifestFile);
    EXPECT_EQ(manifest.value("id", std::string()), "light-splitter");
    EXPECT_TRUE(manifest.value("passed", false));
    ASSERT_EQ(manifest["criteria"].size(), run.criteria.size());
    for (const json& c : manifest["criteria"]) {
        EXPECT_TRUE(c.value("passed", false)) << c.dump();
        EXPECT_EQ(c.value("file", std::string()), "manifest.json");
        // The criterion reads the manifest it is written in.
        EXPECT_TRUE(manifest.contains(json::json_pointer(c.value("pointer", std::string("/")))));
    }
    std::ifstream viewsFile(dir.path / "run" / "views.json");
    const json views = json::parse(viewsFile);
    ASSERT_EQ(views.size(), run.views.size());
    for (const json& v : views)
        EXPECT_EQ(v["values"].size(), v.value("nx", 0u) * v.value("ny", 0u)) << v.value("id", std::string());
    EXPECT_TRUE(fs::exists(dir.path / "run" / "output.png"));
    EXPECT_TRUE(fs::exists(dir.path / "run" / "structure.png"));
}

TEST(LumaWaveService, TheOperationsAreListedWithTheirAccess)
{
    LumaForgeService service;
    const json described = ok(service.call("service.describe"));
    std::set<std::string> names;
    for (const json& o : described["operations"])
        names.insert(o.value("name", std::string()));
    for (const OperationInfo& o : waveOperations())
        EXPECT_TRUE(names.count(o.name)) << o.name;
    EXPECT_EQ(operationAccess("wave.recommend"), "read");
    EXPECT_EQ(operationAccess("wave.propagate"), "execute");
    EXPECT_EQ(operationAccess("demos.run"), "execute");
    EXPECT_EQ(requiredAccess("demos.run", {{"id", "flat-lens"}, {"directory", "runs"}}), "files");
}

TEST(LumaWaveService, AGaussianBeamIsPropagatedWithItsChecksAndAnUndersampledOneRefused)
{
    LumaForgeService service;
    const json beam = {{"kind", "gaussian"}, {"wavelength", 633e-9}, {"waist", 0.1e-3}, {"power", 1e-3}};
    const json grid = {{"n", 256}, {"pitch", 5e-6}};
    const json recommended = ok(service.call("wave.recommend", {{"source", beam}, {"grid", grid}, {"distance", 0.05}}));
    EXPECT_FALSE(recommended.value("method", std::string()).empty());
    EXPECT_FALSE(recommended.value("reason", std::string()).empty());
    const json r = ok(service.call("wave.propagate", {{"source", beam}, {"grid", grid}, {"distance", 0.05}, {"values", true}}));
    EXPECT_TRUE(r.value("reliable", false));
    // w(z) = w0 √(1 + (z/zR)²), zR = π w0²/λ.
    const double zR = kPi * 0.1e-3 * 0.1e-3 / 633e-9, expected = 0.1e-3 * std::sqrt(1.0 + std::pow(0.05 / zR, 2.0));
    EXPECT_NEAR(r["output"].value("radius", 0.0), expected, 0.01 * expected);
    EXPECT_NEAR(r["output"].value("power", 0.0), 1e-3, 1e-5);
    EXPECT_FALSE(r["diagnostics"]["checks"].empty());
    EXPECT_LE(r["irradiance"].value("nx", 1000u), 256u);
    // A beam far too narrow for the samples is refused with the reason.
    const json narrow = {{"kind", "gaussian"}, {"wavelength", 633e-9}, {"waist", 4e-6}};
    const json refused = service.call("wave.propagate", {{"source", narrow}, {"grid", grid}, {"distance", 0.01}, {"method", "angular-spectrum"}});
    EXPECT_FALSE(refused.value("ok", true));
    EXPECT_NE(refused["error"].value("message", std::string()).find("undersampled"), std::string::npos) << refused.dump();
}

TEST(LumaWaveService, GratingsAndZonePlatesFollowTheTheory)
{
    LumaForgeService service;
    const json g = ok(service.call("diffractive.grating", {{"period", 20e-6}, {"profile", "binary-phase"}, {"phase", kPi},
                                                           {"wavelength", 633e-9}, {"maxOrder", 3}}));
    for (const json& o : g["orders"]) {
        const int m = o.value("m", 0);
        const double expected = m % 2 != 0 ? 4.0 / (kPi * kPi * m * m) : 0.0;
        EXPECT_NEAR(o.value("efficiency", -1.0), expected, 1e-6) << m;
        if (m == 1) {
            EXPECT_NEAR(std::sin(o.value("angle", 0.0)), 633e-9 / 20e-6, 1e-12);
        }
    }
    EXPECT_TRUE(g["validity"].value("comfortable", false));
    const json z = ok(service.call("diffractive.zonePlate", {{"wavelength", 633e-9}, {"focalLength", 0.04}, {"zones", 12},
                                                             {"simulate", true}}));
    EXPECT_EQ(z.value("zones", 0), 12);
    EXPECT_NEAR(z["radii"][0].get<double>(), std::sqrt(633e-9 * 0.04 + std::pow(633e-9 / 2.0, 2.0)), 1e-12);
    EXPECT_LT(z["simulation"].value("focusError", 1.0), 0.01);
    EXPECT_FALSE(service.call("diffractive.zonePlate", {{"wavelength", 633e-9}, {"focalLength", 0.04}}).value("ok", true));
}

TEST(LumaWaveService, TheDemonstrationsAreListedAndRunThroughTheService)
{
    LumaForgeService service((fs::path(LUMAFORGE_SOURCE_DIR) / "examples" / "lumaforge").string());
    const json list = ok(service.call("demos.list"));
    ASSERT_EQ(list["demos"].size(), 9u);
    TempDir dir;
    const json run = ok(service.call("demos.run", {{"id", "B"}, {"parameters", {{"pattern", "three"}}}, {"directory", (dir.path / "b").string()}}));
    EXPECT_TRUE(run.value("passed", false)) << run.dump().substr(0, 2000);
    EXPECT_EQ(run["values"].value("beams", 0.0), 3.0);
    EXPECT_TRUE(fs::exists(dir.path / "b" / "manifest.json"));
    const json refused = service.call("demos.run", {{"id", "two-images-one-surface"}, {"parameters", {{"condition", "polarization"}}}});
    EXPECT_FALSE(refused.value("ok", true));
    EXPECT_NE(refused["error"].value("message", std::string()).find("condition"), std::string::npos) << refused.dump();
}
