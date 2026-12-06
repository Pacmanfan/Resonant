// Field-programmable materials, stage 8 (RES-FPCM-027..032, REQ-CHAT-20261128-160): the studio's edits
// and evaluations through the core's checks, the coupled chain, the datasets of the visualization
// engine and the report. The expectations are the core's own functions called directly, closed forms
// (the uniform field V / t, C V^2 per cycle) and the example's stated values.
#include "coupling/FpcmElectrostatics.h"
#include "coupling/FpcmOperations.h"
#include "coupling/FpcmPropertyFields.h"
#include "coupling/FpcmSwitching.h"
#include "coupling/FpcmVisualization.h"
#include "coupling/FpcmWaves.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

#ifdef DRAFT_DIR
const std::string kExample = std::string(DRAFT_DIR) + "/examples/fpcm/programmable-plate.resonant";
#else
const std::string kExample = std::string(RESONANT_SOURCE_DIR) + "/examples/fpcm/programmable-plate.resonant";
#endif

std::unique_ptr<Project> example()
{
    auto loaded = loadProjectFile(kExample);
    EXPECT_TRUE(loaded) << loaded.message();
    return std::move(loaded.value().project);
}

fpcm::Workspace workspace(const Project& p)
{
    auto w = fpcm::workspaceOf(p);
    EXPECT_TRUE(w.ok()) << w.message();
    return w.value();
}

json plateRequest()
{
    return {{"plate",
             {{"length", 0.40}, {"width", 0.26}, {"regionX", 0.16}, {"regionY", 0.09}, {"youngsModulus", 70e9}, {"poissonRatio", 0.33}, {"density", 2700.0},
              {"thickness", 1e-3}, {"lossFactor", 0.002}, {"elementsPerCell", 2}, {"border", 0.09}, {"borderLoss", 2.0}}},
            {"source", {{"kind", "line"}, {"position", 0.10}, {"amplitude", 1.0}}},
            {"targets", json::array({{{"id", "upper"}, {"x0", 0.26}, {"y0", 0.13}, {"x1", 0.30}, {"y1", 0.17}},
                                     {{"id", "lower"}, {"x0", 0.26}, {"y0", 0.09}, {"x1", 0.30}, {"y1", 0.13}}})},
            {"frequency", 5000.0}};
}

json with(json base, const json& more)
{
    for (const auto& [k, v] : more.items())
        base[k] = v;
    return base;
}

}  // namespace

TEST(FpcmStudio, EditsGoThroughTheWorkspacesRules)
{
    auto p = example();
    const fpcm::Workspace w = workspace(*p);
    // A material in use cannot be removed; a channel beyond the material's hard limit is refused.
    EXPECT_FALSE(editFpcm(w, {{"operation", "removeMaterial"}, {"id", "pzt5a-patch"}}).ok());
    EXPECT_FALSE(editFpcm(w, {{"operation", "setChannel"}, {"item", {{"id", "strip-0-0"}, {"input", "voltage"}, {"maximum", 1000.0}}}}).ok());
    EXPECT_FALSE(editFpcm(w, {{"operation", "removeChannel"}, {"id", "strip-1-0"}}).ok());
    EXPECT_FALSE(editFpcm(w, {{"operation", "fly"}}).ok());
    // Two electrodes of different channels that touch on one face would short two terminals.
    EXPECT_FALSE(editFpcm(w, {{"operation", "addElectrode"}, {"region", "strip"},
                              {"item", {{"id", "bad"}, {"face", "top"}, {"x0", 0.0}, {"y0", 0.0}, {"x1", 0.02}, {"y1", 0.01}, {"channel", "strip-0-0"}}}})
                     .ok());
    // Segmenting a region gives one channel and one top electrode per cell and a ground.
    auto seg = editFpcm(w, {{"operation", "segmentElectrodes"}, {"region", "strip"}, {"input", "voltage"}, {"minimum", -100.0}, {"maximum", 150.0},
                            {"prefix", "s"}, {"gap", 0.0005}});
    ASSERT_TRUE(seg.ok()) << seg.message();
    EXPECT_EQ(seg.value().region("strip")->electrodes.size(), 5u);
    EXPECT_NE(seg.value().channel("s-3-0"), nullptr);
    // A commanded state saved from a configuration of areas: the lower-left quarter open.
    auto saved = editFpcm(w, {{"operation", "saveState"}, {"id", "corner"},
                              {"configuration", {{"region", "lens"}, {"frequency", 5000.0}, {"base", {{"shunt", "short"}}},
                                                 {"areas", json::array({{{"x0", 0.0}, {"y0", 0.0}, {"x1", 0.04}, {"y1", 0.04}, {"command", {{"shunt", "open"}}}}})}}}});
    ASSERT_TRUE(saved.ok()) << saved.message();
    auto back = configurationFromJson(saved.value(), {{"snapshot", "corner"}, {"frequency", 5000.0}});
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(back.value().cells[0].shunt->kind, "open");
    EXPECT_EQ(back.value().cells[63].shunt->kind, "short");
    EXPECT_FALSE(editFpcm(saved.value(), {{"operation", "saveState"}, {"id", "corner"}, {"configuration", {{"region", "lens"}, {"uniform", {{"shunt", "open"}}}}}}).ok());
}

TEST(FpcmStudio, TheMechanismDesignerShowsWhatIsImplementedAndWhatIsNot)
{
    auto p = example();
    auto m = evaluateFpcm({{"operation", "mechanism"}, {"material", "pzt5a-actuator"}}, p.get());
    ASSERT_TRUE(m.ok()) << m.message();
    EXPECT_TRUE(m.value()["result"]["implemented"].get<bool>());
    EXPECT_FALSE(m.value()["result"]["constitutiveModel"].empty());
    EXPECT_FALSE(m.value()["result"]["envelope"].empty());
    const json catalog = fpcmCatalog();
    int interfaces = 0;
    for (const auto& x : catalog["mechanisms"])
        if (x["status"] == "interface") {
            ++interfaces;
            EXPECT_FALSE(x["missing"].empty()) << x["id"];
        }
    EXPECT_GT(interfaces, 0);
    // A cell's response with its envelope class.
    auto r = evaluateFpcm({{"operation", "respond"}, {"material", "pzt5a-actuator"}, {"controls", {{"voltage", 200.0}}}, {"thickness", 0.5e-3}}, p.get());
    ASSERT_TRUE(r.ok()) << r.message();
    EXPECT_EQ(r.value()["result"]["envelope"]["voltage"], "within a documented but unvalidated range");
}

TEST(FpcmStudio, TheFieldThePropertiesAndTheChain)
{
    auto p = example();
    const fpcm::Workspace w = workspace(*p);
    const json voltages{{"strip-0-0", 100.0}, {"strip-1-0", 100.0}, {"strip-2-0", 100.0}, {"strip-3-0", 100.0}};
    auto f = evaluateFpcm({{"operation", "field"}, {"region", "strip"}, {"voltages", voltages}}, p.get());
    ASSERT_TRUE(f.ok()) << f.message();
    // Full electrodes at one voltage: the interior field is V / t, and the supplied energy is the stored one.
    const auto direct = solveControlField(w, "strip", {{"strip-0-0", 100.0}, {"strip-1-0", 100.0}, {"strip-2-0", 100.0}, {"strip-3-0", 100.0}});
    ASSERT_TRUE(direct.ok());
    EXPECT_NEAR(f.value()["result"]["energy"]["supplied"].get<double>(), direct.value().suppliedEnergy, 1e-15);
    EXPECT_NEAR(direct.value().suppliedEnergy / direct.value().storedEnergy, 1.0, 1e-6);
    auto chain = evaluateFpcm(with(plateRequest(), {{"operation", "simulate"}, {"region", "strip"}, {"voltages", voltages}, {"configuration", {{"snapshot", "upper-open"}, {"frequency", 5000.0}}}}),
                              p.get());
    ASSERT_TRUE(chain.ok()) << chain.message();
    EXPECT_EQ(chain.value()["result"]["chain"].size(), 3u);
    EXPECT_TRUE(chain.value()["result"].contains("wave"));
    const json& power = chain.value()["result"]["wave"]["power"];
    EXPECT_NEAR(power["dissipated"].get<double>() / power["input"].get<double>(), 1.0, 1e-6);
}

TEST(FpcmStudio, WavesCompareAndTheSecondConfigurationBends)
{
    auto p = example();
    auto c = evaluateFpcm(with(plateRequest(), {{"operation", "compare"}, {"baseline", {{"region", "lens"}, {"uniform", {{"shunt", "short"}}}, {"frequency", 5000.0}}},
                                                {"configuration", {{"snapshot", "upper-open"}, {"frequency", 5000.0}}}}),
                          p.get());
    ASSERT_TRUE(c.ok()) << c.message();
    double upper = 0.0, lower = 0.0;
    for (const auto& t : c.value()["result"]["comparison"]["targets"])
        (t["id"] == "upper" ? upper : lower) = t["configured"].get<double>();
    EXPECT_GT(lower, upper);  // the wave bends towards the slower (shorted) half
}

TEST(FpcmStudio, TransitionsCyclesUncertaintyAndValidation)
{
    auto p = example();
    auto cyc = evaluateFpcm({{"operation", "cycle"}, {"material", "pzt5a-actuator"}, {"drive", {{"capacitance", 1e-8}}}, {"amplitude", 100.0}, {"frequency", 50.0}},
                            p.get());
    ASSERT_TRUE(cyc.ok()) << cyc.message();
    EXPECT_NEAR(cyc.value()["result"]["perCycle"]["value"].get<double>(), 1e-8 * 100.0 * 100.0, 1e-15);
    auto u = evaluateFpcm({{"operation", "uncertainty"}, {"material", "pzt5a-actuator"}, {"input", {{"controls", {{"voltage", 100.0}}}, {"thickness", 0.5e-3}}},
                           {"property", "mechanical.strain"}, {"samples", 400}},
                          p.get());
    ASSERT_TRUE(u.ok()) << u.message();
    EXPECT_GT(u.value()["result"]["standardDeviation"].get<double>(), 0.0);
    auto v = evaluateFpcm({{"operation", "validation"}, {"material", "pzt5a-actuator"}}, p.get());
    ASSERT_TRUE(v.ok()) << v.message();
    EXPECT_EQ(v.value()["result"]["validationStatus"], "uncalibrated");
    EXPECT_EQ(v.value()["result"]["withUncertainty"], json::array({"d31"}));
    // A transition between two commanded voltage states, channel by channel through the drive.
    const fpcm::Workspace w = workspace(*p);
    auto s1 = editFpcm(w, {{"operation", "saveState"}, {"id", "off"}, {"configuration", {{"region", "strip"}, {"uniform", {{"controls", {{"voltage", 0.0}}}}}}},
                           {"voltages", {{"strip-0-0", 0.0}}}});
    ASSERT_TRUE(s1.ok()) << s1.message();
    auto s2 = editFpcm(s1.value(), {{"operation", "saveState"}, {"id", "on"}, {"configuration", {{"region", "strip"}, {"uniform", {{"controls", {{"voltage", 100.0}}}}}}},
                                    {"voltages", {{"strip-0-0", 100.0}, {"strip-1-0", 100.0}}}});
    ASSERT_TRUE(s2.ok()) << s2.message();
    auto t = evaluateFpcm({{"operation", "transition"}, {"workspace", s2.value().toJson()}, {"region", "strip"}, {"fromState", "off"}, {"toState", "on"}, {"duration", 2e-3}},
                          nullptr);
    ASSERT_TRUE(t.ok()) << t.message();
    EXPECT_EQ(t.value()["result"]["channels"].size(), 2u);
    EXPECT_GT(t.value()["result"]["settlingTime"].get<double>(), 0.0);
}

TEST(FpcmStudio, TheSceneShowsTheChainFromControlToWave)
{
    auto p = example();
    const fpcm::Workspace w = workspace(*p);
    json request = with(plateRequest(), {{"region", "strip"},
                                         {"voltages", {{"strip-0-0", 100.0}, {"strip-1-0", 0.0}, {"strip-2-0", 100.0}, {"strip-3-0", 0.0}}},
                                         {"configuration", {{"snapshot", "upper-open"}, {"frequency", 5000.0}}},
                                         {"baseline", {{"region", "lens"}, {"uniform", {{"shunt", "short"}}}, {"frequency", 5000.0}}},
                                         {"state", "upper-open"}});
    auto scene = fpcmScene(w, request);
    ASSERT_TRUE(scene.ok()) << scene.message();
    for (const char* id : {"control/electrodes", "control/potential", "control/electric-field", "control/cell-field", "mechanics/strain", "mechanics/stress",
                           "state/shunt", "wave/displacement", "wave/energy-density", "wave/scattered"})
        EXPECT_NE(scene.value().find(id), nullptr) << id;
    // Where its frames lie in the project's scene (RES-FPCM-031): the strip's object, and the plate's
    // origin in the strip's frame - minus where the region lies on the plate.
    ASSERT_NE(w.region("strip"), nullptr);
    EXPECT_FALSE(w.region("strip")->object.empty());
    EXPECT_EQ(scene.value().object, w.region("strip")->object);
    ASSERT_TRUE(scene.value().plateOrigin.has_value());
    EXPECT_DOUBLE_EQ(scene.value().plateOrigin->x(), -request["plate"]["regionX"].get<double>());
    EXPECT_DOUBLE_EQ(scene.value().plateOrigin->y(), -request["plate"]["regionY"].get<double>());
    // The grids span what they sample (a grid's axes are its whole extent): the plate from edge to edge,
    // the cells from corner to corner. Each spanned one node spacing - 2.5 mm - so nothing was seen.
    const auto* wave = scene.value().find("wave/energy-density");
    ASSERT_NE(wave, nullptr);
    const auto& waveGrid = wave->dataset.geometry->grid;
    EXPECT_NEAR(waveGrid.point(waveGrid.nu - 1, waveGrid.nv - 1, 0).x(), request["plate"]["length"].get<double>(), 1e-9);
    EXPECT_NEAR(waveGrid.point(waveGrid.nu - 1, waveGrid.nv - 1, 0).y(), request["plate"]["width"].get<double>(), 1e-9);
    const auto* cells = scene.value().find("control/cell-field");  // the strip's cells (the state is the lens's)
    ASSERT_NE(cells, nullptr);
    const auto& cellGrid = cells->dataset.geometry->grid;
    EXPECT_NEAR(cellGrid.point(cellGrid.nu - 1, cellGrid.nv - 1, 0).x(), w.region("strip")->length, 1e-9);
    EXPECT_NEAR(cellGrid.point(cellGrid.nu - 1, cellGrid.nv - 1, 0).y(), w.region("strip")->width, 1e-9);
    const json placement = scene.value().toJson()["placement"];
    EXPECT_EQ(placement["object"], w.region("strip")->object);
    EXPECT_DOUBLE_EQ(placement["plateOrigin"][0].get<double>(), -request["plate"]["regionX"].get<double>());
    // The strip's induced strain gives the anisotropy glyph; its configuration comes from the solved field.
    auto strip = fpcmScene(w, {{"region", "strip"},
                               {"configuration", {{"region", "strip"}, {"fromField", {{"voltages", {{"strip-0-0", 100.0}}}}}}},
                               {"transition", {{"material", "pzt5a-actuator"}, {"drive", {{"capacitance", 1e-8}}}, {"from", 0.0}, {"to", 100.0}, {"duration", 1e-3}}}});
    ASSERT_TRUE(strip.ok()) << strip.message();
    EXPECT_NE(strip.value().find("properties/strain-tensor"), nullptr);
    // The step's actual voltage ends at the command (tau = 0.1 ms, ten time constants), on one axis with its energies.
    const auto* actual = strip.value().find("transition/actual");
    ASSERT_NE(actual, nullptr);
    EXPECT_NEAR(actual->dataset.real(0, actual->dataset.tupleCount() - 1), 100.0, 0.01);
    EXPECT_EQ(strip.value().find("transition/supplied")->dataset.geometry.get(), actual->dataset.geometry.get());
}

TEST(FpcmStudio, AReportCarriesTheWorkspaceAndItsResults)
{
    auto p = example();
    auto r = evaluateFpcm({{"operation", "export"},
                           {"evaluations", json::array({{{"operation", "describe"}}, {{"operation", "mechanism"}, {"material", "pzt5a-patch"}}, {{"operation", "nothing"}}})}},
                          p.get());
    ASSERT_TRUE(r.ok()) << r.message();
    EXPECT_EQ(r.value()["result"]["format"], kFpcmReportFormat);
    EXPECT_EQ(r.value()["result"]["results"].size(), 3u);
    EXPECT_TRUE(r.value()["result"]["results"][2].contains("refused"));
}
