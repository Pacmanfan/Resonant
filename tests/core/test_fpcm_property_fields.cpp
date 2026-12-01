// Spatially programmable properties (Prompt 36, REQ-CHAT-20261128-157, RES-FPCM-017..019): per-cell
// commands become cell-constant property maps with their kinds and envelopes; graded commands
// follow a field with their discretization error; the solved field drives the response; maps are
// resampled by integer factors only.
#include "coupling/FpcmPropertyFields.h"
#include "mechanics/PiezoelectricMaterials.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;

namespace {

fpcm::Workspace array(const char* mechanism, int nx, int ny)
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt5a";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = mechanism;
    m.state = {{"electricField", "E", "V/m", materialstate::VariableClass::Reversible, ""}};
    if (std::string(mechanism) == "piezoelectric.induced-strain")
        m.controls = {{"voltage", "electric-potential", "V", ""}};
    else
        m.controls = {{"shunt", "shunt-impedance", "-", ""}};
    fpcm::Limit v;
    v.quantity = "electric-potential";
    v.unit = "V";
    v.validatedMin = -100.0;
    v.validatedMax = 100.0;
    v.documentedMin = -150.0;
    v.documentedMax = 200.0;
    v.hardMin = -200.0;
    v.hardMax = 400.0;
    v.source = "illustrative";
    m.envelope.limits = {v};
    fpcm::Workspace w;
    w.materials = {m};
    w.channels = {{"a", m.controls[0].id, std::nullopt, std::nullopt, std::nullopt, ""}};
    fpcm::ProgrammableRegion r;
    r.id = "array";
    r.material = "pzt5a";
    r.length = 0.08;
    r.width = 0.02;
    r.thickness = 0.5e-3;
    r.cellsX = nx;
    r.cellsY = ny;
    r.electrodes = {{"ground", "array", "bottom", 0.0, 0.0, 0.08, 0.02, "ground"}, {"top", "array", "top", 0.0, 0.0, 0.02, 0.02, "a"}};
    w.regions = {r};
    return w;
}

const FpcmPropertyMap* find(const std::vector<FpcmPropertyMap>& maps, const char* property, int component)
{
    for (const auto& m : maps)
        if (m.property == property && m.component == component)
            return &m;
    return nullptr;
}

}  // namespace

TEST(FpcmPropertyFields, PerCellShuntsMakeAStiffnessAndDampingMap)
{
    const fpcm::Workspace w = array("piezoelectric.shunt-stiffness", 4, 2);
    auto red = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value()).value();
    FpcmConfiguration cfg;
    cfg.region = "array";
    cfg.frequency = 2000.0;
    for (int c = 0; c < 8; ++c) {
        FpcmCellCommand cmd;
        cmd.shunt = FpcmShunt{(c % 2) ? "open" : "short", 0.0, 0.0};  // a checkerboard along x
        cfg.cells.push_back(cmd);
    }
    auto maps = evaluateConfiguration(w, cfg);
    ASSERT_TRUE(maps.ok()) << maps.message();
    const FpcmPropertyMap* Y = find(maps.value(), "mechanical.stiffness", 0);
    ASSERT_NE(Y, nullptr);
    EXPECT_EQ(Y->kind, "effective");
    EXPECT_EQ(Y->interpolation, "cell-constant");
    EXPECT_NEAR(Y->value(0, 0), red.youngsModulus, 1e-9 * red.youngsModulus);
    EXPECT_NEAR(Y->value(1, 0), red.youngsModulus / (1 - red.k31Squared), 1e-9 * red.youngsModulus);
    EXPECT_NEAR(Y->value(1, 1), Y->value(1, 0), 1e-9 * red.youngsModulus);
    ASSERT_EQ(Y->complexValues.size(), 8u);
    // A point of the region reads its cell; beyond the region nothing is read.
    EXPECT_DOUBLE_EQ(Y->at(0.025, 0.005).value(), Y->value(1, 0));
    EXPECT_FALSE(Y->at(0.09, 0.005).ok());
    // A mismatch in cells is refused.
    cfg.cells.pop_back();
    EXPECT_FALSE(evaluateConfiguration(w, cfg).ok());
}

TEST(FpcmPropertyFields, AGradedCommandFollowsItsFieldAndTheSolvedFieldDrivesTheResponse)
{
    const fpcm::Workspace w = array("piezoelectric.induced-strain", 8, 1);
    matter::PropertyField ramp;
    ramp.id = "ramp";
    ramp.region = "array";
    ramp.property = "control.voltage";
    ramp.axis = "x";
    ramp.kind = "linear";
    ramp.from = 0.0;
    ramp.to = 160.0;
    ramp.unit = "V";
    auto cfg = gradedConfiguration(w, "array", "voltage", ramp);
    ASSERT_TRUE(cfg.ok()) << cfg.message();
    EXPECT_NEAR(cfg.value().cells[0].controls.at("voltage"), 10.0, 1e-12);   // the first cell's centre
    EXPECT_NEAR(cfg.value().cells[7].controls.at("voltage"), 150.0, 1e-12);
    EXPECT_NE(cfg.value().notes[0].find("discretization"), std::string::npos);
    auto maps = evaluateConfiguration(w, cfg.value());
    ASSERT_TRUE(maps.ok()) << maps.message();
    const FpcmPropertyMap* T = find(maps.value(), "mechanical.prestress", 0);
    ASSERT_NE(T, nullptr);
    EXPECT_NEAR(T->value(7, 0) / T->value(0, 0), 15.0, 1e-9);  // linear in the command
    EXPECT_EQ(T->envelope[0], "within the validated operating range");
    EXPECT_EQ(T->envelope[7], "within a documented but unvalidated range");
    // The solved field of one segmented electrode drives the cells: under the electrode the
    // reduced-order value, beyond it the decaying field's much smaller one.
    auto field = solveControlField(w, "array", {{"a", 100.0}});
    ASSERT_TRUE(field.ok()) << field.message();
    auto solved = configurationFromField(w, field.value());
    ASSERT_TRUE(solved.ok()) << solved.message();
    auto fromField = evaluateConfiguration(w, solved.value());
    ASSERT_TRUE(fromField.ok()) << fromField.message();
    const FpcmPropertyMap* Tf = find(fromField.value(), "mechanical.prestress", 0);
    FpcmCellInput uniform;
    uniform.controls["voltage"] = 100.0;
    uniform.thickness = 0.5e-3;
    const double expected = evaluateMechanism(w.materials[0], uniform).value().property("mechanical.prestress")->values[0];
    EXPECT_NEAR(Tf->value(0, 0) / expected, 1.0, 0.05);
    EXPECT_LT(std::abs(Tf->value(5, 0)), 0.05 * std::abs(expected));
}

TEST(FpcmPropertyFields, MapsAreResampledByIntegerFactorsOnly)
{
    const fpcm::Workspace w = array("piezoelectric.induced-strain", 4, 2);
    FpcmConfiguration cfg;
    cfg.region = "array";
    for (int c = 0; c < 8; ++c)
        cfg.cells.push_back({{{"voltage", 10.0 * c}}, std::nullopt});
    auto maps = evaluateConfiguration(w, cfg);
    ASSERT_TRUE(maps.ok());
    const FpcmPropertyMap& T = *find(maps.value(), "mechanical.prestress", 0);
    auto fine = resample(T, 8, 4);
    ASSERT_TRUE(fine.ok()) << fine.message();
    EXPECT_DOUBLE_EQ(fine.value().value(3, 1), T.value(1, 0));  // each sub-cell keeps its cell's value
    auto coarse = resample(T, 2, 1);
    ASSERT_TRUE(coarse.ok()) << coarse.message();
    EXPECT_NEAR(coarse.value().value(0, 0), 0.25 * (T.value(0, 0) + T.value(1, 0) + T.value(0, 1) + T.value(1, 1)), 1e-6);
    EXPECT_FALSE(resample(T, 6, 2).ok());  // 4 -> 6 would interpolate
}
